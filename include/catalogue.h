/*
 * catalogue.h : catalogue des ouvrages et de leurs exemplaires.
 *
 * Structure : liste chaînée triée par ISBN.
 *  - le nombre d'ouvrages est variable, sans taille maximale ;
 *  - l'insertion triée garde un affichage toujours ordonné, sans algorithme de tri ;
 *  - la suppression se fait sans décalage d'éléments ;
 *  - la recherche est en O(n), ce qui reste rapide pour un fonds municipal de
 *    quelques milliers d'ouvrages ; grâce au tri, elle s'arrête dès qu'on dépasse la clé.
 * Chaque ouvrage porte sa propre liste chaînée d'exemplaires (taille variable).
 */
#ifndef CATALOGUE_H
#define CATALOGUE_H

#include "types.h"

/* ---- Liste des ouvrages ---- */
Ouvrage   *creerOuvrage(const char *isbn, const char *titre, const char *auteur,
                        const char *editeur, int annee, const char *categorie);
CodeErreur insererTrie(Ouvrage **tete, Ouvrage *nouveau);
Ouvrage   *rechercherParISBN(Ouvrage *tete, const char *isbn);
int        ouvrageCorrespond(const Ouvrage *o, const char *motif);  /* titre, auteur ou catégorie */

/* ---- Opérations de gestion ---- */
CodeErreur ajouterOuvrage(Bibliotheque *b, const char *isbn, const char *titre, const char *auteur,
                          const char *editeur, int annee, const char *categorie);
/* Une chaîne vide ou une année 0 laisse le champ inchangé. */
CodeErreur modifierOuvrage(Bibliotheque *b, const char *isbn, const char *titre, const char *auteur,
                           const char *editeur, int annee, const char *categorie);
CodeErreur supprimerOuvrage(Bibliotheque *b, const char *isbn);

/* ---- Exemplaires ---- */
Exemplaire *attacherExemplaire(Ouvrage *o, const char *code, EtatExemplaire etat, int reservePour);
Exemplaire *rechercherExemplaire(Ouvrage *o, const char *code);
Exemplaire *rechercherExemplaireParCode(Bibliotheque *b, const char *code, Ouvrage **ouvrage);
CodeErreur  ajouterExemplaire(Bibliotheque *b, const char *isbn, char *codeCree);
CodeErreur  supprimerExemplaire(Bibliotheque *b, const char *code);
CodeErreur  changerEtatExemplaire(Bibliotheque *b, const char *code, EtatExemplaire etat);
void        recalculerDisponibles(Ouvrage *o);

void libererCatalogue(Ouvrage **tete);

#endif
