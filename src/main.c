/* main.c : point d'entrée. Charge les données, lance le menu, sauvegarde et libère. */
#include <stdio.h>
#include "adherent.h"
#include "console.h"
#include "menu.h"
#include "persistance.h"
#include "reservation.h"
#include "statistiques.h"

static void afficherResume(const Bibliotheque *b)
{
    const Ouvrage *o;
    const Adherent *a;
    const Emprunt *e;
    int nbOuvrages = 0, nbAdherents = 0, nbEmprunts = 0;

    for (o = b->catalogue; o != NULL; o = o->suivant) nbOuvrages++;
    for (a = b->adherents; a != NULL; a = a->suivant) nbAdherents++;
    for (e = b->empruntsEnCours; e != NULL; e = e->suivant) nbEmprunts++;

    printf("Données chargées : %d ouvrage(s), %d adhérent(s), %d emprunt(s) en cours, %d retard(s).\n",
           nbOuvrages, nbAdherents, nbEmprunts, compterRetards(b));
}

int main(void)
{
    Bibliotheque bibliotheque;   /* la seule « variable d'état », toujours passée par pointeur */
    int expirees;

    initialiserConsole();
    initialiserBibliotheque(&bibliotheque);
    chargerTout(&bibliotheque);

    mettreAJourStatuts(&bibliotheque);
    expirees = verifierReservationsExpirees(&bibliotheque);
    if (expirees > 0) printf("%d réservation(s) expirée(s) : exemplaires réattribués.\n", expirees);

    afficherResume(&bibliotheque);
    pauseConsole();
    menuPrincipal(&bibliotheque);

    if (sauvegarderTout(&bibliotheque) != OK) printf("Attention : la sauvegarde a échoué.\n");
    libererBibliotheque(&bibliotheque);
    printf("Au revoir.\n");
    return 0;
}
