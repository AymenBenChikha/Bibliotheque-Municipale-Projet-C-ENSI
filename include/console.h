/* console.h : tout ce qui dépend du système (Windows / Linux) est isolé ici. */
#ifndef CONSOLE_H
#define CONSOLE_H

void initialiserConsole(void);   /* UTF-8 sous Windows */
void effacerEcran(void);
void pauseConsole(void);         /* attend la touche Entrée */
void creerDossier(const char *chemin);

#endif
