/* emprunt.c : emprunts, retours, renouvellements et listes d'emprunts. */
#include <stdlib.h>
#include <string.h>
#include "adherent.h"
#include "annulation.h"
#include "catalogue.h"
#include "date.h"
#include "emprunt.h"
#include "erreurs.h"
#include "historique.h"
#include "listenoire.h"
#include "penalites.h"
#include "reservation.h"

/* ---------- Outils sur les listes d'emprunts ---------- */

Emprunt *rechercherEmpruntEnCours(Bibliotheque *b, const char *codeExemplaire)
{
    Emprunt *e;
    for (e = b->empruntsEnCours; e != NULL; e = e->suivant)
        if (strcmp(e->codeExemplaire, codeExemplaire) == 0) return e;
    return NULL;
}

int adherentALu(const Bibliotheque *b, int idAdherent, const char *isbn)
{
    const Emprunt *e;
    for (e = b->empruntsEnCours; e != NULL; e = e->suivant)
        if (e->idAdherent == idAdherent && strcmp(e->isbn, isbn) == 0) return 1;
    for (e = b->empruntsTermines; e != NULL; e = e->suivant)
        if (e->idAdherent == idAdherent && strcmp(e->isbn, isbn) == 0) return 1;
    return 0;
}

void ajouterEmpruntEnQueue(Emprunt **tete, Emprunt *e)
{
    Emprunt *dernier;
    e->suivant = NULL;
    if (*tete == NULL) {
        *tete = e;
        return;
    }
    for (dernier = *tete; dernier->suivant != NULL; dernier = dernier->suivant) { }
    dernier->suivant = e;
}

Emprunt *detacherEmprunt(Emprunt **tete, int idEmprunt)
{
    Emprunt *precedent = NULL, *e = *tete;

    while (e != NULL && e->idEmprunt != idEmprunt) {
        precedent = e;
        e = e->suivant;
    }
    if (e == NULL) return NULL;
    if (precedent == NULL) *tete = e->suivant;
    else precedent->suivant = e->suivant;
    e->suivant = NULL;
    return e;
}

void libererEmprunts(Emprunt **tete)
{
    while (*tete != NULL) {
        Emprunt *suivant = (*tete)->suivant;
        free(*tete);
        *tete = suivant;
    }
}

/* ---------- Emprunter ---------- */

/* L'exemplaire mis de côté pour l'adhérent est prioritaire ; sinon le premier disponible. */
static Exemplaire *choisirExemplaire(Ouvrage *o, int idAdherent)
{
    Exemplaire *e;
    for (e = o->exemplaires; e != NULL; e = e->suivant)
        if (e->etat == MIS_DE_COTE && e->reservePour == idAdherent) return e;
    for (e = o->exemplaires; e != NULL; e = e->suivant)
        if (e->etat == DISPONIBLE) return e;
    return NULL;
}

CodeErreur emprunter(Bibliotheque *b, int idAdherent, const char *isbn, char *codeAttribue)
{
    Adherent *a = rechercherAdherent(b->adherents, idAdherent);
    Ouvrage *o;
    Exemplaire *exemplaire;
    Emprunt *e;

    /* 1. contrôles, dans l'ordre du cahier des charges */
    if (a == NULL) return ERR_INTROUVABLE;
    if (!estAutorise(b, a)) return ERR_ADHERENT_BLOQUE;   /* liste noire, suspension, amende... */
    if (a->nbEmpruntsEnCours >= MAX_EMPRUNTS) return ERR_QUOTA_ATTEINT;
    o = rechercherParISBN(b->catalogue, isbn);
    if (o == NULL) return ERR_INTROUVABLE;
    exemplaire = choisirExemplaire(o, idAdherent);
    if (exemplaire == NULL) return ERR_AUCUN_DISPONIBLE;

    /* 2. allocation avant toute modification : en cas d'échec, rien n'a changé */
    e = calloc(1, sizeof *e);
    if (e == NULL) return ERR_MEMOIRE;

    /* 3. l'emprunt lui-même */
    e->idEmprunt = b->prochainIdEmprunt++;
    e->idAdherent = idAdherent;
    copierChaine(e->codeExemplaire, exemplaire->code, sizeof e->codeExemplaire);
    copierChaine(e->isbn, o->isbn, sizeof e->isbn);
    e->dateEmprunt = dateDuJour(b);
    e->dateRetourPrevue = ajouterJours(e->dateEmprunt, DUREE_PRET_JOURS);
    ajouterEmpruntEnQueue(&b->empruntsEnCours, e);

    /* 4. exemplaire, file et compteurs */
    if (exemplaire->etat == MIS_DE_COTE) retirerDeLaFile(&o->reservations, idAdherent);
    exemplaire->etat = EMPRUNTE;
    exemplaire->reservePour = 0;
    recalculerDisponibles(o);
    o->nbEmpruntsTotal++;
    a->nbEmpruntsEnCours++;
    a->nbEmpruntsTotal++;

    if (codeAttribue != NULL) copierChaine(codeAttribue, exemplaire->code, sizeof exemplaire->code);
    enregistrerOperation(b, OP_EMPRUNT, idAdherent, exemplaire->code, o->titre);
    empilerAction(b, OP_EMPRUNT, idAdherent, e->idEmprunt, exemplaire->code, 0);
    return OK;
}

/* ---------- Retourner ---------- */

CodeErreur retourner(Bibliotheque *b, const char *codeExemplaire, float *amendeCalculee, int *idAPrevenir)
{
    Emprunt *e = rechercherEmpruntEnCours(b, codeExemplaire);
    Adherent *a;
    Ouvrage *o;
    Exemplaire *exemplaire;
    Date jour = dateDuJour(b);
    float amende;
    int servi = 0;
    char details[100] = "sans retard";

    if (e == NULL) return ERR_INTROUVABLE;
    a = rechercherAdherent(b->adherents, e->idAdherent);
    exemplaire = rechercherExemplaireParCode(b, codeExemplaire, &o);

    /* 1. amende de retard (module pénalités) */
    amende = calculerAmende(joursDeRetard(e, jour));
    if (amende > 0) sprintf(details, "%d jour(s) de retard, amende %.3f", joursDeRetard(e, jour), amende);

    /* 2. l'emprunt passe de la liste « en cours » à la liste « terminés » */
    detacherEmprunt(&b->empruntsEnCours, e->idEmprunt);
    e->dateRetourEffective = jour;
    ajouterEmpruntEnQueue(&b->empruntsTermines, e);

    /* 3. l'exemplaire va à la tête de la file de réservations, sinon il redevient disponible */
    if (exemplaire != NULL) servi = attribuerExemplaire(b, o, exemplaire);

    /* 4. compte de l'adhérent */
    if (a != NULL) {
        a->nbEmpruntsEnCours--;
        a->amende += amende;
        actualiserStatut(b, a);   /* suspension automatique si le seuil est dépassé */
    }

    if (amendeCalculee != NULL) *amendeCalculee = amende;
    if (idAPrevenir != NULL) *idAPrevenir = servi;
    enregistrerOperation(b, OP_RETOUR, e->idAdherent, codeExemplaire, details);
    if (amende > 0) enregistrerOperation(b, OP_PENALITE, e->idAdherent, codeExemplaire, details);
    empilerAction(b, OP_RETOUR, e->idAdherent, e->idEmprunt, codeExemplaire, amende);
    return OK;
}

/* ---------- Renouveler ---------- */

CodeErreur renouveler(Bibliotheque *b, const char *codeExemplaire)
{
    Emprunt *e = rechercherEmpruntEnCours(b, codeExemplaire);
    Ouvrage *o;

    if (e == NULL) return ERR_INTROUVABLE;
    o = rechercherParISBN(b->catalogue, e->isbn);

    if (e->renouvele) return ERR_RENOUVELLEMENT_REFUSE;                          /* une seule fois */
    if (joursDeRetard(e, dateDuJour(b)) > 0) return ERR_RENOUVELLEMENT_REFUSE;   /* en retard */
    if (o != NULL && !estVide(&o->reservations)) return ERR_RENOUVELLEMENT_REFUSE; /* attendu */

    e->renouvele = 1;
    e->dateRetourPrevue = ajouterJours(e->dateRetourPrevue, DUREE_PRET_JOURS);
    enregistrerOperation(b, OP_RENOUVELLEMENT, e->idAdherent, codeExemplaire, o != NULL ? o->titre : "");
    return OK;
}

/* ---------- Listes ---------- */

Emprunt *listerRetards(const Bibliotheque *b)
{
    Date jour = dateDuJour(b);
    Emprunt *tete = NULL, *copie, *precedent, *courant;
    const Emprunt *e;

    for (e = b->empruntsEnCours; e != NULL; e = e->suivant) {
        if (joursDeRetard(e, jour) == 0) continue;
        copie = malloc(sizeof *copie);
        if (copie == NULL) break;   /* mémoire pleine : la liste est seulement incomplète */
        *copie = *e;

        /* insertion triée : la date prévue la plus ancienne (plus gros retard) en premier */
        precedent = NULL;
        courant = tete;
        while (courant != NULL && comparerDates(courant->dateRetourPrevue, copie->dateRetourPrevue) <= 0) {
            precedent = courant;
            courant = courant->suivant;
        }
        copie->suivant = courant;
        if (precedent == NULL) tete = copie;
        else precedent->suivant = copie;
    }
    return tete;
}

Date prochainRetourPrevu(const Bibliotheque *b, const char *isbn)
{
    Date proche = {0, 0, 0};
    const Emprunt *e;

    for (e = b->empruntsEnCours; e != NULL; e = e->suivant)
        if (strcmp(e->isbn, isbn) == 0
            && (dateVide(proche) || comparerDates(e->dateRetourPrevue, proche) < 0))
            proche = e->dateRetourPrevue;
    return proche;
}
