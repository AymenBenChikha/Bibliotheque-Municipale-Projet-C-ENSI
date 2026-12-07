/* date.c : calculs sur les dates. */
#include <stdio.h>
#include <time.h>
#include "date.h"

static int estBissextile(int annee)
{
    return (annee % 4 == 0 && annee % 100 != 0) || annee % 400 == 0;
}

static int joursDansMois(int mois, int annee)
{
    switch (mois) {
    case 2:  return estBissextile(annee) ? 29 : 28;
    case 4: case 6: case 9: case 11: return 30;
    default: return 31;
    }
}

int dateValide(Date d)
{
    return d.annee >= 1900 && d.annee <= 2999 && d.mois >= 1 && d.mois <= 12
        && d.jour >= 1 && d.jour <= joursDansMois(d.mois, d.annee);
}

int dateVide(Date d)
{
    return d.jour == 0 && d.mois == 0 && d.annee == 0;
}

int comparerDates(Date a, Date b)
{
    if (a.annee != b.annee) return a.annee - b.annee;
    if (a.mois != b.mois)   return a.mois - b.mois;
    return a.jour - b.jour;
}

Date ajouterJours(Date d, int n)
{
    while (n > 0) {
        d.jour++;
        if (d.jour > joursDansMois(d.mois, d.annee)) {
            d.jour = 1;
            d.mois++;
            if (d.mois > 12) { d.mois = 1; d.annee++; }
        }
        n--;
    }
    return d;
}

/* Nombre de jours écoulés depuis le 01/01/0001 : sert à soustraire deux dates. */
static int joursAbsolus(Date d)
{
    int a = d.annee - 1, m;
    int total = a * 365 + a / 4 - a / 100 + a / 400;
    for (m = 1; m < d.mois; m++) total += joursDansMois(m, d.annee);
    return total + d.jour;
}

int differenceJours(Date debut, Date fin)
{
    return joursAbsolus(fin) - joursAbsolus(debut);
}

Date dateDuJour(const Bibliotheque *b)
{
    Date d = {1, 1, 2000};
    time_t maintenant;
    struct tm *local;

    if (!dateVide(b->dateSimulee)) return b->dateSimulee;
    maintenant = time(NULL);
    local = localtime(&maintenant);
    if (local != NULL) {
        d.jour = local->tm_mday;
        d.mois = local->tm_mon + 1;
        d.annee = local->tm_year + 1900;
    }
    return d;
}

char *dateVersTexte(Date d, char *buf)
{
    /* % 100 et % 10000 bornent la longueur écrite, quelle que soit la valeur */
    sprintf(buf, "%02d/%02d/%04d", (d.jour % 100 + 100) % 100, (d.mois % 100 + 100) % 100,
            (d.annee % 10000 + 10000) % 10000);
    return buf;
}

int texteVersDate(const char *texte, Date *d)
{
    Date lue;
    char reste;
    if (sscanf(texte, "%2d/%2d/%4d%c", &lue.jour, &lue.mois, &lue.annee, &reste) != 3) return 0;
    if (!dateValide(lue)) return 0;
    *d = lue;
    return 1;
}
