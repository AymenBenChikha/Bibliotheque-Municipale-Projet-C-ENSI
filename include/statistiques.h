/*
 * statistiques.h : module complémentaire 2, tableau de bord et classements.
 *
 * Les classements utilisent une liste chaînée temporaire de pointeurs, triée par
 * insertion décroissante et limitée à TAILLE_TOP éléments : ni tableau, ni qsort.
 */
#ifndef STATISTIQUES_H
#define STATISTIQUES_H

#include <stdio.h>
#include "types.h"

#define TAILLE_TOP 10

typedef struct ElementTop {
    const Ouvrage *ouvrage;      /* l'un des deux pointeurs est NULL */
    const Adherent *adherent;
    int valeur;                  /* nombre d'emprunts */
    struct ElementTop *suivant;
} ElementTop;

/* Insère par valeur décroissante en ne gardant que les « limite » premiers (valeur <= 0 ignorée). */
void        insererDansTop(ElementTop **tete, const Ouvrage *o, const Adherent *a, int valeur, int limite);
ElementTop *topOuvrages(const Bibliotheque *b);
ElementTop *topAdherents(const Bibliotheque *b);
void        libererTop(ElementTop **tete);

float tauxOccupation(const Bibliotheque *b);   /* % d'exemplaires empruntés */
int   compterRetards(const Bibliotheque *b);

/* Écrivent dans le flux fourni : l'écran (stdout) ou un fichier de rapport. */
void ecrireTableauDeBord(const Bibliotheque *b, FILE *f);
void ecrireTopOuvrages(const Bibliotheque *b, FILE *f);          /* les plus empruntés */
void ecrireClassementLecteurs(const Bibliotheque *b, FILE *f);   /* livres lus par adhérent */
void ecrireMieuxNotes(const Bibliotheque *b, FILE *f);           /* meilleures moyennes */
void ecrireRecompenses(const Bibliotheque *b, FILE *f);
void ecrireListeNoire(const Bibliotheque *b, FILE *f);
void ecrireTops(const Bibliotheque *b, FILE *f);                 /* les trois classements */
CodeErreur exporterRapport(const Bibliotheque *b, char *nomFichier, size_t taille);

#endif
