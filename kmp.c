#include "egrep_clone.h"

int *etape1(const char *motif, int longueur_motif) {
    if (longueur_motif <= 0) return NULL;
    int *tableau_sauts = calloc(longueur_motif, sizeof(int));
    tableau_sauts[0] = -1;
    if (longueur_motif == 1) return tableau_sauts;

    tableau_sauts[1] = 0;
    int position = 2;
    int candidat = 0;

    while (position < longueur_motif) {
        if (motif[position - 1] == motif[candidat]) {
            candidat++;
            tableau_sauts[position] = candidat;
            position++;
        } else if (candidat > 0) {
            candidat = tableau_sauts[candidat];
        } else {
            tableau_sauts[position] = 0;
            position++;
        }
    }
    return tableau_sauts;
}

bool *etape2(const char *motif, const int *tableau_sauts, int longueur_motif) {
    if (longueur_motif <= 0) return NULL;
    bool *replis_redondants = calloc(longueur_motif, sizeof(bool));
    for (int position = 0; position < longueur_motif; position++) {
        int indice_repli = tableau_sauts[position];
        if (indice_repli >= 0 && motif[position] == motif[indice_repli]) {
            replis_redondants[position] = true;
        }
    }
    return replis_redondants;
}

int *etape3(const int *tableau_sauts, const bool *replis_redondants, int longueur_motif) {
    if (longueur_motif <= 0) return NULL;
    int *tableau_optimise = malloc(longueur_motif * sizeof(int));
    memcpy(tableau_optimise, tableau_sauts, longueur_motif * sizeof(int));

    for (int position = 0; position < longueur_motif; position++) {
        if (replis_redondants[position]) {
            tableau_optimise[position] = tableau_optimise[tableau_sauts[position]];
        }
    }
    return tableau_optimise;
}

void recherche_kmp(const char *texte, size_t longueur_texte, const char *motif, int longueur_motif, const int *tableau_optimise, ListeCorrespondances *correspondances) {
    size_t index_texte = 0;
    int index_motif = 0;
    char premier_car = motif[0];

    while (index_texte < longueur_texte) {
        /* Optimisation de l'état 0 : tant qu'aucun préfixe n'est engagé (index_motif == 0),
         * on saute directement au prochain caractère égal à motif[0] au lieu de faire
         * un aller-retour inutile par index_motif = -1. */
        if (index_motif == 0) {
            const char *prochain = memchr(texte + index_texte, premier_car, longueur_texte - index_texte);
            if (!prochain) break;
            index_texte = (size_t)(prochain - texte) + 1;
            if (longueur_motif == 1) {
                ajouter_correspondance(correspondances, index_texte - 1, index_texte);
            } else {
                index_motif = 1;
            }
            continue;
        }

        if (index_motif == -1 || texte[index_texte] == motif[index_motif]) {
            index_texte++;
            index_motif++;
            if (index_motif == longueur_motif) {
                size_t debut = index_texte - (size_t)longueur_motif;
                ajouter_correspondance(correspondances, debut, debut + (size_t)longueur_motif);
                index_motif = 0;
            }
        } else {
            index_motif = tableau_optimise[index_motif];
        }
    }
}