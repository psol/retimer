"""Dernière étape de la chaîne : écrit les CSV publiés, sans la colonne `citation`.

Les CSV de travail (lots des agents, références du contrôle, agrégat de
synth.py) gardent la citation : elle sert pendant l'extraction et le contrôle.
Elle reprend le texte des sites, qui ne nous appartient pas : on ne la publie
pas. Les autres colonnes (durées, action, appareil, étape, URL) suffisent pour
retrouver le passage et refaire la synthèse.

Usage :
  python3 -I publish.py <source.csv> <publié.csv>
  python3 -I publish.py <dossier_source> <dossier_publié>   (tous les *.csv)

Répare au passage les lignes « aucune duree » écrites à 15 champs (comme
synth.py). Échoue si une ligne n'a pas le nombre de champs de l'en-tête.
"""
import glob, os, sys

HEAD = "recette_id;source;langue;url;plat;categorie;etape;citation;action;appareil;nature;duree_min_s;duree_max_s;repetition;intervalle_rappel_s;remarque".split(";")
CIT = HEAD.index("citation")

def repair(fields):
    if len(fields) == 15 and "aucune duree" in fields[-1]:
        return fields[:6] + ["", "", "", ""] + ["sans_duree", "", "", "", "", fields[-1]]
    return fields

def publish(src, dst):
    lines = open(src, encoding="utf-8").read().splitlines()
    head = lines[0].strip().split(";")
    if head != HEAD:
        sys.exit(f"{src} : en-tête inattendu (déjà publié ?)")
    out = [";".join(h for i, h in enumerate(HEAD) if i != CIT)]
    for n, l in enumerate(lines[1:], start=2):
        if not l.strip():
            continue
        f = repair(l.split(";"))
        if len(f) != len(HEAD):
            sys.exit(f"{src}, ligne {n} : {len(f)} champs au lieu de {len(HEAD)}")
        out.append(";".join(x for i, x in enumerate(f) if i != CIT))
    with open(dst, "w", encoding="utf-8", newline="") as fh:
        fh.write("\n".join(out) + "\n")
    return len(out) - 1

def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    src, dst = sys.argv[1], sys.argv[2]
    if os.path.isdir(src):
        os.makedirs(dst, exist_ok=True)
        pairs = [(p, os.path.join(dst, os.path.basename(p)))
                 for p in sorted(glob.glob(os.path.join(src, "*.csv")))]
    else:
        pairs = [(src, dst)]
    total = 0
    for s, d in pairs:
        total += publish(s, d)
    print(f"{len(pairs)} fichier(s), {total} lignes publiées sans citation")

main()
