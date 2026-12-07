/* reservation.c : une file FIFO de réservations par ouvrage. */
#include <stdlib.h>
#include <string.h>
#include "adherent.h"
#include "annulation.h"
#include "catalogue.h"
#include "date.h"
#include "historique.h"
#include "listenoire.h"
#include "reservation.h"

/* ---------- Primitives de file ---------- */

int estVide(const FileReservations *f)
{
    return f->tete == NULL;
}

CodeErreur enfiler(FileReservations *f, int idAdherent, Date dateReservation, Date dateLimite)
{
    Reservation *r = calloc(1, sizeof *r);
    if (r == NULL) return ERR_MEMOIRE;
    r->idAdherent = idAdherent;
    r->dateReservation = dateReservation;
    r->dateLimiteRetrait = dateLimite;

    if (f->queue == NULL) f->tete = r;      /* file vide : le nouveau est aussi la tête */
    else f->queue->suivant = r;
    f->queue = r;
    f->taille++;
    return OK;
}

int defiler(FileReservations *f, Reservation *sortie)
{
    Reservation *tete = f->tete;
    if (tete == NULL) return 0;
    if (sortie != NULL) *sortie = *tete;
    f->tete = tete->suivant;
    if (f->tete == NULL) f->queue = NULL;
    f->taille--;
    free(tete);
    return 1;
}

int positionDans(const FileReservations *f, int idAdherent)
{
    const Reservation *r;
    int position = 1;
    for (r = f->tete; r != NULL; r = r->suivant, position++)
        if (r->idAdherent == idAdherent) return position;
    return 0;
}

Reservation *trouverReservation(FileReservations *f, int idAdherent)
{
    Reservation *r;
    for (r = f->tete; r != NULL; r = r->suivant)
        if (r->idAdherent == idAdherent) return r;
    return NULL;
}

/* Retrait au milieu de la file : opération exceptionnelle pour une file (elle sert aux
   désistements), en O(n). Le fonctionnement normal reste enfiler / défiler. */
int retirerDeLaFile(FileReservations *f, int idAdherent)
{
    Reservation *precedent = NULL, *r = f->tete;

    while (r != NULL && r->idAdherent != idAdherent) {
        precedent = r;
        r = r->suivant;
    }
    if (r == NULL) return 0;

    if (precedent == NULL) f->tete = r->suivant;
    else precedent->suivant = r->suivant;
    if (f->queue == r) f->queue = precedent;   /* on a retiré le dernier */
    f->taille--;
    free(r);
    return 1;
}

void viderFile(FileReservations *f)
{
    while (defiler(f, NULL)) { }
}

/* ---------- Affectation d'un exemplaire ---------- */

int attribuerExemplaire(Bibliotheque *b, Ouvrage *o, Exemplaire *e)
{
    Reservation *r = o->reservations.tete;

    /* les premiers de la file ont peut-être déjà un exemplaire de côté : on les passe */
    while (r != NULL && !dateVide(r->dateLimiteRetrait)) r = r->suivant;

    if (r == NULL) {
        e->etat = DISPONIBLE;
        e->reservePour = 0;
    } else {
        e->etat = MIS_DE_COTE;
        e->reservePour = r->idAdherent;
        r->dateLimiteRetrait = ajouterJours(dateDuJour(b), DELAI_RETRAIT_JOURS);
    }
    recalculerDisponibles(o);
    return e->reservePour;
}

/* Si un exemplaire était gardé pour cet adhérent, il passe au suivant de la file. */
static void libererExemplaireMisDeCote(Bibliotheque *b, Ouvrage *o, int idAdherent)
{
    Exemplaire *e;
    for (e = o->exemplaires; e != NULL; e = e->suivant)
        if (e->etat == MIS_DE_COTE && e->reservePour == idAdherent) attribuerExemplaire(b, o, e);
}

/* ---------- Opérations de gestion ---------- */

static int aDejaEmprunte(const Bibliotheque *b, int idAdherent, const Ouvrage *o)
{
    const Emprunt *e;
    for (e = b->empruntsEnCours; e != NULL; e = e->suivant)
        if (e->idAdherent == idAdherent && strcmp(e->isbn, o->isbn) == 0) return 1;
    return 0;
}

CodeErreur reserver(Bibliotheque *b, int idAdherent, const char *isbn, int *position)
{
    Adherent *a = rechercherAdherent(b->adherents, idAdherent);
    Ouvrage *o = rechercherParISBN(b->catalogue, isbn);
    Date aucune = {0, 0, 0};

    if (a == NULL || o == NULL) return ERR_INTROUVABLE;
    if (!estAutorise(b, a)) return ERR_ADHERENT_BLOQUE;
    if (o->nbDisponibles > 0) return ERR_DISPONIBLE_DONC_PAS_RESERVATION;
    if (positionDans(&o->reservations, idAdherent) > 0) return ERR_DEJA_RESERVE;
    if (aDejaEmprunte(b, idAdherent, o)) return ERR_DEJA_EMPRUNTE;

    if (enfiler(&o->reservations, idAdherent, dateDuJour(b), aucune) != OK) return ERR_MEMOIRE;
    if (position != NULL) *position = o->reservations.taille;

    enregistrerOperation(b, OP_RESERVATION, idAdherent, isbn, o->titre);
    empilerAction(b, OP_RESERVATION, idAdherent, 0, isbn, 0);
    return OK;
}

CodeErreur annulerReservation(Bibliotheque *b, int idAdherent, const char *isbn)
{
    Ouvrage *o = rechercherParISBN(b->catalogue, isbn);

    if (o == NULL || !retirerDeLaFile(&o->reservations, idAdherent)) return ERR_INTROUVABLE;
    libererExemplaireMisDeCote(b, o, idAdherent);
    enregistrerOperation(b, OP_ANNULATION_RES, idAdherent, isbn, o->titre);
    return OK;
}

void annulerReservationsAdherent(Bibliotheque *b, int idAdherent)
{
    Ouvrage *o;
    for (o = b->catalogue; o != NULL; o = o->suivant)
        if (positionDans(&o->reservations, idAdherent) > 0) annulerReservation(b, idAdherent, o->isbn);
}

int verifierReservationsExpirees(Bibliotheque *b)
{
    Date jour = dateDuJour(b);
    Ouvrage *o;
    Reservation expiree = {0, {0, 0, 0}, {0, 0, 0}, NULL};
    int nombre = 0;

    for (o = b->catalogue; o != NULL; o = o->suivant) {
        /* la tête est toujours la réservation servie depuis le plus longtemps */
        while (!estVide(&o->reservations)
               && !dateVide(o->reservations.tete->dateLimiteRetrait)
               && comparerDates(o->reservations.tete->dateLimiteRetrait, jour) < 0) {
            defiler(&o->reservations, &expiree);
            libererExemplaireMisDeCote(b, o, expiree.idAdherent);   /* passe au suivant */
            enregistrerOperation(b, OP_ANNULATION_RES, expiree.idAdherent, o->isbn,
                                 "délai de retrait dépassé");
            nombre++;
        }
    }
    return nombre;
}
