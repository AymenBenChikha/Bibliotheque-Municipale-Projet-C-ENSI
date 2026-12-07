/*
 * historique.h : journal des opérations.
 *
 * Structure : liste chaînée avec pointeur de queue. On ajoute toujours à la fin (O(1))
 * et on relit dans l'ordre chronologique.
 */
#ifndef HISTORIQUE_H
#define HISTORIQUE_H

#include <stdio.h>
#include "types.h"

/* Critères de consultation. Valeur neutre = critère ignoré. */
typedef struct {
    int idAdherent;        /* 0 = tous */
    const char *isbn;      /* NULL = tous */
    int type, typeBis;     /* -1 = tous, sinon un ou deux TypeOperation acceptés */
    Date debut, fin;       /* {0,0,0} = pas de borne */
} FiltreHistorique;

/* Ajoute l'opération à la liste et à la fin de data/historique.log. */
void enregistrerOperation(Bibliotheque *b, TypeOperation type, int idAdherent,
                          const char *reference, const char *details);
void ajouterOperationEnQueue(Bibliotheque *b, Operation *op);
int  operationCorrespond(const Operation *op, const FiltreHistorique *f);
void libererHistorique(Bibliotheque *b);

#endif
