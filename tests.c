#define _POSIX_C_SOURCE 200809L
#include "egrep_clone.h"
#include <assert.h>

static int tests_reussis = 0;
static int tests_echoues = 0;

#define VERIFIER(condition, message) do { \
    if (condition) { \
        printf("  [\033[92mOK\033[0m] %s\n", message); \
        tests_reussis++; \
    } else { \
        printf("  [\033[91mECHEC\033[0m] %s (ligne %d)\n", message, __LINE__); \
        tests_echoues++; \
    } \
} while (0)

/* =========================================================
 * CAS 1 : Tests unitaires KMP (Étapes 1, 2 et 3 du cours)
 * ========================================================= */
static void tester_kmp_unitaire(void) {
    printf("\n=== CAS 1 : Tests Unitaires KMP (Séance 2) ===\n");
    const char *motif = "mamamia";
    int m = (int)strlen(motif);

    int attendu_etape1[] = {-1, 0, 0, 1, 2, 3, 0};
    bool attendu_etape2[] = {false, false, true, true, true, false, false};
    int attendu_etape3[] = {-1, 0, -1, 0, -1, 3, 0};

    int *t1 = etape1(motif, m);
    bool *t2 = etape2(motif, t1, m);
    int *t3 = etape3(t1, t2, m);

    bool ok1 = (memcmp(t1, attendu_etape1, m * sizeof(int)) == 0);
    bool ok2 = (memcmp(t2, attendu_etape2, m * sizeof(bool)) == 0);
    bool ok3 = (memcmp(t3, attendu_etape3, m * sizeof(int)) == 0);

    VERIFIER(ok1, "KMP Étape 1 sur 'mamamia' -> [-1, 0, 0, 1, 2, 3, 0]");
    VERIFIER(ok2, "KMP Étape 2 détection des replis redondants sur 'mamamia'");
    VERIFIER(ok3, "KMP Étape 3 optimisée sur 'mamamia' -> [-1, 0, -1, 0, -1, 3, 0]");

    const char *texte = "xxmamamiayymamamamiazz";
    ListeCorrespondances corr;
    init_correspondances(&corr);
    recherche_kmp(texte, strlen(texte), motif, m, t3, &corr);
    VERIFIER(corr.taille == 2 && corr.donnees[0].debut == 2 && corr.donnees[1].debut == 13,
             "Recherche KMP trouve les positions exactes dans une chaîne");

    liberer_correspondances(&corr);
    free(t1); free(t2); free(t3);
}

/* =========================================================
 * CAS 2 : Routage Littéral vs RegEx & Erreurs de Syntaxe
 * ========================================================= */
static void tester_routage_et_syntaxe(void) {
    printf("\n=== CAS 2 : Routage & Validation Syntaxique ERE ===\n");
    VERIFIER(est_concatenation_litterale("Sargon") == true, "Détection motif littéral simple ('Sargon')");
    VERIFIER(est_concatenation_litterale("to be or not to be") == true, "Détection phrase littérale avec espaces");
    VERIFIER(est_concatenation_litterale("a\\.b\\*c") == true, "Détection caractères échappés comme littéraux");
    VERIFIER(est_concatenation_litterale("S(a|g|r)+on") == false, "Détection RegEx complexe ('S(a|g|r)+on')");
    VERIFIER(est_concatenation_litterale("a.b") == false, "Détection opérateur point '.'");

    AutomateDeterministe afd;
    VERIFIER(!compiler_expression_reguliere("", &afd), "Rejet d'un motif vide");
    VERIFIER(!compiler_expression_reguliere("(abc", &afd), "Rejet parenthèse ouvrante non fermée '(abc'");
    VERIFIER(!compiler_expression_reguliere("abc)", &afd), "Rejet parenthèse fermante orpheline 'abc)'");
    VERIFIER(!compiler_expression_reguliere("*abc", &afd), "Rejet opérateur unaire '*' en début de motif");
    VERIFIER(!compiler_expression_reguliere("a|", &afd), "Rejet alternative '|' sans opérande droit");
}

/* =========================================================
 * CAS 3 : Opérateurs ERE de la Séance 1 (AST -> AFD Min)
 * ========================================================= */
static size_t compter_correspondances_afd(const char *motif, const char *texte) {
    AutomateDeterministe afd;
    if (!compiler_expression_reguliere(motif, &afd)) return (size_t)-1;
    ListeCorrespondances corr;
    init_correspondances(&corr);
    trouver_correspondances(texte, strlen(texte), &afd, &corr);
    size_t n = corr.taille;
    liberer_correspondances(&corr);
    return n;
}

static void tester_operateurs_ere(void) {
    printf("\n=== CAS 3 : Opérateurs ERE & Automate Minimisé (Séance 1) ===\n");
    VERIFIER(compter_correspondances_afd("a|bc*", "a b bc bccc d") == 4,
             "Exemple 10.25 Aho-Ullman 'a|bc*' (alternative + étoile)");
    VERIFIER(compter_correspondances_afd("S(a|g|r)+on", "Sargon Sgon Sron Saagrron Son Sxon") == 4,
             "Motif du sujet 'S(a|g|r)+on' (parenthèses + alternative + plus)");
    VERIFIER(compter_correspondances_afd("c.t", "cat cot cut c_t ct c\nt") == 4,
             "Opérateur point universel 'c.t' (ne traverse pas '\\n')");
    VERIFIER(compter_correspondances_afd("ab*c", "ac abc abbc abbbc") == 4,
             "Opérateur étoile de Kleene 'ab*c' (0 ou plusieurs occurrences)");
    VERIFIER(compter_correspondances_afd("ab+c", "ac abc abbc abbbc") == 3,
             "Opérateur plus 'ab+c' (1 ou plusieurs occurrences)");
}

/* =========================================================
 * CAS 4 : Concordance exacte entre KMP (Séance 2) et AFD (Séance 1)
 * ========================================================= */
static void tester_concordance_kmp_afd(void) {
    printf("\n=== CAS 4 : Équivalence KMP (Séance 2) vs AFD (Séance 1) ===\n");
    const char *texte = "Sargon of Akkad and Sargon of Assyria built Sargon's walls.\nAnother line with Sargon.";
    const char *motif = "Sargon";
    int m = (int)strlen(motif);

    int *t1 = etape1(motif, m);
    bool *t2 = etape2(motif, t1, m);
    int *t3 = etape3(t1, t2, m);
    ListeCorrespondances corr_kmp;
    init_correspondances(&corr_kmp);
    recherche_kmp(texte, strlen(texte), motif, m, t3, &corr_kmp);

    AutomateDeterministe afd;
    compiler_expression_reguliere(motif, &afd);
    ListeCorrespondances corr_afd;
    init_correspondances(&corr_afd);
    trouver_correspondances(texte, strlen(texte), &afd, &corr_afd);

    bool meme_resultat = (corr_kmp.taille == corr_afd.taille && corr_kmp.taille == 4);
    for (size_t i = 0; meme_resultat && i < corr_kmp.taille; i++) {
        if (corr_kmp.donnees[i].debut != corr_afd.donnees[i].debut ||
            corr_kmp.donnees[i].fin != corr_afd.donnees[i].fin) {
            meme_resultat = false;
        }
    }
    VERIFIER(meme_resultat, "KMP et AFD retournent exactement les mêmes intervalles sur 'Sargon'");

    free(t1); free(t2); free(t3);
    liberer_correspondances(&corr_kmp);
    liberer_correspondances(&corr_afd);
}

/* =========================================================
 * CAS 5 : Validation différentielle face à la commande système egrep
 * ========================================================= */
static int compter_lignes_notre_moteur(const char *texte, size_t len, const char *motif, bool forcer_afd) {
    ListeCorrespondances corr;
    init_correspondances(&corr);

    if (!forcer_afd && est_concatenation_litterale(motif)) {
        char *lit = retirer_echappement_litteral(motif);
        int m = (int)strlen(lit);
        int *t1 = etape1(lit, m);
        bool *t2 = etape2(lit, t1, m);
        int *t3 = etape3(t1, t2, m);
        recherche_kmp(texte, len, lit, m, t3, &corr);
        free(lit); free(t1); free(t2); free(t3);
    } else {
        AutomateDeterministe afd;
        compiler_expression_reguliere(motif, &afd);
        trouver_correspondances(texte, len, &afd, &corr);
    }

    int nb_lignes = 0;
    size_t derniere_ligne = (size_t)-1;
    for (size_t i = 0; i < corr.taille; i++) {
        size_t deb = corr.donnees[i].debut;
        while (deb > 0 && texte[deb - 1] != '\n') deb--;
        if (deb != derniere_ligne) {
            nb_lignes++;
            derniere_ligne = deb;
        }
    }
    liberer_correspondances(&corr);
    return nb_lignes;
}

static int compter_lignes_egrep(const char *fichier, const char *motif) {
    char cmd[1024];
    snprintf(cmd, sizeof(cmd), "egrep -c '%s' \"%s\" 2>/dev/null", motif, fichier);
    FILE *fp = popen(cmd, "r");
    if (!fp) return -1;
    int compte = 0;
    if (fscanf(fp, "%d", &compte) != 1) compte = 0;
    pclose(fp);
    return compte;
}

static void tester_contre_egrep_systeme(void) {
    printf("\n=== CAS 5 : Confrontation Différentielle avec 'egrep' Système ===\n");
    const char *fichier_tmp = "test_corpus_ci.txt";
    const char *contenu =
        "state--Sargon and Merodach-baladan--Sennacherib's attempt\n"
        "under the Sargonids--The policies of encouragement and\n"
        "to Sargon of Akkad; and Sargon of Assyria on the same line.\n"
        "To be, or not to be, that is the question:\n"
        "Whether 'tis nobler in the mind to suffer\n"
        "The slings and arrows of outrageous fortune,\n"
        "mamamia mamamia test line for kmp\n"
        "abbbc and ac and a|bc* pattern checks\n"
        "Nothing matches here XYZ123.\n";

    FILE *f = fopen(fichier_tmp, "w");
    assert(f != NULL);
    fputs(contenu, f);
    fclose(f);

    const char *motifs[] = {
        "Sargon",
        "to be",
        "mamamia",
        "S(a|g|r)+on",
        "S.*on",
        "(nobler|slings|fortune)",
        "ab*c",
        "introuvable_xyz"
    };
    size_t nb_motifs = sizeof(motifs) / sizeof(motifs[0]);

    for (size_t i = 0; i < nb_motifs; i++) {
        int attendu_egrep = compter_lignes_egrep(fichier_tmp, motifs[i]);
        int obtenu_auto = compter_lignes_notre_moteur(contenu, strlen(contenu), motifs[i], false);
        int obtenu_afd_force = compter_lignes_notre_moteur(contenu, strlen(contenu), motifs[i], true);

        char msg[256];
        snprintf(msg, sizeof(msg), "Concordance avec egrep sur '%s' (egrep=%d, notre_moteur=%d)",
                 motifs[i], attendu_egrep, obtenu_auto);
        VERIFIER(attendu_egrep == obtenu_auto && attendu_egrep == obtenu_afd_force, msg);
    }

    remove(fichier_tmp);
}

int main(int argc, char **argv) {
    int target_case = 0;
    if (argc > 1) {
        target_case = atoi(argv[1]);
    }

    printf("============================================================\n");
    printf("   SUITE DE TESTS AUTOMATISÉS DAAR (KMP, AFD & EGREP)       \n");
    printf("============================================================\n");

    if (target_case == 0 || target_case == 1) tester_kmp_unitaire();
    if (target_case == 0 || target_case == 2) tester_routage_et_syntaxe();
    if (target_case == 0 || target_case == 3) tester_operateurs_ere();
    if (target_case == 0 || target_case == 4) tester_concordance_kmp_afd();
    if (target_case == 0 || target_case == 5) tester_contre_egrep_systeme();

    printf("\n============================================================\n");
    printf(" Bilan : %d tests réussis, %d échecs.\n", tests_reussis, tests_echoues);
    printf("============================================================\n");

    return (tests_echoues == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}