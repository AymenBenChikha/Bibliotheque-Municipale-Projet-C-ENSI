/* adherent.c : liste chaînée des adhérents triée par id. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "adherent.h"
#include "annulation.h"
#include "date.h"
#include "erreurs.h"
#include "historique.h"
#include "listenoire.h"
#include "penalites.h"
#include "reservation.h"

Adherent *creerAdherent(int id, const char *nom, const char *prenom, const char *telephone,
                        const char *email, Date inscription)
{
    Adherent *a = calloc(1, sizeof *a);
    if (a == NULL) return NULL;
    a->id = id;
    copierChaine(a->nom, nom, sizeof a->nom);
    copierChaine(a->prenom, prenom, sizeof a->prenom);
    copierChaine(a->telephone, telephone, sizeof a->telephone);
    copierChaine(a->email, email, sizeof a->email);
    a->dateInscription = inscription;
    a->dateExpiration = ajouterJours(inscription, DUREE_ABONNEMENT_JOURS);
    a->statut = ACTIF;
    return a;
}

CodeErreur insererAdherentTrie(Adherent **tete, Adherent *nouveau)
{
    Adherent *precedent = NULL, *courant = *tete;

    while (courant != NULL && courant->id < nouveau->id) {
        precedent = courant;
        courant = courant->suivant;
    }
    if (courant != NULL && courant->id == nouveau->id) return ERR_DOUBLON;

    nouveau->suivant = courant;
    if (precedent == NULL) *tete = nouveau;
    else precedent->suivant = nouveau;
    return OK;
}

Adherent *rechercherAdherent(Adherent *tete, int id)
{
    Adherent *a;
    for (a = tete; a != NULL && a->id <= id; a = a->suivant)   /* liste triée : arrêt anticipé */
        if (a->id == id) return a;
    return NULL;
}

/* 1 si un autre adhérent que idIgnore porte déjà ces nom, prénom et téléphone. */
static int existeHomonyme(const Bibliotheque *b, int idIgnore, const char *nom,
                          const char *prenom, const char *telephone)
{
    const Adherent *a;
    for (a = b->adherents; a != NULL; a = a->suivant)
        if (a->id != idIgnore && strcmp(a->nom, nom) == 0 && strcmp(a->prenom, prenom) == 0
            && strcmp(a->telephone, telephone) == 0)
            return 1;
    return 0;
}

CodeErreur inscrireAdherent(Bibliotheque *b, const char *nom, const char *prenom,
                            const char *telephone, const char *email, int *idCree)
{
    Adherent *a;
    char details[100];

    if (existeHomonyme(b, 0, nom, prenom, telephone)) return ERR_DOUBLON;
    a = creerAdherent(b->prochainIdAdherent, nom, prenom, telephone, email, dateDuJour(b));
    if (a == NULL) return ERR_MEMOIRE;

    /* l'id est le plus grand de la liste : le maillon se place en queue */
    insererAdherentTrie(&b->adherents, a);
    b->prochainIdAdherent++;
    if (idCree != NULL) *idCree = a->id;

    sprintf(details, "%s %s", a->nom, a->prenom);
    enregistrerOperation(b, OP_AJOUT_ADHERENT, a->id, "", details);
    empilerAction(b, OP_AJOUT_ADHERENT, a->id, 0, "", 0);
    return OK;
}

CodeErreur modifierAdherent(Bibliotheque *b, int id, const char *nom, const char *prenom,
                            const char *telephone, const char *email)
{
    Adherent *a = rechercherAdherent(b->adherents, id);
    if (a == NULL) return ERR_INTROUVABLE;

    /* une chaîne vide signifie « garder l'ancienne valeur » */
    if (nom[0] == '\0')       nom = a->nom;
    if (prenom[0] == '\0')    prenom = a->prenom;
    if (telephone[0] == '\0') telephone = a->telephone;
    if (email[0] == '\0')     email = a->email;
    if (existeHomonyme(b, id, nom, prenom, telephone)) return ERR_DOUBLON;

    if (nom != a->nom)             copierChaine(a->nom, nom, sizeof a->nom);
    if (prenom != a->prenom)       copierChaine(a->prenom, prenom, sizeof a->prenom);
    if (telephone != a->telephone) copierChaine(a->telephone, telephone, sizeof a->telephone);
    if (email != a->email)         copierChaine(a->email, email, sizeof a->email);
    return OK;
}

CodeErreur supprimerAdherent(Bibliotheque *b, int id)
{
    Adherent *precedent = NULL, *a = b->adherents;
    char details[100];

    while (a != NULL && a->id != id) {
        precedent = a;
        a = a->suivant;
    }
    if (a == NULL) return ERR_INTROUVABLE;
    if (a->nbEmpruntsEnCours > 0 || a->amende > 0) return ERR_SUPPRESSION_REFUSEE;

    annulerReservationsAdherent(b, id);
    oublierListeNoire(b, id);
    if (precedent == NULL) b->adherents = a->suivant;
    else precedent->suivant = a->suivant;

    sprintf(details, "%s %s", a->nom, a->prenom);
    enregistrerOperation(b, OP_SUPPR_ADHERENT, id, "", details);
    free(a);
    return OK;
}

CodeErreur renouvelerAbonnement(Bibliotheque *b, int id)
{
    Adherent *a = rechercherAdherent(b->adherents, id);
    Date depart = dateDuJour(b);

    if (a == NULL) return ERR_INTROUVABLE;
    /* un abonnement encore valide est prolongé à partir de sa date de fin */
    if (comparerDates(a->dateExpiration, depart) > 0) depart = a->dateExpiration;
    a->dateExpiration = ajouterJours(depart, DUREE_ABONNEMENT_JOURS);
    actualiserStatut(b, a);
    return OK;
}

int adherentBloque(const Adherent *a)
{
    return a->statut != ACTIF || a->amende > 0;
}

void mettreAJourStatuts(Bibliotheque *b)
{
    Adherent *a;
    for (a = b->adherents; a != NULL; a = a->suivant) actualiserStatut(b, a);
}

void libererAdherents(Adherent **tete)
{
    while (*tete != NULL) {
        Adherent *suivant = (*tete)->suivant;
        free(*tete);
        *tete = suivant;
    }
}
