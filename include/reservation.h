/*
 * reservation.h : réservations des ouvrages indisponibles.
 *
 * Structure : une file FIFO (pointeurs tête et queue) par ouvrage.
 * Premier arrivé, premier servi : on enfile en queue et on sert la tête, en O(1).
 */
#ifndef RESERVATION_H
#define RESERVATION_H

#include "types.h"

/* ---- Primitives de file ---- */
int          estVide(const FileReservations *f);
CodeErreur   enfiler(FileReservations *f, int idAdherent, Date dateReservation, Date dateLimite);
int          defiler(FileReservations *f, Reservation *sortie);     /* 0 si la file est vide */
int          positionDans(const FileReservations *f, int idAdherent); /* 1 = tête, 0 = absent */
Reservation *trouverReservation(FileReservations *f, int idAdherent);
int          retirerDeLaFile(FileReservations *f, int idAdherent);  /* 1 si retiré */
void         viderFile(FileReservations *f);

/* Donne l'exemplaire à la première réservation en attente (MIS_DE_COTE), sinon DISPONIBLE.
   Renvoie l'id de l'adhérent servi, ou 0. */
int attribuerExemplaire(Bibliotheque *b, Ouvrage *o, Exemplaire *e);

/* ---- Opérations de gestion ---- */
CodeErreur reserver(Bibliotheque *b, int idAdherent, const char *isbn, int *position);
CodeErreur annulerReservation(Bibliotheque *b, int idAdherent, const char *isbn);
void       annulerReservationsAdherent(Bibliotheque *b, int idAdherent);
int        verifierReservationsExpirees(Bibliotheque *b);   /* renvoie le nombre de réservations expirées */

#endif
