/*
 * listenoire.h : liste noire des adhérents bloqués par le bibliothécaire.
 *
 * Structure : liste chaînée (peu d'éléments, ajouts et retraits à tout moment).
 * La liste noire est une décision manuelle avec un motif ; elle s'ajoute aux blocages
 * automatiques (suspension pour retard, abonnement expiré, amende impayée).
 */
#ifndef LISTENOIRE_H
#define LISTENOIRE_H

#include "types.h"

EntreeListeNoire *rechercherListeNoire(const Bibliotheque *b, int idAdherent);
CodeErreur ajouterListeNoire(Bibliotheque *b, int idAdherent, const char *motif);
CodeErreur retirerListeNoire(Bibliotheque *b, int idAdherent);
void       oublierListeNoire(Bibliotheque *b, int idAdherent);   /* retrait sans journal (adhérent supprimé) */

/* 1 si l'adhérent peut emprunter ou réserver : ni liste noire, ni blocage automatique. */
int estAutorise(const Bibliotheque *b, const Adherent *a);
/* Renvoie OK ou le code du refus, et explique la décision dans « raison ». */
CodeErreur verifierAutorisation(const Bibliotheque *b, int idAdherent, char *raison, size_t taille);

void libererListeNoire(EntreeListeNoire **tete);

#endif
