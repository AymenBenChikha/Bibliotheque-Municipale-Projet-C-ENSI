/* menu.c : menu interactif. Tout l'affichage de l'application est regroupé ici. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "adherent.h"
#include "annulation.h"
#include "catalogue.h"
#include "console.h"
#include "date.h"
#include "emprunt.h"
#include "erreurs.h"
#include "evaluation.h"
#include "fidelite.h"
#include "historique.h"
#include "listenoire.h"
#include "menu.h"
#include "penalites.h"
#include "persistance.h"
#include "recommandation.h"
#include "reservation.h"
#include "saisie.h"
#include "statistiques.h"

#define ID_MAX 999999

/* ====================== Outils communs ====================== */

/* Fin de toute action : sauvegarde si elle a réussi, message, puis pause. */
static void conclure(Bibliotheque *b, CodeErreur code)
{
    if (code == OK && sauvegarderTout(b) != OK) code = ERR_FICHIER;
    printf("%s %s\n", code == OK ? "=>" : "ERREUR :", messageErreur(code));
    pauseConsole();
}

static void afficherOuvrage(const Ouvrage *o)
{
    printf("%s | %-45.45s | %-22.22s | %-12.12s | %4d | %d/%d dispo\n", o->isbn, o->titre,
           o->auteur, o->categorie, o->annee, o->nbDisponibles, o->nbExemplaires);
}

static void afficherAdherent(const Adherent *a)
{
    char expiration[TAILLE_DATE];
    printf("N° %-4d %-14s %-12s tél %s | %-8s | expire le %s | %d emprunt(s) | amende %.3f DT\n",
           a->id, a->nom, a->prenom, a->telephone, nomStatut(a->statut),
           dateVersTexte(a->dateExpiration, expiration), a->nbEmpruntsEnCours, a->amende);
}

static void afficherEmprunt(const Bibliotheque *b, const Emprunt *e)
{
    char debut[TAILLE_DATE], prevue[TAILLE_DATE];
    int retard = joursDeRetard(e, dateDuJour(b));

    printf("%-17s adhérent N° %-4d du %s au %s%s", e->codeExemplaire, e->idAdherent,
           dateVersTexte(e->dateEmprunt, debut), dateVersTexte(e->dateRetourPrevue, prevue),
           e->renouvele ? " (renouvelé)" : "");
    if (retard > 0) printf("  ** RETARD : %d jour(s) **", retard);
    printf("\n");
}

/* Emprunts en cours ; idAdherent == 0 et isbn == NULL signifient « pas de filtre ». */
static void afficherEmpruntsEnCours(const Bibliotheque *b, int idAdherent, const char *isbn)
{
    const Emprunt *e;
    int n = 0;
    for (e = b->empruntsEnCours; e != NULL; e = e->suivant) {
        if (idAdherent != 0 && e->idAdherent != idAdherent) continue;
        if (isbn != NULL && strcmp(e->isbn, isbn) != 0) continue;
        afficherEmprunt(b, e);
        n++;
    }
    printf("%d emprunt(s) en cours.\n", n);
}

static void afficherReservationsAdherent(Bibliotheque *b, int idAdherent)
{
    Ouvrage *o;
    int n = 0;
    for (o = b->catalogue; o != NULL; o = o->suivant) {
        int position = positionDans(&o->reservations, idAdherent);
        if (position == 0) continue;
        printf("%s  %-45.45s position %d/%d\n", o->isbn, o->titre, position, o->reservations.taille);
        n++;
    }
    printf("%d réservation(s).\n", n);
}

static void afficherHistorique(const Bibliotheque *b, const FiltreHistorique *filtre)
{
    const Operation *op;
    char date[TAILLE_DATE];
    int n = 0;

    for (op = b->historiqueTete; op != NULL; op = op->suivant) {
        if (!operationCorrespond(op, filtre)) continue;
        printf("%4d  %s  %-16s adh. %-4d %-17s %s\n", op->id, dateVersTexte(op->date, date),
               nomOperation(op->type), op->idAdherent, op->reference, op->details);
        n++;
    }
    printf("%d opération(s).\n", n);
    pauseConsole();
}


/* Historique limité à un ou deux types d'opération, et éventuellement à un adhérent (0 = tous). */
static void afficherHistoriqueTypes(const Bibliotheque *b, int type, int typeBis, int idAdherent)
{
    FiltreHistorique filtre = {0, NULL, -1, -1, {0, 0, 0}, {0, 0, 0}};
    filtre.idAdherent = idAdherent;
    filtre.type = type;
    filtre.typeBis = typeBis;
    afficherHistorique(b, &filtre);
}

/* Affiche si l'adhérent peut emprunter, avec la raison (modules 3 et 7). */
static void actionVerifierAutorisation(Bibliotheque *b)
{
    char raison[160];
    int id = lireEntier("N° de l'adhérent : ", 1, ID_MAX);
    CodeErreur c = verifierAutorisation(b, id, raison, sizeof raison);

    if (c == ERR_INTROUVABLE) { conclure(b, c); return; }
    printf("%s\n", raison);
    pauseConsole();
}

/* ====================== 1. Gestion des livres ====================== */

static void actionAjouterOuvrage(Bibliotheque *b)
{
    char isbn[14], titre[100], auteur[60], editeur[60], categorie[30];
    int annee;

    lireISBN("ISBN (13 chiffres) : ", isbn);
    lireChaine("Titre : ", titre, sizeof titre, 1);
    lireChaine("Auteur : ", auteur, sizeof auteur, 1);
    lireChaine("Éditeur : ", editeur, sizeof editeur, 1);
    annee = lireEntier("Année : ", 1000, 2999);
    lireChaine("Catégorie : ", categorie, sizeof categorie, 1);
    conclure(b, ajouterOuvrage(b, isbn, titre, auteur, editeur, annee, categorie));
}

static void actionModifierOuvrage(Bibliotheque *b)
{
    char isbn[14], titre[100], auteur[60], editeur[60], categorie[30];
    Ouvrage *o;
    int annee;

    lireISBN("ISBN de l'ouvrage à modifier : ", isbn);
    o = rechercherParISBN(b->catalogue, isbn);
    if (o == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    afficherOuvrage(o);
    printf("(Entrée seule = garder la valeur actuelle)\n");
    lireChaine("Nouveau titre : ", titre, sizeof titre, 0);
    lireChaine("Nouvel auteur : ", auteur, sizeof auteur, 0);
    lireChaine("Nouvel éditeur : ", editeur, sizeof editeur, 0);
    annee = lireEntier("Nouvelle année (0 = inchangée) : ", 0, 2999);
    lireChaine("Nouvelle catégorie : ", categorie, sizeof categorie, 0);
    conclure(b, modifierOuvrage(b, isbn, titre, auteur, editeur, annee, categorie));
}

static void actionSupprimerOuvrage(Bibliotheque *b)
{
    char isbn[14];
    Ouvrage *o;

    lireISBN("ISBN de l'ouvrage à supprimer : ", isbn);
    o = rechercherParISBN(b->catalogue, isbn);
    if (o == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    afficherOuvrage(o);
    printf("%d exemplaire(s), %d réservation(s) en attente.\n", o->nbExemplaires, o->reservations.taille);
    if (!confirmer("Confirmer la suppression ? (o/n) : ")) return;
    conclure(b, supprimerOuvrage(b, isbn));
}

static void actionAjouterExemplaire(Bibliotheque *b)
{
    char isbn[14], code[20];
    CodeErreur c;

    lireISBN("ISBN de l'ouvrage : ", isbn);
    c = ajouterExemplaire(b, isbn, code);
    if (c == OK) printf("Exemplaire créé : %s\n", code);
    conclure(b, c);
}

static void actionSupprimerExemplaire(Bibliotheque *b)
{
    char code[20];
    Exemplaire *e;

    lireChaine("Code de l'exemplaire (ISBN-NN) : ", code, sizeof code, 1);
    e = rechercherExemplaireParCode(b, code, NULL);
    if (e == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    printf("Exemplaire %s, état %s.\n", e->code, nomEtat(e->etat));
    if (!confirmer("Confirmer la suppression ? (o/n) : ")) return;
    conclure(b, supprimerExemplaire(b, code));
}

static void actionChangerEtat(Bibliotheque *b)
{
    char code[20];
    int choix;

    lireChaine("Code de l'exemplaire (ISBN-NN) : ", code, sizeof code, 1);
    choix = lireEntier("Nouvel état (1 = disponible, 2 = abîmé, 3 = perdu) : ", 1, 3);
    conclure(b, changerEtatExemplaire(b, code, choix == 1 ? DISPONIBLE : choix == 2 ? ABIME : PERDU));
}

/* motif == NULL : tout le catalogue, dans l'ordre de la liste (donc trié par ISBN). */
static void afficherCatalogue(const Bibliotheque *b, const char *motif)
{
    const Ouvrage *o;
    int n = 0;
    for (o = b->catalogue; o != NULL; o = o->suivant)
        if (motif == NULL || ouvrageCorrespond(o, motif)) {
            afficherOuvrage(o);
            n++;
        }
    printf("%d ouvrage(s).\n", n);
    pauseConsole();
}

static void actionEtatOuvrage(Bibliotheque *b)
{
    char isbn[14], date[TAILLE_DATE];
    const Ouvrage *o;
    const Exemplaire *e;
    float moyenne;
    int nbNotes;

    lireISBN("ISBN de l'ouvrage : ", isbn);
    o = rechercherParISBN(b->catalogue, isbn);
    if (o == NULL) { conclure(b, ERR_INTROUVABLE); return; }

    printf("%s, %s\nDisponibles : %d sur %d\n", o->titre, o->auteur, o->nbDisponibles, o->nbExemplaires);
    for (e = o->exemplaires; e != NULL; e = e->suivant) {
        printf("  %s : %s", e->code, nomEtat(e->etat));
        if (e->etat == MIS_DE_COTE) printf(" (pour l'adhérent N° %d)", e->reservePour);
        printf("\n");
    }
    printf("Réservations en attente : %d\n", o->reservations.taille);
    moyenne = moyenneNotes(b, isbn, &nbNotes);
    if (nbNotes > 0) printf("Note moyenne : %.2f / %d (%d évaluation(s))\n", moyenne, NOTE_MAX, nbNotes);
    else printf("Note moyenne : pas encore évalué\n");
    if (o->nbDisponibles == 0 && !dateVide(prochainRetourPrevu(b, isbn)))
        printf("Prochain retour prévu le %s.\n", dateVersTexte(prochainRetourPrevu(b, isbn), date));
    pauseConsole();
}


static void menuLivres(Bibliotheque *b)
{
    char motif[60];
    int choix;
    do {
        printf("\n--- GESTION DES LIVRES ---\n"
               " 1. Ajouter un livre\n 2. Modifier un livre\n 3. Supprimer un livre\n"
               " 4. Rechercher un livre (titre, auteur ou catégorie)\n 5. Afficher tous les livres\n"
               " 6. Consulter les informations d'un livre\n"
               " 7. Ajouter un exemplaire\n 8. Supprimer un exemplaire\n 9. Changer l'état d'un exemplaire\n"
               " 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 9);
        switch (choix) {
        case 1: actionAjouterOuvrage(b); break;
        case 2: actionModifierOuvrage(b); break;
        case 3: actionSupprimerOuvrage(b); break;
        case 4: lireChaine("Texte recherché : ", motif, sizeof motif, 1);
                afficherCatalogue(b, motif); break;
        case 5: afficherCatalogue(b, NULL); break;
        case 6: actionEtatOuvrage(b); break;
        case 7: actionAjouterExemplaire(b); break;
        case 8: actionSupprimerExemplaire(b); break;
        case 9: actionChangerEtat(b); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== 2. Gestion des adhérents ====================== */

static void actionInscrire(Bibliotheque *b)
{
    char nom[40], prenom[40], telephone[15], email[60];
    int id = 0;
    CodeErreur c;

    lireChaine("Nom : ", nom, sizeof nom, 1);
    lireChaine("Prénom : ", prenom, sizeof prenom, 1);
    lireTelephone("Téléphone (8 chiffres) : ", telephone, 1);
    lireEmail("Email : ", email, sizeof email, 1);
    c = inscrireAdherent(b, nom, prenom, telephone, email, &id);
    if (c == OK) printf("Adhérent inscrit sous le N° %d.\n", id);
    conclure(b, c);
}

static void actionModifierAdherent(Bibliotheque *b)
{
    char nom[40], prenom[40], telephone[15], email[60];
    int id = lireEntier("N° de l'adhérent à modifier : ", 1, ID_MAX);
    Adherent *a = rechercherAdherent(b->adherents, id);

    if (a == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    afficherAdherent(a);
    printf("(Entrée seule = garder la valeur actuelle)\n");
    lireChaine("Nouveau nom : ", nom, sizeof nom, 0);
    lireChaine("Nouveau prénom : ", prenom, sizeof prenom, 0);
    lireTelephone("Nouveau téléphone : ", telephone, 0);
    lireEmail("Nouvel email : ", email, sizeof email, 0);
    conclure(b, modifierAdherent(b, id, nom, prenom, telephone, email));
}

static void actionSupprimerAdherent(Bibliotheque *b)
{
    int id = lireEntier("N° de l'adhérent à supprimer : ", 1, ID_MAX);
    Adherent *a = rechercherAdherent(b->adherents, id);

    if (a == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    afficherAdherent(a);
    printf("Ses réservations seront annulées.\n");
    if (!confirmer("Confirmer la suppression ? (o/n) : ")) return;
    conclure(b, supprimerAdherent(b, id));
}

/* Recherche par numéro si le texte est un nombre, sinon par nom ou prénom (partiel). */
static void actionRechercherAdherent(Bibliotheque *b)
{
    char texte[40], *fin;
    const Adherent *a;
    long id;
    int n = 0;

    lireChaine("N° ou nom recherché : ", texte, sizeof texte, 1);
    id = strtol(texte, &fin, 10);
    for (a = b->adherents; a != NULL; a = a->suivant)
        if ((*fin == '\0' && a->id == id)
            || (*fin != '\0' && (contientSansCasse(a->nom, texte) || contientSansCasse(a->prenom, texte)))) {
            afficherAdherent(a);
            n++;
        }
    printf("%d adhérent(s) trouvé(s).\n", n);
    pauseConsole();
}

static void actionFicheAdherent(Bibliotheque *b)
{
    char inscription[TAILLE_DATE];
    int id = lireEntier("N° de l'adhérent : ", 1, ID_MAX);
    const Adherent *a = rechercherAdherent(b->adherents, id);
    const EntreeListeNoire *noire = rechercherListeNoire(b, id);

    if (a == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    afficherAdherent(a);
    printf("Email : %s | inscrit le %s | %d livre(s) lu(s) au total\n", a->email,
           dateVersTexte(a->dateInscription, inscription), a->nbEmpruntsTotal);
    if (noire != NULL) printf("** SUR LA LISTE NOIRE : %s **\n", noire->motif);
    printf("\nEmprunts en cours :\n");
    afficherEmpruntsEnCours(b, id, NULL);
    printf("\nRéservations :\n");
    afficherReservationsAdherent(b, id);
    pauseConsole();
}

static void afficherAdherents(const Bibliotheque *b, int seulementSuspendus)
{
    const Adherent *a;
    int n = 0;
    for (a = b->adherents; a != NULL; a = a->suivant)
        if (!seulementSuspendus || a->statut == SUSPENDU) {
            afficherAdherent(a);
            n++;
        }
    printf("%d adhérent(s).\n", n);
    pauseConsole();
}

static void menuAdherents(Bibliotheque *b)
{
    FiltreHistorique filtre = {0, NULL, -1, -1, {0, 0, 0}, {0, 0, 0}};
    int choix;
    do {
        printf("\n--- GESTION DES ADHERENTS ---\n"
               " 1. Inscrire un nouvel adhérent\n 2. Modifier ses informations\n 3. Supprimer un adhérent\n"
               " 4. Rechercher un adhérent (N° ou nom)\n 5. Afficher la liste des adhérents\n"
               " 6. Consulter l'historique d'un adhérent\n 7. Fiche détaillée\n 8. Renouveler l'abonnement\n"
               " 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 8);
        switch (choix) {
        case 1: actionInscrire(b); break;
        case 2: actionModifierAdherent(b); break;
        case 3: actionSupprimerAdherent(b); break;
        case 4: actionRechercherAdherent(b); break;
        case 5: afficherAdherents(b, 0); break;
        case 6: filtre.idAdherent = lireEntier("N° de l'adhérent : ", 1, ID_MAX);
                afficherHistorique(b, &filtre); break;
        case 7: actionFicheAdherent(b); break;
        case 8: conclure(b, renouvelerAbonnement(b, lireEntier("N° de l'adhérent : ", 1, ID_MAX))); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== 3. Gestion des emprunts ====================== */

static void actionEmprunter(Bibliotheque *b)
{
    char isbn[14], code[20], limite[TAILLE_DATE];
    int id, position = 0;
    CodeErreur c;

    id = lireEntier("N° de l'adhérent : ", 1, ID_MAX);
    lireISBN("ISBN de l'ouvrage : ", isbn);
    c = emprunter(b, id, isbn, code);
    if (c == OK) {
        printf("Exemplaire prêté : %s. Date limite de retour : %s (%d jours).\n", code,
               dateVersTexte(ajouterJours(dateDuJour(b), DUREE_PRET_JOURS), limite), DUREE_PRET_JOURS);
    } else if (c == ERR_AUCUN_DISPONIBLE) {
        printf("%s\n", messageErreur(c));
        if (confirmer("Réserver cet ouvrage pour l'adhérent ? (o/n) : ")) {
            c = reserver(b, id, isbn, &position);
            if (c == OK) printf("Réservation enregistrée : position %d dans la file.\n", position);
        }
    }
    conclure(b, c);
}

static void menuEmprunts(Bibliotheque *b)
{
    char code[20];
    int choix;
    do {
        printf("\n--- GESTION DES EMPRUNTS ---\n"
               " 1. Enregistrer un emprunt\n 2. Vérifier la disponibilité d'un livre\n"
               " 3. Vérifier si un adhérent est autorisé à emprunter\n 4. Consulter les emprunts en cours\n"
               " 5. Emprunts en cours d'un adhérent\n 6. Renouveler un emprunt (nouvelle date limite)\n 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 6);
        switch (choix) {
        case 1: actionEmprunter(b); break;
        case 2: actionEtatOuvrage(b); break;
        case 3: actionVerifierAutorisation(b); break;
        case 4: afficherEmpruntsEnCours(b, 0, NULL); pauseConsole(); break;
        case 5: afficherEmpruntsEnCours(b, lireEntier("N° de l'adhérent : ", 1, ID_MAX), NULL);
                pauseConsole(); break;
        case 6: lireChaine("Code de l'exemplaire (ISBN-NN) : ", code, sizeof code, 1);
                conclure(b, renouveler(b, code)); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== 4. Gestion des retours ====================== */

static void actionRetourner(Bibliotheque *b)
{
    char code[20], isbn[14] = "";
    const Emprunt *e;
    const Ouvrage *o;
    float amende = 0;
    int idAdherent = 0, idAPrevenir = 0, note;
    CodeErreur c;

    lireChaine("Code de l'exemplaire rendu (ISBN-NN) : ", code, sizeof code, 1);
    e = rechercherEmpruntEnCours(b, code);
    if (e != NULL) {   /* à noter avant le retour : qui rend quoi */
        idAdherent = e->idAdherent;
        copierChaine(isbn, e->isbn, sizeof isbn);
    }
    c = retourner(b, code, &amende, &idAPrevenir);
    if (c != OK) { conclure(b, c); return; }

    /* vérification du retard */
    if (amende > 0) printf("Retour en RETARD : pénalité de %.3f DT.\n", amende);
    else printf("Retour dans les délais, aucune pénalité.\n");

    /* mise à jour du nombre d'exemplaires disponibles */
    o = rechercherParISBN(b->catalogue, isbn);
    if (o != NULL) printf("Exemplaires disponibles : %d sur %d.\n", o->nbDisponibles, o->nbExemplaires);
    if (idAPrevenir != 0) {
        const Adherent *a = rechercherAdherent(b->adherents, idAPrevenir);
        printf("Exemplaire mis de côté, prévenir l'adhérent N° %d (%s)\n", idAPrevenir,
               a != NULL ? a->telephone : "?");
    }

    /* évaluation du livre par l'adhérent qui le rend */
    note = lireEntier("Note du livre, de 1 à 5 étoiles (0 = ne pas noter) : ", 0, NOTE_MAX);
    if (note != 0 && evaluerLivre(b, idAdherent, isbn, note) == OK) printf("Évaluation enregistrée.\n");
    conclure(b, OK);
}

/* Retards triés du plus long au plus court ; avec les coordonnées pour le module pénalités. */
static void afficherRetards(Bibliotheque *b, int avecCoordonnees)
{
    Emprunt *retards = listerRetards(b), *e;
    Date jour = dateDuJour(b);
    int n = 0;

    for (e = retards; e != NULL; e = e->suivant, n++) {
        const Adherent *a = rechercherAdherent(b->adherents, e->idAdherent);
        afficherEmprunt(b, e);
        if (avecCoordonnees && a != NULL)
            printf("    %s %s, tél %s, %s | amende prévue %.3f DT\n", a->nom, a->prenom, a->telephone,
                   a->email, calculerAmende(joursDeRetard(e, jour)));
    }
    printf("%d emprunt(s) en retard.\n", n);
    libererEmprunts(&retards);
    pauseConsole();
}

static void menuRetours(Bibliotheque *b)
{
    int choix;
    do {
        printf("\n--- GESTION DES RETOURS ---\n"
               " 1. Enregistrer le retour d'un livre (retard, disponibilité, évaluation)\n"
               " 2. Vérifier les retards (emprunts en cours en retard)\n 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 2);
        if (choix == 1) actionRetourner(b);
        else if (choix == 2) afficherRetards(b, 0);
    } while (choix != 0);
}

/* ====================== 5. Gestion des réservations ====================== */

static void actionReserver(Bibliotheque *b)
{
    char isbn[14];
    int id, position = 0;
    CodeErreur c;

    id = lireEntier("N° de l'adhérent : ", 1, ID_MAX);
    lireISBN("ISBN de l'ouvrage : ", isbn);
    c = reserver(b, id, isbn, &position);
    if (c == OK) printf("Réservation enregistrée : position %d dans la file.\n", position);
    conclure(b, c);
}

static void actionAnnulerReservation(Bibliotheque *b)
{
    char isbn[14];
    int id = lireEntier("N° de l'adhérent : ", 1, ID_MAX);

    lireISBN("ISBN de l'ouvrage : ", isbn);
    if (!confirmer("Confirmer l'annulation de la réservation ? (o/n) : ")) return;
    conclure(b, annulerReservation(b, id, isbn));
}

static void actionFileOuvrage(Bibliotheque *b)
{
    char isbn[14], reservation[TAILLE_DATE], limite[TAILLE_DATE];
    Ouvrage *o;
    const Reservation *r;
    int position = 1;

    lireISBN("ISBN de l'ouvrage : ", isbn);
    o = rechercherParISBN(b->catalogue, isbn);
    if (o == NULL) { conclure(b, ERR_INTROUVABLE); return; }

    printf("File de « %s » : %d réservation(s)\n", o->titre, o->reservations.taille);
    for (r = o->reservations.tete; r != NULL; r = r->suivant, position++) {
        const Adherent *a = rechercherAdherent(b->adherents, r->idAdherent);
        printf("%2d. adhérent N° %d %s %s, réservé le %s", position, r->idAdherent,
               a != NULL ? a->nom : "?", a != NULL ? a->prenom : "",
               dateVersTexte(r->dateReservation, reservation));
        if (!dateVide(r->dateLimiteRetrait))
            printf(", exemplaire à retirer avant le %s", dateVersTexte(r->dateLimiteRetrait, limite));
        printf("\n");
    }
    pauseConsole();
}

static void menuReservations(Bibliotheque *b)
{
    int choix;
    do {
        printf("\n--- GESTION DES RESERVATIONS ---\n"
               " 1. Réserver un ouvrage\n 2. Annuler une réservation\n 3. File d'attente d'un ouvrage\n"
               " 4. Réservations d'un adhérent\n 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 4);
        switch (choix) {
        case 1: actionReserver(b); break;
        case 2: actionAnnulerReservation(b); break;
        case 3: actionFileOuvrage(b); break;
        case 4: afficherReservationsAdherent(b, lireEntier("N° de l'adhérent : ", 1, ID_MAX));
                pauseConsole(); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== 6. Gestion des pénalités ====================== */

static void actionPayer(Bibliotheque *b)
{
    int id = lireEntier("N° de l'adhérent : ", 1, ID_MAX);
    const Adherent *a = rechercherAdherent(b->adherents, id);
    float montant;
    CodeErreur c;

    if (a == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    printf("Amende due : %.3f DT\n", a->amende);
    if (a->amende <= 0) { pauseConsole(); return; }
    /* petite marge sur le maximum : un float ne représente pas exactement 0.200, 0.400... */
    montant = lireReel("Montant payé (paiement partiel accepté) : ", 0.001f, a->amende + 0.0005f);
    c = payerAmende(b, id, montant);
    if (c == OK) printf("Reste à payer : %.3f DT. Statut : %s.\n", a->amende, nomStatut(a->statut));
    conclure(b, c);
}

static void actionPenalitesAdherent(Bibliotheque *b)
{
    int id = lireEntier("N° de l'adhérent : ", 1, ID_MAX);
    const Adherent *a = rechercherAdherent(b->adherents, id);

    if (a == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    printf("%s %s : pénalité à payer %.3f DT, statut %s.\nHistorique de ses pénalités et paiements :\n",
           a->nom, a->prenom, a->amende, nomStatut(a->statut));
    afficherHistoriqueTypes(b, OP_PENALITE, OP_PAIEMENT, id);
}

static void menuPenalites(Bibliotheque *b)
{
    int choix;
    do {
        printf("\n--- GESTION DES PENALITES ---\n"
               " 1. Retards en cours (jours de retard et pénalité calculée)\n"
               " 2. Afficher les pénalités d'un adhérent\n 3. Enregistrer le paiement d'une pénalité\n"
               " 4. Historique des pénalités\n 5. Adhérents suspendus\n 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 5);
        switch (choix) {
        case 1: afficherRetards(b, 1); break;
        case 2: actionPenalitesAdherent(b); break;
        case 3: actionPayer(b); break;
        case 4: afficherHistoriqueTypes(b, OP_PENALITE, OP_PAIEMENT, 0); break;
        case 5: afficherAdherents(b, 1); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== 7. Gestion de la liste noire ====================== */

static void actionAjouterListeNoire(Bibliotheque *b)
{
    char motif[80];
    int id = lireEntier("N° de l'adhérent à bloquer : ", 1, ID_MAX);
    const Adherent *a = rechercherAdherent(b->adherents, id);

    if (a == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    afficherAdherent(a);
    lireChaine("Motif du blocage : ", motif, sizeof motif, 1);
    conclure(b, ajouterListeNoire(b, id, motif));
}

static void actionRetirerListeNoire(Bibliotheque *b)
{
    int id = lireEntier("N° de l'adhérent à retirer de la liste noire : ", 1, ID_MAX);
    const EntreeListeNoire *noire = rechercherListeNoire(b, id);

    if (noire == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    printf("Motif du blocage : %s\n", noire->motif);
    if (!confirmer("Confirmer le retrait ? (o/n) : ")) return;
    conclure(b, retirerListeNoire(b, id));
}

static void menuListeNoire(Bibliotheque *b)
{
    int choix;
    do {
        printf("\n--- GESTION DE LA LISTE NOIRE ---\n"
               " 1. Ajouter un adhérent à la liste noire (avec motif)\n 2. Afficher les adhérents bloqués\n"
               " 3. Retirer un adhérent de la liste noire\n 4. Vérifier si un adhérent est autorisé à emprunter\n"
               " 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 4);
        switch (choix) {
        case 1: actionAjouterListeNoire(b); break;
        case 2: ecrireListeNoire(b, stdout); pauseConsole(); break;
        case 3: actionRetirerListeNoire(b); break;
        case 4: actionVerifierAutorisation(b); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== 8. Programme de fidélité et récompenses ====================== */

/* Demande un mois ; par défaut on pense au mois qui vient de se terminer. */
static void lireMois(const Bibliotheque *b, int *mois, int *annee)
{
    Date jour = dateDuJour(b);
    *annee = lireEntier("Année : ", 2000, jour.annee);
    *mois = lireEntier("Mois (1 à 12) : ", 1, 12);
}

static void actionMeilleurLecteur(Bibliotheque *b)
{
    const Adherent *a;
    const Recompense *r;
    int mois, annee, nbLivres;

    lireMois(b, &mois, &annee);
    a = meilleurLecteur(b, mois, annee, &nbLivres);
    if (a == NULL) printf("Aucun livre emprunté en %02d/%d.\n", mois, annee);
    else printf("Meilleur lecteur de %02d/%d : N° %d %s %s, %d livre(s).\n", mois, annee, a->id, a->nom,
                a->prenom, nbLivres);
    r = rechercherRecompense(b, mois, annee);
    if (r != NULL) printf("Prix déjà attribué pour ce mois : %s\n", r->prix);
    pauseConsole();
}

static void actionAttribuerPrix(Bibliotheque *b)
{
    char prix[60];
    int mois, annee, idGagnant = 0;
    CodeErreur c;

    lireMois(b, &mois, &annee);
    lireChaine("Prix offert (ex. Bon d'achat de 20 DT) : ", prix, sizeof prix, 1);
    c = attribuerPrix(b, mois, annee, prix, &idGagnant);
    if (c == OK) printf("Prix attribué à l'adhérent N° %d.\n", idGagnant);
    else if (c == ERR_OPERATION_IMPOSSIBLE) printf("Ce mois n'est pas encore terminé.\n");
    else if (c == ERR_DOUBLON) printf("Le prix de ce mois a déjà été attribué.\n");
    else if (c == ERR_INTROUVABLE) printf("Aucun lecteur ce mois-là.\n");
    conclure(b, c);
}

static void actionOffrirLivre(Bibliotheque *b)
{
    char isbn[14], code[20] = "";
    int mois, annee, idGagnant = 0;
    CodeErreur c;

    lireMois(b, &mois, &annee);
    lireISBN("ISBN du livre offert : ", isbn);
    c = offrirLivre(b, mois, annee, isbn, &idGagnant, code);
    if (c == OK) printf("L'exemplaire %s est offert à l'adhérent N° %d : il sort du fonds de la bibliothèque.\n", code, idGagnant);
    else if (c == ERR_OPERATION_IMPOSSIBLE) printf("Ce mois n'est pas encore terminé.\n");
    else if (c == ERR_DOUBLON) printf("Le prix de ce mois a déjà été attribué.\n");
    conclure(b, c);
}

static void menuFidelite(Bibliotheque *b)
{
    int choix;
    do {
        printf("\n--- PROGRAMME DE FIDELITE ET RECOMPENSES ---\n"
               " 1. Classement des lecteurs (livres lus par adhérent)\n 2. Meilleur lecteur d'un mois\n"
               " 3. Attribuer le prix du meilleur lecteur du mois\n 4. Historique des récompenses\n"
               " 5. Offrir un livre au meilleur lecteur du mois (il en devient propriétaire)\n 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 5);
        switch (choix) {
        case 1: ecrireClassementLecteurs(b, stdout); pauseConsole(); break;
        case 2: actionMeilleurLecteur(b); break;
        case 3: actionAttribuerPrix(b); break;
        case 4: ecrireRecompenses(b, stdout); pauseConsole(); break;
        case 5: actionOffrirLivre(b); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== 9. Évaluation des livres ====================== */

static void actionEvaluer(Bibliotheque *b)
{
    char isbn[14];
    int id = lireEntier("N° de l'adhérent : ", 1, ID_MAX);
    int note;
    CodeErreur c;

    lireISBN("ISBN du livre : ", isbn);
    note = lireEntier("Note de 1 à 5 étoiles : ", NOTE_MIN, NOTE_MAX);
    c = evaluerLivre(b, id, isbn, note);
    if (c == ERR_OPERATION_IMPOSSIBLE) printf("Cet adhérent n'a jamais emprunté ce livre.\n");
    conclure(b, c);
}

/* Évaluations d'un livre (isbn != NULL) ou d'un adhérent (idAdherent != 0). */
static void afficherEvaluations(Bibliotheque *b, int idAdherent, const char *isbn)
{
    const Evaluation *e;
    char date[TAILLE_DATE];
    int n = 0;

    for (e = b->evaluations; e != NULL; e = e->suivant) {
        const Ouvrage *o = rechercherParISBN(b->catalogue, e->isbn);
        if (idAdherent != 0 && e->idAdherent != idAdherent) continue;
        if (isbn != NULL && strcmp(e->isbn, isbn) != 0) continue;
        printf("%s  adhérent N° %-4d %d/%d  %s\n", dateVersTexte(e->date, date), e->idAdherent, e->note,
               NOTE_MAX, o != NULL ? o->titre : e->isbn);
        n++;
    }
    printf("%d évaluation(s).\n", n);
}

static void actionMoyenneLivre(Bibliotheque *b)
{
    char isbn[14];
    const Ouvrage *o;
    float moyenne;
    int nbNotes;

    lireISBN("ISBN du livre : ", isbn);
    o = rechercherParISBN(b->catalogue, isbn);
    if (o == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    moyenne = moyenneNotes(b, isbn, &nbNotes);
    printf("%s : moyenne %.2f / %d sur %d note(s).\n", o->titre, moyenne, NOTE_MAX, nbNotes);
    afficherEvaluations(b, 0, isbn);
    pauseConsole();
}

static void menuEvaluations(Bibliotheque *b)
{
    int choix;
    do {
        printf("\n--- EVALUATION DES LIVRES ---\n"
               " 1. Donner une note à un livre lu\n 2. Moyenne et évaluations d'un livre\n"
               " 3. Livres les mieux notés\n 4. Évaluations d'un adhérent\n 5. Toutes les évaluations\n 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 5);
        switch (choix) {
        case 1: actionEvaluer(b); break;
        case 2: actionMoyenneLivre(b); break;
        case 3: ecrireMieuxNotes(b, stdout); pauseConsole(); break;
        case 4: afficherEvaluations(b, lireEntier("N° de l'adhérent : ", 1, ID_MAX), NULL);
                pauseConsole(); break;
        case 5: afficherEvaluations(b, 0, NULL); pauseConsole(); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== 10. Système de recommandation ====================== */

static void actionRecommander(Bibliotheque *b)
{
    int id = lireEntier("N° de l'adhérent : ", 1, ID_MAX);
    const Adherent *a = rechercherAdherent(b->adherents, id);
    const char *categorie;
    ElementTop *liste, *e;
    float moyenne;
    int rang, nbNotes;

    if (a == NULL) { conclure(b, ERR_INTROUVABLE); return; }
    printf("\n--- RECOMMANDATIONS POUR %s %s ---\n", a->nom, a->prenom);
    printf("Ses évaluations :\n");
    afficherEvaluations(b, id, NULL);

    categorie = categoriePreferee(b, id, &moyenne);
    if (categorie != NULL) printf("Catégorie préférée : %s (moyenne de ses notes : %.2f)\n", categorie, moyenne);
    else printf("Aucune évaluation : recommandations basées sur les notes des autres lecteurs.\n");

    printf("\nLivres recommandés (jamais lus par cet adhérent) :\n");
    liste = recommander(b, id);
    for (e = liste, rang = 1; e != NULL; e = e->suivant, rang++) {
        moyenne = moyenneNotes(b, e->ouvrage->isbn, &nbNotes);
        printf("%d. %s (%s)\n   catégorie %s, préférence %.2f | ", rang, e->ouvrage->titre, e->ouvrage->auteur,
               e->ouvrage->categorie, preferenceCategorie(b, id, e->ouvrage->categorie));
        if (nbNotes > 0) printf("note moyenne %.2f", moyenne);
        else printf("pas encore noté");
        printf(" | score %.2f | %d exemplaire(s) disponible(s)\n", (float)e->valeur / 100, e->ouvrage->nbDisponibles);
    }
    if (liste == NULL) printf("(aucun livre à recommander)\n");
    libererTop(&liste);
    pauseConsole();
}

/* ====================== 11. Historique des opérations ====================== */

static void menuHistorique(Bibliotheque *b)
{
    char isbn[14];
    int choix;
    do {
        FiltreHistorique filtre = {0, NULL, -1, -1, {0, 0, 0}, {0, 0, 0}};   /* aucun critère */

        printf("\n--- HISTORIQUE DES OPERATIONS ---\n"
               " 1. Historique des emprunts\n 2. Historique des retours\n 3. Historique des pénalités\n"
               " 4. Historique des réservations\n 5. Historique des récompenses\n 6. Historique des évaluations\n"
               " 7. Tout l'historique\n 8. Par adhérent\n 9. Par livre\n10. Par période\n 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 10);
        switch (choix) {
        case 1: filtre.type = OP_EMPRUNT; filtre.typeBis = OP_RENOUVELLEMENT; break;
        case 2: filtre.type = OP_RETOUR; break;
        case 3: filtre.type = OP_PENALITE; filtre.typeBis = OP_PAIEMENT; break;
        case 4: filtre.type = OP_RESERVATION; filtre.typeBis = OP_ANNULATION_RES; break;
        case 5: filtre.type = OP_RECOMPENSE; break;
        case 6: filtre.type = OP_EVALUATION; break;
        case 8: filtre.idAdherent = lireEntier("N° de l'adhérent : ", 1, ID_MAX); break;
        case 9: lireISBN("ISBN du livre : ", isbn);
                filtre.isbn = isbn; break;
        case 10: filtre.debut = lireDate("Du (jj/mm/aaaa) : ");
                 filtre.fin = lireDate("Au (jj/mm/aaaa) : "); break;
        default: break;
        }
        if (choix != 0) afficherHistorique(b, &filtre);
    } while (choix != 0);
}

/* ====================== 12. Disponibilité des ouvrages ====================== */

static void afficherDisponibles(const Bibliotheque *b, int disponibles)
{
    const Ouvrage *o;
    int n = 0;
    for (o = b->catalogue; o != NULL; o = o->suivant)
        if ((o->nbDisponibles > 0) == disponibles) {
            afficherOuvrage(o);
            n++;
        }
    printf("%d ouvrage(s) %s.\n", n, disponibles ? "disponible(s)" : "indisponible(s)");
    pauseConsole();
}

static void menuDisponibilite(Bibliotheque *b)
{
    char isbn[14];
    int choix;
    do {
        printf("\n--- DISPONIBILITE DES OUVRAGES ---\n"
               " 1. État d'un ouvrage (exemplaires, file d'attente, prochain retour)\n"
               " 2. Ouvrages disponibles\n 3. Ouvrages indisponibles\n 4. Emprunts en cours d'un ouvrage\n 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 4);
        switch (choix) {
        case 1: actionEtatOuvrage(b); break;
        case 2: afficherDisponibles(b, 1); break;
        case 3: afficherDisponibles(b, 0); break;
        case 4: lireISBN("ISBN de l'ouvrage : ", isbn);
                afficherEmpruntsEnCours(b, 0, isbn); pauseConsole(); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== 0. Outils (hors des 13 choix du cahier des charges) ====================== */

static void actionAnnuler(Bibliotheque *b)
{
    TypeOperation type = OP_ANNULATION;
    CodeErreur c = annulerDerniereOperation(b, &type);

    if (c != ERR_PILE_VIDE) printf("Opération concernée : %s\n", nomOperation(type));
    conclure(b, c);
}

/* Après un changement de date, les statuts et les délais de retrait sont réévalués. */
static void changerDate(Bibliotheque *b, Date nouvelle)
{
    char date[TAILLE_DATE];
    int expirees;

    b->dateSimulee = nouvelle;
    mettreAJourStatuts(b);
    expirees = verifierReservationsExpirees(b);
    printf("Date courante : %s\n", dateVersTexte(dateDuJour(b), date));
    if (expirees > 0) printf("%d réservation(s) expirée(s) : exemplaires réattribués.\n", expirees);
    conclure(b, OK);
}

static void menuOutils(Bibliotheque *b)
{
    Date systeme = {0, 0, 0};
    char nomFichier[32];
    int choix;
    CodeErreur c;
    do {
        printf("\n--- OUTILS ---\n"
               " 1. Définir la date simulée (pour tester les retards)\n 2. Avancer la date de N jours\n"
               " 3. Revenir à la date système\n 4. Annuler la dernière opération\n"
               " 5. Tableau de bord (statistiques)\n 6. Exporter le rapport complet\n 7. Sauvegarde manuelle\n 0. Retour\n");
        choix = lireEntier("Choix : ", 0, 7);
        switch (choix) {
        case 1: changerDate(b, lireDate("Date simulée (jj/mm/aaaa) : ")); break;
        case 2: changerDate(b, ajouterJours(dateDuJour(b), lireEntier("Nombre de jours : ", 1, 3650))); break;
        case 3: changerDate(b, systeme); break;
        case 4: actionAnnuler(b); break;
        case 5: ecrireTableauDeBord(b, stdout); ecrireTopOuvrages(b, stdout); pauseConsole(); break;
        case 6: c = exporterRapport(b, nomFichier, sizeof nomFichier);
                if (c == OK) printf("Rapport écrit dans %s\n", nomFichier);
                else printf("ERREUR : %s\n", messageErreur(c));
                pauseConsole(); break;
        case 7: conclure(b, OK); break;
        default: break;
        }
    } while (choix != 0);
}

/* ====================== Menu principal ====================== */

void menuPrincipal(Bibliotheque *b)
{
    char date[TAILLE_DATE];
    int choix;
    do {
        effacerEcran();
        printf("===== BIBLIOTHEQUE MUNICIPALE =====   Date : %s%s\n", dateVersTexte(dateDuJour(b), date),
               dateVide(b->dateSimulee) ? "" : " [simulée]");
        printf("  1. Gestion des livres\n"
               "  2. Gestion des adherents\n"
               "  3. Gestion des emprunts\n"
               "  4. Gestion des retours\n"
               "  5. Gestion des reservations\n"
               "  6. Gestion des penalites\n"
               "  7. Gestion de la liste noire\n"
               "  8. Programme de fidelite et recompenses\n"
               "  9. Evaluation des livres\n"
               " 10. Systeme de recommandation\n"
               " 11. Historique des operations\n"
               " 12. Disponibilite des ouvrages\n"
               " 13. Quitter\n"
               "  0. Outils (date simulee, annulation, statistiques)\n");
        choix = lireEntier("Choix : ", 0, 13);
        switch (choix) {
        case 1:  menuLivres(b); break;
        case 2:  menuAdherents(b); break;
        case 3:  menuEmprunts(b); break;
        case 4:  menuRetours(b); break;
        case 5:  menuReservations(b); break;
        case 6:  menuPenalites(b); break;
        case 7:  menuListeNoire(b); break;
        case 8:  menuFidelite(b); break;
        case 9:  menuEvaluations(b); break;
        case 10: actionRecommander(b); break;
        case 11: menuHistorique(b); break;
        case 12: menuDisponibilite(b); break;
        case 0:  menuOutils(b); break;
        default: break;   /* 13 : main.c sauvegarde, libère la mémoire et quitte */
        }
    } while (choix != 13);
}
