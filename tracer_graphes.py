#!/usr/bin/env python3
import sys
import os
import csv

try:
    import matplotlib.pyplot as plt
except ImportError:
    print("\n[Erreur] 'matplotlib' n'est pas installé.")
    print("Installez-le avec : sudo apt install python3-matplotlib")
    sys.exit(1)


def generer_graphes(chemin_csv):
    if not os.path.exists(chemin_csv):
        print(f"[Erreur] Le fichier '{chemin_csv}' est introuvable.")
        sys.exit(1)

    lignes = []
    with open(chemin_csv, mode="r", encoding="utf-8") as f:
        lecteur = csv.DictReader(f)
        for row in lecteur:
            lignes.append(row)

    if not lignes:
        print("[Erreur] Le fichier CSV est vide.")
        sys.exit(1)

    # Trier par taille de fichier croissante pour la courbe
    lignes.sort(key=lambda r: int(r["taille_fichier_octets"]))

    motif = lignes[0]["motif"]
    mode = lignes[0]["mode_recherche"]
    a_kmp = all(
        r.get("temps_moyen_kmp_secondes") not in (None, "", "NaN")
        for r in lignes
    )

    noms_courts = [
        r["fichier"].split("/")[-1].replace(".txt", "")[:18] for r in lignes
    ]
    tailles_mo = [int(r["taille_fichier_octets"]) / 1e6 for r in lignes]

    afd_moy_ms = [float(r["temps_moyen_afd_secondes"]) * 1000 for r in lignes]
    afd_std_ms = [float(r["ecart_type_afd_secondes"]) * 1000 for r in lignes]
    egrep_moy_ms = [float(r["temps_moyen_egrep_secondes"]) * 1000 for r in lignes]
    egrep_std_ms = [float(r["ecart_type_egrep_secondes"]) * 1000 for r in lignes]

    if a_kmp:
        kmp_moy_ms = [float(r["temps_moyen_kmp_secondes"]) * 1000 for r in lignes]
        kmp_std_ms = [float(r["ecart_type_kmp_secondes"]) * 1000 for r in lignes]

    fig, axes = plt.subplots(1, 3, figsize=(18, 5.5))
    fig.suptitle(
        f"Analyse de Performance DAAR — Motif : « {motif} » (Mode : {mode})",
        fontsize=14,
        fontweight="bold",
    )

    # =========================================================================
    # GRAPHE 1 : Courbes (Temps d'exécution vs Taille du fichier)
    # =========================================================================
    ax1 = axes[0]
    if a_kmp:
        ax1.errorbar(
            tailles_mo, kmp_moy_ms, yerr=kmp_std_ms,
            marker="o", capsize=3, label="KMP (Séance 2)"
        )
    ax1.errorbar(
        tailles_mo, afd_moy_ms, yerr=afd_std_ms,
        marker="^", capsize=3, label="AFD Minimisé (Séance 1)"
    )
    ax1.errorbar(
        tailles_mo, egrep_moy_ms, yerr=egrep_std_ms,
        marker="s", capsize=3, label="Système egrep"
    )
    ax1.set_title("1. Courbes : Temps vs Taille du fichier")
    ax1.set_xlabel("Taille du fichier (Mo)")
    ax1.set_ylabel("Temps d'exécution moyen (ms)")
    ax1.grid(True, linestyle="--", alpha=0.5)
    ax1.legend()

    # =========================================================================
    # GRAPHE 2 : Diagramme bâton (Moyenne + Écart-type par fichier)
    # =========================================================================
    ax2 = axes[1]
    n = len(noms_courts)
    indices = list(range(n))

    if a_kmp:
        largeur = 0.26
        x_kmp = [i - largeur for i in indices]
        x_afd = indices
        x_egrep = [i + largeur for i in indices]

        ax2.bar(x_kmp, kmp_moy_ms, largeur, yerr=kmp_std_ms, capsize=3, label="KMP")
        ax2.bar(x_afd, afd_moy_ms, largeur, yerr=afd_std_ms, capsize=3, label="AFD")
        ax2.bar(x_egrep, egrep_moy_ms, largeur, yerr=egrep_std_ms, capsize=3, label="egrep")
    else:
        largeur = 0.36
        x_afd = [i - largeur / 2 for i in indices]
        x_egrep = [i + largeur / 2 for i in indices]

        ax2.bar(x_afd, afd_moy_ms, largeur, yerr=afd_std_ms, capsize=3, label="AFD")
        ax2.bar(x_egrep, egrep_moy_ms, largeur, yerr=egrep_std_ms, capsize=3, label="egrep")

    ax2.set_title("2. Diagramme bâton (Moyenne ± Écart-type)")
    ax2.set_xticks(indices)
    ax2.set_xticklabels(noms_courts, rotation=45, ha="right", fontsize=8)
    ax2.set_ylabel("Temps d'exécution (ms)")
    ax2.grid(True, axis="y", linestyle="--", alpha=0.5)
    ax2.legend()

   # =========================================================================
    # GRAPHE 3 : Débit de traitement (Mo/s) par fichier (Fréquence de lecture)
    # =========================================================================
    ax3 = axes[2]
    debit_afd = [t / float(r["temps_moyen_afd_secondes"]) for t, r in zip(tailles_mo, lignes)]
    debit_egrep = [t / float(r["temps_moyen_egrep_secondes"]) for t, r in zip(tailles_mo, lignes)]

    if a_kmp:
        debit_kmp = [t / float(r["temps_moyen_kmp_secondes"]) for t, r in zip(tailles_mo, lignes)]
        ax3.plot( indices, debit_kmp, marker="o", linestyle="-", label="KMP (Mo/s)" )

    ax3.plot(indices, debit_afd, marker="^", linestyle="-", label="AFD (Mo/s)")
    ax3.plot(indices, debit_egrep, marker="s", linestyle="--", label="egrep (Mo/s)")

    ax3.set_title("3. Vitesse de lecture (Débit en Mo/s par fichier)")
    ax3.set_xticks(indices)
    ax3.set_xticklabels(noms_courts, rotation=45, ha="right", fontsize=8)
    ax3.set_ylabel("Débit de traitement (Mo/s)")
    ax3.grid(True, linestyle="--", alpha=0.5)
    ax3.legend()

    plt.tight_layout()

    sortie_png = os.path.splitext(chemin_csv)[0] + "_graphes.png"
    plt.savefig(sortie_png, dpi=150)
    print(f"\n[Succès] Graphiques sauvegardés dans : '{sortie_png}'")

    if os.environ.get("DISPLAY") or os.environ.get("WAYLAND_DISPLAY"):
        print("Ouverture de la fenêtre graphique (fermez la fenêtre pour revenir au menu)...")
        plt.show()
    else:
        print("(Mode sans affichage détecté : ouvrez directement le fichier PNG généré).")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print("Usage: python3 tracer_graphes.py <fichier.csv>")
        sys.exit(1)
    generer_graphes(sys.argv[1])