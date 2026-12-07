/*
 * adherent.h : gestion des adhérents.
 *
 * Structure : liste chaînée triée par id (taille variable, suppression sans décalage,
 * affichage toujours trié). Les nouveaux ids étant croissants, une inscription se place
 * toujours en queue de liste, sans recherche de position.
 */
#ifndef ADHERENT_H
#define ADHERENT_H

#include "types.h"

Adherent  *creerAdherent(int id, const char *nom, const char *prenom, const char *telephone,
                         const char *email, Date inscription);
CodeErreur insererAdherentTrie(Adherent **tete, Adherent *nouveau);
Adherent  *rechercherAdherent(Adherent *tete, int id);

CodeErreur inscrireAdherent(Bibliotheque *b, const char *nom, const char *prenom,
                            const char *telephone, const char *email, int *idCree);
/* Une chaîne vide laisse le champ inchangé. */
CodeErreur modifierAdherent(Bibliotheque *b, int id, const char *nom, const char *prenom,
                            const char *telephone, const char *email);
CodeErreur supprimerAdherent(Bibliotheque *b, int id);
CodeErreur renouvelerAbonnement(Bibliotheque *b, int id);

int  adherentBloque(const Adherent *a);      /* suspendu, expiré ou amende impayée */
void mettreAJourStatuts(Bibliotheque *b);
void libererAdherents(Adherent **tete);

#endif
