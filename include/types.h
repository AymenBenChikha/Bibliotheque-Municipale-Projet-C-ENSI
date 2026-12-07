/* types.h : constantes de gestion et structures de données (aucun traitement ici). */
#ifndef TYPES_H
#define TYPES_H

#include <stddef.h>

/* ---- Règles de gestion ---- */
#define MAX_EMPRUNTS            3
#define DUREE_PRET_JOURS        14
#define DELAI_RETRAIT_JOURS     3
#define DUREE_ABONNEMENT_JOURS  365
#define AMENDE_PAR_JOUR         0.200f   /* en dinars */
#define AMENDE_MAX              10.000f  /* plafond par emprunt */
#define SEUIL_SUSPENSION        5.000f   /* amende au-delà de laquelle l'adhérent est suspendu */
#define RETARD_SUSPENSION_JOURS 30       /* retard au-delà duquel l'adhérent est suspendu */
#define TAILLE_PILE_ANNULATION  20
#define NOTE_MIN                1        /* évaluation d'un livre : de 1 à 5 étoiles */
#define NOTE_MAX                5
#define NB_RECOMMANDATIONS      5

typedef struct { int jour, mois, annee; } Date;

typedef enum { DISPONIBLE, EMPRUNTE, MIS_DE_COTE, ABIME, PERDU } EtatExemplaire;
typedef enum { ACTIF, SUSPENDU, EXPIRE } StatutAdherent;
typedef enum { OP_AJOUT_OUVRAGE, OP_SUPPR_OUVRAGE, OP_AJOUT_EXEMPLAIRE, OP_SUPPR_EXEMPLAIRE,
               OP_AJOUT_ADHERENT, OP_SUPPR_ADHERENT, OP_EMPRUNT, OP_RETOUR, OP_RENOUVELLEMENT,
               OP_RESERVATION, OP_ANNULATION_RES, OP_PAIEMENT, OP_PENALITE, OP_EVALUATION,
               OP_RECOMPENSE, OP_LISTE_NOIRE_AJOUT, OP_LISTE_NOIRE_RETRAIT,
               OP_ANNULATION /* doit rester le dernier */ } TypeOperation;

/* Exemplaire : maillon de la liste chaînée des exemplaires d'un ouvrage. */
typedef struct Exemplaire {
    char code[20];                 /* "ISBN-NN" */
    EtatExemplaire etat;
    int reservePour;               /* id adhérent si MIS_DE_COTE, sinon 0 */
    struct Exemplaire *suivant;
} Exemplaire;

/* Réservation : maillon d'une file FIFO (premier arrivé, premier servi). */
typedef struct Reservation {
    int idAdherent;
    Date dateReservation;
    Date dateLimiteRetrait;        /* {0,0,0} tant qu'aucun exemplaire n'est mis de côté */
    struct Reservation *suivant;
} Reservation;

typedef struct { Reservation *tete, *queue; int taille; } FileReservations;

typedef struct Ouvrage {
    char isbn[14], titre[100], auteur[60], editeur[60], categorie[30];
    int annee, nbExemplaires, nbDisponibles, nbEmpruntsTotal;
    Exemplaire *exemplaires;
    FileReservations reservations;
    struct Ouvrage *suivant;       /* liste chaînée triée par ISBN */
} Ouvrage;

typedef struct Adherent {
    int id;
    char nom[40], prenom[40], telephone[15], email[60];
    Date dateInscription, dateExpiration;
    StatutAdherent statut;
    int nbEmpruntsEnCours, nbEmpruntsTotal;
    float amende;
    struct Adherent *suivant;      /* liste chaînée triée par id */
} Adherent;

typedef struct Emprunt {
    int idEmprunt, idAdherent, renouvele;
    char codeExemplaire[20], isbn[14];
    Date dateEmprunt, dateRetourPrevue, dateRetourEffective;   /* effective {0,0,0} si en cours */
    struct Emprunt *suivant;
} Emprunt;

typedef struct Operation {
    int id, idAdherent;
    TypeOperation type;
    Date date;
    char reference[20], details[100];
    struct Operation *suivant;
} Operation;

/* Liste noire : adhérents bloqués à la main par le bibliothécaire, avec un motif. */
typedef struct EntreeListeNoire {
    int idAdherent;
    char motif[80];
    Date date;
    struct EntreeListeNoire *suivant;
} EntreeListeNoire;

/* Évaluation : note donnée par un adhérent à un livre qu'il a lu (une seule par livre). */
typedef struct Evaluation {
    int idAdherent;
    char isbn[14];
    int note;                      /* de NOTE_MIN à NOTE_MAX */
    Date date;
    struct Evaluation *suivant;
} Evaluation;

/* Récompense : prix du meilleur lecteur d'un mois. */
typedef struct Recompense {
    int idAdherent, mois, annee, nbLivres;
    char prix[60];
    Date date;
    struct Recompense *suivant;
} Recompense;

/* Élément de pile : de quoi inverser l'opération. */
typedef struct ActionAnnulable {
    TypeOperation type;
    int idAdherent, idEmprunt;
    char reference[20];
    float montant;
    struct ActionAnnulable *suivant;
} ActionAnnulable;

typedef struct { ActionAnnulable *sommet; int taille; } PileAnnulation;

/* Toute l'application tient dans cette structure, passée par pointeur. */
typedef struct {
    Ouvrage *catalogue;
    Adherent *adherents;
    Emprunt *empruntsEnCours, *empruntsTermines;
    Operation *historiqueTete, *historiqueQueue;
    EntreeListeNoire *listeNoire;
    Evaluation *evaluations;
    Recompense *recompenses;
    PileAnnulation pile;
    int prochainIdAdherent, prochainIdEmprunt, prochainIdOperation;
    Date dateSimulee;              /* {0,0,0} = date système */
} Bibliotheque;

typedef enum { OK = 0, ERR_INTROUVABLE, ERR_DOUBLON, ERR_QUOTA_ATTEINT, ERR_ADHERENT_BLOQUE,
               ERR_AUCUN_DISPONIBLE, ERR_DISPONIBLE_DONC_PAS_RESERVATION, ERR_DEJA_RESERVE,
               ERR_DEJA_EMPRUNTE, ERR_RENOUVELLEMENT_REFUSE, ERR_SUPPRESSION_REFUSEE,
               ERR_PILE_VIDE, ERR_MEMOIRE, ERR_FICHIER, ERR_SAISIE,
               ERR_OPERATION_IMPOSSIBLE } CodeErreur;

#endif
