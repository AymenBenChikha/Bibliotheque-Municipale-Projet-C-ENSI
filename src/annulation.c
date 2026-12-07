/* annulation.c : pile LIFO bornée qui permet d'annuler la dernière opération. */
#include <stdio.h>
#include <stdlib.h>
#include "adherent.h"
#include "annulation.h"
#include "catalogue.h"
#include "date.h"
#include "emprunt.h"
#include "erreurs.h"
#include "historique.h"
#include "penalites.h"
#include "reservation.h"

/* ---------- Pile ---------- */

/* Retire l'élément le plus ancien (le fond de la pile) quand la borne est dépassée. */
static void supprimerFond(PileAnnulation *p)
{
    ActionAnnulable *precedent = NULL, *a = p->sommet;
    if (a == NULL) return;
    while (a->suivant != NULL) {
        precedent = a;
        a = a->suivant;
    }
    if (precedent == NULL) p->sommet = NULL;
    else precedent->suivant = NULL;
    free(a);
    p->taille--;
}

/* Si la mémoire manque, l'opération reste valable : elle ne sera simplement pas annulable. */
void empilerAction(Bibliotheque *b, TypeOperation type, int idAdherent, int idEmprunt,
                   const char *reference, float montant)
{
    ActionAnnulable *a = calloc(1, sizeof *a);
    if (a == NULL) return;
    a->type = type;
    a->idAdherent = idAdherent;
    a->idEmprunt = idEmprunt;
    a->montant = montant;
    copierChaine(a->reference, reference, sizeof a->reference);

    a->suivant = b->pile.sommet;
    b->pile.sommet = a;
    b->pile.taille++;
    if (b->pile.taille > TAILLE_PILE_ANNULATION) supprimerFond(&b->pile);
}

void viderPile(PileAnnulation *p)
{
    while (p->sommet != NULL) {
        ActionAnnulable *suivant = p->sommet->suivant;
        free(p->sommet);
        p->sommet = suivant;
    }
    p->taille = 0;
}

/* ---------- Opérations inverses ---------- */

/* Emprunt -> retour sans amende : l'emprunt est effacé comme s'il n'avait pas eu lieu.
   (Si l'emprunt avait servi une réservation, celle-ci n'est pas recréée.) */
static CodeErreur annulerEmprunt(Bibliotheque *b, const ActionAnnulable *action)
{
    Emprunt *e = detacherEmprunt(&b->empruntsEnCours, action->idEmprunt);
    Adherent *a = rechercherAdherent(b->adherents, action->idAdherent);
    Ouvrage *o;
    Exemplaire *exemplaire = rechercherExemplaireParCode(b, action->reference, &o);

    if (e == NULL) return ERR_OPERATION_IMPOSSIBLE;   /* déjà rendu depuis */
    free(e);
    if (a != NULL) {
        a->nbEmpruntsEnCours--;
        a->nbEmpruntsTotal--;
    }
    if (exemplaire != NULL) {
        o->nbEmpruntsTotal--;
        attribuerExemplaire(b, o, exemplaire);
    }
    return OK;
}

/* Retour -> réouverture de l'emprunt, sauf si l'exemplaire a été prêté à quelqu'un d'autre. */
static CodeErreur annulerRetour(Bibliotheque *b, const ActionAnnulable *action)
{
    Adherent *a = rechercherAdherent(b->adherents, action->idAdherent);
    Ouvrage *o;
    Exemplaire *exemplaire = rechercherExemplaireParCode(b, action->reference, &o);
    Reservation *r;
    Emprunt *e;
    Date aucune = {0, 0, 0};

    if (a == NULL || exemplaire == NULL) return ERR_OPERATION_IMPOSSIBLE;
    if (exemplaire->etat != DISPONIBLE && exemplaire->etat != MIS_DE_COTE) return ERR_OPERATION_IMPOSSIBLE;
    e = detacherEmprunt(&b->empruntsTermines, action->idEmprunt);
    if (e == NULL) return ERR_OPERATION_IMPOSSIBLE;

    /* l'exemplaire avait été mis de côté : la réservation retourne en attente */
    if (exemplaire->etat == MIS_DE_COTE) {
        r = trouverReservation(&o->reservations, exemplaire->reservePour);
        if (r != NULL) r->dateLimiteRetrait = aucune;
    }
    exemplaire->etat = EMPRUNTE;
    exemplaire->reservePour = 0;
    recalculerDisponibles(o);

    e->dateRetourEffective = aucune;
    ajouterEmpruntEnQueue(&b->empruntsEnCours, e);
    a->nbEmpruntsEnCours++;
    a->amende -= action->montant;
    if (a->amende < 0.0005f) a->amende = 0;
    actualiserStatut(b, a);
    return OK;
}

/* Paiement -> l'amende est restaurée. */
static CodeErreur annulerPaiement(Bibliotheque *b, const ActionAnnulable *action)
{
    Adherent *a = rechercherAdherent(b->adherents, action->idAdherent);
    if (a == NULL) return ERR_OPERATION_IMPOSSIBLE;
    a->amende += action->montant;
    actualiserStatut(b, a);
    return OK;
}

CodeErreur annulerDerniereOperation(Bibliotheque *b, TypeOperation *typeAnnule)
{
    ActionAnnulable *action = b->pile.sommet;
    CodeErreur code;
    char details[100];

    if (action == NULL) return ERR_PILE_VIDE;

    /* dépiler : l'action quitte la pile, que l'annulation réussisse ou non */
    b->pile.sommet = action->suivant;
    b->pile.taille--;
    if (typeAnnule != NULL) *typeAnnule = action->type;

    switch (action->type) {
    case OP_EMPRUNT:        code = annulerEmprunt(b, action); break;
    case OP_RETOUR:         code = annulerRetour(b, action); break;
    case OP_PAIEMENT:       code = annulerPaiement(b, action); break;
    case OP_RESERVATION:    code = annulerReservation(b, action->idAdherent, action->reference); break;
    case OP_AJOUT_ADHERENT: code = supprimerAdherent(b, action->idAdherent); break;
    case OP_AJOUT_OUVRAGE:  code = supprimerOuvrage(b, action->reference); break;
    default:                code = ERR_OPERATION_IMPOSSIBLE; break;
    }

    if (code == OK) {
        sprintf(details, "annulation : %s", nomOperation(action->type));
        enregistrerOperation(b, OP_ANNULATION, action->idAdherent, action->reference, details);
    }
    free(action);
    return code;
}
