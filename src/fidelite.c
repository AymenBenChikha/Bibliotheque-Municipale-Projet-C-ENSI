/* fidelite.c : meilleur lecteur du mois et historique des récompenses. */
#include <stdio.h>
#include <stdlib.h>
#include "catalogue.h"
#include "date.h"
#include "erreurs.h"
#include "fidelite.h"
#include "historique.h"

static int compterDansListe(const Emprunt *e, int idAdherent, int mois, int annee)
{
    int n = 0;
    for (; e != NULL; e = e->suivant)
        if (e->idAdherent == idAdherent && e->dateEmprunt.mois == mois && e->dateEmprunt.annee == annee) n++;
    return n;
}

int livresLusDuMois(const Bibliotheque *b, int idAdherent, int mois, int annee)
{
    return compterDansListe(b->empruntsEnCours, idAdherent, mois, annee)
         + compterDansListe(b->empruntsTermines, idAdherent, mois, annee);
}

const Adherent *meilleurLecteur(const Bibliotheque *b, int mois, int annee, int *nbLivres)
{
    const Adherent *a, *meilleur = NULL;
    int n, maximum = 0;

    /* la liste est triée par n° : en cas d'égalité, le premier rencontré est gardé */
    for (a = b->adherents; a != NULL; a = a->suivant) {
        n = livresLusDuMois(b, a->id, mois, annee);
        if (n > maximum) {
            maximum = n;
            meilleur = a;
        }
    }
    if (nbLivres != NULL) *nbLivres = maximum;
    return meilleur;
}

const Recompense *rechercherRecompense(const Bibliotheque *b, int mois, int annee)
{
    const Recompense *r;
    for (r = b->recompenses; r != NULL; r = r->suivant)
        if (r->mois == mois && r->annee == annee) return r;
    return NULL;
}

CodeErreur attribuerPrix(Bibliotheque *b, int mois, int annee, const char *prix, int *idGagnant)
{
    Date jour = dateDuJour(b);
    const Adherent *gagnant;
    Recompense *r, *dernier;
    char details[100];
    int nbLivres = 0;

    if (mois < 1 || mois > 12) return ERR_SAISIE;
    if (annee > jour.annee || (annee == jour.annee && mois >= jour.mois))
        return ERR_OPERATION_IMPOSSIBLE;                       /* le mois n'est pas terminé */
    if (rechercherRecompense(b, mois, annee) != NULL) return ERR_DOUBLON;   /* prix déjà attribué */
    gagnant = meilleurLecteur(b, mois, annee, &nbLivres);
    if (gagnant == NULL) return ERR_INTROUVABLE;               /* personne n'a lu ce mois-là */

    r = calloc(1, sizeof *r);
    if (r == NULL) return ERR_MEMOIRE;
    r->idAdherent = gagnant->id;
    r->mois = mois;
    r->annee = annee;
    r->nbLivres = nbLivres;
    r->date = jour;
    copierChaine(r->prix, prix, sizeof r->prix);

    if (b->recompenses == NULL) {
        b->recompenses = r;
    } else {
        for (dernier = b->recompenses; dernier->suivant != NULL; dernier = dernier->suivant) { }
        dernier->suivant = r;
    }
    if (idGagnant != NULL) *idGagnant = gagnant->id;

    sprintf(details, "%02d/%04d, %d livre(s) : %.59s", mois % 100, annee % 10000, nbLivres % 1000, r->prix);
    enregistrerOperation(b, OP_RECOMPENSE, gagnant->id, "", details);
    return OK;
}

CodeErreur offrirLivre(Bibliotheque *b, int mois, int annee, const char *isbn, int *idGagnant, char *codeOffert)
{
    Ouvrage *o = rechercherParISBN(b->catalogue, isbn);
    const Exemplaire *e;
    char prix[60], code[20];
    CodeErreur c;

    if (o == NULL) return ERR_INTROUVABLE;
    for (e = o->exemplaires; e != NULL && e->etat != DISPONIBLE; e = e->suivant) { }
    if (e == NULL) return ERR_AUCUN_DISPONIBLE;        /* on n'offre qu'un exemplaire présent en rayon */
    copierChaine(code, e->code, sizeof code);

    /* le prix est d'abord attribué (toutes ses règles sont vérifiées), puis l'exemplaire quitte le fonds */
    sprintf(prix, "Livre offert : %.40s", o->titre);
    c = attribuerPrix(b, mois, annee, prix, idGagnant);
    if (c != OK) return c;
    if (codeOffert != NULL) copierChaine(codeOffert, code, sizeof code);
    return supprimerExemplaire(b, code);
}

void libererRecompenses(Recompense **tete)
{
    while (*tete != NULL) {
        Recompense *suivant = (*tete)->suivant;
        free(*tete);
        *tete = suivant;
    }
}
