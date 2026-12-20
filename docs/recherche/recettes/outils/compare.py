"""Compare une extraction à sa référence (même lot, mêmes recettes).
Usage : python3 -I compare.py <agent.csv> <ref.csv> [ids_a_garder.txt]
Une ligne « identique » : mêmes recette_id, nature, duree_min_s, duree_max_s,
repetition (normalisée) et intervalle_rappel_s. Accord = 2·communes / (n_agent + n_ref)."""
import csv, sys, re
from collections import Counter

def norm_rep(s):
    s = (s or "").lower()
    m = re.search(r"x\s*(\d+)", s)
    return "x" + m.group(1) if m else ""

def load(p, keep=None):
    rows = list(csv.DictReader(open(p, encoding="utf-8"), delimiter=";"))
    if keep is not None:
        rows = [r for r in rows if r["recette_id"] in keep]
    return rows

def key(r, with_nature=True):
    k = (r["recette_id"], r["duree_min_s"].strip(), r["duree_max_s"].strip(),
         norm_rep(r.get("repetition")), (r.get("intervalle_rappel_s") or "").strip())
    return k + ((r["nature"].strip(),) if with_nature else ())

def main():
    keep = None
    if len(sys.argv) > 3:
        keep = set(l.strip() for l in open(sys.argv[3]) if l.strip())
    a, b = load(sys.argv[1], keep), load(sys.argv[2], keep)
    ca, cb = Counter(map(key, a)), Counter(map(key, b))
    common = sum((ca & cb).values())
    acc = 2 * common / (len(a) + len(b)) if a or b else 1.0
    da = Counter(key(r, False) for r in a); db = Counter(key(r, False) for r in b)
    acc_dur = 2 * sum((da & db).values()) / (len(a) + len(b)) if a or b else 1.0
    ta=[r for r in a if r["duree_min_s"].strip()]; tb=[r for r in b if r["duree_min_s"].strip()]
    cta, ctb = Counter(map(key, ta)), Counter(map(key, tb))
    acc_t = 2 * sum((cta & ctb).values()) / (len(ta) + len(tb)) if ta or tb else 1.0
    # durées seules (valeur min/max), sans nature, répétition ni intervalle
    k2 = lambda r: (r["recette_id"], r["duree_min_s"].strip(), r["duree_max_s"].strip())
    cva, cvb = Counter(map(k2, ta)), Counter(map(k2, tb))
    acc_v = 2 * sum((cva & cvb).values()) / (len(ta) + len(tb)) if ta or tb else 1.0
    print(f"agent={len(a)} ref={len(b)} communes={common} accord={acc:.1%} accord_sans_nature={acc_dur:.1%} | lignes chiffrées : agent={len(ta)} ref={len(tb)} accord={acc_t:.1%} accord_valeurs={acc_v:.1%}")
    if "-v" in sys.argv:
        for k, n in sorted((ca - cb).items()):
            print("  agent seul :", k, n)
        for k, n in sorted((cb - ca).items()):
            print("  ref seule  :", k, n)

main()
