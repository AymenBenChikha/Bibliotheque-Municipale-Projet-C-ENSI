/* saisie.c : lecture contrôlée du clavier, toujours par fgets (jamais scanf("%s") ni gets). */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "date.h"
#include "erreurs.h"
#include "saisie.h"

#define TAILLE_LIGNE 256

/* Lit une ligne sans son '\n'. Renvoie 0 si elle est trop longue (le reste est jeté). */
static int lireLigne(char *ligne, size_t taille)
{
    size_t n;
    int c;

    fflush(stdout);
    if (fgets(ligne, (int)taille, stdin) == NULL) {
        /* plus rien à lire (Ctrl+D ou fin d'un fichier redirigé) : inutile de boucler */
        printf("\nFin de l'entrée : arrêt du programme.\n");
        exit(EXIT_FAILURE);
    }
    n = strlen(ligne);
    if (n > 0 && ligne[n - 1] == '\n') {
        ligne[--n] = '\0';
        if (n > 0 && ligne[n - 1] == '\r') ligne[n - 1] = '\0';
        return 1;
    }
    if (feof(stdin)) return 1;   /* dernière ligne sans '\n' */
    while ((c = getchar()) != '\n' && c != EOF) { }   /* vidage du buffer */
    return 0;
}

/* Supprime les espaces en début et en fin de chaîne. */
static void rogner(char *s)
{
    size_t debut = 0, fin = strlen(s);
    while (isspace((unsigned char)s[debut])) debut++;
    while (fin > debut && isspace((unsigned char)s[fin - 1])) fin--;
    memmove(s, s + debut, fin - debut);
    s[fin - debut] = '\0';
}

static int queDesChiffres(const char *s, size_t longueur)
{
    size_t i;
    if (strlen(s) != longueur) return 0;
    for (i = 0; i < longueur; i++)
        if (!isdigit((unsigned char)s[i])) return 0;
    return 1;
}

int isbnValide(const char *isbn)     { return queDesChiffres(isbn, 13); }
int telephoneValide(const char *tel) { return queDesChiffres(tel, 8); }

void lireChaine(const char *msg, char *buf, size_t taille, int obligatoire)
{
    char ligne[TAILLE_LIGNE];
    for (;;) {
        printf("%s", msg);
        if (!lireLigne(ligne, sizeof ligne)) {
            printf("  Texte trop long.\n");
            continue;
        }
        rogner(ligne);
        if (strlen(ligne) >= taille)         printf("  Texte trop long (%d caractères au maximum).\n", (int)taille - 1);
        else if (strchr(ligne, ';') != NULL) printf("  Le caractère ';' est interdit.\n");
        else if (obligatoire && ligne[0] == '\0') printf("  Ce champ est obligatoire.\n");
        else break;
    }
    copierChaine(buf, ligne, taille);
}

int lireEntier(const char *msg, int min, int max)
{
    char texte[32], *fin;
    long valeur;
    for (;;) {
        lireChaine(msg, texte, sizeof texte, 1);
        valeur = strtol(texte, &fin, 10);
        if (*fin == '\0' && valeur >= min && valeur <= max) return (int)valeur;
        printf("  Entrez un nombre entier entre %d et %d.\n", min, max);
    }
}

float lireReel(const char *msg, float min, float max)
{
    char texte[32], *fin;
    double valeur;
    for (;;) {
        lireChaine(msg, texte, sizeof texte, 1);
        valeur = strtod(texte, &fin);
        if (*fin == '\0' && valeur >= min && valeur <= max) return (float)valeur;
        printf("  Entrez un nombre entre %.3f et %.3f.\n", min, max);
    }
}

void lireISBN(const char *msg, char *isbn)
{
    char texte[32];
    for (;;) {
        lireChaine(msg, texte, sizeof texte, 1);
        if (isbnValide(texte)) break;
        printf("  Un ISBN contient exactement 13 chiffres.\n");
    }
    copierChaine(isbn, texte, 14);
}

void lireTelephone(const char *msg, char *tel, int obligatoire)
{
    char texte[32];
    for (;;) {
        lireChaine(msg, texte, sizeof texte, obligatoire);
        if (texte[0] == '\0' || telephoneValide(texte)) break;
        printf("  Un numéro de téléphone contient exactement 8 chiffres.\n");
    }
    copierChaine(tel, texte, 15);
}

/* Valide si : un seul '@', pas en première position, suivi plus loin d'un '.' non final. */
int emailValide(const char *email)
{
    const char *arobase = strchr(email, '@');
    const char *point;
    if (arobase == NULL || arobase == email || arobase[1] == '\0') return 0;
    if (strchr(arobase + 1, '@') != NULL) return 0;
    point = strchr(arobase + 2, '.');
    return point != NULL && point[1] != '\0';
}

void lireEmail(const char *msg, char *email, size_t taille, int obligatoire)
{
    for (;;) {
        lireChaine(msg, email, taille, obligatoire);
        if (email[0] == '\0' || emailValide(email)) break;
        printf("  Adresse invalide (forme attendue : nom@domaine.tn).\n");
    }
}

Date lireDate(const char *msg)
{
    char texte[32];
    Date d;
    for (;;) {
        lireChaine(msg, texte, sizeof texte, 1);
        if (texteVersDate(texte, &d)) return d;
        printf("  Date invalide (format jj/mm/aaaa).\n");
    }
}

int confirmer(const char *msg)
{
    char texte[8];
    for (;;) {
        lireChaine(msg, texte, sizeof texte, 1);
        if (strcmp(texte, "o") == 0 || strcmp(texte, "O") == 0) return 1;
        if (strcmp(texte, "n") == 0 || strcmp(texte, "N") == 0) return 0;
        printf("  Répondez par o (oui) ou n (non).\n");
    }
}
