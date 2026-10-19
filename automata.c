#include "egrep_clone.h"

void init_correspondances(ListeCorrespondances *liste) {
    liste->taille = 0;
    liste->capacite = 128;
    liste->donnees = malloc(liste->capacite * sizeof(Intervalle));
}

void ajouter_correspondance(ListeCorrespondances *liste, size_t debut, size_t fin) {
    if (liste->taille >= liste->capacite) {
        liste->capacite *= 2;
        liste->donnees = realloc(liste->donnees, liste->capacite * sizeof(Intervalle));
    }
    liste->donnees[liste->taille].debut = debut;
    liste->donnees[liste->taille].fin = fin;
    liste->taille++;
}

void liberer_correspondances(ListeCorrespondances *liste) {
    free(liste->donnees);
    liste->donnees = NULL;
    liste->taille = 0;
    liste->capacite = 0;
}

char *lire_fichier_complet(const char *chemin, size_t *taille_sortie) {
    FILE *f = fopen(chemin, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long taille = ftell(f);
    if (taille < 0) { fclose(f); return NULL; }
    rewind(f);
    char *buffer = malloc((size_t)taille + 1);
    if (!buffer) { fclose(f); return NULL; }
    size_t lu = fread(buffer, 1, (size_t)taille, f);
    buffer[lu] = '\0';
    fclose(f);
    if (taille_sortie) *taille_sortie = lu;
    return buffer;
}

/* ==========================================
 * ÉTAPE 0 : AIDE AU CHOIX ENTRE KMP ET AUTOMATE
 * ========================================== */
bool est_concatenation_litterale(const char *motif) {
    for (size_t i = 0; motif[i] != '\0'; i++) {
        if (motif[i] == '\\') {
            if (motif[i + 1] != '\0') i++;
            continue;
        }
        if (strchr("()|*+.", motif[i]) != NULL) {
            return false;
        }
    }
    return true;
}

char *retirer_echappement_litteral(const char *motif) {
    size_t n = strlen(motif);
    char *resultat = malloc(n + 1);
    size_t j = 0;
    for (size_t i = 0; i < n; i++) {
        if (motif[i] == '\\' && i + 1 < n) {
            resultat[j++] = motif[++i];
        } else {
            resultat[j++] = motif[i];
        }
    }
    resultat[j] = '\0';
    return resultat;
}

/* ==========================================
 * ÉTAPE 1 : ARBRE SYNTAXIQUE ABSTRAIT (AST)
 * ========================================== */
static ArbreRegEx *creer_noeud(int racine, int nb_enfants, ArbreRegEx *e1, ArbreRegEx *e2) {
    ArbreRegEx *noeud = malloc(sizeof(ArbreRegEx));
    noeud->racine = racine;
    noeud->nb_sous_arbres = nb_enfants;
    if (nb_enfants > 0) {
        noeud->sous_arbres = malloc(nb_enfants * sizeof(ArbreRegEx *));
        noeud->sous_arbres[0] = e1;
        if (nb_enfants > 1) noeud->sous_arbres[1] = e2;
    } else {
        noeud->sous_arbres = NULL;
    }
    return noeud;
}

void liberer_arbre(ArbreRegEx *arbre) {
    if (!arbre) return;
    for (int i = 0; i < arbre->nb_sous_arbres; i++) {
        liberer_arbre(arbre->sous_arbres[i]);
    }
    free(arbre->sous_arbres);
    free(arbre);
}

static int caractere_vers_racine(char c) {
    if (c == '.') return DOT;
    if (c == '*') return ETOILE;
    if (c == '+') return PLUS;
    if (c == '|') return ALTERN;
    if (c == '(') return PARENTHESEOUVRANT;
    if (c == ')') return PARENTHESEFERMANT;
    return (unsigned char)c;
}

static ArbreRegEx *retirer_protection(ArbreRegEx *arbre) {
    if (!arbre) return NULL;
    if (arbre->racine == PROTECTION) {
        ArbreRegEx *enfant = arbre->sous_arbres[0];
        free(arbre->sous_arbres);
        free(arbre);
        return retirer_protection(enfant);
    }
    for (int i = 0; i < arbre->nb_sous_arbres; i++) {
        arbre->sous_arbres[i] = retirer_protection(arbre->sous_arbres[i]);
    }
    return arbre;
}

static bool contient_parenthese(ArbreRegEx **arbres, int n) {
    for (int i = 0; i < n; i++)
        if (arbres[i]->racine == PARENTHESEFERMANT || arbres[i]->racine == PARENTHESEOUVRANT)
            return true;
    return false;
}

static bool contient_unaires(ArbreRegEx **arbres, int n) {
    for (int i = 0; i < n; i++)
        if ((arbres[i]->racine == ETOILE || arbres[i]->racine == PLUS) && arbres[i]->nb_sous_arbres == 0)
            return true;
    return false;
}

static bool contient_concat(ArbreRegEx **arbres, int n) {
    bool premier = false;
    for (int i = 0; i < n; i++) {
        if (!premier && arbres[i]->racine != ALTERN) { premier = true; continue; }
        if (premier) {
            if (arbres[i]->racine != ALTERN) return true;
            premier = false;
        }
    }
    return false;
}

static bool contient_altern(ArbreRegEx **arbres, int n) {
    for (int i = 0; i < n; i++)
        if (arbres[i]->racine == ALTERN && arbres[i]->nb_sous_arbres == 0)
            return true;
    return false;
}

static ArbreRegEx *analyser_liste_arbres(ArbreRegEx **liste, int n);

static bool traiter_parenthese(ArbreRegEx ***p_arbres, int *p_n) {
    ArbreRegEx **arbres = *p_arbres;
    int n = *p_n;
    ArbreRegEx **res = malloc(n * sizeof(ArbreRegEx *));
    int r_len = 0;
    bool trouve = false;

    for (int i = 0; i < n; i++) {
        if (!trouve && arbres[i]->racine == PARENTHESEFERMANT) {
            liberer_arbre(arbres[i]);
            bool termine = false;
            ArbreRegEx **contenu = malloc(n * sizeof(ArbreRegEx *));
            int c_len = 0;
            while (!termine && r_len > 0) {
                if (res[r_len - 1]->racine == PARENTHESEOUVRANT) {
                    termine = true;
                    liberer_arbre(res[--r_len]);
                } else {
                    contenu[c_len++] = res[--r_len];
                }
            }
            if (!termine || c_len == 0) {
                for (int k = 0; k < c_len; k++) liberer_arbre(contenu[k]);
                free(contenu);
                for (int k = 0; k < r_len; k++) liberer_arbre(res[k]);
                for (int k = i + 1; k < n; k++) liberer_arbre(arbres[k]);
                free(res); free(arbres);
                return false;
            }
            /* Remettre le contenu dans l'ordre */
            for (int k = 0; k < c_len / 2; k++) {
                ArbreRegEx *tmp = contenu[k];
                contenu[k] = contenu[c_len - 1 - k];
                contenu[c_len - 1 - k] = tmp;
            }
            ArbreRegEx *interne = analyser_liste_arbres(contenu, c_len);
            if (!interne) {
                for (int k = 0; k < r_len; k++) liberer_arbre(res[k]);
                for (int k = i + 1; k < n; k++) liberer_arbre(arbres[k]);
                free(res); free(arbres);
                return false;
            }
            res[r_len++] = creer_noeud(PROTECTION, 1, interne, NULL);
            trouve = true;
        } else {
            res[r_len++] = arbres[i];
        }
    }
    free(arbres);
    if (!trouve) {
        for (int k = 0; k < r_len; k++) liberer_arbre(res[k]);
        free(res);
        return false;
    }
    *p_arbres = res;
    *p_n = r_len;
    return true;
}

static bool traiter_unaires(ArbreRegEx ***p_arbres, int *p_n) {
    ArbreRegEx **arbres = *p_arbres;
    int n = *p_n;
    ArbreRegEx **res = malloc(n * sizeof(ArbreRegEx *));
    int r_len = 0;
    bool trouve = false;

    for (int i = 0; i < n; i++) {
        if (!trouve && (arbres[i]->racine == ETOILE || arbres[i]->racine == PLUS) && arbres[i]->nb_sous_arbres == 0) {
            if (r_len == 0) {
                for (int k = i; k < n; k++) liberer_arbre(arbres[k]);
                free(res); free(arbres);
                return false;
            }
            trouve = true;
            int op = arbres[i]->racine;
            liberer_arbre(arbres[i]);
            ArbreRegEx *dernier = res[--r_len];
            res[r_len++] = creer_noeud(op, 1, dernier, NULL);
        } else {
            res[r_len++] = arbres[i];
        }
    }
    free(arbres);
    *p_arbres = res;
    *p_n = r_len;
    return true;
}

static bool traiter_concat(ArbreRegEx ***p_arbres, int *p_n) {
    ArbreRegEx **arbres = *p_arbres;
    int n = *p_n;
    ArbreRegEx **res = malloc(n * sizeof(ArbreRegEx *));
    int r_len = 0;
    bool trouve = false;
    bool premier = false;

    for (int i = 0; i < n; i++) {
        if (!trouve && !premier && arbres[i]->racine != ALTERN) {
            premier = true;
            res[r_len++] = arbres[i];
        } else if (!trouve && premier && arbres[i]->racine == ALTERN) {
            premier = false;
            res[r_len++] = arbres[i];
        } else if (!trouve && premier && arbres[i]->racine != ALTERN) {
            trouve = true;
            ArbreRegEx *dernier = res[--r_len];
            res[r_len++] = creer_noeud(CONCAT, 2, dernier, arbres[i]);
        } else {
            res[r_len++] = arbres[i];
        }
    }
    free(arbres);
    *p_arbres = res;
    *p_n = r_len;
    return true;
}

static bool traiter_altern(ArbreRegEx ***p_arbres, int *p_n) {
    ArbreRegEx **arbres = *p_arbres;
    int n = *p_n;
    ArbreRegEx **res = malloc(n * sizeof(ArbreRegEx *));
    int r_len = 0;
    bool trouve = false;
    bool termine = false;
    ArbreRegEx *gauche = NULL;

    for (int i = 0; i < n; i++) {
        if (!trouve && arbres[i]->racine == ALTERN && arbres[i]->nb_sous_arbres == 0) {
            if (r_len == 0) {
                for (int k = i; k < n; k++) liberer_arbre(arbres[k]);
                free(res); free(arbres);
                return false;
            }
            trouve = true;
            liberer_arbre(arbres[i]);
            gauche = res[--r_len];
        } else if (trouve && !termine) {
            termine = true;
            res[r_len++] = creer_noeud(ALTERN, 2, gauche, arbres[i]);
        } else {
            res[r_len++] = arbres[i];
        }
    }
    free(arbres);
    if (trouve && !termine) {
        if (gauche) liberer_arbre(gauche);
        for (int k = 0; k < r_len; k++) liberer_arbre(res[k]);
        free(res);
        return false;
    }
    *p_arbres = res;
    *p_n = r_len;
    return true;
}

static ArbreRegEx *analyser_liste_arbres(ArbreRegEx **liste, int n) {
    while (contient_parenthese(liste, n))
        if (!traiter_parenthese(&liste, &n)) return NULL;
    while (contient_unaires(liste, n))
        if (!traiter_unaires(&liste, &n)) return NULL;
    while (contient_concat(liste, n))
        if (!traiter_concat(&liste, &n)) return NULL;
    while (contient_altern(liste, n))
        if (!traiter_altern(&liste, &n)) return NULL;

    if (n != 1) {
        for (int i = 0; i < n; i++) liberer_arbre(liste[i]);
        free(liste);
        return NULL;
    }
    ArbreRegEx *racine = liste[0];
    free(liste);
    return racine;
}

ArbreRegEx *analyser_expression_reguliere_vers_ast(const char *motif) {
    if (!motif || motif[0] == '\0') return NULL;
    size_t len = strlen(motif);
    ArbreRegEx **liste = malloc(len * sizeof(ArbreRegEx *));
    int n = 0;

    for (size_t i = 0; i < len; i++) {
        if (motif[i] == '\\') {
            if (i + 1 >= len) {
                for (int k = 0; k < n; k++) liberer_arbre(liste[k]);
                free(liste);
                return NULL;
            }
            ArbreRegEx *feuille = creer_noeud((unsigned char)motif[++i], 0, NULL, NULL);
            liste[n++] = creer_noeud(PROTECTION, 1, feuille, NULL);
        } else {
            liste[n++] = creer_noeud(caractere_vers_racine(motif[i]), 0, NULL, NULL);
        }
    }
    ArbreRegEx *brut = analyser_liste_arbres(liste, n);
    if (!brut) return NULL;
    return retirer_protection(brut);
}

/* ==========================================
 * ÉTAPE 2 : AFN-ε D'AHO-ULLMAN
 * ========================================== */
static int nouvel_etat_afn(AutomateAFNEpsilon *afn) {
    int s = afn->nombre_etats++;
    afn->epsilon[s] = 0ULL;
    afn->trans_symbole[s] = -1;
    afn->trans_cible[s] = 0ULL;
    return s;
}

static void construire_afn_recursif(const ArbreRegEx *noeud, AutomateAFNEpsilon *afn, int *depart, int *arrivee) {
    if (noeud->nb_sous_arbres == 0) {
        int s = nouvel_etat_afn(afn);
        int f = nouvel_etat_afn(afn);
        afn->trans_symbole[s] = noeud->racine;
        afn->trans_cible[s] |= (1ULL << f);
        *depart = s; *arrivee = f;
        return;
    }
    if (noeud->racine == CONCAT) {
        int sg, fg, sd, fd;
        construire_afn_recursif(noeud->sous_arbres[0], afn, &sg, &fg);
        construire_afn_recursif(noeud->sous_arbres[1], afn, &sd, &fd);
        afn->epsilon[fg] |= (1ULL << sd);
        *depart = sg; *arrivee = fd;
    } else if (noeud->racine == ALTERN) {
        int s = nouvel_etat_afn(afn);
        int f = nouvel_etat_afn(afn);
        int sg, fg, sd, fd;
        construire_afn_recursif(noeud->sous_arbres[0], afn, &sg, &fg);
        construire_afn_recursif(noeud->sous_arbres[1], afn, &sd, &fd);
        afn->epsilon[s] |= (1ULL << sg) | (1ULL << sd);
        afn->epsilon[fg] |= (1ULL << f);
        afn->epsilon[fd] |= (1ULL << f);
        *depart = s; *arrivee = f;
    } else if (noeud->racine == ETOILE) {
        int s = nouvel_etat_afn(afn);
        int f = nouvel_etat_afn(afn);
        int se, fe;
        construire_afn_recursif(noeud->sous_arbres[0], afn, &se, &fe);
        afn->epsilon[s] |= (1ULL << se) | (1ULL << f);
        afn->epsilon[fe] |= (1ULL << se) | (1ULL << f);
        *depart = s; *arrivee = f;
    } else if (noeud->racine == PLUS) {
        int s = nouvel_etat_afn(afn);
        int f = nouvel_etat_afn(afn);
        int se, fe;
        construire_afn_recursif(noeud->sous_arbres[0], afn, &se, &fe);
        afn->epsilon[s] |= (1ULL << se);
        afn->epsilon[fe] |= (1ULL << se) | (1ULL << f);
        *depart = s; *arrivee = f;
    }
}

/* ==========================================
 * ÉTAPE 3 : DÉTERMINISATION (SOUS-ENSEMBLES)
 * ========================================== */
static uint64_t fermeture_epsilon(const AutomateAFNEpsilon *afn, uint64_t etats) {
    uint64_t fermeture = etats;
    uint64_t pile = etats;
    while (pile) {
        int u = __builtin_ctzll(pile);
        pile &= ~(1ULL << u);
        uint64_t suivants = afn->epsilon[u] & ~fermeture;
        fermeture |= suivants;
        pile |= suivants;
    }
    return fermeture;
}

static void determiner_automate(const AutomateAFNEpsilon *afn, AutomateDeterministe *afd) {
    uint64_t sous_ensembles[MAX_ETATS_AFD];
    int nb_afd = 0;

    uint64_t init_set = fermeture_epsilon(afn, 1ULL << afn->etat_initial);
    sous_ensembles[nb_afd++] = init_set;
    afd->etat_initial = 0;

    for (int i = 0; i < MAX_ETATS_AFD; i++) {
        afd->est_acceptant[i] = false;
        for (int c = 0; c < 256; c++) afd->transitions[i][c] = -1;
    }
    afd->est_acceptant[0] = ((init_set & (1ULL << afn->etat_acceptant)) != 0);

    for (int curr = 0; curr < nb_afd; curr++) {
        uint64_t ens = sous_ensembles[curr];
        for (int c = 0; c < 256; c++) {
            if (c == '\n') continue;
            uint64_t cibles = 0ULL;
            uint64_t temp = ens;
            while (temp) {
                int u = __builtin_ctzll(temp);
                temp &= ~(1ULL << u);
                if (afn->trans_symbole[u] == c || afn->trans_symbole[u] == DOT) {
                    cibles |= afn->trans_cible[u];
                }
            }
            if (!cibles) continue;
            uint64_t suiv = fermeture_epsilon(afn, cibles);
            int id_suiv = -1;
            for (int k = 0; k < nb_afd; k++) {
                if (sous_ensembles[k] == suiv) { id_suiv = k; break; }
            }
            if (id_suiv == -1 && nb_afd < MAX_ETATS_AFD) {
                id_suiv = nb_afd++;
                sous_ensembles[id_suiv] = suiv;
                afd->est_acceptant[id_suiv] = ((suiv & (1ULL << afn->etat_acceptant)) != 0);
            }
            afd->transitions[curr][c] = id_suiv;
        }
    }
    afd->nombre_etats = nb_afd;
}

/* ==========================================
 * ÉTAPE 4 : MINIMISATION DE L'AFD (MOORE)
 * ========================================== */
static void minimiser_automate(const AutomateDeterministe *afd, AutomateDeterministe *min_afd) {
    int n = afd->nombre_etats;
    if (n <= 1) { *min_afd = *afd; return; }

    int groupe[MAX_ETATS_AFD];
    for (int s = 0; s < n; s++) {
        groupe[s] = afd->est_acceptant[s] ? 1 : 0;
    }

    int nb_groupes = 2;
    while (true) {
        int nouv_groupe[MAX_ETATS_AFD];
        int rep[MAX_ETATS_AFD];
        int compteur_groupes = 0;

        for (int s = 0; s < n; s++) {
            int trouve_g = -1;
            for (int g = 0; g < compteur_groupes; g++) {
                int r = rep[g];
                if (groupe[s] != groupe[r]) continue;
                bool meme_signature = true;
                for (int c = 0; c < 256; c++) {
                    int ts = afd->transitions[s][c];
                    int tr = afd->transitions[r][c];
                    int gs = (ts == -1) ? -1 : groupe[ts];
                    int gr = (tr == -1) ? -1 : groupe[tr];
                    if (gs != gr) { meme_signature = false; break; }
                }
                if (meme_signature) { trouve_g = g; break; }
            }
            if (trouve_g == -1) {
                trouve_g = compteur_groupes++;
                rep[trouve_g] = s;
            }
            nouv_groupe[s] = trouve_g;
        }

        memcpy(groupe, nouv_groupe, n * sizeof(int));
        if (compteur_groupes == nb_groupes) break;
        nb_groupes = compteur_groupes;
    }

    min_afd->nombre_etats = nb_groupes;
    min_afd->etat_initial = groupe[afd->etat_initial];
    for (int g = 0; g < nb_groupes; g++) {
        min_afd->est_acceptant[g] = false;
        for (int c = 0; c < 256; c++) min_afd->transitions[g][c] = -1;
    }
    for (int s = 0; s < n; s++) {
        int g = groupe[s];
        if (afd->est_acceptant[s]) min_afd->est_acceptant[g] = true;
        for (int c = 0; c < 256; c++) {
            int t = afd->transitions[s][c];
            if (t != -1) min_afd->transitions[g][c] = groupe[t];
        }
    }
}

bool compiler_expression_reguliere(const char *motif, AutomateDeterministe *afd_sortie) {
    ArbreRegEx *arbre = analyser_expression_reguliere_vers_ast(motif);
    if (!arbre) return false;

    AutomateAFNEpsilon afn;
    afn.nombre_etats = 0;
    construire_afn_recursif(arbre, &afn, &afn.etat_initial, &afn.etat_acceptant);
    liberer_arbre(arbre);

    AutomateDeterministe afd_brut;
    determiner_automate(&afn, &afd_brut);
    minimiser_automate(&afd_brut, afd_sortie);
    return true;
}

/* ==========================================
 * ÉTAPE 5 : RECHERCHE DANS LE TEXTE AVEC AFD
 * ========================================== */
void trouver_correspondances(const char *texte, size_t longueur_texte, const AutomateDeterministe *automate, ListeCorrespondances *correspondances) {
    size_t position_depart = 0;
    int etat_init = automate->etat_initial;
    bool init_acceptant = automate->est_acceptant[etat_init];
    const int *trans_init = automate->transitions[etat_init];

    while (position_depart < longueur_texte) {
        unsigned char premier_car = (unsigned char)texte[position_depart];

        if (!init_acceptant) {
            if (premier_car == '\n' || trans_init[premier_car] == -1) {
                position_depart++;
                continue;
            }
        }

        int etat_courant = etat_init;
        ssize_t derniere_pos_accept = init_acceptant ? (ssize_t)position_depart : -1;
        size_t position_lecture = position_depart;

        while (position_lecture < longueur_texte) {
            unsigned char c = (unsigned char)texte[position_lecture];
            if (c == '\n') break;

            int suivant = automate->transitions[etat_courant][c];
            if (suivant == -1) break;

            etat_courant = suivant;
            position_lecture++;
            if (automate->est_acceptant[etat_courant]) {
                derniere_pos_accept = (ssize_t)position_lecture;
            }
        }

        if (derniere_pos_accept != -1) {
            ajouter_correspondance(correspondances, position_depart, (size_t)derniere_pos_accept);
            size_t prochain = (size_t)derniere_pos_accept;
            position_depart = (prochain > position_depart) ? prochain : position_depart + 1;
        } else {
            position_depart++;
        }
    }
}