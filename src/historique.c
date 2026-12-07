/* historique.c : journal des opérations, en mémoire et dans data/historique.log. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "date.h"
#include "erreurs.h"
#include "historique.h"
#include "persistance.h"

void ajouterOperationEnQueue(Bibliotheque *b, Operation *op)
{
    op->suivant = NULL;
    if (b->historiqueQueue == NULL) b->historiqueTete = op;
    else b->historiqueQueue->suivant = op;
    b->historiqueQueue = op;
}

/* Le journal est un complément d'information : s'il ne peut pas être écrit (mémoire ou
   disque), l'opération de gestion déjà réalisée reste valable. */
void enregistrerOperation(Bibliotheque *b, TypeOperation type, int idAdherent,
                          const char *reference, const char *details)
{
    Operation *op = calloc(1, sizeof *op);
    char date[TAILLE_DATE];
    FILE *f;

    if (op == NULL) return;
    op->id = b->prochainIdOperation++;
    op->idAdherent = idAdherent;
    op->type = type;
    op->date = dateDuJour(b);
    copierChaine(op->reference, reference, sizeof op->reference);
    copierChaine(op->details, details, sizeof op->details);
    ajouterOperationEnQueue(b, op);

    /* mode "a" : on ajoute une ligne à la fin, sans jamais réécrire le fichier */
    f = fopen(FICHIER_HISTORIQUE, "a");
    if (f != NULL) {
        fprintf(f, "%d;%s;%s;%d;%s;%s\n", op->id, nomOperation(op->type),
                dateVersTexte(op->date, date), op->idAdherent, op->reference, op->details);
        fclose(f);
    }
}

int operationCorrespond(const Operation *op, const FiltreHistorique *f)
{
    if (f->idAdherent != 0 && op->idAdherent != f->idAdherent) return 0;
    /* la référence est un ISBN ou un code "ISBN-NN" : on compare les 13 premiers caractères */
    if (f->isbn != NULL && strncmp(op->reference, f->isbn, 13) != 0) return 0;
    if (f->type != -1 && (int)op->type != f->type && (int)op->type != f->typeBis) return 0;
    if (!dateVide(f->debut) && comparerDates(op->date, f->debut) < 0) return 0;
    if (!dateVide(f->fin) && comparerDates(op->date, f->fin) > 0) return 0;
    return 1;
}

void libererHistorique(Bibliotheque *b)
{
    while (b->historiqueTete != NULL) {
        Operation *suivant = b->historiqueTete->suivant;
        free(b->historiqueTete);
        b->historiqueTete = suivant;
    }
    b->historiqueQueue = NULL;
}
