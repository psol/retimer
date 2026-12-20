"""Construit le prompt d'un lot. Usage : python3 -I mkprompt.py <liste.txt> <lot> <sortie.csv>"""
import sys, os
HERE = os.path.dirname(os.path.abspath(__file__))
S = os.path.dirname(HERE)
lst, lot, out = sys.argv[1:4]
files = [l.strip() for l in open(lst) if l.strip()]
t = open(os.path.join(HERE, "modele-prompt.md")).read()
cons = open(os.path.join(S, "consigne.md")).read()
# La consigne indique son propre chemin de sortie : le paramètre du lot prime.
lotnum = lot.rsplit("-", 1)[-1]
def line(i, f):
    # Lot de contrôle : « chemin<TAB>recette_id » impose l'identifiant d'origine.
    if "\t" in f:
        p, rid = f.split("\t", 1)
        if "/guardian/" in p:
            return f"{i:02d}. {p}   → préfixe imposé : {rid} (ajoute la lettre a, b, c… de chaque recette : {rid}a, {rid}b…)"
        return f"{i:02d}. {p}   → recette_id imposé : {rid}"
    return f"{i:02d}. {f}"
body = "\n".join(line(i, f) for i, f in enumerate(files, 1))
if any("\t" in f for f in files):
    body = ("Lot de contrôle : pour chaque fichier, utilise exactement le recette_id imposé indiqué après la flèche, "
            "au lieu de le construire.\n" + body)
GUARD = """
=== PRÉCISIONS POUR LE GUARDIAN (ce lot) ===
- Chaque fichier est un article d'Ottolenghi en anglais, et non une recette : il peut contenir plusieurs recettes (la ligne RECETTES ESTIMEES en donne une estimation). Il n'y a pas de section ETAPES : le TEXTE est fait de paragraphes numérotés, qui mêlent introduction, ingrédients et étapes. `etape` = le numéro du paragraphe.
- Ne relève que les durées des paragraphes d'instructions d'une recette, pas celles de l'introduction ou des anecdotes.
- Une recette = un `recette_id` : `guardian-<lot>-<rang du fichier sur 2 chiffres><lettre>`, la lettre a, b, c… dans l'ordre des recettes de l'article, même s'il n'y en a qu'une (`guardian-03-07a`). `plat` = le nom de la recette (en anglais).
- `citation` en anglais, telle quelle ; `action` en français à l'infinitif. « overnight » = une nuit (28800 et 43200).
- Un article sans aucune recette exploitable : une ligne `guardian-<lot>-<rang>a` avec `nature=sans_duree`, `remarque=aucune recette`.
"""
if lot.startswith("guardian") or any("/guardian/" in f for f in files):
    body = body + "\n" + GUARD
print(t.replace("{N}", f"{len(files):02d}").replace("{LOT}", lot).replace("{LOTNUM}", lotnum)
       .replace("{OUT}", out).replace("{CONSIGNE}", cons).replace("{FILES}", body))
