/* erreurs.h : messages d'erreur, libellés des énumérations et utilitaires de chaînes. */
#ifndef ERREURS_H
#define ERREURS_H

#include "types.h"

const char *messageErreur(CodeErreur c);

/* Libellés utilisés à l'écran et dans les fichiers. */
const char *nomEtat(EtatExemplaire e);
const char *nomStatut(StatutAdherent s);
const char *nomOperation(TypeOperation t);

/* Conversions inverses : renvoient 1 si le texte est reconnu, 0 sinon. */
int texteVersEtat(const char *texte, EtatExemplaire *e);
int texteVersStatut(const char *texte, StatutAdherent *s);
int texteVersOperation(const char *texte, TypeOperation *t);

/* Copie bornée qui garantit le '\0' final. */
void copierChaine(char *dest, const char *src, size_t taille);

/* 1 si motif apparaît dans texte, sans tenir compte de la casse. */
int contientSansCasse(const char *texte, const char *motif);

#endif
