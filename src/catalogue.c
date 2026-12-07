/* catalogue.c : liste chaînée des ouvrages triée par ISBN, et exemplaires de chaque ouvrage. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "annulation.h"
#include "catalogue.h"
#include "erreurs.h"
#include "evaluation.h"
#include "historique.h"
#include "reservation.h"

/* ---------- Liste des ouvrages ---------- */

Ouvrage *creerOuvrage(const char *isbn, const char *titre, const char *auteur,
                      const char *editeur, int annee, const char *categorie)
{
    Ouvrage *o = calloc(1, sizeof *o);   /* calloc : compteurs à 0, pointeurs à NULL */
    if (o == NULL) return NULL;
    copierChaine(o->isbn, isbn, sizeof o->isbn);
    copierChaine(o->titre, titre, sizeof o->titre);
    copierChaine(o->auteur, auteur, sizeof o->auteur);
    copierChaine(o->editeur, editeur, sizeof o->editeur);
    copierChaine(o->categorie, categorie, sizeof o->categorie);
    o->annee = annee;
    return o;
}

CodeErreur insererTrie(Ouvrage **tete, Ouvrage *nouveau)
{
    Ouvrage *precedent = NULL, *courant = *tete;

    /* on avance tant que l'ISBN courant est plus petit */
    while (courant != NULL && strcmp(courant->isbn, nouveau->isbn) < 0) {
        precedent = courant;
        courant = courant->suivant;
    }
    if (courant != NULL && strcmp(courant->isbn, nouveau->isbn) == 0) return ERR_DOUBLON;

    nouveau->suivant = courant;                      /* courant == NULL : insertion en queue */
    if (precedent == NULL) *tete = nouveau;          /* insertion en tête */
    else precedent->suivant = nouveau;               /* insertion au milieu ou en queue */
    return OK;
}

Ouvrage *rechercherParISBN(Ouvrage *tete, const char *isbn)
{
    Ouvrage *o;
    for (o = tete; o != NULL; o = o->suivant) {
        int comparaison = strcmp(o->isbn, isbn);
        if (comparaison == 0) return o;
        if (comparaison > 0) return NULL;   /* liste triée : on a dépassé la clé */
    }
    return NULL;
}

int ouvrageCorrespond(const Ouvrage *o, const char *motif)
{
    return contientSansCasse(o->titre, motif) || contientSansCasse(o->auteur, motif)
        || contientSansCasse(o->categorie, motif);
}

CodeErreur ajouterOuvrage(Bibliotheque *b, const char *isbn, const char *titre, const char *auteur,
                          const char *editeur, int annee, const char *categorie)
{
    Ouvrage *o = creerOuvrage(isbn, titre, auteur, editeur, annee, categorie);
    if (o == NULL) return ERR_MEMOIRE;
    if (insererTrie(&b->catalogue, o) != OK) {
        free(o);
        return ERR_DOUBLON;
    }
    enregistrerOperation(b, OP_AJOUT_OUVRAGE, 0, isbn, titre);
    empilerAction(b, OP_AJOUT_OUVRAGE, 0, 0, isbn, 0);
    return OK;
}

CodeErreur modifierOuvrage(Bibliotheque *b, const char *isbn, const char *titre, const char *auteur,
                           const char *editeur, int annee, const char *categorie)
{
    Ouvrage *o = rechercherParISBN(b->catalogue, isbn);
    if (o == NULL) return ERR_INTROUVABLE;
    if (titre[0] != '\0')     copierChaine(o->titre, titre, sizeof o->titre);
    if (auteur[0] != '\0')    copierChaine(o->auteur, auteur, sizeof o->auteur);
    if (editeur[0] != '\0')   copierChaine(o->editeur, editeur, sizeof o->editeur);
    if (categorie[0] != '\0') copierChaine(o->categorie, categorie, sizeof o->categorie);
    if (annee != 0)           o->annee = annee;
    return OK;
}

static void libererExemplaires(Ouvrage *o)
{
    while (o->exemplaires != NULL) {
        Exemplaire *suivant = o->exemplaires->suivant;
        free(o->exemplaires);
        o->exemplaires = suivant;
    }
}

CodeErreur supprimerOuvrage(Bibliotheque *b, const char *isbn)
{
    Ouvrage *precedent = NULL, *o = b->catalogue;
    Exemplaire *e;

    while (o != NULL && strcmp(o->isbn, isbn) != 0) {
        precedent = o;
        o = o->suivant;
    }
    if (o == NULL) return ERR_INTROUVABLE;

    if (!estVide(&o->reservations)) return ERR_SUPPRESSION_REFUSEE;
    for (e = o->exemplaires; e != NULL; e = e->suivant)
        if (e->etat == EMPRUNTE) return ERR_SUPPRESSION_REFUSEE;

    /* le maillon précédent saute par-dessus l'ouvrage (tête, milieu ou queue) */
    if (precedent == NULL) b->catalogue = o->suivant;
    else precedent->suivant = o->suivant;

    enregistrerOperation(b, OP_SUPPR_OUVRAGE, 0, o->isbn, o->titre);
    supprimerEvaluationsOuvrage(b, o->isbn);
    libererExemplaires(o);
    free(o);
    return OK;
}

/* ---------- Exemplaires ---------- */

void recalculerDisponibles(Ouvrage *o)
{
    const Exemplaire *e;
    o->nbExemplaires = 0;
    o->nbDisponibles = 0;
    for (e = o->exemplaires; e != NULL; e = e->suivant) {
        o->nbExemplaires++;
        if (e->etat == DISPONIBLE) o->nbDisponibles++;
    }
}

/* Crée un exemplaire et l'ajoute en fin de liste. Renvoie NULL si la mémoire manque. */
Exemplaire *attacherExemplaire(Ouvrage *o, const char *code, EtatExemplaire etat, int reservePour)
{
    Exemplaire *dernier, *e = calloc(1, sizeof *e);
    if (e == NULL) return NULL;
    copierChaine(e->code, code, sizeof e->code);
    e->etat = etat;
    e->reservePour = reservePour;

    if (o->exemplaires == NULL) {
        o->exemplaires = e;
    } else {
        for (dernier = o->exemplaires; dernier->suivant != NULL; dernier = dernier->suivant) { }
        dernier->suivant = e;
    }
    recalculerDisponibles(o);
    return e;
}

Exemplaire *rechercherExemplaire(Ouvrage *o, const char *code)
{
    Exemplaire *e;
    for (e = o->exemplaires; e != NULL; e = e->suivant)
        if (strcmp(e->code, code) == 0) return e;
    return NULL;
}

/* Le code "ISBN-NN" commence par l'ISBN : on retrouve d'abord l'ouvrage, puis l'exemplaire. */
Exemplaire *rechercherExemplaireParCode(Bibliotheque *b, const char *code, Ouvrage **ouvrage)
{
    char isbn[14];
    Ouvrage *o;

    copierChaine(isbn, code, sizeof isbn);   /* garde les 13 premiers caractères */
    o = rechercherParISBN(b->catalogue, isbn);
    if (ouvrage != NULL) *ouvrage = o;
    return o == NULL ? NULL : rechercherExemplaire(o, code);
}

/* Numéro NN d'un code "ISBN-NN". */
static int numeroExemplaire(const char *code)
{
    const char *tiret = strrchr(code, '-');
    return tiret == NULL ? 0 : atoi(tiret + 1);
}

CodeErreur ajouterExemplaire(Bibliotheque *b, const char *isbn, char *codeCree)
{
    Ouvrage *o = rechercherParISBN(b->catalogue, isbn);
    Exemplaire *e;
    char code[20];
    int numeroMax = 0;

    if (o == NULL) return ERR_INTROUVABLE;
    for (e = o->exemplaires; e != NULL; e = e->suivant)
        if (numeroExemplaire(e->code) > numeroMax) numeroMax = numeroExemplaire(e->code);
    if (numeroMax >= 99) return ERR_OPERATION_IMPOSSIBLE;

    sprintf(code, "%.13s-%02d", o->isbn, (numeroMax + 1) % 100);   /* % 100 : deux chiffres au plus */
    e = attacherExemplaire(o, code, DISPONIBLE, 0);
    if (e == NULL) return ERR_MEMOIRE;

    attribuerExemplaire(b, o, e);   /* quelqu'un l'attend peut-être dans la file */
    enregistrerOperation(b, OP_AJOUT_EXEMPLAIRE, 0, code, o->titre);
    if (codeCree != NULL) copierChaine(codeCree, code, sizeof code);
    return OK;
}

CodeErreur supprimerExemplaire(Bibliotheque *b, const char *code)
{
    Ouvrage *o;
    Exemplaire *precedent = NULL, *e;

    if (rechercherExemplaireParCode(b, code, &o) == NULL) return ERR_INTROUVABLE;
    for (e = o->exemplaires; strcmp(e->code, code) != 0; e = e->suivant) precedent = e;
    if (e->etat == EMPRUNTE || e->etat == MIS_DE_COTE) return ERR_SUPPRESSION_REFUSEE;

    if (precedent == NULL) o->exemplaires = e->suivant;
    else precedent->suivant = e->suivant;
    free(e);
    recalculerDisponibles(o);
    enregistrerOperation(b, OP_SUPPR_EXEMPLAIRE, 0, code, o->titre);
    return OK;
}

/* Seuls les passages entre DISPONIBLE, ABIME et PERDU se font à la main :
   EMPRUNTE et MIS_DE_COTE sont gérés par les emprunts et les réservations. */
CodeErreur changerEtatExemplaire(Bibliotheque *b, const char *code, EtatExemplaire etat)
{
    Ouvrage *o;
    Exemplaire *e = rechercherExemplaireParCode(b, code, &o);

    if (e == NULL) return ERR_INTROUVABLE;
    if (e->etat == EMPRUNTE || e->etat == MIS_DE_COTE) return ERR_OPERATION_IMPOSSIBLE;
    if (etat == EMPRUNTE || etat == MIS_DE_COTE) return ERR_OPERATION_IMPOSSIBLE;

    e->etat = etat;
    if (etat == DISPONIBLE) attribuerExemplaire(b, o, e);   /* sert la file si elle attend */
    recalculerDisponibles(o);
    return OK;
}

/* ---------- Libération ---------- */

void libererCatalogue(Ouvrage **tete)
{
    while (*tete != NULL) {
        Ouvrage *suivant = (*tete)->suivant;
        libererExemplaires(*tete);            /* d'abord ce que l'ouvrage possède */
        viderFile(&(*tete)->reservations);
        free(*tete);                          /* puis l'ouvrage lui-même */
        *tete = suivant;
    }
}
