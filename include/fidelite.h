/*
 * fidelite.h : programme de fidélité. Le meilleur lecteur de chaque mois reçoit un prix.
 *
 * Structure : liste chaînée des récompenses, dans l'ordre où elles ont été attribuées.
 * Le « nombre de livres lus » d'un mois est le nombre d'emprunts commencés ce mois-là.
 */
#ifndef FIDELITE_H
#define FIDELITE_H

#include "types.h"

int livresLusDuMois(const Bibliotheque *b, int idAdherent, int mois, int annee);
/* Adhérent qui a lu le plus de livres ce mois-là (le plus petit n° en cas d'égalité), ou NULL. */
const Adherent   *meilleurLecteur(const Bibliotheque *b, int mois, int annee, int *nbLivres);
const Recompense *rechercherRecompense(const Bibliotheque *b, int mois, int annee);
/* Un seul prix par mois, et seulement pour un mois terminé. */
CodeErreur attribuerPrix(Bibliotheque *b, int mois, int annee, const char *prix, int *idGagnant);
/* Le prix est un livre du catalogue : un exemplaire disponible sort du fonds et devient
   la propriété du gagnant. codeOffert reçoit le code de l'exemplaire donné. */
CodeErreur offrirLivre(Bibliotheque *b, int mois, int annee, const char *isbn, int *idGagnant, char *codeOffert);
void       libererRecompenses(Recompense **tete);

#endif
