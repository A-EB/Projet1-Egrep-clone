#include "egrep_clone.h"
#include <dirent.h>
#include <sys/stat.h>

#define MAX_FICHIERS_MENU 128

typedef struct {
    char chemin[1024];
    char nom[1024];
} FichierMenu;

// Fonction récursive pour lister tous les .txt dans Data/
static void lister_fichiers_rec(const char *courant, FichierMenu *fichiers, int *nb) {
    DIR *dir = opendir(courant);
    if (!dir) return;
    struct dirent *entree;
    while ((entree = readdir(dir)) != NULL) {
        if (strcmp(entree->d_name, ".") == 0 || strcmp(entree->d_name, "..") == 0) continue;
        char chemin[1024];
        snprintf(chemin, sizeof(chemin), "%s/%s", courant, entree->d_name);
        struct stat st;
        if (stat(chemin, &st) == -1) continue;
        if (S_ISDIR(st.st_mode)) {
            lister_fichiers_rec(chemin, fichiers, nb);
        } else if (S_ISREG(st.st_mode)) {
            size_t len = strlen(entree->d_name);
            if (len >= 4 && strcmp(entree->d_name + len - 4, ".txt") == 0) {
                if (*nb < MAX_FICHIERS_MENU) {
                    snprintf(fichiers[*nb].chemin, sizeof(fichiers[*nb].chemin), "%s", chemin);
                    const char *rel = chemin;
                    if (strncmp(chemin, "Data/", 5) == 0) rel = chemin + 5;
                    snprintf(fichiers[*nb].nom, sizeof(fichiers[*nb].nom), "%s", rel);
                    (*nb)++;
                }
            }
        }
    }
    closedir(dir);
}

int choisir_fichier(char *chemin_sortie, size_t taille_max) {
    FichierMenu fichiers[MAX_FICHIERS_MENU];
    int nb_fichiers = 0;

    lister_fichiers_rec("Data", fichiers, &nb_fichiers);

    if (nb_fichiers == 0) {
        printf("\n[Erreur] Aucun fichier .txt trouvé dans le dossier 'Data/'.\n");
        return 0;
    }

    printf("\n--- Liste des fichiers texte disponibles ---\n");
    for (int i = 0; i < nb_fichiers; i++) {
        printf(" [%d] %s\n", i + 1, fichiers[i].nom);
    }
    printf("--------------------------------------------\n");
    printf("Choisissez un numéro (1-%d) : ", nb_fichiers);

    int choix = 0;
    if (scanf("%d", &choix) != 1 || choix < 1 || choix > nb_fichiers) {
        printf("[Erreur] Choix invalide.\n");
        return 0;
    }

    snprintf(chemin_sortie, taille_max, "%s", fichiers[choix - 1].chemin);
    return 1;
}

int choisir_fichier_csv(char *chemin_sortie, size_t taille_max) {
    FichierMenu fichiers[MAX_FICHIERS_MENU];
    int nb_fichiers = 0;

    DIR *dir = opendir(".");
    if (!dir) return 0;
    struct dirent *entree;
    while ((entree = readdir(dir)) != NULL) {
        size_t len = strlen(entree->d_name);
        if (len >= 4 && strcmp(entree->d_name + len - 4, ".csv") == 0) {
            if (nb_fichiers < MAX_FICHIERS_MENU) {
                snprintf(fichiers[nb_fichiers].chemin, sizeof(fichiers[nb_fichiers].chemin), "%s", entree->d_name);
                snprintf(fichiers[nb_fichiers].nom, sizeof(fichiers[nb_fichiers].nom), "%s", entree->d_name);
                nb_fichiers++;
            }
        }
    }
    closedir(dir);

    if (nb_fichiers == 0) {
        printf("\n[Erreur] Aucun fichier .csv trouvé. Lancez d'abord l'option [3] Benchmark !\n");
        return 0;
    }

    printf("\n--- Liste des fichiers CSV de résultats ---\n");
    for (int i = 0; i < nb_fichiers; i++) {
        printf(" [%d] %s\n", i + 1, fichiers[i].nom);
    }
    printf("-------------------------------------------\n");
    printf("Choisissez un fichier CSV (1-%d) : ", nb_fichiers);

    int choix = 0;
    if (scanf("%d", &choix) != 1 || choix < 1 || choix > nb_fichiers) {
        printf("[Erreur] Choix invalide.\n");
        return 0;
    }

    snprintf(chemin_sortie, taille_max, "%s", fichiers[choix - 1].chemin);
    return 1;
}

void afficher_menu(void) {
    printf("\n============================================================\n");
    printf("          PROJET 1 DAAR : CLONE DE EGREP (M2 RES)           \n");
    printf("============================================================\n");
    printf(" [1] Rechercher par Expression Régulière (Séance 1 - AFD)\n");
    printf(" [2] Rechercher par Motif Littéral (Séance 2 - KMP)\n");
    printf(" [3] Lancer le Benchmark complet (KMP vs AFD vs egrep)\n");
    printf(" [4] Générer et afficher les Graphes depuis un CSV\n");
    printf(" [5] Quitter\n");
    printf("------------------------------------------------------------\n");
    printf("Votre choix (1-5) : ");
}

void executer_recherche(bool forcer_afd) {
    char motif[256];
    char chemin_fichier[1024];

    printf("\n--- %s ---\n", forcer_afd ? "Recherche RegEx (AFD)" : "Recherche Littérale (KMP)");
    printf("Entrez le motif : ");
    if (scanf(" %[^\n]", motif) != 1) return;

    if (!choisir_fichier(chemin_fichier, sizeof(chemin_fichier))) {
        return;
    }

    printf("\nAnalyse du fichier '%s'...\n", chemin_fichier);
    size_t longueur_texte = 0;
    char *texte_complet = lire_fichier_complet(chemin_fichier, &longueur_texte);
    if (!texte_complet) {
        fprintf(stderr, "Erreur : Impossible d'ouvrir ou de lire le fichier '%s'.\n", chemin_fichier);
        return;
    }

    ListeCorrespondances correspondances;
    init_correspondances(&correspondances);

    bool utiliser_afd = forcer_afd || !est_concatenation_litterale(motif);

    if (!utiliser_afd) {
        char *motif_litteral = retirer_echappement_litteral(motif);
        int m = (int)strlen(motif_litteral);
        int *tab1 = etape1(motif_litteral, m);
        bool *redondants = etape2(motif_litteral, tab1, m);
        int *tab_opt = etape3(tab1, redondants, m);

        recherche_kmp(texte_complet, longueur_texte, motif_litteral, m, tab_opt, &correspondances);

        free(motif_litteral);
        free(tab1);
        free(redondants);
        free(tab_opt);
    } else {
        AutomateDeterministe afd;
        if (!compiler_expression_reguliere(motif, &afd)) {
            fprintf(stderr, "Erreur : Expression régulière invalide : '%s'\n", motif);
            free(texte_complet);
            liberer_correspondances(&correspondances);
            return;
        }
        trouver_correspondances(texte_complet, longueur_texte, &afd, &correspondances);
    }

    printf("\n[Résultat] Trouvé %zu correspondances.\n\n", correspondances.taille);

    const char *ROUGE = "\033[91m";
    const char *REINITIALISER = "\033[0m";
    size_t derniere_ligne_affichee = (size_t)-1;

    for (size_t i = 0; i < correspondances.taille; i++) {
        size_t debut = correspondances.donnees[i].debut;
        size_t fin = correspondances.donnees[i].fin;

        size_t debut_ligne = debut;
        while (debut_ligne > 0 && texte_complet[debut_ligne - 1] != '\n') {
            debut_ligne--;
        }

        if (debut_ligne == derniere_ligne_affichee) continue;
        derniere_ligne_affichee = debut_ligne;

        size_t fin_ligne = debut;
        while (fin_ligne < longueur_texte && texte_complet[fin_ligne] != '\n') {
            fin_ligne++;
        }

        size_t fin_surlignage = (fin < fin_ligne) ? fin : fin_ligne;

        fwrite(texte_complet + debut_ligne, 1, debut - debut_ligne, stdout);
        fputs(ROUGE, stdout);
        fwrite(texte_complet + debut, 1, fin_surlignage - debut, stdout);
        fputs(REINITIALISER, stdout);
        fwrite(texte_complet + fin_surlignage, 1, fin_ligne - fin_surlignage, stdout);
        fputc('\n', stdout);
    }

    liberer_correspondances(&correspondances);
    free(texte_complet);
}

void lancer_benchmark_interactif(void) {
    char motif[256];
    int iterations = 5;

    printf("\n--- Lancement des Benchmarks ---\n");
    printf("Entrez le motif à tester : ");
    if (scanf(" %[^\n]", motif) != 1) return;

    printf("Nombre d'itérations par fichier (défaut 5) : ");
    if (scanf("%d", &iterations) != 1 || iterations < 2) iterations = 5;

    char commande[1024];
    snprintf(commande, sizeof(commande), "./testbeds --iterations %d \"%s\" benchmark_resultats_menu.csv", iterations, motif);
    
    printf("\nExécution en cours...\n");
    int ret = system(commande);
    if (ret == 0) {
        printf("\n[Succès] Rapport généré dans 'benchmark_resultats_menu.csv' !\n");
    } else {
        printf("\n[Erreur] L'exécution du benchmark a échoué.\n");
    }
}

void afficher_graphes_interactif(void) {
    char chemin_csv[1024];
    if (!choisir_fichier_csv(chemin_csv, sizeof(chemin_csv))) {
        return;
    }

    char commande[1200];
    snprintf(commande, sizeof(commande), "python3 tracer_graphes.py \"%s\"", chemin_csv);
    printf("\nGénération des graphiques pour '%s'...\n", chemin_csv);
    int ret = system(commande);
    if (ret != 0) {
        printf("\n[Erreur] Impossible de générer les graphiques (vérifiez que python3, pandas et matplotlib sont installés).\n");
    }
}

int main(void) {
    int choix = 0;
    do {
        afficher_menu();
        if (scanf("%d", &choix) != 1) {
            printf("Entrée invalide. Sortie.\n");
            break;
        }

        switch (choix) {
            case 1:
                executer_recherche(true);  // Forcer AFD (Séance 1)
                break;
            case 2:
                executer_recherche(false); // KMP / Auto (Séance 2)
                break;
            case 3:
                lancer_benchmark_interactif();
                break;
            case 4:
                afficher_graphes_interactif();
                break;
            case 5:
                printf("\nAu revoir !\n");
                break;
            default:
                printf("\n[Erreur] Choix invalide, veuillez choisir entre 1 et 5.\n");
        }
    } while (choix != 5);

    return EXIT_SUCCESS;
}