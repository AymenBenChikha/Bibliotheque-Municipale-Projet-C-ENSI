/* persistance.h : chargement et sauvegarde des données dans des fichiers texte (séparateur ';'). */
#ifndef PERSISTANCE_H
#define PERSISTANCE_H

#include "types.h"

#define DOSSIER_DATA         "data"
#define FICHIER_OUVRAGES     "data/ouvrages.txt"
#define FICHIER_EXEMPLAIRES  "data/exemplaires.txt"
#define FICHIER_ADHERENTS    "data/adherents.txt"
#define FICHIER_EMPRUNTS     "data/emprunts.txt"
#define FICHIER_RESERVATIONS "data/reservations.txt"
#define FICHIER_HISTORIQUE   "data/historique.log"
#define FICHIER_COMPTEURS    "data/compteurs.txt"
#define FICHIER_LISTE_NOIRE  "data/liste_noire.txt"
#define FICHIER_EVALUATIONS  "data/evaluations.txt"
#define FICHIER_RECOMPENSES  "data/recompenses.txt"

void       initialiserBibliotheque(Bibliotheque *b);
void       chargerTout(Bibliotheque *b);
CodeErreur sauvegarderTout(const Bibliotheque *b);
void       libererBibliotheque(Bibliotheque *b);

#endif
