/* listenoire.c : liste noire et contrôle de l'autorisation d'emprunter. */
#include <stdio.h>
#include <stdlib.h>
#include "adherent.h"
#include "date.h"
#include "erreurs.h"
#include "historique.h"
#include "listenoire.h"

EntreeListeNoire *rechercherListeNoire(const Bibliotheque *b, int idAdherent)
{
    EntreeListeNoire *e;
    for (e = b->listeNoire; e != NULL; e = e->suivant)
        if (e->idAdherent == idAdherent) return e;
    return NULL;
}

CodeErreur ajouterListeNoire(Bibliotheque *b, int idAdherent, const char *motif)
{
    EntreeListeNoire *e;

    if (rechercherAdherent(b->adherents, idAdherent) == NULL) return ERR_INTROUVABLE;
    if (rechercherListeNoire(b, idAdherent) != NULL) return ERR_DOUBLON;
    e = calloc(1, sizeof *e);
    if (e == NULL) return ERR_MEMOIRE;

    e->idAdherent = idAdherent;
    e->date = dateDuJour(b);
    copierChaine(e->motif, motif, sizeof e->motif);
    e->suivant = b->listeNoire;   /* ajout en tête : l'ordre n'a pas d'importance */
    b->listeNoire = e;
    enregistrerOperation(b, OP_LISTE_NOIRE_AJOUT, idAdherent, "", motif);
    return OK;
}

/* Retire le maillon de la liste. Renvoie 1 s'il existait. */
static int detacher(Bibliotheque *b, int idAdherent)
{
    EntreeListeNoire *precedent = NULL, *e = b->listeNoire;

    while (e != NULL && e->idAdherent != idAdherent) {
        precedent = e;
        e = e->suivant;
    }
    if (e == NULL) return 0;
    if (precedent == NULL) b->listeNoire = e->suivant;
    else precedent->suivant = e->suivant;
    free(e);
    return 1;
}

CodeErreur retirerListeNoire(Bibliotheque *b, int idAdherent)
{
    if (!detacher(b, idAdherent)) return ERR_INTROUVABLE;
    enregistrerOperation(b, OP_LISTE_NOIRE_RETRAIT, idAdherent, "", "retiré de la liste noire");
    return OK;
}

void oublierListeNoire(Bibliotheque *b, int idAdherent)
{
    detacher(b, idAdherent);
}

int estAutorise(const Bibliotheque *b, const Adherent *a)
{
    return !adherentBloque(a) && rechercherListeNoire(b, a->id) == NULL;
}

CodeErreur verifierAutorisation(const Bibliotheque *b, int idAdherent, char *raison, size_t taille)
{
    const Adherent *a = rechercherAdherent(b->adherents, idAdherent);
    const EntreeListeNoire *noire = rechercherListeNoire(b, idAdherent);
    char texte[160];
    CodeErreur code = ERR_ADHERENT_BLOQUE;

    if (a == NULL) return ERR_INTROUVABLE;
    if (noire != NULL)                 sprintf(texte, "Refusé : sur la liste noire (%s).", noire->motif);
    else if (a->statut == SUSPENDU)    sprintf(texte, "Refusé : adhérent suspendu pour retard ou amende.");
    else if (a->statut == EXPIRE)      sprintf(texte, "Refusé : abonnement expiré.");
    else if (a->amende > 0)            sprintf(texte, "Refusé : amende impayée de %.3f DT.", a->amende);
    else if (a->nbEmpruntsEnCours >= MAX_EMPRUNTS) {
        sprintf(texte, "Refusé : quota atteint (%d emprunts en cours).", a->nbEmpruntsEnCours);
        code = ERR_QUOTA_ATTEINT;
    } else {
        sprintf(texte, "Autorisé à emprunter (%d emprunt(s) en cours sur %d).", a->nbEmpruntsEnCours, MAX_EMPRUNTS);
        code = OK;
    }
    copierChaine(raison, texte, taille);
    return code;
}

void libererListeNoire(EntreeListeNoire **tete)
{
    while (*tete != NULL) {
        EntreeListeNoire *suivant = (*tete)->suivant;
        free(*tete);
        *tete = suivant;
    }
}
