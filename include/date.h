/* date.h : calculs sur les dates (format texte jj/mm/aaaa). */
#ifndef DATE_H
#define DATE_H

#include "types.h"

#define TAILLE_DATE 11   /* "jj/mm/aaaa" + '\0' */

int  dateValide(Date d);
int  dateVide(Date d);                      /* 1 si {0,0,0} */
int  comparerDates(Date a, Date b);         /* <0, 0 ou >0 comme strcmp */
Date ajouterJours(Date d, int n);           /* n >= 0 */
int  differenceJours(Date debut, Date fin); /* fin - debut, en jours */
Date dateDuJour(const Bibliotheque *b);     /* date simulée si définie, sinon date système */

char *dateVersTexte(Date d, char *buf);     /* buf d'au moins TAILLE_DATE ; renvoie buf */
int   texteVersDate(const char *texte, Date *d);   /* 1 si le texte est une date valide */

#endif
