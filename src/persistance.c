/*
 * persistance.c : chargement et sauvegarde dans des fichiers texte.
 *
 * Format : une ligne par enregistrement, champs séparés par ';', dates en jj/mm/aaaa.
 *
 * Les listes sont sauvegardées dans leur ordre, qui est déjà trié. Au chargement, chaque
 * élément est donc ajouté EN QUEUE grâce à un pointeur de fin, en O(1). On évite ainsi une
 * insertion triée en O(n) par ligne, soit O(n²) pour tout le fichier. Si une ligne n'est pas
 * dans l'ordre (fichier modifié à la main), on revient à l'insertion triée pour cette ligne.
 *
 * Ce module écrit ses avertissements de chargement sur stderr : c'est la seule sortie
 * console en dehors de menu.c et saisie.c.
 */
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
#include "persistance.h"
#include "reservation.h"

#define TAILLE_LIGNE 512
#define MAX_CHAMPS   10

/* Pointeurs de fin de liste, utilisés seulement pendant le chargement. */
typedef struct {
    Ouvrage *ouvrage;
    Adherent *adherent;
    Emprunt *enCours, *termine;
    EntreeListeNoire *noire;
    Evaluation *evaluation;
    Recompense *recompense;
    int maxIdEmprunt;
} Queues;

/* Traite les champs d'une ligne. Renvoie NULL si tout va bien, sinon le motif du rejet. */
typedef const char *(*TraiterLigne)(Bibliotheque *b, char **champs, Queues *q);
/* Écrit un fichier complet. Renvoie 1 si toutes les écritures ont réussi. */
typedef int (*EcrireFichier)(const Bibliotheque *b, FILE *f);

/* ---------- Initialisation et libération ---------- */

void initialiserBibliotheque(Bibliotheque *b)
{
    memset(b, 0, sizeof *b);   /* tous les pointeurs à NULL, date simulée vide */
    b->prochainIdAdherent = 1;
    b->prochainIdEmprunt = 1;
    b->prochainIdOperation = 1;
}

void libererBibliotheque(Bibliotheque *b)
{
    libererCatalogue(&b->catalogue);          /* chaque fonction remet son pointeur à NULL */
    libererAdherents(&b->adherents);
    libererEmprunts(&b->empruntsEnCours);
    libererEmprunts(&b->empruntsTermines);
    libererHistorique(b);
    libererListeNoire(&b->listeNoire);
    libererEvaluations(&b->evaluations);
    libererRecompenses(&b->recompenses);
    viderPile(&b->pile);
}

/* ---------- Outils de lecture ---------- */

/* Remplace chaque ';' par '\0' et range le début de chaque champ. Renvoie le nombre de champs. */
static int decouper(char *ligne, char **champs)
{
    int n = 0;
    char *p = ligne;

    champs[n++] = p;
    while ((p = strchr(p, ';')) != NULL) {
        *p++ = '\0';
        if (n == MAX_CHAMPS) return MAX_CHAMPS + 1;   /* trop de champs */
        champs[n++] = p;
    }
    return n;
}

static int texteVersEntier(const char *texte, int *valeur)
{
    char *fin;
    long lu = strtol(texte, &fin, 10);
    if (texte[0] == '\0' || *fin != '\0' || lu < 0 || lu > 1000000000L) return 0;
    *valeur = (int)lu;
    return 1;
}

static int texteVersReel(const char *texte, float *valeur)
{
    char *fin;
    double lu = strtod(texte, &fin);
    if (texte[0] == '\0' || *fin != '\0' || lu < 0 || lu > 1000000.0) return 0;
    *valeur = (float)lu;
    return 1;
}

/* Date d'un fichier ; "00/00/0000" (date vide) n'est acceptée que si videPermise vaut 1. */
static int texteVersDateFichier(const char *texte, Date *d, int videPermise)
{
    if (strcmp(texte, "00/00/0000") == 0) {
        d->jour = d->mois = d->annee = 0;
        return videPermise;
    }
    return texteVersDate(texte, d);
}

/* Lit un fichier ligne par ligne ; une ligne mal formée est sautée avec un avertissement. */
static void chargerFichier(Bibliotheque *b, const char *chemin, int nbChamps,
                           TraiterLigne traiter, Queues *q)
{
    FILE *f = fopen(chemin, "r");
    char ligne[TAILLE_LIGNE];
    char *champs[MAX_CHAMPS];
    const char *motif;
    int numero = 0;

    if (f == NULL) return;   /* fichier absent : on démarre avec des données vides */
    while (fgets(ligne, sizeof ligne, f) != NULL) {
        numero++;
        ligne[strcspn(ligne, "\r\n")] = '\0';
        if (ligne[0] == '\0') continue;

        if (decouper(ligne, champs) != nbChamps) motif = "nombre de champs incorrect";
        else motif = traiter(b, champs, q);
        if (motif != NULL)
            fprintf(stderr, "Avertissement : %s, ligne %d ignorée (%s).\n", chemin, numero, motif);
    }
    fclose(f);
}

/* ---------- Une fonction par type de ligne ---------- */

/* prochainIdAdherent;prochainIdEmprunt;prochainIdOperation */
static const char *ligneCompteurs(Bibliotheque *b, char **c, Queues *q)
{
    int adherent, emprunt, operation;
    (void)q;
    if (!texteVersEntier(c[0], &adherent) || !texteVersEntier(c[1], &emprunt)
        || !texteVersEntier(c[2], &operation) || adherent < 1 || emprunt < 1 || operation < 1)
        return "compteur invalide";
    b->prochainIdAdherent = adherent;
    b->prochainIdEmprunt = emprunt;
    b->prochainIdOperation = operation;
    return NULL;
}

/* isbn;titre;auteur;editeur;annee;categorie;nbEmpruntsTotal */
static const char *ligneOuvrage(Bibliotheque *b, char **c, Queues *q)
{
    Ouvrage *o;
    int annee, total;

    if (strlen(c[0]) != 13 || c[1][0] == '\0') return "ISBN ou titre invalide";
    if (!texteVersEntier(c[4], &annee) || !texteVersEntier(c[6], &total)) return "nombre invalide";
    o = creerOuvrage(c[0], c[1], c[2], c[3], annee, c[5]);
    if (o == NULL) return "mémoire insuffisante";
    o->nbEmpruntsTotal = total;

    if (q->ouvrage == NULL || strcmp(q->ouvrage->isbn, o->isbn) < 0) {
        /* cas normal : fichier trié, ajout en queue en O(1) */
        if (q->ouvrage == NULL) b->catalogue = o;
        else q->ouvrage->suivant = o;
        q->ouvrage = o;
    } else if (insererTrie(&b->catalogue, o) != OK) {   /* ligne déplacée à la main */
        free(o);
        return "ISBN en double";
    }
    return NULL;
}

/* code;isbn;etat;reservePour */
static const char *ligneExemplaire(Bibliotheque *b, char **c, Queues *q)
{
    Ouvrage *o = rechercherParISBN(b->catalogue, c[1]);
    EtatExemplaire etat;
    int reservePour;
    (void)q;

    if (o == NULL) return "ouvrage inconnu";
    if (strlen(c[0]) < 15 || strlen(c[0]) > 19 || strncmp(c[0], c[1], 13) != 0 || c[0][13] != '-')
        return "code d'exemplaire invalide";
    if (rechercherExemplaire(o, c[0]) != NULL) return "code d'exemplaire en double";
    if (!texteVersEtat(c[2], &etat) || !texteVersEntier(c[3], &reservePour)) return "état invalide";
    if (attacherExemplaire(o, c[0], etat, reservePour) == NULL) return "mémoire insuffisante";
    return NULL;
}

/* id;nom;prenom;telephone;email;dateInscription;dateExpiration;statut;nbEmpruntsTotal;amende */
static const char *ligneAdherent(Bibliotheque *b, char **c, Queues *q)
{
    Adherent *a;
    Date inscription, expiration;
    StatutAdherent statut;
    int id, total;
    float amende;

    if (!texteVersEntier(c[0], &id) || id < 1 || c[1][0] == '\0') return "identifiant ou nom invalide";
    if (!texteVersDateFichier(c[5], &inscription, 0) || !texteVersDateFichier(c[6], &expiration, 0))
        return "date invalide";
    if (!texteVersStatut(c[7], &statut)) return "statut invalide";
    if (!texteVersEntier(c[8], &total) || !texteVersReel(c[9], &amende)) return "nombre invalide";

    a = creerAdherent(id, c[1], c[2], c[3], c[4], inscription);
    if (a == NULL) return "mémoire insuffisante";
    a->dateExpiration = expiration;
    a->statut = statut;
    a->nbEmpruntsTotal = total;
    a->amende = amende;

    if (q->adherent == NULL || q->adherent->id < id) {   /* ajout en queue en O(1) */
        if (q->adherent == NULL) b->adherents = a;
        else q->adherent->suivant = a;
        q->adherent = a;
    } else if (insererAdherentTrie(&b->adherents, a) != OK) {
        free(a);
        return "identifiant en double";
    }
    if (id >= b->prochainIdAdherent) b->prochainIdAdherent = id + 1;
    return NULL;
}

static int idEmpruntExiste(const Bibliotheque *b, int id)
{
    const Emprunt *e;
    for (e = b->empruntsEnCours; e != NULL; e = e->suivant) if (e->idEmprunt == id) return 1;
    for (e = b->empruntsTermines; e != NULL; e = e->suivant) if (e->idEmprunt == id) return 1;
    return 0;
}

/* idEmprunt;codeExemplaire;isbn;idAdherent;dateEmprunt;datePrevue;dateEffective;renouvele */
static const char *ligneEmprunt(Bibliotheque *b, char **c, Queues *q)
{
    Emprunt *e, **tete, **queue;
    Adherent *a = NULL;
    Date debut, prevue, effective;
    int id, idAdherent, renouvele, enCours;

    if (!texteVersEntier(c[0], &id) || id < 1 || !texteVersEntier(c[3], &idAdherent)
        || !texteVersEntier(c[7], &renouvele))
        return "nombre invalide";
    if (!texteVersDateFichier(c[4], &debut, 0) || !texteVersDateFichier(c[5], &prevue, 0)
        || !texteVersDateFichier(c[6], &effective, 1))
        return "date invalide";
    if (strlen(c[1]) > 19 || strlen(c[2]) != 13) return "code ou ISBN invalide";
    /* les ids sont croissants : la recherche de doublon n'a lieu que pour une ligne déplacée */
    if (id <= q->maxIdEmprunt && idEmpruntExiste(b, id)) return "identifiant en double";

    enCours = dateVide(effective);   /* date effective 00/00/0000 = emprunt en cours */
    if (enCours) {
        /* un emprunt en cours doit désigner un adhérent et un exemplaire EMPRUNTE existants */
        Exemplaire *exemplaire = rechercherExemplaireParCode(b, c[1], NULL);
        a = rechercherAdherent(b->adherents, idAdherent);
        if (a == NULL) return "adhérent inconnu";
        if (exemplaire == NULL || exemplaire->etat != EMPRUNTE) return "exemplaire inconnu ou non emprunté";
        if (rechercherEmpruntEnCours(b, c[1]) != NULL) return "exemplaire déjà emprunté";
    }

    e = calloc(1, sizeof *e);
    if (e == NULL) return "mémoire insuffisante";
    e->idEmprunt = id;
    e->idAdherent = idAdherent;
    e->renouvele = renouvele != 0;
    copierChaine(e->codeExemplaire, c[1], sizeof e->codeExemplaire);
    copierChaine(e->isbn, c[2], sizeof e->isbn);
    e->dateEmprunt = debut;
    e->dateRetourPrevue = prevue;
    e->dateRetourEffective = effective;

    /* ajout en queue de la bonne liste, avec son pointeur de fin */
    tete = enCours ? &b->empruntsEnCours : &b->empruntsTermines;
    queue = enCours ? &q->enCours : &q->termine;
    if (*queue == NULL) *tete = e;
    else (*queue)->suivant = e;
    *queue = e;

    if (a != NULL) a->nbEmpruntsEnCours++;   /* compteur recalculé, jamais stocké */
    if (id > q->maxIdEmprunt) q->maxIdEmprunt = id;
    if (id >= b->prochainIdEmprunt) b->prochainIdEmprunt = id + 1;
    return NULL;
}

/* isbn;idAdherent;dateReservation;dateLimiteRetrait */
static const char *ligneReservation(Bibliotheque *b, char **c, Queues *q)
{
    Ouvrage *o = rechercherParISBN(b->catalogue, c[0]);
    Date reservation, limite;
    int idAdherent;
    (void)q;

    if (o == NULL) return "ouvrage inconnu";
    if (!texteVersEntier(c[1], &idAdherent) || rechercherAdherent(b->adherents, idAdherent) == NULL)
        return "adhérent inconnu";
    if (!texteVersDateFichier(c[2], &reservation, 0) || !texteVersDateFichier(c[3], &limite, 1))
        return "date invalide";
    if (positionDans(&o->reservations, idAdherent) > 0) return "réservation en double";
    /* les lignes sont dans l'ordre de la file : enfiler conserve l'ordre FIFO */
    if (enfiler(&o->reservations, idAdherent, reservation, limite) != OK) return "mémoire insuffisante";
    return NULL;
}

/* id;type;date;idAdherent;reference;details */
static const char *ligneOperation(Bibliotheque *b, char **c, Queues *q)
{
    Operation *op;
    TypeOperation type;
    Date date;
    int id, idAdherent;
    (void)q;

    if (!texteVersEntier(c[0], &id) || !texteVersEntier(c[3], &idAdherent)) return "nombre invalide";
    if (!texteVersOperation(c[1], &type)) return "type d'opération inconnu";
    if (!texteVersDateFichier(c[2], &date, 0)) return "date invalide";

    op = calloc(1, sizeof *op);
    if (op == NULL) return "mémoire insuffisante";
    op->id = id;
    op->idAdherent = idAdherent;
    op->type = type;
    op->date = date;
    copierChaine(op->reference, c[4], sizeof op->reference);
    copierChaine(op->details, c[5], sizeof op->details);
    ajouterOperationEnQueue(b, op);
    if (id >= b->prochainIdOperation) b->prochainIdOperation = id + 1;
    return NULL;
}

/* idAdherent;date;motif */
static const char *ligneListeNoire(Bibliotheque *b, char **c, Queues *q)
{
    EntreeListeNoire *e;
    Date date;
    int id;

    if (!texteVersEntier(c[0], &id) || rechercherAdherent(b->adherents, id) == NULL) return "adhérent inconnu";
    if (!texteVersDateFichier(c[1], &date, 0)) return "date invalide";
    if (rechercherListeNoire(b, id) != NULL) return "adhérent déjà sur la liste noire";

    e = calloc(1, sizeof *e);
    if (e == NULL) return "mémoire insuffisante";
    e->idAdherent = id;
    e->date = date;
    copierChaine(e->motif, c[2], sizeof e->motif);
    if (q->noire == NULL) b->listeNoire = e;   /* ajout en queue en O(1) */
    else q->noire->suivant = e;
    q->noire = e;
    return NULL;
}

/* idAdherent;isbn;note;date */
static const char *ligneEvaluation(Bibliotheque *b, char **c, Queues *q)
{
    Evaluation *e;
    Date date;
    int id, note;

    if (!texteVersEntier(c[0], &id) || id < 1) return "adhérent invalide";
    if (rechercherParISBN(b->catalogue, c[1]) == NULL) return "ouvrage inconnu";
    if (!texteVersEntier(c[2], &note) || note < NOTE_MIN || note > NOTE_MAX) return "note invalide";
    if (!texteVersDateFichier(c[3], &date, 0)) return "date invalide";
    if (rechercherEvaluation(b, id, c[1]) != NULL) return "évaluation en double";

    e = calloc(1, sizeof *e);
    if (e == NULL) return "mémoire insuffisante";
    e->idAdherent = id;
    e->note = note;
    e->date = date;
    copierChaine(e->isbn, c[1], sizeof e->isbn);
    if (q->evaluation == NULL) b->evaluations = e;
    else q->evaluation->suivant = e;
    q->evaluation = e;
    return NULL;
}

/* annee;mois;idAdherent;nbLivres;date;prix */
static const char *ligneRecompense(Bibliotheque *b, char **c, Queues *q)
{
    Recompense *r;
    Date date;
    int annee, mois, id, nbLivres;

    if (!texteVersEntier(c[0], &annee) || !texteVersEntier(c[1], &mois) || mois < 1 || mois > 12
        || !texteVersEntier(c[2], &id) || !texteVersEntier(c[3], &nbLivres))
        return "nombre invalide";
    if (!texteVersDateFichier(c[4], &date, 0)) return "date invalide";
    if (rechercherRecompense(b, mois, annee) != NULL) return "mois déjà récompensé";

    r = calloc(1, sizeof *r);
    if (r == NULL) return "mémoire insuffisante";
    r->annee = annee;
    r->mois = mois;
    r->idAdherent = id;
    r->nbLivres = nbLivres;
    r->date = date;
    copierChaine(r->prix, c[5], sizeof r->prix);
    if (q->recompense == NULL) b->recompenses = r;
    else q->recompense->suivant = r;
    q->recompense = r;
    return NULL;
}

/* Après un fichier abîmé, un exemplaire peut rester EMPRUNTE sans emprunt, ou MIS_DE_COTE
   sans réservation : on le remet alors en circulation. */
static void reparerEtats(Bibliotheque *b)
{
    Ouvrage *o;
    Exemplaire *e;

    for (o = b->catalogue; o != NULL; o = o->suivant) {
        for (e = o->exemplaires; e != NULL; e = e->suivant) {
            int orphelin = (e->etat == EMPRUNTE && rechercherEmpruntEnCours(b, e->code) == NULL)
                || (e->etat == MIS_DE_COTE && trouverReservation(&o->reservations, e->reservePour) == NULL);
            if (orphelin) {
                fprintf(stderr, "Avertissement : exemplaire %s remis en circulation.\n", e->code);
                attribuerExemplaire(b, o, e);
            }
        }
        recalculerDisponibles(o);   /* nbDisponibles n'est jamais stocké */
    }
}

void chargerTout(Bibliotheque *b)
{
    Queues q;

    memset(&q, 0, sizeof q);   /* tous les pointeurs de fin à NULL */

    creerDossier(DOSSIER_DATA);   /* sans effet si le dossier existe déjà */
    chargerFichier(b, FICHIER_COMPTEURS, 3, ligneCompteurs, &q);
    chargerFichier(b, FICHIER_OUVRAGES, 7, ligneOuvrage, &q);
    chargerFichier(b, FICHIER_EXEMPLAIRES, 4, ligneExemplaire, &q);
    chargerFichier(b, FICHIER_ADHERENTS, 10, ligneAdherent, &q);
    chargerFichier(b, FICHIER_EMPRUNTS, 8, ligneEmprunt, &q);
    chargerFichier(b, FICHIER_RESERVATIONS, 4, ligneReservation, &q);
    chargerFichier(b, FICHIER_HISTORIQUE, 6, ligneOperation, &q);
    chargerFichier(b, FICHIER_LISTE_NOIRE, 3, ligneListeNoire, &q);
    chargerFichier(b, FICHIER_EVALUATIONS, 4, ligneEvaluation, &q);
    chargerFichier(b, FICHIER_RECOMPENSES, 6, ligneRecompense, &q);
    reparerEtats(b);
}

/* ---------- Écriture ---------- */

static int ecrireCompteurs(const Bibliotheque *b, FILE *f)
{
    return fprintf(f, "%d;%d;%d\n", b->prochainIdAdherent, b->prochainIdEmprunt,
                   b->prochainIdOperation) >= 0;
}

static int ecrireOuvrages(const Bibliotheque *b, FILE *f)
{
    const Ouvrage *o;
    for (o = b->catalogue; o != NULL; o = o->suivant)
        if (fprintf(f, "%s;%s;%s;%s;%d;%s;%d\n", o->isbn, o->titre, o->auteur, o->editeur,
                    o->annee, o->categorie, o->nbEmpruntsTotal) < 0)
            return 0;
    return 1;
}

static int ecrireExemplaires(const Bibliotheque *b, FILE *f)
{
    const Ouvrage *o;
    const Exemplaire *e;
    for (o = b->catalogue; o != NULL; o = o->suivant)
        for (e = o->exemplaires; e != NULL; e = e->suivant)
            if (fprintf(f, "%s;%s;%s;%d\n", e->code, o->isbn, nomEtat(e->etat), e->reservePour) < 0)
                return 0;
    return 1;
}

static int ecrireAdherents(const Bibliotheque *b, FILE *f)
{
    const Adherent *a;
    char inscription[TAILLE_DATE], expiration[TAILLE_DATE];
    for (a = b->adherents; a != NULL; a = a->suivant)
        if (fprintf(f, "%d;%s;%s;%s;%s;%s;%s;%s;%d;%.3f\n", a->id, a->nom, a->prenom, a->telephone,
                    a->email, dateVersTexte(a->dateInscription, inscription),
                    dateVersTexte(a->dateExpiration, expiration), nomStatut(a->statut),
                    a->nbEmpruntsTotal, a->amende) < 0)
            return 0;
    return 1;
}

static int ecrireListeEmprunts(const Emprunt *e, FILE *f)
{
    char debut[TAILLE_DATE], prevue[TAILLE_DATE], effective[TAILLE_DATE];
    for (; e != NULL; e = e->suivant)
        if (fprintf(f, "%d;%s;%s;%d;%s;%s;%s;%d\n", e->idEmprunt, e->codeExemplaire, e->isbn,
                    e->idAdherent, dateVersTexte(e->dateEmprunt, debut),
                    dateVersTexte(e->dateRetourPrevue, prevue),
                    dateVersTexte(e->dateRetourEffective, effective), e->renouvele) < 0)
            return 0;
    return 1;
}

/* Un seul fichier pour les deux listes : les terminés, puis les emprunts en cours. */
static int ecrireEmprunts(const Bibliotheque *b, FILE *f)
{
    return ecrireListeEmprunts(b->empruntsTermines, f) && ecrireListeEmprunts(b->empruntsEnCours, f);
}

static int ecrireReservations(const Bibliotheque *b, FILE *f)
{
    const Ouvrage *o;
    const Reservation *r;
    char reservation[TAILLE_DATE], limite[TAILLE_DATE];
    for (o = b->catalogue; o != NULL; o = o->suivant)
        for (r = o->reservations.tete; r != NULL; r = r->suivant)   /* de la tête à la queue */
            if (fprintf(f, "%s;%d;%s;%s\n", o->isbn, r->idAdherent,
                        dateVersTexte(r->dateReservation, reservation),
                        dateVersTexte(r->dateLimiteRetrait, limite)) < 0)
                return 0;
    return 1;
}

static int ecrireListeNoireFichier(const Bibliotheque *b, FILE *f)
{
    const EntreeListeNoire *e;
    char date[TAILLE_DATE];
    for (e = b->listeNoire; e != NULL; e = e->suivant)
        if (fprintf(f, "%d;%s;%s\n", e->idAdherent, dateVersTexte(e->date, date), e->motif) < 0) return 0;
    return 1;
}

static int ecrireEvaluations(const Bibliotheque *b, FILE *f)
{
    const Evaluation *e;
    char date[TAILLE_DATE];
    for (e = b->evaluations; e != NULL; e = e->suivant)
        if (fprintf(f, "%d;%s;%d;%s\n", e->idAdherent, e->isbn, e->note, dateVersTexte(e->date, date)) < 0)
            return 0;
    return 1;
}

static int ecrireRecompensesFichier(const Bibliotheque *b, FILE *f)
{
    const Recompense *r;
    char date[TAILLE_DATE];
    for (r = b->recompenses; r != NULL; r = r->suivant)
        if (fprintf(f, "%d;%d;%d;%d;%s;%s\n", r->annee, r->mois, r->idAdherent, r->nbLivres,
                    dateVersTexte(r->date, date), r->prix) < 0)
            return 0;
    return 1;
}

/* Écriture atomique : on écrit dans fichier.tmp, puis on remplace l'original seulement si
   tout a réussi. Une coupure en cours d'écriture ne peut donc pas abîmer les données. */
static CodeErreur ecrireAtomique(const Bibliotheque *b, const char *chemin, EcrireFichier ecrire)
{
    char temporaire[64];
    FILE *f;
    int reussi;

    sprintf(temporaire, "%.50s.tmp", chemin);
    f = fopen(temporaire, "w");
    if (f == NULL) return ERR_FICHIER;
    reussi = ecrire(b, f);
    if (fclose(f) != 0) reussi = 0;
    if (!reussi) {
        remove(temporaire);
        return ERR_FICHIER;
    }
    remove(chemin);   /* nécessaire sous Windows, où rename ne remplace pas un fichier existant */
    return rename(temporaire, chemin) == 0 ? OK : ERR_FICHIER;
}

/* L'historique n'est pas réécrit ici : il est complété ligne par ligne (voir historique.c). */
CodeErreur sauvegarderTout(const Bibliotheque *b)
{
    CodeErreur code = OK;

    creerDossier(DOSSIER_DATA);
    if (ecrireAtomique(b, FICHIER_COMPTEURS, ecrireCompteurs) != OK)       code = ERR_FICHIER;
    if (ecrireAtomique(b, FICHIER_OUVRAGES, ecrireOuvrages) != OK)         code = ERR_FICHIER;
    if (ecrireAtomique(b, FICHIER_EXEMPLAIRES, ecrireExemplaires) != OK)   code = ERR_FICHIER;
    if (ecrireAtomique(b, FICHIER_ADHERENTS, ecrireAdherents) != OK)       code = ERR_FICHIER;
    if (ecrireAtomique(b, FICHIER_EMPRUNTS, ecrireEmprunts) != OK)         code = ERR_FICHIER;
    if (ecrireAtomique(b, FICHIER_RESERVATIONS, ecrireReservations) != OK) code = ERR_FICHIER;
    if (ecrireAtomique(b, FICHIER_LISTE_NOIRE, ecrireListeNoireFichier) != OK) code = ERR_FICHIER;
    if (ecrireAtomique(b, FICHIER_EVALUATIONS, ecrireEvaluations) != OK)   code = ERR_FICHIER;
    if (ecrireAtomique(b, FICHIER_RECOMPENSES, ecrireRecompensesFichier) != OK) code = ERR_FICHIER;
    return code;
}
