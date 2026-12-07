/* penalites.h : module complémentaire 1, amendes de retard et suspensions. */
#ifndef PENALITES_H
#define PENALITES_H

#include "types.h"

int   joursDeRetard(const Emprunt *e, Date jour);   /* 0 si l'emprunt n'est pas en retard */
float calculerAmende(int joursRetard);              /* plafonnée à AMENDE_MAX */
void  actualiserStatut(Bibliotheque *b, Adherent *a);
CodeErreur payerAmende(Bibliotheque *b, int idAdherent, float montant);

#endif
