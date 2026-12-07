/* saisie.h : lecture contrôlée du clavier. Chaque fonction redemande tant que la saisie est invalide. */
#ifndef SAISIE_H
#define SAISIE_H

#include "types.h"

/* Règles de validation, partagées avec l'interface graphique. */
int   isbnValide(const char *isbn);          /* 13 chiffres */
int   telephoneValide(const char *tel);      /* 8 chiffres */
int   emailValide(const char *email);        /* x@y.z */

int   lireEntier(const char *msg, int min, int max);
float lireReel(const char *msg, float min, float max);
void  lireChaine(const char *msg, char *buf, size_t taille, int obligatoire);
void  lireISBN(const char *msg, char *isbn);                                   /* 13 chiffres */
void  lireTelephone(const char *msg, char *tel, int obligatoire);              /* 8 chiffres */
void  lireEmail(const char *msg, char *email, size_t taille, int obligatoire); /* x@y.z */
Date  lireDate(const char *msg);                                               /* jj/mm/aaaa */
int   confirmer(const char *msg);                                              /* 1 = oui */

#endif
