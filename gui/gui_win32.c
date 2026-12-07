/*
 * gui_win32.c : interface graphique Windows (API Win32 pure, aucune bibliothèque externe).
 *
 * Ce fichier remplace main.c et menu.c : il réutilise tels quels tous les modules de
 * traitement (catalogue, adherent, emprunt, reservation, penalites, statistiques,
 * annulation, persistance). Il n'y a aucune variable globale : l'état de l'application
 * est une structure Application attachée à la fenêtre principale.
 *
 * Les données sont en UTF-8 ; Windows travaille en UTF-16 : on convertit à l'affichage
 * et à la saisie.
 */
#define UNICODE
#define _UNICODE
#define _WIN32_IE 0x0600
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "adherent.h"
#include "annulation.h"
#include "catalogue.h"
#include "date.h"
#include "emprunt.h"
#include "erreurs.h"
#include "evaluation.h"
#include "fidelite.h"
#include "listenoire.h"
#include "penalites.h"
#include "persistance.h"
#include "recommandation.h"
#include "reservation.h"
#include "saisie.h"
#include "statistiques.h"

#define CLASSE_FENETRE    L"BibliothequeFenetre"
#define CLASSE_FORMULAIRE L"BibliothequeFormulaire"
#define FICHIER_ECRAN     "data/statistiques.tmp"

#define NB_BOUTONS    8
#define ID_ONGLETS    100
#define ID_LISTE      101
#define ID_BOUTON     200      /* 200 à 207 : boutons de l'onglet courant */
#define ID_ANNULER    300
#define ID_DATE       301
#define TAILLE_CHAMP  100      /* taille d'une valeur de formulaire, en octets UTF-8 */
#define MAX_CHAMPS    6

enum { ONGLET_CATALOGUE, ONGLET_ADHERENTS, ONGLET_EMPRUNTS, ONGLET_RESERVATIONS,
       ONGLET_HISTORIQUE, ONGLET_FIDELITE, ONGLET_STATISTIQUES, NB_ONGLETS };

typedef struct {
    Bibliotheque b;
    HWND fenetre, onglets, liste, texte, statut, annuler, date;
    HWND boutons[NB_BOUTONS];
    char recherche[60];        /* filtre du catalogue, vide = tout */
    int retardsSeuls;          /* onglet Emprunts : n'afficher que les retards */
    int recompensesAffichees;  /* onglet Fidélité : 0 = classement des lecteurs, 1 = récompenses */
} Application;

/* ====================== Outils ====================== */

static const wchar_t *versLarge(const char *utf8, wchar_t *buf, int taille)
{
    if (MultiByteToWideChar(CP_UTF8, 0, utf8, -1, buf, taille) == 0) buf[0] = L'\0';
    return buf;
}

static void versUtf8(const wchar_t *large, char *buf, int taille)
{
    if (WideCharToMultiByte(CP_UTF8, 0, large, -1, buf, taille, NULL, NULL) == 0) buf[0] = '\0';
}

static void afficherMessage(Application *app, const char *utf8, UINT icone)
{
    wchar_t texte[1024];
    MessageBox(app->fenetre, versLarge(utf8, texte, 1024), L"Bibliothèque municipale", MB_OK | icone);
}

static int demanderConfirmation(Application *app, const char *utf8)
{
    wchar_t texte[512];
    return MessageBox(app->fenetre, versLarge(utf8, texte, 512), L"Confirmation",
                      MB_YESNO | MB_ICONQUESTION) == IDYES;
}

static void definirStatut(Application *app, const char *message)
{
    char ligne[256], date[TAILLE_DATE];
    wchar_t large[256];

    sprintf(ligne, "Date : %s%s   |   %.200s", dateVersTexte(dateDuJour(&app->b), date),
            dateVide(app->b.dateSimulee) ? "" : " [simulée]", message);
    SetWindowText(app->statut, versLarge(ligne, large, 256));
}

static HWND creerControle(HWND parent, const wchar_t *classe, const wchar_t *texte, DWORD style, int id)
{
    HWND h = CreateWindowEx(0, classe, texte, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, parent,
                            (HMENU)(INT_PTR)id, GetModuleHandle(NULL), NULL);
    SendMessage(h, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return h;
}

/* ====================== Formulaire de saisie ====================== */

typedef struct {
    int nb, termine, valide;
    HWND champs[MAX_CHAMPS];
    char (*valeurs)[TAILLE_CHAMP];
} Formulaire;

static LRESULT CALLBACK procFormulaire(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    Formulaire *f = (Formulaire *)GetWindowLongPtr(h, GWLP_USERDATA);
    wchar_t tampon[TAILLE_CHAMP];
    int i;

    if (f != NULL && msg == WM_COMMAND && LOWORD(w) == IDOK) {
        for (i = 0; i < f->nb; i++) {
            GetWindowText(f->champs[i], tampon, TAILLE_CHAMP);
            versUtf8(tampon, f->valeurs[i], TAILLE_CHAMP);
        }
        f->valide = 1;
        f->termine = 1;
        return 0;
    }
    if (f != NULL && ((msg == WM_COMMAND && LOWORD(w) == IDCANCEL) || msg == WM_CLOSE)) {
        f->termine = 1;
        return 0;
    }
    return DefWindowProc(h, msg, w, l);
}

/* Ouvre une petite fenêtre modale avec nb champs. Les valeurs servent de contenu initial
   et reçoivent la saisie. Renvoie 1 si l'utilisateur a validé. */
static int saisirFormulaire(Application *app, const wchar_t *titre, int nb,
                            const wchar_t *const *libelles, char valeurs[][TAILLE_CHAMP])
{
    Formulaire f;
    HINSTANCE instance = GetModuleHandle(NULL);
    HFONT police = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    RECT r;
    HWND h, c;
    MSG msg;
    wchar_t tampon[TAILLE_CHAMP];
    int i, y = 14 + nb * 32;

    memset(&f, 0, sizeof f);
    f.nb = nb;
    f.valeurs = valeurs;

    GetWindowRect(app->fenetre, &r);
    h = CreateWindowEx(WS_EX_DLGMODALFRAME, CLASSE_FORMULAIRE, titre, WS_POPUP | WS_CAPTION | WS_SYSMENU,
                       r.left + 120, r.top + 120, 470, y + 80, app->fenetre, NULL, instance, NULL);
    if (h == NULL) return 0;
    SetWindowLongPtr(h, GWLP_USERDATA, (LONG_PTR)&f);

    for (i = 0; i < nb; i++) {
        c = CreateWindowEx(0, L"STATIC", libelles[i], WS_CHILD | WS_VISIBLE, 12, 16 + i * 32, 160, 20,
                           h, NULL, instance, NULL);
        SendMessage(c, WM_SETFONT, (WPARAM)police, TRUE);
        f.champs[i] = CreateWindowEx(WS_EX_CLIENTEDGE, L"EDIT", versLarge(valeurs[i], tampon, TAILLE_CHAMP),
                                     WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                     178, 12 + i * 32, 265, 24, h, NULL, instance, NULL);
        SendMessage(f.champs[i], WM_SETFONT, (WPARAM)police, TRUE);
        SendMessage(f.champs[i], EM_LIMITTEXT, 45, 0);   /* 45 caractères tiennent toujours en UTF-8 */
    }
    c = CreateWindowEx(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                       263, y, 85, 28, h, (HMENU)IDOK, instance, NULL);
    SendMessage(c, WM_SETFONT, (WPARAM)police, TRUE);
    c = CreateWindowEx(0, L"BUTTON", L"Annuler", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
                       358, y, 85, 28, h, (HMENU)IDCANCEL, instance, NULL);
    SendMessage(c, WM_SETFONT, (WPARAM)police, TRUE);

    /* boucle modale : la fenêtre principale est désactivée tant que le formulaire est ouvert */
    EnableWindow(app->fenetre, FALSE);
    ShowWindow(h, SW_SHOW);
    SetFocus(f.champs[0]);
    while (!f.termine && GetMessage(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessage(h, &msg)) {   /* gère Tab, Entrée (OK) et Échap (Annuler) */
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }
    EnableWindow(app->fenetre, TRUE);
    DestroyWindow(h);
    SetForegroundWindow(app->fenetre);

    for (i = 0; f.valide && i < nb; i++)
        if (strchr(valeurs[i], ';') != NULL) {   /* ';' est le séparateur des fichiers */
            afficherMessage(app, "Le caractère ';' est interdit.", MB_ICONWARNING);
            return 0;
        }
    return f.valide;
}

/* Formulaire à un seul champ qui demande un numéro d'adhérent. Renvoie 0 si abandon. */
static int demanderAdherent(Application *app, const wchar_t *titre)
{
    const wchar_t *const libelles[] = { L"N° de l'adhérent :" };
    char valeurs[1][TAILLE_CHAMP] = { "" };
    int id;

    if (!saisirFormulaire(app, titre, 1, libelles, valeurs)) return 0;
    id = atoi(valeurs[0]);
    if (id <= 0) afficherMessage(app, "Numéro d'adhérent invalide.", MB_ICONWARNING);
    return id > 0 ? id : 0;
}

/* ====================== Liste ====================== */

static void definirColonnes(HWND liste, int nb, const wchar_t *const *titres, const int *largeurs)
{
    LVCOLUMN colonne;
    int i;

    ListView_DeleteAllItems(liste);
    while (ListView_DeleteColumn(liste, 0)) { }
    for (i = 0; i < nb; i++) {
        memset(&colonne, 0, sizeof colonne);
        colonne.mask = LVCF_TEXT | LVCF_WIDTH;
        colonne.pszText = (wchar_t *)titres[i];
        colonne.cx = largeurs[i];
        ListView_InsertColumn(liste, i, &colonne);
    }
}

/* Écrit une cellule ; la colonne 0 crée la ligne. */
static void ecrireCellule(HWND liste, int ligne, int colonne, const char *utf8)
{
    wchar_t large[256];
    LVITEM item;

    memset(&item, 0, sizeof item);
    item.mask = LVIF_TEXT;
    item.iItem = ligne;
    item.iSubItem = colonne;
    item.pszText = (wchar_t *)versLarge(utf8, large, 256);
    if (colonne == 0) ListView_InsertItem(liste, &item);
    else ListView_SetItem(liste, &item);
}

static void ecrireEntier(HWND liste, int ligne, int colonne, int valeur)
{
    char texte[16];
    sprintf(texte, "%d", valeur);
    ecrireCellule(liste, ligne, colonne, texte);
}

/* Texte d'une colonne de la ligne sélectionnée. Renvoie 0 (avec un message) si rien n'est sélectionné. */
static int lireSelection(Application *app, int colonne, char *buf, int taille)
{
    wchar_t large[256];
    int ligne = ListView_GetNextItem(app->liste, -1, LVNI_SELECTED);

    if (ligne < 0) {
        afficherMessage(app, "Sélectionnez d'abord une ligne dans la liste.", MB_ICONINFORMATION);
        return 0;
    }
    large[0] = L'\0';
    ListView_GetItemText(app->liste, ligne, colonne, large, 256);
    versUtf8(large, buf, taille);
    return 1;
}

/* ====================== Remplissage des onglets ====================== */

static void remplirCatalogue(Application *app)
{
    const wchar_t *const titres[] = { L"ISBN", L"Titre", L"Auteur", L"Catégorie", L"Année", L"Disponibles", L"File" };
    const int largeurs[] = { 110, 300, 170, 100, 55, 80, 45 };
    const Ouvrage *o;
    char texte[32];
    int ligne = 0;

    definirColonnes(app->liste, 7, titres, largeurs);
    for (o = app->b.catalogue; o != NULL; o = o->suivant) {
        if (app->recherche[0] != '\0' && !ouvrageCorrespond(o, app->recherche)) continue;
        ecrireCellule(app->liste, ligne, 0, o->isbn);
        ecrireCellule(app->liste, ligne, 1, o->titre);
        ecrireCellule(app->liste, ligne, 2, o->auteur);
        ecrireCellule(app->liste, ligne, 3, o->categorie);
        ecrireEntier(app->liste, ligne, 4, o->annee);
        sprintf(texte, "%d / %d", o->nbDisponibles, o->nbExemplaires);
        ecrireCellule(app->liste, ligne, 5, texte);
        ecrireEntier(app->liste, ligne, 6, o->reservations.taille);
        ligne++;
    }
}

static void remplirAdherents(Application *app)
{
    const wchar_t *const titres[] = { L"N°", L"Nom", L"Prénom", L"Téléphone", L"Email", L"Statut",
                                      L"Expire le", L"Emprunts", L"Amende (DT)", L"Liste noire" };
    const int largeurs[] = { 40, 110, 100, 75, 180, 75, 80, 60, 80, 200 };
    const Adherent *a;
    char texte[32];
    int ligne = 0;

    definirColonnes(app->liste, 10, titres, largeurs);
    for (a = app->b.adherents; a != NULL; a = a->suivant, ligne++) {
        const EntreeListeNoire *noire = rechercherListeNoire(&app->b, a->id);
        ecrireEntier(app->liste, ligne, 0, a->id);
        ecrireCellule(app->liste, ligne, 1, a->nom);
        ecrireCellule(app->liste, ligne, 2, a->prenom);
        ecrireCellule(app->liste, ligne, 3, a->telephone);
        ecrireCellule(app->liste, ligne, 4, a->email);
        ecrireCellule(app->liste, ligne, 5, nomStatut(a->statut));
        ecrireCellule(app->liste, ligne, 6, dateVersTexte(a->dateExpiration, texte));
        ecrireEntier(app->liste, ligne, 7, a->nbEmpruntsEnCours);
        sprintf(texte, "%.3f", a->amende);
        ecrireCellule(app->liste, ligne, 8, texte);
        if (noire != NULL) ecrireCellule(app->liste, ligne, 9, noire->motif);
    }
}

static void remplirEmprunts(Application *app)
{
    const wchar_t *const titres[] = { L"Exemplaire", L"Titre", L"N° adh.", L"Adhérent", L"Emprunté le",
                                      L"Retour prévu", L"Retard (jours)", L"Renouvelé" };
    const int largeurs[] = { 130, 250, 55, 150, 85, 85, 90, 70 };
    Date jour = dateDuJour(&app->b);
    const Emprunt *e;
    char texte[100];
    int ligne = 0;

    definirColonnes(app->liste, 8, titres, largeurs);
    for (e = app->b.empruntsEnCours; e != NULL; e = e->suivant) {
        const Ouvrage *o = rechercherParISBN(app->b.catalogue, e->isbn);
        const Adherent *a = rechercherAdherent(app->b.adherents, e->idAdherent);
        int retard = joursDeRetard(e, jour);

        if (app->retardsSeuls && retard == 0) continue;
        ecrireCellule(app->liste, ligne, 0, e->codeExemplaire);
        ecrireCellule(app->liste, ligne, 1, o != NULL ? o->titre : "?");
        ecrireEntier(app->liste, ligne, 2, e->idAdherent);
        sprintf(texte, "%s %s", a != NULL ? a->nom : "?", a != NULL ? a->prenom : "");
        ecrireCellule(app->liste, ligne, 3, texte);
        ecrireCellule(app->liste, ligne, 4, dateVersTexte(e->dateEmprunt, texte));
        ecrireCellule(app->liste, ligne, 5, dateVersTexte(e->dateRetourPrevue, texte));
        if (retard > 0) ecrireEntier(app->liste, ligne, 6, retard);
        ecrireCellule(app->liste, ligne, 7, e->renouvele ? "oui" : "");
        ligne++;
    }
}

static void remplirReservations(Application *app)
{
    const wchar_t *const titres[] = { L"ISBN", L"Titre", L"Position", L"N° adh.", L"Adhérent",
                                      L"Réservé le", L"À retirer avant le" };
    const int largeurs[] = { 110, 280, 60, 55, 160, 85, 120 };
    Ouvrage *o;
    const Reservation *r;
    char texte[100];
    int ligne = 0, position;

    definirColonnes(app->liste, 7, titres, largeurs);
    for (o = app->b.catalogue; o != NULL; o = o->suivant)
        for (r = o->reservations.tete, position = 1; r != NULL; r = r->suivant, position++, ligne++) {
            const Adherent *a = rechercherAdherent(app->b.adherents, r->idAdherent);
            ecrireCellule(app->liste, ligne, 0, o->isbn);
            ecrireCellule(app->liste, ligne, 1, o->titre);
            ecrireEntier(app->liste, ligne, 2, position);
            ecrireEntier(app->liste, ligne, 3, r->idAdherent);
            sprintf(texte, "%s %s", a != NULL ? a->nom : "?", a != NULL ? a->prenom : "");
            ecrireCellule(app->liste, ligne, 4, texte);
            ecrireCellule(app->liste, ligne, 5, dateVersTexte(r->dateReservation, texte));
            if (!dateVide(r->dateLimiteRetrait))
                ecrireCellule(app->liste, ligne, 6, dateVersTexte(r->dateLimiteRetrait, texte));
        }
}

static void remplirHistorique(Application *app)
{
    const wchar_t *const titres[] = { L"N°", L"Date", L"Opération", L"N° adh.", L"Référence", L"Détails" };
    const int largeurs[] = { 45, 80, 130, 55, 130, 400 };
    const Operation *op;
    char date[TAILLE_DATE];
    int ligne = 0;

    definirColonnes(app->liste, 6, titres, largeurs);
    for (op = app->b.historiqueTete; op != NULL; op = op->suivant, ligne++) {
        ecrireEntier(app->liste, ligne, 0, op->id);
        ecrireCellule(app->liste, ligne, 1, dateVersTexte(op->date, date));
        ecrireCellule(app->liste, ligne, 2, nomOperation(op->type));
        if (op->idAdherent != 0) ecrireEntier(app->liste, ligne, 3, op->idAdherent);
        ecrireCellule(app->liste, ligne, 4, op->reference);
        ecrireCellule(app->liste, ligne, 5, op->details);
    }
    if (ligne > 0) ListView_EnsureVisible(app->liste, ligne - 1, FALSE);   /* les plus récentes en bas */
}

static int compterPrix(const Bibliotheque *b, int idAdherent)
{
    const Recompense *r;
    int n = 0;
    for (r = b->recompenses; r != NULL; r = r->suivant)
        if (r->idAdherent == idAdherent) n++;
    return n;
}

/* Onglet Fidélité, vue 1 : classement des lecteurs par nombre de livres lus. */
static void remplirClassement(Application *app)
{
    const wchar_t *const titres[] = { L"Rang", L"N°", L"Nom", L"Prénom", L"Livres lus", L"Ce mois-ci", L"Prix reçus" };
    const int largeurs[] = { 50, 50, 160, 140, 80, 80, 80 };
    Date jour = dateDuJour(&app->b);
    ElementTop *top = topAdherents(&app->b), *e;
    int ligne = 0;

    definirColonnes(app->liste, 7, titres, largeurs);
    for (e = top; e != NULL; e = e->suivant, ligne++) {
        ecrireEntier(app->liste, ligne, 0, ligne + 1);
        ecrireEntier(app->liste, ligne, 1, e->adherent->id);
        ecrireCellule(app->liste, ligne, 2, e->adherent->nom);
        ecrireCellule(app->liste, ligne, 3, e->adherent->prenom);
        ecrireEntier(app->liste, ligne, 4, e->valeur);
        ecrireEntier(app->liste, ligne, 5, livresLusDuMois(&app->b, e->adherent->id, jour.mois, jour.annee));
        ecrireEntier(app->liste, ligne, 6, compterPrix(&app->b, e->adherent->id));
    }
    libererTop(&top);
}

/* Onglet Fidélité, vue 2 : historique des récompenses. */
static void remplirRecompenses(Application *app)
{
    const wchar_t *const titres[] = { L"Mois", L"N° adh.", L"Gagnant", L"Livres lus", L"Prix", L"Attribué le" };
    const int largeurs[] = { 70, 55, 180, 80, 380, 90 };
    const Recompense *r;
    char texte[100];
    int ligne = 0;

    definirColonnes(app->liste, 6, titres, largeurs);
    for (r = app->b.recompenses; r != NULL; r = r->suivant, ligne++) {
        const Adherent *a = rechercherAdherent(app->b.adherents, r->idAdherent);
        sprintf(texte, "%02d/%04d", r->mois % 100, r->annee % 10000);
        ecrireCellule(app->liste, ligne, 0, texte);
        ecrireEntier(app->liste, ligne, 1, r->idAdherent);
        sprintf(texte, "%s %s", a != NULL ? a->nom : "(adhérent supprimé)", a != NULL ? a->prenom : "");
        ecrireCellule(app->liste, ligne, 2, texte);
        ecrireEntier(app->liste, ligne, 3, r->nbLivres);
        ecrireCellule(app->liste, ligne, 4, r->prix);
        ecrireCellule(app->liste, ligne, 5, dateVersTexte(r->date, texte));
    }
}

/* Le module statistiques écrit dans un flux : on passe par un fichier temporaire, relu
   ensuite pour remplir la zone de texte. */
static void remplirStatistiques(Application *app)
{
    FILE *f = fopen(FICHIER_ECRAN, "w");
    char *utf8;
    wchar_t *large;
    long taille;
    size_t lus;

    SetWindowText(app->texte, L"");
    if (f == NULL) return;
    ecrireTableauDeBord(&app->b, f);
    ecrireTops(&app->b, f);
    ecrireRecompenses(&app->b, f);
    ecrireListeNoire(&app->b, f);
    fclose(f);

    /* écrit en mode texte puis relu en binaire : les fins de ligne sont déjà \r\n */
    f = fopen(FICHIER_ECRAN, "rb");
    if (f == NULL) return;
    fseek(f, 0, SEEK_END);
    taille = ftell(f);
    rewind(f);
    utf8 = taille >= 0 ? malloc((size_t)taille + 1) : NULL;
    large = taille >= 0 ? malloc(((size_t)taille + 1) * sizeof *large) : NULL;
    if (utf8 != NULL && large != NULL) {
        lus = fread(utf8, 1, (size_t)taille, f);
        utf8[lus] = '\0';
        SetWindowText(app->texte, versLarge(utf8, large, (int)taille + 1));
    }
    free(utf8);
    free(large);
    fclose(f);
    remove(FICHIER_ECRAN);
}

/* Redessine l'onglet courant : contenu, puis libellés des boutons. */
static void rafraichir(Application *app)
{
    static const wchar_t *const LIBELLES[NB_ONGLETS][NB_BOUTONS] = {
        { L"Ajouter", L"Modifier", L"Supprimer", L"+ Exemplaire", L"Détails", L"Emprunter", L"Réserver", L"Rechercher" },
        { L"Inscrire", L"Modifier", L"Supprimer", L"Renouveler abonnement", L"Payer l'amende", L"Liste noire +/-",
          L"Recommandations", NULL },
        { L"Retourner", L"Renouveler", L"Retards / Tous", NULL, NULL, NULL, NULL, NULL },
        { L"Annuler la réservation", NULL, NULL, NULL, NULL, NULL, NULL, NULL },
        { NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL },
        { L"Classement / Récompenses", L"Meilleur lecteur du mois", L"Attribuer un prix", L"Offrir un livre",
          NULL, NULL, NULL, NULL },
        { L"Exporter le rapport", NULL, NULL, NULL, NULL, NULL, NULL, NULL }
    };
    int onglet = TabCtrl_GetCurSel(app->onglets), i;

    ShowWindow(app->liste, onglet == ONGLET_STATISTIQUES ? SW_HIDE : SW_SHOW);
    ShowWindow(app->texte, onglet == ONGLET_STATISTIQUES ? SW_SHOW : SW_HIDE);
    switch (onglet) {
    case ONGLET_CATALOGUE:    remplirCatalogue(app); break;
    case ONGLET_ADHERENTS:    remplirAdherents(app); break;
    case ONGLET_EMPRUNTS:     remplirEmprunts(app); break;
    case ONGLET_RESERVATIONS: remplirReservations(app); break;
    case ONGLET_HISTORIQUE:   remplirHistorique(app); break;
    case ONGLET_FIDELITE:
        if (app->recompensesAffichees) remplirRecompenses(app);
        else remplirClassement(app);
        break;
    default:                  remplirStatistiques(app); break;
    }
    for (i = 0; i < NB_BOUTONS; i++) {
        const wchar_t *libelle = LIBELLES[onglet][i];
        if (libelle != NULL) SetWindowText(app->boutons[i], libelle);
        ShowWindow(app->boutons[i], libelle != NULL ? SW_SHOW : SW_HIDE);
    }
}

/* Fin de toute action : sauvegarde et rafraîchissement si elle a réussi, sinon message d'erreur. */
static void conclure(Application *app, CodeErreur code, const char *information)
{
    if (code == OK && sauvegarderTout(&app->b) != OK) code = ERR_FICHIER;
    if (code != OK) {
        afficherMessage(app, messageErreur(code), MB_ICONWARNING);
        return;
    }
    rafraichir(app);
    definirStatut(app, information != NULL ? information : messageErreur(OK));
}

/* ====================== Actions : catalogue ====================== */

static void actionOuvrage(Application *app, int modification)
{
    const wchar_t *const libelles[] = { L"ISBN (13 chiffres) :", L"Titre :", L"Auteur :", L"Éditeur :",
                                        L"Année :", L"Catégorie :" };
    char v[6][TAILLE_CHAMP] = { "", "", "", "", "", "" };
    char isbn[14];
    const Ouvrage *o;
    int annee;

    if (modification) {
        if (!lireSelection(app, 0, isbn, sizeof isbn)) return;
        o = rechercherParISBN(app->b.catalogue, isbn);
        if (o == NULL) return;
        copierChaine(v[0], o->isbn, TAILLE_CHAMP);
        copierChaine(v[1], o->titre, TAILLE_CHAMP);
        copierChaine(v[2], o->auteur, TAILLE_CHAMP);
        copierChaine(v[3], o->editeur, TAILLE_CHAMP);
        sprintf(v[4], "%d", o->annee);
        copierChaine(v[5], o->categorie, TAILLE_CHAMP);
    }
    if (!saisirFormulaire(app, modification ? L"Modifier l'ouvrage" : L"Nouvel ouvrage", 6, libelles, v)) return;

    annee = atoi(v[4]);
    if (!isbnValide(v[0]) || v[1][0] == '\0' || v[2][0] == '\0' || v[3][0] == '\0' || v[5][0] == '\0'
        || annee < 1000 || annee > 2999) {
        afficherMessage(app, "Tous les champs sont obligatoires : ISBN de 13 chiffres et année entre 1000 et 2999.",
                        MB_ICONWARNING);
        return;
    }
    if (modification && strcmp(v[0], isbn) != 0) {
        afficherMessage(app, "L'ISBN d'un ouvrage ne peut pas être modifié.", MB_ICONWARNING);
        return;
    }
    if (modification) conclure(app, modifierOuvrage(&app->b, isbn, v[1], v[2], v[3], annee, v[5]), "Ouvrage modifié.");
    else conclure(app, ajouterOuvrage(&app->b, v[0], v[1], v[2], v[3], annee, v[5]), "Ouvrage ajouté.");
}

static void actionSupprimerOuvrage(Application *app)
{
    char isbn[14], question[200];

    if (!lireSelection(app, 0, isbn, sizeof isbn)) return;
    sprintf(question, "Supprimer l'ouvrage %s et tous ses exemplaires ?", isbn);
    if (demanderConfirmation(app, question)) conclure(app, supprimerOuvrage(&app->b, isbn), "Ouvrage supprimé.");
}

static void actionAjouterExemplaire(Application *app)
{
    char isbn[14], code[20] = "", information[64];
    CodeErreur c;

    if (!lireSelection(app, 0, isbn, sizeof isbn)) return;
    c = ajouterExemplaire(&app->b, isbn, code);
    sprintf(information, "Exemplaire créé : %s", code);
    conclure(app, c, information);
}

static void actionDetailsOuvrage(Application *app)
{
    char isbn[14], texte[1024], date[TAILLE_DATE];
    const Ouvrage *o;
    const Exemplaire *e;
    float moyenne;
    int nbNotes;
    size_t n;

    if (!lireSelection(app, 0, isbn, sizeof isbn)) return;
    o = rechercherParISBN(app->b.catalogue, isbn);
    if (o == NULL) return;

    n = (size_t)sprintf(texte, "%s\n%s, %s, %d\n\nDisponibles : %d sur %d\n", o->titre, o->auteur,
                        o->editeur, o->annee, o->nbDisponibles, o->nbExemplaires);
    for (e = o->exemplaires; e != NULL && n < sizeof texte - 200; e = e->suivant) {
        n += (size_t)sprintf(texte + n, "   %s : %s", e->code, nomEtat(e->etat));
        if (e->etat == MIS_DE_COTE) n += (size_t)sprintf(texte + n, " (adhérent N° %d)", e->reservePour);
        n += (size_t)sprintf(texte + n, "\n");
    }
    n += (size_t)sprintf(texte + n, "\nRéservations en attente : %d\n", o->reservations.taille);
    moyenne = moyenneNotes(&app->b, isbn, &nbNotes);
    if (nbNotes > 0) n += (size_t)sprintf(texte + n, "Note moyenne : %.2f / %d (%d évaluation(s))\n", moyenne, NOTE_MAX, nbNotes);
    if (o->nbDisponibles == 0 && !dateVide(prochainRetourPrevu(&app->b, isbn)))
        sprintf(texte + n, "Prochain retour prévu le %s", dateVersTexte(prochainRetourPrevu(&app->b, isbn), date));
    afficherMessage(app, texte, MB_ICONINFORMATION);
}

static void actionReserver(Application *app, const char *isbn, int idAdherent)
{
    char information[64];
    int position = 0;
    CodeErreur c = reserver(&app->b, idAdherent, isbn, &position);

    sprintf(information, "Réservation enregistrée : position %d dans la file.", position);
    conclure(app, c, information);
}

static void actionEmprunter(Application *app, int reservationDirecte)
{
    char isbn[14], code[20] = "", information[64];
    int id;
    CodeErreur c;

    if (!lireSelection(app, 0, isbn, sizeof isbn)) return;
    id = demanderAdherent(app, reservationDirecte ? L"Réserver l'ouvrage" : L"Emprunter l'ouvrage");
    if (id == 0) return;
    if (reservationDirecte) {
        actionReserver(app, isbn, id);
        return;
    }
    c = emprunter(&app->b, id, isbn, code);
    if (c == ERR_AUCUN_DISPONIBLE) {
        if (demanderConfirmation(app, "Aucun exemplaire disponible.\nRéserver cet ouvrage pour l'adhérent ?"))
            actionReserver(app, isbn, id);
        return;
    }
    sprintf(information, "Exemplaire prêté : %s, pour %d jours.", code, DUREE_PRET_JOURS);
    conclure(app, c, information);
}

static void actionRechercher(Application *app)
{
    const wchar_t *const libelles[] = { L"Titre, auteur ou catégorie :" };
    char v[1][TAILLE_CHAMP];

    copierChaine(v[0], app->recherche, TAILLE_CHAMP);
    if (!saisirFormulaire(app, L"Rechercher (vide = tout afficher)", 1, libelles, v)) return;
    copierChaine(app->recherche, v[0], sizeof app->recherche);
    rafraichir(app);
    definirStatut(app, app->recherche[0] != '\0' ? "Catalogue filtré." : "Catalogue complet.");
}

/* ====================== Actions : adhérents ====================== */

static void actionAdherent(Application *app, int modification)
{
    const wchar_t *const libelles[] = { L"Nom :", L"Prénom :", L"Téléphone (8 chiffres) :", L"Email :" };
    char v[4][TAILLE_CHAMP] = { "", "", "", "" };
    char texte[16], information[64];
    const Adherent *a;
    int id = 0;
    CodeErreur c;

    if (modification) {
        if (!lireSelection(app, 0, texte, sizeof texte)) return;
        id = atoi(texte);
        a = rechercherAdherent(app->b.adherents, id);
        if (a == NULL) return;
        copierChaine(v[0], a->nom, TAILLE_CHAMP);
        copierChaine(v[1], a->prenom, TAILLE_CHAMP);
        copierChaine(v[2], a->telephone, TAILLE_CHAMP);
        copierChaine(v[3], a->email, TAILLE_CHAMP);
    }
    if (!saisirFormulaire(app, modification ? L"Modifier l'adhérent" : L"Nouvel adhérent", 4, libelles, v)) return;

    if (v[0][0] == '\0' || v[1][0] == '\0' || !telephoneValide(v[2]) || !emailValide(v[3])) {
        afficherMessage(app, "Nom et prénom obligatoires, téléphone de 8 chiffres, email de la forme nom@domaine.tn.",
                        MB_ICONWARNING);
        return;
    }
    if (modification) {
        conclure(app, modifierAdherent(&app->b, id, v[0], v[1], v[2], v[3]), "Adhérent modifié.");
    } else {
        c = inscrireAdherent(&app->b, v[0], v[1], v[2], v[3], &id);
        sprintf(information, "Adhérent inscrit sous le N° %d.", id);
        conclure(app, c, information);
    }
}

static void actionSupprimerAdherent(Application *app)
{
    char texte[16], question[200];

    if (!lireSelection(app, 0, texte, sizeof texte)) return;
    sprintf(question, "Supprimer l'adhérent N° %d ?\nSes réservations seront annulées.", atoi(texte));
    if (demanderConfirmation(app, question))
        conclure(app, supprimerAdherent(&app->b, atoi(texte)), "Adhérent supprimé.");
}

static void actionPayer(Application *app)
{
    const wchar_t *const libelles[] = { L"Montant payé (DT) :" };
    char v[1][TAILLE_CHAMP], texte[16], information[100], *fin;
    const Adherent *a;
    double montant;
    CodeErreur c;

    if (!lireSelection(app, 0, texte, sizeof texte)) return;
    a = rechercherAdherent(app->b.adherents, atoi(texte));
    if (a == NULL) return;
    if (a->amende <= 0) {
        afficherMessage(app, "Cet adhérent n'a aucune amende à payer.", MB_ICONINFORMATION);
        return;
    }
    sprintf(v[0], "%.3f", a->amende);   /* le montant total est proposé ; un paiement partiel est accepté */
    if (!saisirFormulaire(app, L"Payer l'amende", 1, libelles, v)) return;

    montant = strtod(v[0], &fin);
    if (v[0][0] == '\0' || *fin != '\0' || montant <= 0 || montant > a->amende + 0.0005) {
        afficherMessage(app, "Montant invalide : il doit être positif et ne pas dépasser l'amende (ex. 1.200).",
                        MB_ICONWARNING);
        return;
    }
    c = payerAmende(&app->b, a->id, (float)montant);
    sprintf(information, "Paiement enregistré. Reste à payer : %.3f DT, statut %s.", a->amende, nomStatut(a->statut));
    conclure(app, c, information);
}

/* Ajoute l'adhérent sélectionné à la liste noire (avec un motif), ou l'en retire s'il y est déjà. */
static void actionListeNoire(Application *app)
{
    const wchar_t *const libelles[] = { L"Motif du blocage :" };
    char v[1][TAILLE_CHAMP] = { "" };
    char texte[16];
    int id;

    if (!lireSelection(app, 0, texte, sizeof texte)) return;
    id = atoi(texte);
    if (rechercherListeNoire(&app->b, id) != NULL) {
        if (demanderConfirmation(app, "Retirer cet adhérent de la liste noire ?"))
            conclure(app, retirerListeNoire(&app->b, id), "Adhérent retiré de la liste noire.");
        return;
    }
    if (!saisirFormulaire(app, L"Ajouter à la liste noire", 1, libelles, v)) return;
    if (v[0][0] == '\0') {
        afficherMessage(app, "Le motif est obligatoire.", MB_ICONWARNING);
        return;
    }
    conclure(app, ajouterListeNoire(&app->b, id, v[0]), "Adhérent ajouté à la liste noire.");
}

static void actionRecommandations(Application *app)
{
    char texte[2048], numero[16];
    const char *categorie;
    ElementTop *liste, *e;
    float moyenne;
    size_t n;
    int id, rang, nbNotes;

    if (!lireSelection(app, 0, numero, sizeof numero)) return;
    id = atoi(numero);
    categorie = categoriePreferee(&app->b, id, &moyenne);
    if (categorie != NULL)
        n = (size_t)sprintf(texte, "Catégorie préférée : %s (moyenne de ses notes : %.2f)\n\n", categorie, moyenne);
    else
        n = (size_t)sprintf(texte, "Aucune évaluation : recommandations basées sur les notes des autres lecteurs.\n\n");

    liste = recommander(&app->b, id);
    for (e = liste, rang = 1; e != NULL; e = e->suivant, rang++) {
        moyenne = moyenneNotes(&app->b, e->ouvrage->isbn, &nbNotes);
        n += (size_t)sprintf(texte + n, "%d. %s (%s)\n    %s, score %.2f, ", rang, e->ouvrage->titre,
                             e->ouvrage->auteur, e->ouvrage->categorie, (float)e->valeur / 100);
        if (nbNotes > 0) n += (size_t)sprintf(texte + n, "note moyenne %.2f\n", moyenne);
        else n += (size_t)sprintf(texte + n, "pas encore noté\n");
    }
    if (liste == NULL) sprintf(texte + n, "Aucun livre à recommander.");
    libererTop(&liste);
    afficherMessage(app, texte, MB_ICONINFORMATION);
}

/* ====================== Actions : fidélité et récompenses ====================== */

/* Demande un mois et une année ; le mois précédent est proposé. Renvoie 0 si abandon.
   avecChamp ajoute un troisième champ (prix ou ISBN du livre offert), rendu dans « valeur ». */
static int demanderMois(Application *app, const wchar_t *titre, const wchar_t *champ, int *mois, int *annee,
                        char *valeur)
{
    const wchar_t *libelles[3] = { L"Mois (1 à 12) :", L"Année :", NULL };
    char v[3][TAILLE_CHAMP] = { "", "", "" };
    Date jour = dateDuJour(&app->b);

    libelles[2] = champ;
    sprintf(v[0], "%d", jour.mois == 1 ? 12 : jour.mois - 1);
    sprintf(v[1], "%d", jour.mois == 1 ? jour.annee - 1 : jour.annee);
    if (valeur != NULL) copierChaine(v[2], valeur, TAILLE_CHAMP);   /* valeur proposée */
    if (!saisirFormulaire(app, titre, champ != NULL ? 3 : 2, libelles, v)) return 0;

    *mois = atoi(v[0]);
    *annee = atoi(v[1]);
    if (*mois < 1 || *mois > 12 || *annee < 2000 || (champ != NULL && v[2][0] == '\0')) {
        afficherMessage(app, "Saisie incomplète : mois de 1 à 12, année, et le dernier champ rempli.", MB_ICONWARNING);
        return 0;
    }
    if (valeur != NULL) copierChaine(valeur, v[2], TAILLE_CHAMP);
    return 1;
}

static void actionMeilleurLecteur(Application *app)
{
    char texte[400];
    const Adherent *a;
    const Recompense *r;
    size_t n;
    int mois, annee, nbLivres = 0;

    if (!demanderMois(app, L"Meilleur lecteur du mois", NULL, &mois, &annee, NULL)) return;
    a = meilleurLecteur(&app->b, mois, annee, &nbLivres);
    if (a == NULL) n = (size_t)sprintf(texte, "Aucun livre emprunté en %02d/%d.", mois, annee % 10000);
    else n = (size_t)sprintf(texte, "Meilleur lecteur de %02d/%d :\n\nN° %d  %s %s\n%d livre(s) lu(s) ce mois-là.",
                             mois, annee % 10000, a->id, a->nom, a->prenom, nbLivres);
    r = rechercherRecompense(&app->b, mois, annee);
    if (r != NULL) sprintf(texte + n, "\n\nPrix déjà attribué : %s", r->prix);
    else if (a != NULL) sprintf(texte + n, "\n\nAucun prix attribué pour ce mois.");
    afficherMessage(app, texte, MB_ICONINFORMATION);
}

/* Fin commune aux deux façons de récompenser : message adapté au refus, ou succès. */
static void conclureRecompense(Application *app, CodeErreur c, const char *information)
{
    if (c == ERR_OPERATION_IMPOSSIBLE) afficherMessage(app, "Ce mois n'est pas encore terminé.", MB_ICONWARNING);
    else if (c == ERR_DOUBLON) afficherMessage(app, "Le prix de ce mois a déjà été attribué.", MB_ICONWARNING);
    else if (c == ERR_INTROUVABLE) afficherMessage(app, "Aucun lecteur ce mois-là, ou livre inconnu.", MB_ICONWARNING);
    else {
        if (c == OK) app->recompensesAffichees = 1;   /* montrer la nouvelle récompense */
        conclure(app, c, information);
    }
}

/* Prix libre : un texte décrit ce qui est offert. */
static void actionAttribuerPrix(Application *app)
{
    char prix[TAILLE_CHAMP] = "", information[100];
    int mois, annee, idGagnant = 0;
    CodeErreur c;

    if (!demanderMois(app, L"Attribuer un prix au meilleur lecteur", L"Prix offert :", &mois, &annee, prix)) return;
    c = attribuerPrix(&app->b, mois, annee, prix, &idGagnant);
    sprintf(information, "Prix attribué à l'adhérent N° %d.", idGagnant);
    conclureRecompense(app, c, information);
}

/* Livre offert : un exemplaire disponible sort du fonds et appartient désormais au gagnant. */
static void actionOffrirLivre(Application *app)
{
    char isbn[TAILLE_CHAMP] = "", code[20] = "", information[120];
    int mois, annee, idGagnant = 0;
    CodeErreur c;

    if (!demanderMois(app, L"Offrir un livre au meilleur lecteur", L"ISBN du livre offert :", &mois, &annee, isbn))
        return;
    if (!isbnValide(isbn)) {
        afficherMessage(app, "Un ISBN contient exactement 13 chiffres (il se lit dans l'onglet Catalogue).", MB_ICONWARNING);
        return;
    }
    c = offrirLivre(&app->b, mois, annee, isbn, &idGagnant, code);
    sprintf(information, "Exemplaire %s offert à l'adhérent N° %d : il sort du fonds.", code, idGagnant);
    conclureRecompense(app, c, information);
}

/* ====================== Actions : emprunts et réservations ====================== */

static void actionRetourner(Application *app)
{
    const wchar_t *const libelles[] = { L"Note de 1 à 5 étoiles :" };
    char v[1][TAILLE_CHAMP] = { "" };
    char code[20], isbn[14] = "", texte[300];
    const Emprunt *emprunt;
    float amende = 0;
    int idAdherent = 0, idAPrevenir = 0;
    size_t n;
    CodeErreur c;

    if (!lireSelection(app, 0, code, sizeof code)) return;
    emprunt = rechercherEmpruntEnCours(&app->b, code);
    if (emprunt != NULL) {   /* à noter avant le retour : qui rend quoi */
        idAdherent = emprunt->idAdherent;
        copierChaine(isbn, emprunt->isbn, sizeof isbn);
    }
    c = retourner(&app->b, code, &amende, &idAPrevenir);
    if (c != OK) {
        conclure(app, c, NULL);
        return;
    }
    /* évaluation du livre par l'adhérent qui le rend (champ vide = pas de note) */
    if (saisirFormulaire(app, L"Évaluation du livre rendu", 1, libelles, v) && v[0][0] != '\0'
        && evaluerLivre(&app->b, idAdherent, isbn, atoi(v[0])) != OK)
        afficherMessage(app, "Note non enregistrée : elle doit être comprise entre 1 et 5.", MB_ICONWARNING);
    conclure(app, OK, "Retour enregistré.");
    if (amende <= 0 && idAPrevenir == 0) return;

    n = (size_t)sprintf(texte, "Retour de l'exemplaire %s enregistré.\n", code);
    if (amende > 0) n += (size_t)sprintf(texte + n, "\nRetour en retard : amende de %.3f DT.\n", amende);
    if (idAPrevenir != 0) {
        const Adherent *a = rechercherAdherent(app->b.adherents, idAPrevenir);
        sprintf(texte + n, "\nExemplaire mis de côté, prévenir l'adhérent N° %d (%s).", idAPrevenir,
                a != NULL ? a->telephone : "?");
    }
    afficherMessage(app, texte, MB_ICONINFORMATION);
}

static void actionRenouvelerEmprunt(Application *app)
{
    char code[20];
    if (lireSelection(app, 0, code, sizeof code)) conclure(app, renouveler(&app->b, code), "Emprunt renouvelé.");
}

static void actionAnnulerReservation(Application *app)
{
    char isbn[14], texte[16];

    if (!lireSelection(app, 0, isbn, sizeof isbn) || !lireSelection(app, 3, texte, sizeof texte)) return;
    if (demanderConfirmation(app, "Annuler cette réservation ?"))
        conclure(app, annulerReservation(&app->b, atoi(texte), isbn), "Réservation annulée.");
}

/* ====================== Actions générales ====================== */

static void actionAnnulerOperation(Application *app)
{
    TypeOperation type = OP_ANNULATION;
    char information[64];
    CodeErreur c = annulerDerniereOperation(&app->b, &type);

    sprintf(information, "Opération annulée : %s", nomOperation(type));
    conclure(app, c, information);
}

/* Après un changement de date, les statuts et les délais de retrait sont réévalués. */
static void actionDateSimulee(Application *app)
{
    const wchar_t *const libelles[] = { L"Date (jj/mm/aaaa) :" };
    char v[1][TAILLE_CHAMP], information[100];
    Date nouvelle = {0, 0, 0};
    int expirees;

    dateVersTexte(dateDuJour(&app->b), v[0]);
    if (!saisirFormulaire(app, L"Date simulée (vide = date du système)", 1, libelles, v)) return;
    if (v[0][0] != '\0' && !texteVersDate(v[0], &nouvelle)) {
        afficherMessage(app, "Date invalide (format jj/mm/aaaa).", MB_ICONWARNING);
        return;
    }
    app->b.dateSimulee = nouvelle;
    mettreAJourStatuts(&app->b);
    expirees = verifierReservationsExpirees(&app->b);
    sprintf(information, "Date modifiée. %d réservation(s) expirée(s).", expirees);
    conclure(app, OK, information);
}

static void actionExporter(Application *app)
{
    char nom[40] = "", information[100];
    CodeErreur c = exporterRapport(&app->b, nom, sizeof nom);

    sprintf(information, "Rapport écrit dans %s", nom);
    conclure(app, c, information);
}

/* Bouton n° « numero » de l'onglet courant. */
static void executerBouton(Application *app, int numero)
{
    char texte[16];

    switch (TabCtrl_GetCurSel(app->onglets) * NB_BOUTONS + numero) {
    case ONGLET_CATALOGUE * NB_BOUTONS + 0: actionOuvrage(app, 0); break;
    case ONGLET_CATALOGUE * NB_BOUTONS + 1: actionOuvrage(app, 1); break;
    case ONGLET_CATALOGUE * NB_BOUTONS + 2: actionSupprimerOuvrage(app); break;
    case ONGLET_CATALOGUE * NB_BOUTONS + 3: actionAjouterExemplaire(app); break;
    case ONGLET_CATALOGUE * NB_BOUTONS + 4: actionDetailsOuvrage(app); break;
    case ONGLET_CATALOGUE * NB_BOUTONS + 5: actionEmprunter(app, 0); break;
    case ONGLET_CATALOGUE * NB_BOUTONS + 6: actionEmprunter(app, 1); break;
    case ONGLET_CATALOGUE * NB_BOUTONS + 7: actionRechercher(app); break;

    case ONGLET_ADHERENTS * NB_BOUTONS + 0: actionAdherent(app, 0); break;
    case ONGLET_ADHERENTS * NB_BOUTONS + 1: actionAdherent(app, 1); break;
    case ONGLET_ADHERENTS * NB_BOUTONS + 2: actionSupprimerAdherent(app); break;
    case ONGLET_ADHERENTS * NB_BOUTONS + 3:
        if (lireSelection(app, 0, texte, sizeof texte))
            conclure(app, renouvelerAbonnement(&app->b, atoi(texte)), "Abonnement renouvelé pour un an.");
        break;
    case ONGLET_ADHERENTS * NB_BOUTONS + 4: actionPayer(app); break;
    case ONGLET_ADHERENTS * NB_BOUTONS + 5: actionListeNoire(app); break;
    case ONGLET_ADHERENTS * NB_BOUTONS + 6: actionRecommandations(app); break;

    case ONGLET_EMPRUNTS * NB_BOUTONS + 0: actionRetourner(app); break;
    case ONGLET_EMPRUNTS * NB_BOUTONS + 1: actionRenouvelerEmprunt(app); break;
    case ONGLET_EMPRUNTS * NB_BOUTONS + 2:
        app->retardsSeuls = !app->retardsSeuls;
        rafraichir(app);
        definirStatut(app, app->retardsSeuls ? "Emprunts en retard seulement." : "Tous les emprunts en cours.");
        break;

    case ONGLET_RESERVATIONS * NB_BOUTONS + 0: actionAnnulerReservation(app); break;
    case ONGLET_FIDELITE * NB_BOUTONS + 0:
        app->recompensesAffichees = !app->recompensesAffichees;
        rafraichir(app);
        definirStatut(app, app->recompensesAffichees ? "Historique des récompenses." : "Classement des lecteurs.");
        break;
    case ONGLET_FIDELITE * NB_BOUTONS + 1: actionMeilleurLecteur(app); break;
    case ONGLET_FIDELITE * NB_BOUTONS + 2: actionAttribuerPrix(app); break;
    case ONGLET_FIDELITE * NB_BOUTONS + 3: actionOffrirLivre(app); break;

    case ONGLET_STATISTIQUES * NB_BOUTONS + 0: actionExporter(app); break;
    default: break;
    }
}

/* ====================== Fenêtre principale ====================== */

static void creerControles(Application *app)
{
    const wchar_t *const noms[NB_ONGLETS] = { L"Catalogue", L"Adhérents", L"Emprunts", L"Réservations",
                                              L"Historique", L"Fidélité", L"Statistiques" };
    TCITEM onglet;
    int i;

    app->onglets = creerControle(app->fenetre, WC_TABCONTROL, L"", WS_TABSTOP, ID_ONGLETS);
    for (i = 0; i < NB_ONGLETS; i++) {
        memset(&onglet, 0, sizeof onglet);
        onglet.mask = TCIF_TEXT;
        onglet.pszText = (wchar_t *)noms[i];
        TabCtrl_InsertItem(app->onglets, i, &onglet);
    }
    app->liste = creerControle(app->fenetre, WC_LISTVIEW, L"",
                               WS_BORDER | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS, ID_LISTE);
    ListView_SetExtendedListViewStyle(app->liste, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    app->texte = creerControle(app->fenetre, L"EDIT", L"",
                               WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL, 0);
    SendMessage(app->texte, WM_SETFONT, (WPARAM)GetStockObject(ANSI_FIXED_FONT), TRUE);
    for (i = 0; i < NB_BOUTONS; i++)
        app->boutons[i] = creerControle(app->fenetre, L"BUTTON", L"", WS_TABSTOP, ID_BOUTON + i);
    app->annuler = creerControle(app->fenetre, L"BUTTON", L"Annuler la dernière opération", WS_TABSTOP, ID_ANNULER);
    app->date = creerControle(app->fenetre, L"BUTTON", L"Date simulée...", WS_TABSTOP, ID_DATE);
    app->statut = creerControle(app->fenetre, L"STATIC", L"", SS_LEFTNOWORDWRAP, 0);
}

/* Place les contrôles selon la taille de la fenêtre. */
static void disposer(Application *app, int largeur, int hauteur)
{
    int i, largeurBouton = (largeur - 16) / NB_BOUTONS;

    MoveWindow(app->onglets, 4, 4, largeur - 8, 26, TRUE);
    MoveWindow(app->liste, 8, 34, largeur - 16, hauteur - 142, TRUE);
    MoveWindow(app->texte, 8, 34, largeur - 16, hauteur - 142, TRUE);
    for (i = 0; i < NB_BOUTONS; i++)
        MoveWindow(app->boutons[i], 8 + i * largeurBouton, hauteur - 100, largeurBouton - 6, 28, TRUE);
    MoveWindow(app->annuler, 8, hauteur - 64, 200, 28, TRUE);
    MoveWindow(app->date, 216, hauteur - 64, 130, 28, TRUE);
    MoveWindow(app->statut, 8, hauteur - 26, largeur - 16, 20, TRUE);
}

static LRESULT CALLBACK procFenetre(HWND h, UINT msg, WPARAM w, LPARAM l)
{
    Application *app = (Application *)GetWindowLongPtr(h, GWLP_USERDATA);
    int id;

    switch (msg) {
    case WM_CREATE:
        /* l'application est transmise par CreateWindowEx : on l'attache à la fenêtre */
        app = (Application *)((CREATESTRUCT *)l)->lpCreateParams;
        app->fenetre = h;
        SetWindowLongPtr(h, GWLP_USERDATA, (LONG_PTR)app);
        creerControles(app);
        rafraichir(app);
        definirStatut(app, "Données chargées.");
        return 0;
    case WM_SIZE:
        if (app != NULL) disposer(app, LOWORD(l), HIWORD(l));
        return 0;
    case WM_NOTIFY:
        if (app != NULL && ((NMHDR *)l)->idFrom == ID_ONGLETS && ((NMHDR *)l)->code == TCN_SELCHANGE)
            rafraichir(app);
        return 0;
    case WM_COMMAND:
        id = LOWORD(w);
        if (app == NULL || HIWORD(w) != BN_CLICKED) break;
        if (id >= ID_BOUTON && id < ID_BOUTON + NB_BOUTONS) executerBouton(app, id - ID_BOUTON);
        else if (id == ID_ANNULER) actionAnnulerOperation(app);
        else if (id == ID_DATE) actionDateSimulee(app);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProc(h, msg, w, l);
}

/* Les données sont dans data/, à côté de l'exécutable ou un cran au-dessus (bin/ ou bin/Debug/). */
static void choisirDossierDeTravail(void)
{
    wchar_t chemin[MAX_PATH], *barre;
    int niveau;

    if (GetFileAttributes(L"data") != INVALID_FILE_ATTRIBUTES) return;   /* déjà au bon endroit */
    if (GetModuleFileName(NULL, chemin, MAX_PATH) == 0) return;
    for (niveau = 0; niveau < 3; niveau++) {
        barre = wcsrchr(chemin, L'\\');
        if (barre == NULL) return;
        *barre = L'\0';                     /* remonte d'un dossier */
        SetCurrentDirectory(chemin);
        if (GetFileAttributes(L"data") != INVALID_FILE_ATTRIBUTES) return;
    }
}

static int enregistrerClasse(HINSTANCE instance, const wchar_t *nom, WNDPROC procedure)
{
    WNDCLASS classe;
    memset(&classe, 0, sizeof classe);
    classe.lpfnWndProc = procedure;
    classe.hInstance = instance;
    classe.hCursor = LoadCursor(NULL, IDC_ARROW);
    classe.hIcon = LoadIcon(NULL, IDI_APPLICATION);
    classe.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    classe.lpszClassName = nom;
    return RegisterClass(&classe) != 0;
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE precedente, LPSTR ligneCommande, int affichage)
{
    Application app;
    INITCOMMONCONTROLSEX controles = { sizeof controles, ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES };
    MSG msg;
    (void)precedente;
    (void)ligneCommande;

    InitCommonControlsEx(&controles);
    choisirDossierDeTravail();

    memset(&app, 0, sizeof app);
    initialiserBibliotheque(&app.b);
    chargerTout(&app.b);
    mettreAJourStatuts(&app.b);
    verifierReservationsExpirees(&app.b);

    if (!enregistrerClasse(instance, CLASSE_FENETRE, procFenetre)
        || !enregistrerClasse(instance, CLASSE_FORMULAIRE, procFormulaire))
        return 1;
    if (CreateWindowEx(0, CLASSE_FENETRE, L"Bibliothèque municipale", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                       CW_USEDEFAULT, CW_USEDEFAULT, 1060, 640, NULL, NULL, instance, &app) == NULL)
        return 1;
    ShowWindow(app.fenetre, affichage);
    UpdateWindow(app.fenetre);

    while (GetMessage(&msg, NULL, 0, 0) > 0) {
        if (!IsDialogMessage(app.fenetre, &msg)) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
    }

    sauvegarderTout(&app.b);
    libererBibliotheque(&app.b);
    return 0;
}
