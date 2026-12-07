/*
 * annulation.h : annulation de la dernière opération (module bonus).
 *
 * Structure : pile LIFO, car on annule toujours l'opération la plus récente d'abord.
 * La pile est bornée à TAILLE_PILE_ANNULATION et ne vit que le temps de la session.
 */
#ifndef ANNULATION_H
#define ANNULATION_H

#include "types.h"

void empilerAction(Bibliotheque *b, TypeOperation type, int idAdherent, int idEmprunt,
                   const char *reference, float montant);
/* typeAnnule reçoit le type de l'opération qu'on a tenté d'annuler. */
CodeErreur annulerDerniereOperation(Bibliotheque *b, TypeOperation *typeAnnule);
void viderPile(PileAnnulation *p);

#endif
