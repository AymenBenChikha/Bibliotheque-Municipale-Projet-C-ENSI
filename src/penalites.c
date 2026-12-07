/* penalites.c : amendes de retard, suspension et paiement. */
#include <stdio.h>
#include "adherent.h"
#include "annulation.h"
#include "date.h"
#include "historique.h"
#include "penalites.h"

int joursDeRetard(const Emprunt *e, Date jour)
{
    int jours = differenceJours(e->dateRetourPrevue, jour);
    return jours > 0 ? jours : 0;
}

float calculerAmende(int joursRetard)
{
    float amende = (float)joursRetard * AMENDE_PAR_JOUR;
    return amende > AMENDE_MAX ? AMENDE_MAX : amende;
}

/* Recalcule le statut d'un adhérent à partir de son amende, de ses retards et de son abonnement. */
void actualiserStatut(Bibliotheque *b, Adherent *a)
{
    Date jour = dateDuJour(b);
    const Emprunt *e;
    int retardMax = 0;

    for (e = b->empruntsEnCours; e != NULL; e = e->suivant)
        if (e->idAdherent == a->id && joursDeRetard(e, jour) > retardMax)
            retardMax = joursDeRetard(e, jour);

    if (a->amende > SEUIL_SUSPENSION || retardMax > RETARD_SUSPENSION_JOURS)
        a->statut = SUSPENDU;
    else if (a->statut == SUSPENDU && a->amende > 0)
        a->statut = SUSPENDU;                  /* reste suspendu tant que l'amende n'est pas soldée */
    else if (comparerDates(a->dateExpiration, jour) < 0)
        a->statut = EXPIRE;
    else
        a->statut = ACTIF;
}

CodeErreur payerAmende(Bibliotheque *b, int idAdherent, float montant)
{
    Adherent *a = rechercherAdherent(b->adherents, idAdherent);
    char details[100];

    if (a == NULL) return ERR_INTROUVABLE;
    if (a->amende <= 0 || montant <= 0) return ERR_OPERATION_IMPOSSIBLE;
    if (montant > a->amende) montant = a->amende;      /* on n'encaisse jamais plus que dû */

    a->amende -= montant;
    if (a->amende < 0.0005f) a->amende = 0;            /* efface les résidus d'arrondi */
    actualiserStatut(b, a);                            /* réactive si tout est soldé */

    sprintf(details, "montant %.3f", montant);
    enregistrerOperation(b, OP_PAIEMENT, idAdherent, "", details);
    empilerAction(b, OP_PAIEMENT, idAdherent, 0, "", montant);
    return OK;
}
