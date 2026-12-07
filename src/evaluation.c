/* evaluation.c : enregistrement des notes et calcul des moyennes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "adherent.h"
#include "catalogue.h"
#include "date.h"
#include "emprunt.h"
#include "erreurs.h"
#include "evaluation.h"
#include "historique.h"

Evaluation *rechercherEvaluation(const Bibliotheque *b, int idAdherent, const char *isbn)
{
    Evaluation *e;
    for (e = b->evaluations; e != NULL; e = e->suivant)
        if (e->idAdherent == idAdherent && strcmp(e->isbn, isbn) == 0) return e;
    return NULL;
}

CodeErreur evaluerLivre(Bibliotheque *b, int idAdherent, const char *isbn, int note)
{
    const Ouvrage *o = rechercherParISBN(b->catalogue, isbn);
    Evaluation *e, *dernier;
    char details[100];

    if (rechercherAdherent(b->adherents, idAdherent) == NULL || o == NULL) return ERR_INTROUVABLE;
    if (note < NOTE_MIN || note > NOTE_MAX) return ERR_SAISIE;
    if (!adherentALu(b, idAdherent, isbn)) return ERR_OPERATION_IMPOSSIBLE;   /* on ne note que ce qu'on a lu */

    e = rechercherEvaluation(b, idAdherent, isbn);
    if (e == NULL) {
        e = calloc(1, sizeof *e);
        if (e == NULL) return ERR_MEMOIRE;
        e->idAdherent = idAdherent;
        copierChaine(e->isbn, isbn, sizeof e->isbn);
        /* ajout en queue : la liste reste dans l'ordre chronologique */
        if (b->evaluations == NULL) {
            b->evaluations = e;
        } else {
            for (dernier = b->evaluations; dernier->suivant != NULL; dernier = dernier->suivant) { }
            dernier->suivant = e;
        }
    }
    e->note = note;
    e->date = dateDuJour(b);

    sprintf(details, "note %d/%d : %.80s", note, NOTE_MAX, o->titre);
    enregistrerOperation(b, OP_EVALUATION, idAdherent, isbn, details);
    return OK;
}

float moyenneNotes(const Bibliotheque *b, const char *isbn, int *nombre)
{
    const Evaluation *e;
    int total = 0, n = 0;

    for (e = b->evaluations; e != NULL; e = e->suivant)
        if (strcmp(e->isbn, isbn) == 0) {
            total += e->note;
            n++;
        }
    if (nombre != NULL) *nombre = n;
    return n == 0 ? 0 : (float)total / (float)n;
}

void supprimerEvaluationsOuvrage(Bibliotheque *b, const char *isbn)
{
    Evaluation *precedent = NULL, *e = b->evaluations, *suivant;

    while (e != NULL) {
        suivant = e->suivant;
        if (strcmp(e->isbn, isbn) == 0) {
            if (precedent == NULL) b->evaluations = suivant;
            else precedent->suivant = suivant;
            free(e);
        } else {
            precedent = e;
        }
        e = suivant;
    }
}

void libererEvaluations(Evaluation **tete)
{
    while (*tete != NULL) {
        Evaluation *suivant = (*tete)->suivant;
        free(*tete);
        *tete = suivant;
    }
}
