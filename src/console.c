/* console.c : seul fichier qui contient du code spécifique au système. */
#include <stdio.h>
#include <stdlib.h>
#include "console.h"

#ifdef _WIN32
#include <windows.h>
#include <direct.h>
#else
#include <sys/stat.h>
#endif

void initialiserConsole(void)
{
#ifdef _WIN32
    SetConsoleOutputCP(65001);   /* UTF-8 pour les accents */
    SetConsoleCP(65001);
#endif
}

void effacerEcran(void)
{
    int ignore;
#ifdef _WIN32
    ignore = system("cls");
#else
    ignore = system("clear");
#endif
    (void)ignore;   /* un échec d'effacement est sans conséquence */
}

void pauseConsole(void)
{
    int c;
    printf("\nAppuyez sur Entrée pour continuer...");
    fflush(stdout);
    while ((c = getchar()) != '\n' && c != EOF) { }
}

void creerDossier(const char *chemin)
{
    /* si le dossier existe déjà, l'appel échoue sans conséquence */
#ifdef _WIN32
    _mkdir(chemin);
#else
    mkdir(chemin, 0755);
#endif
}
