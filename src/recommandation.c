/* recommandation.c : calcul des recommandations personnalisées. */
#include <string.h>
#include "emprunt.h"
#include "evaluation.h"
#include "recommandation.h"

/* Recherche d'un ouvrage dans une liste constante (le catalogue n'est pas modifié ici). */
static const Ouvrage *trouverOuvrage(const Bibliotheque *b, const char *isbn)
{
    const Ouvrage *o;
    for (o = b->catalogue; o != NULL; o = o->suivant)
        if (strcmp(o->isbn, isbn) == 0) return o;
    return NULL;
}

float preferenceCategorie(const Bibliotheque *b, int idAdherent, const char *categorie)
{
    const Evaluation *e;
    int total = 0, n = 0;

    /* on parcourt les évaluations de l'adhérent et on garde celles de la catégorie */
    for (e = b->evaluations; e != NULL; e = e->suivant) {
        const Ouvrage *o = e->idAdherent == idAdherent ? trouverOuvrage(b, e->isbn) : NULL;
        if (o != NULL && strcmp(o->categorie, categorie) == 0) {
            total += e->note;
            n++;
        }
    }
    return n == 0 ? 0 : (float)total / (float)n;
}

const char *categoriePreferee(const Bibliotheque *b, int idAdherent, float *moyenne)
{
    const Ouvrage *o;
    const char *meilleure = NULL;
    float preference, maximum = 0;

    for (o = b->catalogue; o != NULL; o = o->suivant) {
        preference = preferenceCategorie(b, idAdherent, o->categorie);
        if (preference > maximum) {
            maximum = preference;
            meilleure = o->categorie;
        }
    }
    if (moyenne != NULL) *moyenne = maximum;
    return meilleure;
}

ElementTop *recommander(const Bibliotheque *b, int idAdherent)
{
    ElementTop *top = NULL;
    const Ouvrage *o;
    float moyenne, score;
    int nbNotes;

    for (o = b->catalogue; o != NULL; o = o->suivant) {
        if (adherentALu(b, idAdherent, o->isbn)) continue;        /* exclure les livres déjà lus */
        moyenne = moyenneNotes(b, o->isbn, &nbNotes);
        if (nbNotes == 0) moyenne = NOTE_NEUTRE;
        score = 2 * preferenceCategorie(b, idAdherent, o->categorie) + moyenne;
        insererDansTop(&top, o, NULL, (int)(score * 100 + 0.5f), NB_RECOMMANDATIONS);
    }
    return top;
}
