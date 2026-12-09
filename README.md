# Gestion d'une bibliothèque municipale (C99)

Application console organisée en 11 modules : livres, adhérents, emprunts, retours, réservations,
pénalités, liste noire, fidélité et récompenses, évaluation des livres, recommandations
personnalisées et historique.

## Menu principal

```
  1. Gestion des livres                     8. Programme de fidelite et recompenses
  2. Gestion des adherents                  9. Evaluation des livres
  3. Gestion des emprunts                  10. Systeme de recommandation
  4. Gestion des retours                   11. Historique des operations
  5. Gestion des reservations              12. Disponibilite des ouvrages
  6. Gestion des penalites                 13. Quitter
  7. Gestion de la liste noire              0. Outils (date simulee, annulation, statistiques)
```

Le choix `0` n'est pas dans le cahier des charges : il regroupe les outils de démonstration
(date simulée pour tester les retards, annulation de la dernière opération, tableau de bord, rapport).

## Compilation et lancement

**Code::Blocks** (Windows ou Linux) : *File → Open → `Bibliotheque.cbp`*, puis **F9**.
Le répertoire d'exécution est la racine du projet, donc `data/` est trouvé automatiquement.

**Ligne de commande** :

```
make            # compile bin/bibliotheque (0 warning avec -Wall -Wextra -std=c99)
make run        # compile et lance depuis la racine du projet
make debug      # version -g -O0 (faire make clean avant de changer de mode)
make valgrind   # lance sous valgrind
make clean
```

Sous Windows, `make` et `make run` fonctionnent avec GNU Make et GCC MinGW-w64 ; le binaire
est alors `bin/bibliotheque.exe`.
`make valgrind` nécessite Linux ou WSL avec Valgrind installé ; Valgrind ne s'exécute pas sur
un binaire Windows natif.

**Versions Windows** (MinGW ; depuis Linux, lancer avec Wine) :

```
make exe        # bin/Bibliotheque.exe     : application console  ->  wine bin/Bibliotheque.exe
make gui        # bin/BibliothequeGUI.exe  : interface graphique  ->  wine bin/BibliothequeGUI.exe
```

Sous Windows, l'interface graphique peut aussi se compiler avec `make gui` ou en ouvrant
`BibliothequeGUI.cbp` dans Code::Blocks.

Le programme doit toujours être lancé depuis la racine du projet (les chemins `data/...` sont relatifs).

Test automatique (à lancer sur une copie, car il modifie `data/`) :

```
mkdir /tmp/essai && cp -r data /tmp/essai/ && cd /tmp/essai
/chemin/vers/Bibliotheque/bin/bibliotheque < /chemin/vers/Bibliotheque/tests/scenario_demo.txt
```

## Organisation du code

Les structures sont toutes dans `include/types.h` ; les traitements sont dans un couple `.h` / `.c` par module.

| Module du cahier des charges | Fichiers | Contenu |
|---|---|---|
| 1. Livres | `catalogue` | ajouter, modifier, supprimer, rechercher, afficher, consulter ; exemplaires |
| 2. Adhérents | `adherent` | inscrire, modifier, supprimer, rechercher, afficher, historique d'un adhérent |
| 3. Emprunts | `emprunt` | enregistrer, vérifier disponibilité et autorisation, date limite, emprunts en cours |
| 4. Retours | `emprunt` | retour, contrôle du retard, mise à jour des disponibles, demande de note |
| 5. Réservations | `reservation` | réserver, consulter, annuler, prévenir l'adhérent servi |
| 6. Pénalités | `penalites` | jours de retard, montant, pénalités d'un adhérent, paiement, historique |
| 7. Liste noire | `listenoire` | ajouter avec motif, afficher, retirer, vérifier l'autorisation |
| 8. Fidélité | `fidelite` | livres lus, classement, meilleur lecteur du mois, prix, historique des prix |
| 9. Évaluations | `evaluation` | note de 1 à 5, moyenne d'un livre, livres les mieux notés, consultation |
| 10. Recommandations | `recommandation` | préférences de l'adhérent + notes moyennes, livres déjà lus exclus |
| 11. Historique | `historique` | emprunts, retours, pénalités, réservations, récompenses, évaluations |

Modules techniques : `erreurs` (messages, libellés, `copierChaine`), `date`, `saisie` (clavier, `fgets`
uniquement), `console` (code propre à Windows / Linux), `persistance` (fichiers), `statistiques`
(tableau de bord, classements, rapport), `annulation` (pile), `menu` (menus et affichage).

Les modules de traitement ne font ni `printf` ni `scanf` : ils renvoient un `CodeErreur`, et `menu.c`
affiche le message. Deux exceptions assumées : `persistance.c` écrit ses avertissements de chargement
sur `stderr`, et `statistiques.c` écrit son rapport dans le flux que le menu lui donne (écran ou fichier).
Il n'y a aucune variable globale : `main` crée une `Bibliotheque` et la passe par pointeur.

## Règles de gestion

| Règle | Comportement |
|---|---|
| Quota | 3 emprunts en cours au maximum par adhérent |
| Prêt | 14 jours |
| Renouvellement | une seule fois ; refusé si l'emprunt est en retard ou si l'ouvrage est réservé |
| Réservation | seulement si aucun exemplaire n'est disponible ; refusée si déjà réservé ou déjà emprunté |
| Retrait | un exemplaire mis de côté est gardé 3 jours, puis il passe au suivant de la file |
| Adhérent non autorisé | sur la liste noire, suspendu, expiré ou avec une amende impayée : ni emprunt ni réservation |
| Liste noire | blocage manuel par le bibliothécaire, avec un motif ; levé seulement par un retrait manuel |
| Évaluation | note de 1 à 5, demandée au retour ; un adhérent ne note que les livres qu'il a empruntés, une note par livre (la nouvelle remplace l'ancienne) |
| Livre offert | le prix peut être un livre du catalogue : un exemplaire disponible sort du fonds et appartient au gagnant |
| Fidélité | livres lus = emprunts ; le meilleur lecteur d'un mois terminé reçoit un prix, un seul prix par mois ; égalité : le plus petit n° |
| Amende | 0,200 DT par jour de retard, 10 DT au maximum par emprunt |
| Suspension | amende supérieure à 5 DT, ou retard de plus de 30 jours ; levée quand l'amende est soldée |
| Suppressions | ouvrage : refusée s'il est emprunté ou réservé ; exemplaire : refusée s'il est emprunté ou mis de côté ; adhérent : refusée s'il a un emprunt ou une amende (ses réservations sont annulées) |
| Doublons | ISBN, code d'exemplaire et n° d'adhérent uniques ; pas deux adhérents avec les mêmes nom, prénom et téléphone |

Les constantes sont dans `include/types.h`.

## Structures de données

Le projet n'utilise que des listes chaînées, des files et une pile : aucun arbre, aucun tableau de stockage.

| Structure | Utilisation | Pourquoi | Complexité |
|---|---|---|---|
| Liste chaînée triée par ISBN | catalogue | taille variable ; toujours triée sans algorithme de tri ; suppression sans décalage | insertion, recherche, suppression : O(n), avec arrêt dès que la clé est dépassée |
| Liste chaînée triée par id | adhérents | mêmes avantages ; un nouvel id est le plus grand, il se place donc toujours en queue | O(n) |
| Liste chaînée | exemplaires d'un ouvrage | 1 à quelques exemplaires, nombre variable | O(k), k très petit |
| Liste chaînée | emprunts en cours / terminés | un retour déplace un maillon d'une liste à l'autre | O(n) |
| Liste chaînée + pointeur de queue | historique | on ajoute toujours à la fin | ajout O(1), consultation O(n) |
| File FIFO (tête / queue) | réservations, une par ouvrage | premier arrivé, premier servi | enfiler et défiler : O(1) |
| Pile LIFO bornée | annulation | on annule la plus récente d'abord | empiler et dépiler : O(1) |
| Liste chaînée | liste noire, évaluations, récompenses | taille variable, ajouts fréquents | O(n) |
| Liste chaînée temporaire | classements, recommandations et statistiques par catégorie | tri par insertion sans tableau ni `qsort` | O(n × 10) |

Le retrait au milieu d'une file (annulation d'une réservation) est une opération exceptionnelle, en O(n).

## Fichiers de données

Tous dans `data/`, en texte, une ligne par enregistrement, champs séparés par `;`, dates en `jj/mm/aaaa`.

```
ouvrages.txt       isbn;titre;auteur;editeur;annee;categorie;nbEmpruntsTotal
exemplaires.txt    code;isbn;etat;reservePour
adherents.txt      id;nom;prenom;telephone;email;dateInscription;dateExpiration;statut;nbEmpruntsTotal;amende
emprunts.txt       idEmprunt;codeExemplaire;isbn;idAdherent;dateEmprunt;datePrevue;dateEffective;renouvele
reservations.txt   isbn;idAdherent;dateReservation;dateLimiteRetrait
historique.log     id;type;date;idAdherent;reference;details
compteurs.txt      prochainIdAdherent;prochainIdEmprunt;prochainIdOperation
liste_noire.txt    idAdherent;date;motif
evaluations.txt    idAdherent;isbn;note;date
recompenses.txt    annee;mois;idAdherent;nbLivres;date;prix
```

Choix et justifications :

- **Texte plutôt que binaire** : les fichiers se lisent et se corrigent avec un éditeur, ils ne dépendent
  ni de la machine ni du compilateur (taille des `int`, alignement des structures), et une ligne abîmée
  ne fait perdre que cette ligne. Le prix à payer est d'analyser chaque ligne, et d'interdire `;` dans les saisies.
- **Sauvegarde dans l'ordre trié, chargement en queue** : les listes sont écrites dans leur ordre. Au
  chargement, chaque élément est ajouté en queue grâce à un pointeur de fin, en O(1), au lieu d'une
  insertion triée en O(n) par ligne (O(n²) au total). Si une ligne n'est pas à sa place, le programme
  revient à l'insertion triée pour cette ligne seulement.
- **Écriture atomique** : chaque fichier est écrit dans `fichier.tmp`, chaque `fprintf` et le `fclose`
  sont vérifiés, puis le temporaire remplace l'original. Une panne pendant l'écriture ne détruit rien.
- **Rien de calculable n'est stocké** : `nbDisponibles` et `nbEmpruntsEnCours` sont recalculés au chargement.
- `emprunts.txt` contient les emprunts terminés puis les emprunts en cours (`00/00/0000` = en cours).
- `historique.log` n'est jamais réécrit : chaque opération y ajoute une ligne.
- Une ligne mal formée est ignorée, avec un avertissement qui donne le fichier et le numéro de ligne.
- Si `data/` n'existe pas, le programme le crée et démarre avec des données vides.
- La sauvegarde complète est faite après chaque opération réussie, et en quittant.

## Recommandation personnalisée

Pour un adhérent donné, chaque livre **qu'il n'a jamais emprunté** reçoit un score :

```
score = 2 x (moyenne des notes que l'adhérent a données aux livres de cette catégorie)
          + (moyenne des notes du livre, tous adhérents confondus)
```

- Le premier terme mesure ses préférences personnelles par catégorie (0 s'il n'a rien noté dans la catégorie).
- Le second mesure la qualité du livre ; un livre que personne n'a noté reçoit la valeur neutre 2,5.
- Les 5 meilleurs scores sont affichés, avec la catégorie préférée de l'adhérent.
- Un adhérent sans aucune évaluation reçoit simplement les livres les mieux notés par les autres.

Les scores sont triés par insertion dans une liste chaînée temporaire limitée à 5 éléments.

## Outils (choix 0)

- **Date simulée** : permet de tester les retards sans attendre ; les statuts et les délais de retrait sont
  réévalués à chaque changement. Elle n'est pas sauvegardée.
- **Annulation** : pile LIFO de 20 opérations ; annule la dernière parmi emprunt, retour, réservation,
  paiement, ajout de livre et ajout d'adhérent. Chaque annulation est notée dans l'historique.
- **Statistiques** : tableau de bord, taux d'occupation, répartition par catégorie, emprunts par mois,
  ouvrages jamais empruntés, export complet dans `rapport_AAAA-MM-JJ.txt`.

## Interface graphique Windows (en plus du sujet)

`gui/gui_win32.c` est une seconde façade, écrite avec l'API Win32 seule (aucune bibliothèque externe).
Elle remplace `main.c` et `menu.c` et réutilise tous les autres modules : c'est l'intérêt d'avoir
séparé les traitements de l'affichage. L'application console reste la version de référence.

- Sept onglets : Catalogue, Adhérents, Emprunts, Réservations, Historique, Fidélité, Statistiques.
- Onglet Fidélité : classement des lecteurs ou historique des récompenses, meilleur lecteur d'un mois,
  « Attribuer un prix » (texte libre) et « Offrir un livre » (un exemplaire donné au gagnant).
- Onglet Adhérents : boutons « Liste noire +/- » et « Recommandations ». Un retour demande la note du livre.
- Onglet Statistiques : classements, livres les mieux notés, récompenses, liste noire.
- On sélectionne une ligne, puis on clique sur un bouton d'action ; les saisies passent par un petit formulaire.
- « Annuler la dernière opération » et « Date simulée... » sont toujours disponibles en bas de la fenêtre.
- L'état de l'application est une structure attachée à la fenêtre : toujours aucune variable globale.
- Non disponibles dans l'interface graphique (à faire dans la console) : suppression et changement
  d'état d'un exemplaire, filtres de l'historique, notation d'un livre en dehors d'un retour.
- L'exécutable cherche `data/` dans son dossier, puis dans les dossiers parents : il peut être lancé
  par double-clic depuis `bin/`.

## Données de démonstration

15 ouvrages, 25 exemplaires, 8 adhérents (n° 5 suspendu avec 6 DT d'amende, n° 6 expiré et sur la liste
noire), 6 emprunts en cours dont 2 en retard au 07/12/2026, 10 emprunts terminés et notés, 2 récompenses
(septembre et octobre 2026). « Le Langage C pas à pas »
(`9789938000016`) a ses 2 exemplaires empruntés et une file de 2 réservations.

## Limites

- Recherches en O(n) dans les listes : acceptable pour quelques milliers d'ouvrages, pas pour une très grande base.
- La pile d'annulation est limitée à la session et à 20 opérations : elle n'est pas sauvegardée, car annuler
  une opération d'une session précédente alors que les données ont pu changer serait risqué.
- Annuler un emprunt qui avait servi une réservation ne recrée pas cette réservation.
- Les suppressions, les modifications, les renouvellements, les évaluations, les prix et la liste noire ne sont pas annulables.
- Annuler un emprunt ou un retour ne retire pas la note ni la ligne de pénalité déjà inscrites dans l'historique.
- La recommandation ne tient compte que des catégories et des notes, pas des auteurs.
- La sauvegarde complète après chaque opération est simple et sûre, mais serait lente sur une très grande base.
- En fin d'entrée (Ctrl+D), le programme s'arrête aussitôt ; rien n'est perdu puisque tout est déjà sauvegardé.
