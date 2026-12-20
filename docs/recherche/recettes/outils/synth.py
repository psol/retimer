"""Agrège les CSV de lots et calcule la synthèse de la section 5 de plan-molette.md.
Usage : python3 -I synth.py <dossier_lots> <sortie_agrégée.csv> > chiffres.md
Lit les lots de travail (avec `citation`) comme les lots publiés (sans, voir
publish.py) ; l'agrégat garde la citation seulement si tous les lots l'ont.
Répare au passage les lignes « aucune duree » à 15 champs."""
import csv, glob, os, sys, re
from collections import Counter, defaultdict

HEAD = "recette_id;source;langue;url;plat;categorie;etape;citation;action;appareil;nature;duree_min_s;duree_max_s;repetition;intervalle_rappel_s;remarque".split(";")
REG06 = [60, 120, 180, 300, 600, 900, 1200, 1800, 2700, 3600]
JALONS = [60, 120, 180, 300, 600, 900, 1200, 1500, 1800, 2400, 2700, 3600, 4500, 5400, 7200, 9000, 10800]
TRANCHES = [(0, 60, "< 1 min"), (60, 300, "1–5 min"), (300, 1200, "5–20 min"),
            (1200, 3600, "20–60 min"), (3600, 10800, "1–3 h"), (10800, 10**9, "> 3 h")]
# Paliers de pas (section 4 de plan-molette.md) : (à partir de, pas) en secondes.
PAS_ACTUEL = [(0, 5), (60, 15), (300, 30), (1200, 60), (3600, 120), (7200, 300)]
PAS_CANDIDAT = [(0, 5), (60, 15), (120, 30), (300, 60), (1200, 300), (3600, 300), (7200, 900)]

def repair(fields):
    if len(fields) == 15 and "aucune duree" in fields[-1]:
        return fields[:6] + ["", "", "", ""] + ["sans_duree", "", "", "", "", fields[-1]]
    return fields

HEAD_PUB = [h for h in HEAD if h != "citation"]

def load(d):
    rows, bad, cited = [], 0, True
    for p in sorted(glob.glob(os.path.join(d, "*.csv"))):
        lines = open(p, encoding="utf-8").read().splitlines()
        published = lines[0].strip().split(";") == HEAD_PUB
        cited = cited and not published
        for l in lines[1:]:
            if not l.strip():
                continue
            f = l.split(";")
            if published and len(f) == len(HEAD_PUB):
                f.insert(HEAD.index("citation"), "")
            f = repair(f)
            if len(f) != 16:
                bad += 1
                continue
            r = dict(zip(HEAD, [x.strip() for x in f]))
            r["lot"] = os.path.basename(p)[:-4]
            rows.append(r)
    return rows, bad, cited

def secs(x):
    try:
        return int(round(float(x)))
    except ValueError:
        return None

def fmt(s):
    if s < 60: return f"{s} s"
    if s < 3600:
        m, r = divmod(s, 60)
        return f"{m} min" + (f" {r:02d} s" if r else "")
    h, r = divmod(s, 3600)
    m = r // 60
    return f"{h} h" + (f" {m:02d}" if m else "") + (f" (+{r % 60} s)" if r % 60 else "")

def reachable(v, paliers):
    """Valeur atteinte exactement par crans depuis 0 avec ces paliers (pas selon la valeur de départ)."""
    x = 0
    while x < v:
        pas = [p for a, p in paliers if x >= a][-1]
        x += pas
    return x == v

def table_top(durs, n=30):
    lo = Counter(d[0] for d in durs); hi = Counter(d[1] for d in durs)
    rank_hi = {v: i + 1 for i, (v, _) in enumerate(hi.most_common())}
    out = ["| Rang | Durée (borne basse) | Nombre | Part | Rang en borne haute |", "|---:|---|---:|---:|---:|"]
    tot = len(durs)
    for i, (v, c) in enumerate(lo.most_common(n), 1):
        out.append(f"| {i} | {fmt(v)} | {c} | {c / tot:.1%} | {rank_hi.get(v, '—')} |")
    # valeurs qui entrent dans le top en borne haute seulement
    top_lo = {v for v, _ in lo.most_common(n)}
    extra = [(v, c) for v, c in hi.most_common(n) if v not in top_lo]
    return "\n".join(out), extra

def main():
    rows, bad, cited = load(sys.argv[1])
    cols = HEAD if cited else HEAD_PUB
    with open(sys.argv[2], "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f, delimiter=";", lineterminator="\n")
        w.writerow(cols)
        for r in rows:
            w.writerow([r[h] for h in cols])
    recettes = {r["recette_id"]: r for r in rows}
    groupe = lambda r: "Ottolenghi (Guardian)" if r["source"] == "guardian" else "françaises"
    print(f"# Chiffres bruts\n\nLignes : {len(rows)} (lignes rejetées : {bad}). Recettes : {len(recettes)}.\n")
    par_src = Counter(r["source"] for r in recettes.values())
    print("Recettes par source : " + ", ".join(f"{s} {n}" for s, n in sorted(par_src.items())) + "\n")
    nat = Counter(r["nature"] for r in rows)
    print("Lignes par nature : " + ", ".join(f"{k} {v}" for k, v in nat.most_common()) + "\n")
    print("Recettes par catégorie : " + ", ".join(f"{k} {v}" for k, v in Counter(r['categorie'] for r in recettes.values()).most_common()) + "\n")

    def durs(nature, filt=lambda r: True):
        out = []
        for r in rows:
            if r["nature"] == nature and filt(r):
                a, b = secs(r["duree_min_s"]), secs(r["duree_max_s"])
                if a is not None and b is not None and a > 0:
                    out.append((a, b, r))
        return out

    for nature, titre in (("cuisson", "cuisson mesurée"), ("attente", "attente mesurée")):
        for g in (None, "françaises", "Ottolenghi (Guardian)"):
            d = durs(nature, (lambda r: True) if g is None else (lambda r, g=g: groupe(r) == g))
            if not d:
                continue
            t, extra = table_top(d)
            print(f"## 1. Les 30 durées les plus fréquentes : {titre}, {g or 'toutes sources'} ({len(d)} durées)\n\n{t}\n")
            if extra:
                print("Entrent dans les 30 premières en borne haute seulement : " + ", ".join(f"{fmt(v)} ({c})" for v, c in extra) + "\n")

    print("## 2. Répartition par tranches (borne basse)\n")
    print("| Tranche | Cuisson | Part | Attente | Part |\n|---|---:|---:|---:|---:|")
    dc, da = durs("cuisson"), durs("attente")
    for a, b, lab in TRANCHES:
        nc = sum(1 for d in dc if a <= d[0] < b); na = sum(1 for d in da if a <= d[0] < b)
        print(f"| {lab} | {nc} | {nc / len(dc):.1%} | {na} | {na / max(1, len(da)):.1%} |")
    fourch = sum(1 for d in dc if d[0] != d[1])
    print(f"\nCuissons données en fourchette : {fourch} sur {len(dc)} ({fourch / len(dc):.1%}).")
    nonronde = [d for d in dc if d[0] % 300 and d[0] >= 1200]
    print(f"Cuissons de 20 min et plus qui ne sont pas un multiple de 5 min : {len(nonronde)} sur {sum(1 for d in dc if d[0] >= 1200)}"
          + (" (" + ", ".join(f"{fmt(v)} ×{c}" for v, c in Counter(d[0] for d in nonronde).most_common(10)) + ")" if nonronde else "") + ".")
    nonmin = [d for d in dc if 300 <= d[0] < 1200 and d[0] % 60]
    print(f"Cuissons de 5 à 20 min qui ne tombent pas sur la minute : {len(nonmin)} sur {sum(1 for d in dc if 300 <= d[0] < 1200)}.\n")

    print("## 3. Couverture\n")
    for nom, test in (("jalons candidats (R3)", lambda v: v in JALONS),
                      ("pas actuels (crans depuis 0)", lambda v: reachable(v, PAS_ACTUEL)),
                      ("pas candidats de la section 4", lambda v: reachable(v, PAS_CANDIDAT))):
        for borne, idx in (("basse", 0), ("haute", 1)):
            c = sum(1 for d in dc if test(d[idx]))
            ca = sum(1 for d in da if test(d[idx]))
            print(f"- {nom}, borne {borne} : cuisson {c / len(dc):.1%}, attente {ca / max(1, len(da)):.1%}")
        # dans une fourchette : au moins une valeur atteignable entre min et max
    infourch = lambda d, test: any(test(v) for v in range(d[0], d[1] + 1, 5))
    for nom, test in (("jalons candidats", lambda v: v in JALONS), ("pas candidats", lambda v: reachable(v, PAS_CANDIDAT))):
        c = sum(1 for d in dc if infourch(d, test))
        print(f"- {nom}, une valeur atteinte dans la fourchette : cuisson {c / len(dc):.1%}")
    print(f"\nJalons candidats : {', '.join(fmt(j) for j in JALONS)}.")
    manque = Counter(d[0] for d in dc if d[0] not in JALONS and d[0] <= 10800)
    print("Cuissons fréquentes hors jalons : " + ", ".join(f"{fmt(v)} ({c})" for v, c in manque.most_common(15)) + "\n")

    print("## 4. Intervalles de rappel\n")
    iv = [(secs(r["intervalle_rappel_s"]), r) for r in rows if secs(r["intervalle_rappel_s"] or "x") not in (None, 0)]
    print(f"{len(iv)} lignes avec un intervalle, dans {len({r['recette_id'] for _, r in iv})} recettes.\n")
    print("| Intervalle | Nombre | Dans REG-06 | Valeur REG-06 la plus proche |\n|---|---:|---|---|")
    for v, c in Counter(v for v, _ in iv).most_common(25):
        near = min(REG06, key=lambda x: abs(x - v))
        print(f"| {fmt(v)} | {c} | {'oui' if v in REG06 else 'non'} | {fmt(near)} |")
    mi = sum(1 for _, r in iv if "mi-cuisson" in r["remarque"])
    print(f"\nDont « mi-cuisson » : {mi}. Dans REG-06 : {sum(1 for v, _ in iv if v in REG06)} sur {len(iv)}.\n")
    rep = Counter(r["repetition"].lower() for r in rows if r["repetition"])
    print("Répétitions relevées : " + ", ".join(f"{k} ({v})" for k, v in rep.most_common(10)) + "\n")

    print("## 5. Cuissons mesurées par recette\n")
    par = defaultdict(int)
    for d in dc:
        par[d[2]["recette_id"]] += 1
    dist = Counter(par.get(rid, 0) for rid in recettes)
    print("| Cuissons mesurées | Recettes | Part |\n|---:|---:|---:|")
    for k in sorted(dist):
        print(f"| {k} | {dist[k]} | {dist[k] / len(recettes):.1%} |")
    sd = Counter(r["recette_id"] for r in rows if r["nature"] == "sans_duree" and "aucune duree" not in r["remarque"])
    print(f"\nRecettes avec au moins une cuisson sans durée (« jusqu'à doré ») : {len(sd)} ({len(sd) / len(recettes):.1%}) ; lignes sans_duree : {sum(sd.values())}.")
    aucune = sum(1 for r in rows if "aucune duree" in r["remarque"])
    print(f"Recettes sans aucune durée : {aucune}.")
    long_ = sum(1 for d in dc if d[0] >= 3600)
    print(f"Cuissons d'une heure ou plus : {long_} ({long_ / len(dc):.1%}).\n")
    print("### Par catégorie (cuisson, médiane de la borne basse)\n\n| Catégorie | Cuissons | Médiane | Cuissons/recette |\n|---|---:|---|---:|")
    bycat = defaultdict(list)
    for d in dc:
        bycat[d[2]["categorie"]].append(d[0])
    nrec = Counter(r["categorie"] for r in recettes.values())
    for c, v in sorted(bycat.items(), key=lambda x: -len(x[1])):
        v.sort()
        print(f"| {c} | {len(v)} | {fmt(v[len(v) // 2])} | {len(v) / max(1, nrec[c]):.2f} |")

main()
