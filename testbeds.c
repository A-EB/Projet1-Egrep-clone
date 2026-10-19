#define _POSIX_C_SOURCE 200809L
#include "egrep_clone.h"
#include <time.h>
#include <math.h>
#include <dirent.h>
#include <sys/stat.h>

typedef struct {
    char chemin_complet[1024];
    char chemin_relatif[1024];
    size_t taille;
} FichierTest;

static int comparer_fichiers(const void *a, const void *b) {
    const FichierTest *fa = (const FichierTest *)a;
    const FichierTest *fb = (const FichierTest *)b;
    return strcmp(fa->chemin_relatif, fb->chemin_relatif);
}

static void parcourir_dossier(const char *racine, const char *courant, FichierTest **liste, size_t *nb, size_t *cap) {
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
            parcourir_dossier(racine, chemin, liste, nb, cap);
        } else if (S_ISREG(st.st_mode)) {
            size_t len = strlen(entree->d_name);
            if (len >= 4 && strcmp(entree->d_name + len - 4, ".txt") == 0) {
                if (*nb >= *cap) {
                    *cap *= 2;
                    *liste = realloc(*liste, (*cap) * sizeof(FichierTest));
                }
                snprintf((*liste)[*nb].chemin_complet, sizeof((*liste)[*nb].chemin_complet), "%s", chemin);
                const char *rel = chemin + strlen(racine);
                if (*rel == '/') rel++;
                snprintf((*liste)[*nb].chemin_relatif, sizeof((*liste)[*nb].chemin_relatif), "%s", rel);
                (*liste)[*nb].taille = (size_t)st.st_size;
                (*nb)++;
            }
        }
    }
    closedir(dir);
}

static double temps_actuel_secondes(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

static void calculer_stats(const double *temps, int n, double *moyenne, double *ecart_type) {
    double somme = 0.0;
    for (int i = 0; i < n; i++) somme += temps[i];
    *moyenne = somme / n;
    if (n <= 1) { *ecart_type = 0.0; return; }
    double var = 0.0;
    for (int i = 0; i < n; i++) {
        double d = temps[i] - *moyenne;
        var += d * d;
    }
    *ecart_type = sqrt(var / (n - 1));
}

static void mesurer_kmp(const char *texte, size_t taille_texte, const char *motif, int nb_iter, double *moy, double *std) {
    char *motif_lit = retirer_echappement_litteral(motif);
    int m = (int)strlen(motif_lit);
    double *temps = malloc(nb_iter * sizeof(double));

    for (int i = 0; i < nb_iter; i++) {
        ListeCorrespondances corr;
        init_correspondances(&corr);
        double t0 = temps_actuel_secondes();

        int *t1 = etape1(motif_lit, m);
        bool *t2 = etape2(motif_lit, t1, m);
        int *t3 = etape3(t1, t2, m);
        recherche_kmp(texte, taille_texte, motif_lit, m, t3, &corr);

        double t1_fin = temps_actuel_secondes();
        temps[i] = t1_fin - t0;
        free(t1); free(t2); free(t3);
        liberer_correspondances(&corr);
    }
    calculer_stats(temps, nb_iter, moy, std);
    free(temps);
    free(motif_lit);
}

static void mesurer_afd(const char *texte, size_t taille_texte, const char *motif, int nb_iter, double *moy, double *std) {
    double *temps = malloc(nb_iter * sizeof(double));
    for (int i = 0; i < nb_iter; i++) {
        ListeCorrespondances corr;
        init_correspondances(&corr);
        AutomateDeterministe afd;
        double t0 = temps_actuel_secondes();

        compiler_expression_reguliere(motif, &afd);
        trouver_correspondances(texte, taille_texte, &afd, &corr);

        double t1_fin = temps_actuel_secondes();
        temps[i] = t1_fin - t0;
        liberer_correspondances(&corr);
    }
    calculer_stats(temps, nb_iter, moy, std);
    free(temps);
}

static void mesurer_egrep(const char *chemin_fichier, const char *motif, int nb_iter, double *moy, double *std) {
    double *temps = malloc(nb_iter * sizeof(double));
    char cmd[2048];
    snprintf(cmd, sizeof(cmd), "egrep -b '%s' \"%s\" > /dev/null 2>&1", motif, chemin_fichier);

    for (int i = 0; i < nb_iter; i++) {
        double t0 = temps_actuel_secondes();
        int ret = system(cmd);
        (void)ret;
        double t1_fin = temps_actuel_secondes();
        temps[i] = t1_fin - t0;
    }
    calculer_stats(temps, nb_iter, moy, std);
    free(temps);
}

int main(int argc, char **argv) {
    bool forcer_regex = false;
    int nb_iter = 5;
    int idx = 1;

    while (idx < argc && strncmp(argv[idx], "--", 2) == 0) {
        if (strcmp(argv[idx], "--regex") == 0) {
            forcer_regex = true;
            idx++;
        } else if (strcmp(argv[idx], "--iterations") == 0 && idx + 1 < argc) {
            nb_iter = atoi(argv[idx + 1]);
            if (nb_iter < 2) nb_iter = 2;
            idx += 2;
        } else {
            break;
        }
    }

    if (argc - idx < 1) {
        fprintf(stderr, "Usage: %s [--regex] [--iterations N] <motif> [sortie_csv]\n", argv[0]);
        return EXIT_FAILURE;
    }

    const char *motif = argv[idx];
    const char *sortie_csv = (argc - idx >= 2) ? argv[idx + 1] : "benchmark_results.csv";

    AutomateDeterministe afd_test;
    if (!compiler_expression_reguliere(motif, &afd_test)) {
        fprintf(stderr, "Expression régulière invalide : %s\n", motif);
        return EXIT_FAILURE;
    }

    size_t nb_fichiers = 0, cap_fichiers = 16;
    FichierTest *fichiers = malloc(cap_fichiers * sizeof(FichierTest));
    parcourir_dossier("Data", "Data", &fichiers, &nb_fichiers, &cap_fichiers);

    if (nb_fichiers == 0) {
        fprintf(stderr, "Aucun fichier .txt trouvé dans Data/\n");
        free(fichiers);
        return EXIT_FAILURE;
    }
    qsort(fichiers, nb_fichiers, sizeof(FichierTest), comparer_fichiers);

    bool peut_utiliser_kmp = est_concatenation_litterale(motif) && !forcer_regex;
    printf("Benchmark C du motif « %s » | Itérations : %d\n", motif, nb_iter);
    if (peut_utiliser_kmp) {
        printf("%-45s | %10s | %21s | %21s | %21s\n", "Fichier", "Taille (o)", "KMP moy±std (s)", "AFD moy±std (s)", "egrep moy±std (s)");
    } else {
        printf("%-45s | %10s | %21s | %21s\n", "Fichier", "Taille (o)", "AFD moy±std (s)", "egrep moy±std (s)");
    }

    FILE *csv = fopen(sortie_csv, "w");
    fprintf(csv, "mode_recherche,motif,fichier,taille_fichier_octets,nombre_iterations,temps_moyen_kmp_secondes,ecart_type_kmp_secondes,temps_moyen_afd_secondes,ecart_type_afd_secondes,temps_moyen_egrep_secondes,ecart_type_egrep_secondes\n");

    for (size_t i = 0; i < nb_fichiers; i++) {
        size_t taille_texte = 0;
        char *texte = lire_fichier_complet(fichiers[i].chemin_complet, &taille_texte);
        if (!texte) continue;

        double moy_afd = 0, std_afd = 0, moy_egrep = 0, std_egrep = 0, moy_kmp = 0, std_kmp = 0;
        mesurer_afd(texte, taille_texte, motif, nb_iter, &moy_afd, &std_afd);
        mesurer_egrep(fichiers[i].chemin_complet, motif, nb_iter, &moy_egrep, &std_egrep);

        if (peut_utiliser_kmp) {
            mesurer_kmp(texte, taille_texte, motif, nb_iter, &moy_kmp, &std_kmp);
            printf("%-45s | %10zu | %9.6f ± %-9.6f | %9.6f ± %-9.6f | %9.6f ± %-9.6f\n",
                   fichiers[i].chemin_relatif, fichiers[i].taille,
                   moy_kmp, std_kmp, moy_afd, std_afd, moy_egrep, std_egrep);
            fprintf(csv, "litteral,\"%s\",%s,%zu,%d,%.9f,%.9f,%.9f,%.9f,%.9f,%.9f\n",
                    motif, fichiers[i].chemin_relatif, fichiers[i].taille, nb_iter,
                    moy_kmp, std_kmp, moy_afd, std_afd, moy_egrep, std_egrep);
        } else {
            printf("%-45s | %10zu | %9.6f ± %-9.6f | %9.6f ± %-9.6f\n",
                   fichiers[i].chemin_relatif, fichiers[i].taille,
                   moy_afd, std_afd, moy_egrep, std_egrep);
            fprintf(csv, "regex,\"%s\",%s,%zu,%d,,,%.9f,%.9f,%.9f,%.9f\n",
                    motif, fichiers[i].chemin_relatif, fichiers[i].taille, nb_iter,
                    moy_afd, std_afd, moy_egrep, std_egrep);
        }
        free(texte);
    }

    fclose(csv);
    free(fichiers);
    printf("\nRésultats CSV enregistrés dans : %s\n", sortie_csv);
    return EXIT_SUCCESS;
}