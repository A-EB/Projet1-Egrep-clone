#ifndef EGREP_CLONE_H
#define EGREP_CLONE_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <sys/types.h>

/* ==========================================
 * MACROS (Issues de RegEx.java / automata.py)
 * ========================================== */
#define CONCAT            0xC04CA7
#define ETOILE            0xE7011E
#define PLUS              0x9105
#define ALTERN            0xA17E54
#define PROTECTION        0xBADDAD
#define PARENTHESEOUVRANT 0x16641664
#define PARENTHESEFERMANT 0x51515151
#define DOT               0xD07
#define EPSILON           -1

#define MAX_ETATS_AFN     256
#define MAX_ETATS_AFD     512
#define TAILLE_HACHAGE    127

typedef struct {
    size_t debut;
    size_t fin;
} Intervalle;

typedef struct {
    Intervalle *donnees;
    size_t taille;
    size_t capacite;
} ListeCorrespondances;

/* ==========================================
 * ÉTAPE 1 : ARBRE SYNTAXIQUE (ArbreRegEx)
 * ========================================== */
typedef struct ArbreRegEx {
    int racine;
    struct ArbreRegEx **sous_arbres;
    int nb_sous_arbres;
} ArbreRegEx;

/* ==========================================
 * ÉTAPE 2 : AFN-ε PAR LISTES D'ADJACENCE
 * ========================================== */
typedef struct TransitionAFN {
    int symbole;                 /* Caractère ASCII, DOT, ou EPSILON (-1) */
    int etat_cible;              /* État d'arrivée de la transition */
    struct TransitionAFN *suiv;  /* Maillon suivant dans la liste chaînée */
} TransitionAFN;

typedef struct {
    int nombre_etats;
    int etat_initial;
    int etat_acceptant;
    TransitionAFN *transitions[MAX_ETATS_AFN]; /* Liste chaînée par état */
} AutomateAFNEpsilon;

/* ==========================================
 * ÉTAPE 3 : TABLE DE HACHAGE DES SOUS-ENSEMBLES
 * ========================================== */
typedef struct {
    bool present[MAX_ETATS_AFN]; /* present[i] == true si l'état i est dans l'ensemble */
} SousEnsembleEtats;

typedef struct EntreeHachage {
    SousEnsembleEtats sous_ensemble; /* Clé : le sous-ensemble d'états de l'AFN */
    int id_etat_afd;                 /* Valeur : le numéro d'état correspondant dans l'AFD */
    struct EntreeHachage *suiv;      /* Gestion des collisions par chaînage */
} EntreeHachage;

typedef struct {
    EntreeHachage *alveoles[TAILLE_HACHAGE];
} TableHachageSousEnsembles;

/* ==========================================
 * ÉTAPES 3 & 4 : AFD & AFD MINIMISÉ
 * ========================================== */
typedef struct {
    int nombre_etats;
    int etat_initial;
    bool est_acceptant[MAX_ETATS_AFD];
    int transitions[MAX_ETATS_AFD][256];
} AutomateDeterministe;

/* Prototypes - Utilitaires de correspondances */
void init_correspondances(ListeCorrespondances *liste);
void ajouter_correspondance(ListeCorrespondances *liste, size_t debut, size_t fin);
void liberer_correspondances(ListeCorrespondances *liste);
char *lire_fichier_complet(const char *chemin, size_t *taille_sortie);

/* Prototypes - Séance 1 (automata.c) */
bool est_concatenation_litterale(const char *motif);
char *retirer_echappement_litteral(const char *motif);
ArbreRegEx *analyser_expression_reguliere_vers_ast(const char *motif);
void liberer_arbre(ArbreRegEx *arbre);
bool compiler_expression_reguliere(const char *motif, AutomateDeterministe *afd_sortie);
void trouver_correspondances(const char *texte, size_t longueur_texte, const AutomateDeterministe *automate, ListeCorrespondances *correspondances);

/* Prototypes - Séance 2 (kmp.c) */
int *etape1(const char *motif, int longueur_motif);
bool *etape2(const char *motif, const int *tableau_sauts, int longueur_motif);
int *etape3(const int *tableau_sauts, const bool *replis_redondants, int longueur_motif);
void recherche_kmp(const char *texte, size_t longueur_texte, const char *motif, int longueur_motif, const int *tableau_optimise, ListeCorrespondances *correspondances);

#endif