#!/usr/bin/env python3
"""Liste les exigences de la partie 1 de SPEC.md, et les besoins INK-xx de
docs/EINK.md, qui n'ont aucun test.

Un test « couvre » une exigence quand son nom contient l'identifiant, par
exemple test_ECH_05_ETA_16_reminder_restarts_from_ack couvre ECH-05
(docs/DEVELOPMENT.md, section 1.2).

Certaines exigences ne se vérifient pas sur l'hôte (matériel, principes) :
elles sont listées dans NOT_ON_HOST avec la raison, et vérifiées sur la carte ou
en essai.

Pour docs/EINK.md, les besoins sont les lignes « - **INK-xx.** » (les besoins
barrés, « - ~~**INK-xx.**~~ », sont ignorés). Un besoin sans test doit figurer
dans l'une des trois listes d'exceptions ci-dessous (docs/PLAN.md, étape 2),
avec sa raison. La liste INK_NOT_YET se vide au fil du plan : chaque étape en
retire ses besoins en même temps qu'elle ajoute leurs tests, et un besoin
encore listé alors qu'un test le cite fait échouer le script.

    python3 tools/coverage.py          code de sortie 1 si une exigence manque
    python3 tools/coverage.py --eink F lit F au lieu de docs/EINK.md (essai
                                       du script, tools/test_coverage.py)
"""
import argparse
import pathlib
import re
import sys

root = pathlib.Path(__file__).resolve().parent.parent

parser = argparse.ArgumentParser()
parser.add_argument("--eink", type=pathlib.Path,
                    default=root / "docs" / "EINK.md")
args = parser.parse_args()

NOT_ON_HOST = {
    "GEN-01": "principe : tout sur l'appareil",
    "GEN-02": "principe : un seul décompte (structure de la minuterie)",
    "GEN-03": "principe : pas de modes (une fonction par commande, saisie)",
    "GEN-04": "principe, vérifié par ECH-01 et ECH-02",
    "GEN-06": "vérifié par la structure du composant constantes",
    "GEN-07": "vérifié par la CI sur macOS arm64 et sur le Mac",
    "CMD-04": "capteur « mains sales » absent de cette étape (CLAUDE.md)",
    "CMD-07": "indicateurs d'alerte : vérifiés sur la carte",
    "CMD-08": "indicateur de batterie : pas encore implémenté (docs/EINK.md, INK-53), à tester dans render",
    "ACQ-06": "capteur « mains sales » absent de cette étape",
    "ACQ-07": "capteur « mains sales » absent de cette étape",
    "ACQ-08": "capteur « mains sales » absent de cette étape",
    "ACQ-09": "capteur « mains sales » absent de cette étape",
    "ERR-05": "capteur « mains sales » absent de cette étape",
    "ETA-02": "état sans transition propre, couvert par ETA-10 à ETA-13",
    "ETA-03": "couvert par DEM-01 à DEM-04",
    "ETA-04": "couvert par ECH et MOD",
    "ETA-05": "couvert par ETA-17 à ETA-21",
    "ETA-06": "couvert par ECH-04",
    "HP-01": "hors périmètre",
    "HP-02": "hors périmètre",
    "HP-03": "hors périmètre",
}

# ---- Exceptions de docs/EINK.md ------------------------------------------

# Besoins de pure description : raison d'être, écart assumé, forme libre.
INK_DESCRIPTION = {
    "INK-02": "raison d'être des niveaux (INK-01)",
    "INK-11": "raison d'être des 15 s (INK-10)",
    "INK-19": "écart assumé avec le fabricant, sans comportement à tester",
}

# Besoins qui ne se vérifient que sur la carte ou en essai.
INK_BOARD_ONLY = {
    "INK-43": "essai : inversion visible de loin, sans traces "
              "(verifications-carte.md, E7 et G4)",
}

# Besoins pas encore implémentés, avec l'étape de docs/PLAN.md qui les couvre.
INK_NOT_YET = {
    "INK-01": "étape 4 (trois niveaux)",
    "INK-03": "étape 4 (règle des tirets)",
    "INK-04": "étape 4 (minuteries indépendantes)",
    "INK-05": "étape 4 (seuils de niveau)",
    "INK-06": "étape 4 (niveaux seulement en Décompte)",
    "INK-13": "étape 4 (retour au niveau)",
    "INK-16": "étape 4 (mise à jour sur changement de niveau)",
    "INK-17": "étape 4 (prochain réveil par minuterie)",
    "INK-12": "étape 5 (rémanence du réglage)",
    "INK-14": "étape 5 (révélation selon la minuterie réglée)",
    "INK-15": "étape 5 (pendant la rémanence, tout règle)",
    "INK-32": "étape 6 (jauge de démarrage)",
    "INK-33": "étape 6 (jauge proportionnelle au délai)",
    "INK-34": "étape 6 (forme de la jauge)",
    "INK-35": "étape 6 (toute action vide la jauge)",
    "INK-36": "étape 6 (rafraîchissement de la jauge)",
    "INK-37": "étape 6 (place et disparition de la jauge)",
    "INK-20": "étape 7 (compteur de partiels sorti du pilote)",
    "INK-22": "étape 9 (complet toutes les 24 h)",
    "INK-50": "étape 3 (disposition sans libellé)",
    "INK-52": "étape 3 (zone libre en haut)",
    "INK-53": "étape 8 (indicateur de batterie)",
}

PREFIXES = "GEN|CMD|PLG|REG|DEM|ECH|MOD|ACQ|ETA|ERR|HP"

spec = (root / "SPEC.md").read_text(encoding="utf-8")
part1 = spec.split("# Partie 2")[0]
# Identifiants définis : en gras, ou en première colonne d'un tableau.
ids = set(re.findall(r"\*\*((?:%s)-\d\d)\b" % PREFIXES, part1))
ids |= set(re.findall(r"^\|\s*((?:%s)-\d\d)\s*\|" % PREFIXES, part1, re.M))

tests = ""
for f in sorted((root / "test/host").glob("test_*.c")):
    tests += f.read_text(encoding="utf-8")
covered = {m.replace("_", "-")
        for m in re.findall(r"(?<![A-Z])(?:%s)_\d\d(?!\d)" % PREFIXES, tests)}

elsewhere = {i for i in ids if i in NOT_ON_HOST}
missing = sorted(i for i in ids if i not in covered and i not in NOT_ON_HOST)
print(f"{len(ids)} exigences en partie 1 : {len(ids & covered)} testées sur "
      f"l'hôte, {len(elsewhere - covered)} vérifiées ailleurs.")
failed = False
if missing:
    print("Sans test :", ", ".join(missing))
    failed = True
else:
    print("Toutes les exigences applicables ont au moins un test.")

# ---- docs/EINK.md -------------------------------------------------------

eink = args.eink.read_text(encoding="utf-8")
ink_ids = set(re.findall(r"^- \*\*(INK-\d\d)\.", eink, re.M))
ink_covered = {m.replace("_", "-")
               for m in re.findall(r"(?<![A-Z])INK_\d\d(?!\d)", tests)}
exceptions = {**INK_DESCRIPTION, **INK_BOARD_ONLY, **INK_NOT_YET}

ink_missing = sorted(i for i in ink_ids
                     if i not in ink_covered and i not in exceptions)
# Un besoin testé ne reste pas « pas encore implémenté ».
stale = sorted(i for i in INK_NOT_YET if i in ink_covered)
# Une exception doit nommer un besoin de EINK.md.
unknown = sorted(i for i in exceptions if i not in ink_ids)

print(f"{len(ink_ids)} besoins dans EINK.md : "
      f"{len(ink_ids & ink_covered)} testés sur l'hôte, "
      f"{len(ink_ids & INK_DESCRIPTION.keys())} de description, "
      f"{len(ink_ids & INK_BOARD_ONLY.keys())} sur la carte ou en essai, "
      f"{len((ink_ids & INK_NOT_YET.keys()) - ink_covered)} pas encore "
      f"implémentés.")
if ink_missing:
    print("Besoins INK sans test ni exception :", ", ".join(ink_missing))
    failed = True
if stale:
    print("Testés mais encore dans INK_NOT_YET (à retirer) :",
          ", ".join(stale))
    failed = True
if unknown:
    print("Exceptions qui ne sont pas des besoins de EINK.md :",
          ", ".join(unknown))
    failed = True
if not (ink_missing or stale or unknown):
    print("Tous les besoins INK ont un test ou une exception.")

sys.exit(1 if failed else 0)
