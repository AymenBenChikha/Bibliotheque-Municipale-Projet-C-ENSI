/* erreurs.c : messages d'erreur, libellés et utilitaires de chaînes. */
#include <ctype.h>
#include <string.h>
#include "erreurs.h"

const char *messageErreur(CodeErreur c)
{
    switch (c) {
    case OK:                    return "Opération réussie.";
    case ERR_INTROUVABLE:       return "Élément introuvable.";
    case ERR_DOUBLON:           return "Cet élément existe déjà (doublon refusé).";
    case ERR_QUOTA_ATTEINT:     return "Quota d'emprunts atteint pour cet adhérent.";
    case ERR_ADHERENT_BLOQUE:   return "Adhérent non autorisé (liste noire, suspendu, abonnement expiré ou amende impayée).";
    case ERR_AUCUN_DISPONIBLE:  return "Aucun exemplaire disponible.";
    case ERR_DISPONIBLE_DONC_PAS_RESERVATION:
                                return "Un exemplaire est disponible : empruntez-le au lieu de réserver.";
    case ERR_DEJA_RESERVE:      return "Cet adhérent a déjà réservé cet ouvrage.";
    case ERR_DEJA_EMPRUNTE:     return "Cet adhérent a déjà emprunté cet ouvrage.";
    case ERR_RENOUVELLEMENT_REFUSE:
                                return "Renouvellement refusé (déjà renouvelé, en retard ou ouvrage réservé).";
    case ERR_SUPPRESSION_REFUSEE:
                                return "Suppression refusée (emprunt, réservation ou amende en cours).";
    case ERR_PILE_VIDE:         return "Aucune opération à annuler.";
    case ERR_MEMOIRE:           return "Mémoire insuffisante.";
    case ERR_FICHIER:           return "Erreur de lecture ou d'écriture d'un fichier.";
    case ERR_SAISIE:            return "Saisie invalide.";
    case ERR_OPERATION_IMPOSSIBLE:
                                return "Opération impossible dans l'état actuel des données.";
    }
    return "Erreur inconnue.";
}

const char *nomEtat(EtatExemplaire e)
{
    switch (e) {
    case DISPONIBLE:  return "DISPONIBLE";
    case EMPRUNTE:    return "EMPRUNTE";
    case MIS_DE_COTE: return "MIS_DE_COTE";
    case ABIME:       return "ABIME";
    case PERDU:       return "PERDU";
    }
    return "?";
}

const char *nomStatut(StatutAdherent s)
{
    switch (s) {
    case ACTIF:    return "ACTIF";
    case SUSPENDU: return "SUSPENDU";
    case EXPIRE:   return "EXPIRE";
    }
    return "?";
}

const char *nomOperation(TypeOperation t)
{
    switch (t) {
    case OP_AJOUT_OUVRAGE:    return "AJOUT_OUVRAGE";
    case OP_SUPPR_OUVRAGE:    return "SUPPR_OUVRAGE";
    case OP_AJOUT_EXEMPLAIRE: return "AJOUT_EXEMPLAIRE";
    case OP_SUPPR_EXEMPLAIRE: return "SUPPR_EXEMPLAIRE";
    case OP_AJOUT_ADHERENT:   return "AJOUT_ADHERENT";
    case OP_SUPPR_ADHERENT:   return "SUPPR_ADHERENT";
    case OP_EMPRUNT:          return "EMPRUNT";
    case OP_RETOUR:           return "RETOUR";
    case OP_RENOUVELLEMENT:   return "RENOUVELLEMENT";
    case OP_RESERVATION:      return "RESERVATION";
    case OP_ANNULATION_RES:   return "ANNULATION_RES";
    case OP_PAIEMENT:         return "PAIEMENT";
    case OP_PENALITE:         return "PENALITE";
    case OP_EVALUATION:       return "EVALUATION";
    case OP_RECOMPENSE:       return "RECOMPENSE";
    case OP_LISTE_NOIRE_AJOUT:   return "LISTE_NOIRE_AJOUT";
    case OP_LISTE_NOIRE_RETRAIT: return "LISTE_NOIRE_RETRAIT";
    case OP_ANNULATION:       return "ANNULATION";
    }
    return "?";
}

/* Les conversions inverses comparent le texte à chaque libellé de l'énumération. */
int texteVersEtat(const char *texte, EtatExemplaire *e)
{
    int i;
    for (i = DISPONIBLE; i <= PERDU; i++)
        if (strcmp(texte, nomEtat((EtatExemplaire)i)) == 0) { *e = (EtatExemplaire)i; return 1; }
    return 0;
}

int texteVersStatut(const char *texte, StatutAdherent *s)
{
    int i;
    for (i = ACTIF; i <= EXPIRE; i++)
        if (strcmp(texte, nomStatut((StatutAdherent)i)) == 0) { *s = (StatutAdherent)i; return 1; }
    return 0;
}

int texteVersOperation(const char *texte, TypeOperation *t)
{
    int i;
    for (i = OP_AJOUT_OUVRAGE; i <= OP_ANNULATION; i++)
        if (strcmp(texte, nomOperation((TypeOperation)i)) == 0) { *t = (TypeOperation)i; return 1; }
    return 0;
}

void copierChaine(char *dest, const char *src, size_t taille)
{
    size_t i = 0;
    if (taille == 0) return;
    while (i < taille - 1 && src[i] != '\0') { dest[i] = src[i]; i++; }
    dest[i] = '\0';
}

int contientSansCasse(const char *texte, const char *motif)
{
    size_t i, j;
    for (i = 0; ; i++) {
        /* on compare le motif à partir de la position i */
        for (j = 0; motif[j] != '\0'; j++)
            if (tolower((unsigned char)texte[i + j]) != tolower((unsigned char)motif[j])) break;
        if (motif[j] == '\0') return 1;
        if (texte[i] == '\0') return 0;
    }
}
