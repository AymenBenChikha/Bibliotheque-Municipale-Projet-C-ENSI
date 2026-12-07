/*
 * recommandation.h : recommandations personnalisées.
 *
 * Deux critères :
 *   1. les préférences de l'adhérent : la moyenne des notes qu'il a données aux livres
 *      de chaque catégorie ;
 *   2. la qualité du livre : la moyenne des notes données par tous les adhérents.
 * Score d'un livre = 2 x préférence pour sa catégorie + note moyenne du livre.
 * Les livres déjà lus par l'adhérent sont exclus.
 */
#ifndef RECOMMANDATION_H
#define RECOMMANDATION_H

#include "statistiques.h"
#include "types.h"

#define NOTE_NEUTRE 2.5f   /* valeur utilisée pour un livre que personne n'a encore noté */

/* Moyenne des notes données par l'adhérent aux livres de cette catégorie (0 s'il n'en a noté aucun). */
float preferenceCategorie(const Bibliotheque *b, int idAdherent, const char *categorie);
/* Catégorie la mieux notée par l'adhérent, ou NULL s'il n'a rien noté. */
const char *categoriePreferee(const Bibliotheque *b, int idAdherent, float *moyenne);
/* Liste triée des NB_RECOMMANDATIONS meilleurs livres (valeur = score x 100). À libérer avec libererTop. */
ElementTop *recommander(const Bibliotheque *b, int idAdherent);

#endif
