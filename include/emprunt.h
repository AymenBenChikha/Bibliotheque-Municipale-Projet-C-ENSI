/*
 * emprunt.h : emprunts, retours et renouvellements.
 *
 * Structure : deux listes chaînées (emprunts en cours, emprunts terminés).
 * Leur taille varie sans cesse ; un retour déplace simplement un maillon d'une liste à l'autre.
 */
#ifndef EMPRUNT_H
#define EMPRUNT_H

#include "types.h"

CodeErreur emprunter(Bibliotheque *b, int idAdherent, const char *isbn, char *codeAttribue);
/* idAPrevenir reçoit l'adhérent pour qui l'exemplaire est mis de côté, ou 0. */
CodeErreur retourner(Bibliotheque *b, const char *codeExemplaire, float *amendeCalculee, int *idAPrevenir);
CodeErreur renouveler(Bibliotheque *b, const char *codeExemplaire);

/* 1 si l'adhérent a déjà emprunté ce livre (emprunt en cours ou terminé). */
int      adherentALu(const Bibliotheque *b, int idAdherent, const char *isbn);
Emprunt *rechercherEmpruntEnCours(Bibliotheque *b, const char *codeExemplaire);
void     ajouterEmpruntEnQueue(Emprunt **tete, Emprunt *e);
Emprunt *detacherEmprunt(Emprunt **tete, int idEmprunt);     /* retire le maillon sans le libérer */

/* Copie des emprunts en retard, triée par jours de retard décroissants. À libérer. */
Emprunt *listerRetards(const Bibliotheque *b);
/* Date de retour prévue la plus proche pour un ouvrage ({0,0,0} si aucun emprunt). */
Date     prochainRetourPrevu(const Bibliotheque *b, const char *isbn);

void libererEmprunts(Emprunt **tete);

#endif
