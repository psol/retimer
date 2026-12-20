"""Vérifie les CSV de lots, de travail (avec `citation`) ou publiés (sans, voir publish.py).
Usage : python3 -I validate.py <lot.csv>...
Signale : colonnes, recettes manquantes (attendu 20), nature inconnue, durée à moitié remplie,
min > max, catégorie inconnue."""
import csv, sys, os, re

NAT = {"cuisson", "attente", "preparation", "sans_duree"}
CAT = {"viande", "volaille", "poisson", "legumes", "feculents", "oeufs", "soupe", "sauce",
       "dessert", "patisserie", "pain", "boisson", "autre"}
HEAD = "recette_id;source;langue;url;plat;categorie;etape;citation;action;appareil;nature;duree_min_s;duree_max_s;repetition;intervalle_rappel_s;remarque"
HEAD_PUB = HEAD.replace("citation;", "")

def check(p):
    probs = []
    raw = open(p, encoding="utf-8").read().splitlines()
    if not raw or raw[0].strip() not in (HEAD, HEAD_PUB):
        probs.append("en-tête")
    sep = raw[0].count(";") if raw else 15
    bad = [i + 1 for i, l in enumerate(raw) if l.count(";") != sep]
    if bad:
        probs.append(f"colonnes l.{bad[:5]}")
    rows = list(csv.DictReader(raw, delimiter=";"))
    lot = os.path.basename(p)[:-4]
    ids = {r["recette_id"] for r in rows}
    expected = 20
    if len(ids) != expected:
        probs.append(f"{len(ids)} recettes")
    pre = lot.rsplit("-", 1)
    wrong_id = [i for i in ids if not re.fullmatch(rf"[a-z0-9]+-{pre[-1]}-\d\d", i or "")]
    if wrong_id:
        probs.append(f"ids {sorted(wrong_id)[:3]}")
    for r in rows:
        if r["nature"] not in NAT:
            probs.append(f"nature {r['nature']!r} {r['recette_id']}")
        if r["categorie"] not in CAT:
            probs.append(f"categorie {r['categorie']!r} {r['recette_id']}")
        a, b = r["duree_min_s"].strip(), r["duree_max_s"].strip()
        if bool(a) != bool(b):
            probs.append(f"durée incomplète {r['recette_id']}")
        elif a and b:
            try:
                if int(float(a)) > int(float(b)):
                    probs.append(f"min>max {r['recette_id']}")
            except ValueError:
                probs.append(f"durée non numérique {r['recette_id']}")
    print(f"{lot}: {len(ids)} recettes, {len(rows)} lignes" + (" | " + "; ".join(probs[:8]) if probs else " | ok"))

for p in sys.argv[1:]:
    check(p)
