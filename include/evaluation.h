/*
 * evaluation.h : notes de 1 à 5 étoiles données par les adhérents aux livres qu'ils ont lus.
 *
 * Structure : liste chaînée (on ajoute une évaluation à chaque retour, sans limite de taille).
 * Un adhérent n'a qu'une évaluation par livre : noter à nouveau remplace l'ancienne note.
 */
#ifndef EVALUATION_H
#define EVALUATION_H

#include "types.h"

Evaluation *rechercherEvaluation(const Bibliotheque *b, int idAdherent, const char *isbn);
CodeErreur  evaluerLivre(Bibliotheque *b, int idAdherent, const char *isbn, int note);
/* Moyenne des notes d'un livre (0 si aucune) ; nombre reçoit le nombre de notes. */
float       moyenneNotes(const Bibliotheque *b, const char *isbn, int *nombre);
void        supprimerEvaluationsOuvrage(Bibliotheque *b, const char *isbn);
void        libererEvaluations(Evaluation **tete);

#endif
