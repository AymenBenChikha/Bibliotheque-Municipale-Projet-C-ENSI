/* statistiques.c : tableau de bord, classements et export d'un rapport. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "date.h"
#include "erreurs.h"
#include "evaluation.h"
#include "penalites.h"
#include "statistiques.h"

/* ---------- Classements (top 10) ---------- */

void insererDansTop(ElementTop **tete, const Ouvrage *o, const Adherent *a, int valeur, int limite)
{
    ElementTop *nouveau, *precedent = NULL, *courant = *tete;
    int rang = 0;

    if (valeur <= 0) return;
    while (courant != NULL && courant->valeur >= valeur) {
        precedent = courant;
        courant = courant->suivant;
        rang++;
    }
    if (rang >= limite) return;   /* trop faible pour entrer dans le classement */

    nouveau = malloc(sizeof *nouveau);
    if (nouveau == NULL) return;
    nouveau->ouvrage = o;
    nouveau->adherent = a;
    nouveau->valeur = valeur;
    nouveau->suivant = courant;
    if (precedent == NULL) *tete = nouveau;
    else precedent->suivant = nouveau;

    /* la liste a peut-être un élément de trop : on coupe après le dernier rang autorisé */
    courant = *tete;
    for (rang = 1; rang < limite && courant != NULL; rang++) courant = courant->suivant;
    if (courant != NULL && courant->suivant != NULL) {
        free(courant->suivant);
        courant->suivant = NULL;
    }
}

ElementTop *topOuvrages(const Bibliotheque *b)
{
    ElementTop *top = NULL;
    const Ouvrage *o;
    for (o = b->catalogue; o != NULL; o = o->suivant)
        insererDansTop(&top, o, NULL, o->nbEmpruntsTotal, TAILLE_TOP);
    return top;
}

ElementTop *topAdherents(const Bibliotheque *b)
{
    ElementTop *top = NULL;
    const Adherent *a;
    for (a = b->adherents; a != NULL; a = a->suivant)
        insererDansTop(&top, NULL, a, a->nbEmpruntsTotal, TAILLE_TOP);
    return top;
}

void libererTop(ElementTop **tete)
{
    while (*tete != NULL) {
        ElementTop *suivant = (*tete)->suivant;
        free(*tete);
        *tete = suivant;
    }
}

void ecrireTopOuvrages(const Bibliotheque *b, FILE *f)
{
    ElementTop *top = topOuvrages(b), *e;
    int rang;

    fprintf(f, "\n--- Top %d des ouvrages les plus empruntés ---\n", TAILLE_TOP);
    for (e = top, rang = 1; e != NULL; e = e->suivant, rang++)
        fprintf(f, "%2d. %3d emprunt(s)  %s (%s)\n", rang, e->valeur, e->ouvrage->titre, e->ouvrage->auteur);
    if (top == NULL) fprintf(f, "(aucun emprunt)\n");
    libererTop(&top);
}

/* Programme de fidélité : nombre de livres lus par adhérent, du plus grand lecteur au plus petit. */
void ecrireClassementLecteurs(const Bibliotheque *b, FILE *f)
{
    ElementTop *top = topAdherents(b), *e;
    int rang;

    fprintf(f, "\n--- Classement des lecteurs (top %d) ---\n", TAILLE_TOP);
    for (e = top, rang = 1; e != NULL; e = e->suivant, rang++)
        fprintf(f, "%2d. %3d livre(s) lu(s)  N° %d %s %s\n", rang, e->valeur, e->adherent->id,
                e->adherent->nom, e->adherent->prenom);
    if (top == NULL) fprintf(f, "(aucun emprunt)\n");
    libererTop(&top);
}

/* Classement par note moyenne ; la valeur triée est la moyenne x 100. */
void ecrireMieuxNotes(const Bibliotheque *b, FILE *f)
{
    ElementTop *top = NULL, *e;
    const Ouvrage *o;
    int rang, nbNotes;

    for (o = b->catalogue; o != NULL; o = o->suivant) {
        float moyenne = moyenneNotes(b, o->isbn, &nbNotes);
        insererDansTop(&top, o, NULL, (int)(moyenne * 100 + 0.5f), TAILLE_TOP);
    }
    fprintf(f, "\n--- Livres les mieux notés (top %d) ---\n", TAILLE_TOP);
    for (e = top, rang = 1; e != NULL; e = e->suivant, rang++) {
        moyenneNotes(b, e->ouvrage->isbn, &nbNotes);
        fprintf(f, "%2d. %.2f / %d (%d note(s))  %s\n", rang, (float)e->valeur / 100, NOTE_MAX, nbNotes,
                e->ouvrage->titre);
    }
    if (top == NULL) fprintf(f, "(aucune évaluation)\n");
    libererTop(&top);
}

void ecrireRecompenses(const Bibliotheque *b, FILE *f)
{
    const Recompense *r;
    const Adherent *a;

    fprintf(f, "\n--- Récompenses : meilleur lecteur du mois ---\n");
    for (r = b->recompenses; r != NULL; r = r->suivant) {
        for (a = b->adherents; a != NULL && a->id != r->idAdherent; a = a->suivant) { }
        fprintf(f, "%02d/%d : N° %d %s %s, %d livre(s), prix : %s\n", r->mois, r->annee, r->idAdherent,
                a != NULL ? a->nom : "(adhérent supprimé)", a != NULL ? a->prenom : "", r->nbLivres, r->prix);
    }
    if (b->recompenses == NULL) fprintf(f, "(aucune récompense)\n");
}

void ecrireListeNoire(const Bibliotheque *b, FILE *f)
{
    const EntreeListeNoire *n;
    const Adherent *a;
    char date[TAILLE_DATE];

    fprintf(f, "\n--- Liste noire ---\n");
    for (n = b->listeNoire; n != NULL; n = n->suivant) {
        for (a = b->adherents; a != NULL && a->id != n->idAdherent; a = a->suivant) { }
        fprintf(f, "N° %d %s %s, depuis le %s, motif : %s\n", n->idAdherent, a != NULL ? a->nom : "?",
                a != NULL ? a->prenom : "", dateVersTexte(n->date, date), n->motif);
    }
    if (b->listeNoire == NULL) fprintf(f, "(personne)\n");
}

void ecrireTops(const Bibliotheque *b, FILE *f)
{
    ecrireTopOuvrages(b, f);
    ecrireClassementLecteurs(b, f);
    ecrireMieuxNotes(b, f);
}

/* ---------- Indicateurs ---------- */

float tauxOccupation(const Bibliotheque *b)
{
    const Ouvrage *o;
    const Exemplaire *e;
    int total = 0, empruntes = 0;

    for (o = b->catalogue; o != NULL; o = o->suivant)
        for (e = o->exemplaires; e != NULL; e = e->suivant) {
            total++;
            if (e->etat == EMPRUNTE) empruntes++;
        }
    return total == 0 ? 0 : 100.0f * (float)empruntes / (float)total;
}

int compterRetards(const Bibliotheque *b)
{
    Date jour = dateDuJour(b);
    const Emprunt *e;
    int n = 0;
    for (e = b->empruntsEnCours; e != NULL; e = e->suivant)
        if (joursDeRetard(e, jour) > 0) n++;
    return n;
}

/* ---------- Répartition par catégorie ---------- */

/* Liste chaînée temporaire : un maillon par catégorie rencontrée. */
typedef struct Categorie {
    char nom[30];
    int nbOuvrages, nbEmprunts;
    struct Categorie *suivant;
} Categorie;

static void ecrireCategories(const Bibliotheque *b, FILE *f)
{
    Categorie *liste = NULL, *c;
    const Ouvrage *o;

    for (o = b->catalogue; o != NULL; o = o->suivant) {
        for (c = liste; c != NULL && strcmp(c->nom, o->categorie) != 0; c = c->suivant) { }
        if (c == NULL) {   /* première fois qu'on voit cette catégorie */
            c = calloc(1, sizeof *c);
            if (c == NULL) break;
            copierChaine(c->nom, o->categorie, sizeof c->nom);
            c->suivant = liste;
            liste = c;
        }
        c->nbOuvrages++;
        c->nbEmprunts += o->nbEmpruntsTotal;
    }

    fprintf(f, "\n--- Par catégorie ---\n");
    while (liste != NULL) {   /* affichage puis libération, maillon par maillon */
        c = liste;
        fprintf(f, "%-20s %3d ouvrage(s)  %3d emprunt(s)\n", c->nom, c->nbOuvrages, c->nbEmprunts);
        liste = c->suivant;
        free(c);
    }
}

/* ---------- Tableau de bord ---------- */

static int compterEmpruntsDuMois(const Emprunt *e, int mois, int annee)
{
    int n = 0;
    for (; e != NULL; e = e->suivant)
        if (e->dateEmprunt.mois == mois && e->dateEmprunt.annee == annee) n++;
    return n;
}

void ecrireTableauDeBord(const Bibliotheque *b, FILE *f)
{
    Date jour = dateDuJour(b);
    const Ouvrage *o;
    const Adherent *a;
    const Emprunt *e;
    int nbOuvrages = 0, nbExemplaires = 0, nbAdherents = 0, nbEnCours = 0, nbTermines = 0;
    int mois, jamais = 0;

    for (o = b->catalogue; o != NULL; o = o->suivant) { nbOuvrages++; nbExemplaires += o->nbExemplaires; }
    for (a = b->adherents; a != NULL; a = a->suivant) nbAdherents++;
    for (e = b->empruntsEnCours; e != NULL; e = e->suivant) nbEnCours++;
    for (e = b->empruntsTermines; e != NULL; e = e->suivant) nbTermines++;

    fprintf(f, "--- Tableau de bord ---\n");
    fprintf(f, "Ouvrages            : %d (%d exemplaires)\n", nbOuvrages, nbExemplaires);
    fprintf(f, "Adhérents           : %d\n", nbAdherents);
    fprintf(f, "Emprunts en cours   : %d (dont %d en retard)\n", nbEnCours, compterRetards(b));
    fprintf(f, "Emprunts terminés   : %d\n", nbTermines);
    fprintf(f, "Taux d'occupation   : %.1f %% des exemplaires sont empruntés\n", tauxOccupation(b));

    ecrireCategories(b, f);

    fprintf(f, "\n--- Emprunts par mois en %d ---\n", jour.annee);
    for (mois = 1; mois <= 12; mois++)
        fprintf(f, "%02d/%d : %d\n", mois, jour.annee,
                compterEmpruntsDuMois(b->empruntsEnCours, mois, jour.annee)
                + compterEmpruntsDuMois(b->empruntsTermines, mois, jour.annee));

    fprintf(f, "\n--- Ouvrages jamais empruntés ---\n");
    for (o = b->catalogue; o != NULL; o = o->suivant)
        if (o->nbEmpruntsTotal == 0) {
            fprintf(f, "%s  %s\n", o->isbn, o->titre);
            jamais++;
        }
    if (jamais == 0) fprintf(f, "(aucun)\n");
}

CodeErreur exporterRapport(const Bibliotheque *b, char *nomFichier, size_t taille)
{
    Date jour = dateDuJour(b);
    char nom[32], date[TAILLE_DATE];
    FILE *f;

    sprintf(nom, "rapport_%04d-%02d-%02d.txt", jour.annee % 10000, jour.mois % 100, jour.jour % 100);
    f = fopen(nom, "w");
    if (f == NULL) return ERR_FICHIER;
    fprintf(f, "BIBLIOTHEQUE MUNICIPALE - Rapport du %s\n\n", dateVersTexte(jour, date));
    ecrireTableauDeBord(b, f);
    ecrireTops(b, f);
    ecrireRecompenses(b, f);
    ecrireListeNoire(b, f);
    if (ferror(f)) {
        fclose(f);
        return ERR_FICHIER;
    }
    if (fclose(f) != 0) return ERR_FICHIER;
    copierChaine(nomFichier, nom, taille);
    return OK;
}
