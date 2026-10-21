# Projet 1 – Automate & Clone de `egrep` (DAAR)

Ce dépôt contient l'implémentation complète du **Projet 1 de l'UE DAAR** (Master 2 RES, Sorbonne Université). Le projet consiste à développer un moteur de recherche de motifs textuels (*offline*) inspiré de la commande Unix `egrep`, supportant la norme restreinte des expressions régulières ERE (parenthèses, alternatives, concaténations, étoiles de Kleene, opérateur plus et caractères universels) ainsi qu'une stratégie d'accélération par l'algorithme de Knuth-Morris-Pratt (KMP).

---

## 👥 Auteurs
* **Ali El Boukili**
* **Yorgo Younes**

---

## 📁 Structure du Projet

Le projet est entièrement développé en **Langage C (C11)** pour les moteurs de recherche, et en **Python** pour la visualisation graphique des performances :

* `egrep_clone.h` : Fichier d'en-tête regroupant les structures de données (AST, AFN-$\varepsilon$, AFD, tables de transitions), les macros hexadécimales issues du cours et les prototypes.
* `automata.c` : Implémentation du pipeline de la **Séance 1** (AST $\rightarrow$ AFN-ε par Aho-Ullman $\rightarrow$ Déterminisation par sous-ensembles $\rightarrow$ Minimisation de Moore $\rightarrow$ Recherche DFA).
* `kmp.c` : Implémentation du pipeline de la **Séance 2** (Précalcul $C_0$, optimisation des replis redondants et recherche KMP vectorisée avec `memchr`).
* `main.c` : Interface en ligne de commande et **menu interactif** pour le professeur (recherche, sélection de fichiers par numéro, lancement des benchmarks et tracé des graphes).
* `testbeds.c` : Programme de test automatisé mesurant les performances (moyenne et écart-type) de KMP, de l'AFD et de `egrep` sur l'ensemble du corpus Gutenberg.
* `tracer_graphes.py` : Script Python générant les 3 graphiques d'analyse (courbes, diagrammes bâtons avec barres d'erreur et distribution des débits) exigés par l'énoncé.
* `Makefile` : Fichier de compilation optimisée (`-O3`).
* `Data/` : Répertoire contenant les instances de test textuelles (corpus Gutenberg : Alice, Frankenstein, Moby Dick, Shakespeare, Bible, etc.).

---

## 🛠️ Compilation

Le projet dispose d'un `Makefile` configuré avec les drapeaux d'optimisation maximale (`-O3`). Pour compiler l'ensemble des exécutables, exécutez :

```bash
make
```

Cette commande produit deux binaires :
1. `my_egrep` : L'exécutable principal (doté du menu interactif).
2. `testbeds` : Le banc de test pour générer les fichiers CSV de performance.

Pour nettoyer les fichiers objets et binaires :
```bash
make clean
```

---

## 🚀 Guide d'Utilisation

### 1. Mode Interactif (Recommandé pour l'évaluation)
Lancez simplement l'exécutable sans argument pour afficher le menu interactif :
```bash
./my_egrep
```
Le menu vous propose 5 options :
* **[1] Rechercher par Expression Régulière (Séance 1 - AFD)** : Saisissez un motif ERE (ex: `S(a|g|r)+on`) et sélectionnez un fichier dans la liste numérotée affichée automatiquement. Le programme affiche les lignes correspondantes avec un surlignage ANSI rouge (identique à `egrep`).
* **[2] Rechercher par Motif Littéral (Séance 2 - KMP)** : Saisissez un mot littéral (ex: `to be or not to be` ou `holy`) et sélectionnez un fichier par son numéro. Le moteur bascule automatiquement sur KMP.
* **[3] Lancer le Benchmark complet** : Exécute sur tout le corpus de test les algorithmes KMP, AFD et la commande système `egrep` sur plusieurs itérations, calculant la moyenne et l'écart-type, et exporte le tout dans un fichier CSV.
* **[4] Générer et afficher les Graphes depuis un CSV** : Liste les fichiers CSV produits, en sélectionne un par numéro, et trace instantanément la planche de graphiques (Courbes, Barres d'erreur, Fréquences).
* **[5] Quitter**.

### 2. Mode Ligne de Commande (Direct)
Vous pouvez également utiliser le binaire directement en ligne de commande :
```bash
# Recherche littérale (KMP)
./my_egrep "Sargon" Data/Big/bible.txt

# Recherche par expression régulière (AFD - Séance 1)
./my_egrep --regex "S(a|g|r)+on" Data/Big/bible.txt

# Lancer le benchmark pour générer un CSV
./testbeds --iterations 5 "to be or not to be" benchmark_literal.csv
```

---

## 📊 Évaluation des Performances et Rapport

Conformément aux exigences du sujet (50% réalisation, 50% rapport de 5 à 10 pages), le projet intègre un protocole de test rigoureux :
* **Linéarité $O(n)$** : Les mesures expérimentales prouvent que l'automate minimal et KMP parcourent les fichiers avec une complexité strictement linéaire, indépendante du nombre de correspondances.
* **Comparaison KMP vs AFD vs `egrep`** : Le code C montre l'efficacité des tables de saut de KMP, tout en soulignant la robustesse de l'automate de la Séance 1 pour gérer toute la norme ERE.