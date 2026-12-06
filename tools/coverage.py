#!/usr/bin/env python3
"""Liste les exigences de la partie 1 de SPEC.md, et les besoins INK-xx de
docs/EINK.md, qui n'ont aucun test.

Un test « couvre » une exigence quand son nom contient l'identifiant, par
exemple test_ECH_05_ETA_16_reminder_restarts_from_ack couvre ECH-05
(docs/DEVELOPMENT.md, section 1.2).

Certaines exigences ne se vérifient pas sur l'hôte (matériel, principes) :
elles sont listées dans NOT_ON_HOST avec la raison, et vérifiées sur la carte ou
en essai. Les exigences barrées (« ~~**MOD-03.**~~ », « | ~~ETA-17~~ | ») sont
ignorées. Une exigence pas encore implémentée figure dans SPEC_NOT_YET avec
l'étape de docs/PLAN.md qui l'attend ; comme pour INK_NOT_YET, une exigence
encore listée alors qu'un test la cite fait échouer le script.

Pour docs/EINK.md, les besoins sont les lignes « - **INK-xx.** » (les besoins
barrés, « - ~~**INK-xx.**~~ », sont ignorés). Un besoin sans test doit figurer
dans l'une des trois listes d'exceptions ci-dessous, avec sa raison. La liste
INK_NOT_YET se vide à mesure qu'on implémente : on y retire un besoin en même
temps qu'on ajoute son test, et un besoin encore listé alors qu'un test le
cite fait échouer le script.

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
    "CMD-04": "capteur « mains sales » absent du matériel actuel (CLAUDE.md)",
    "CMD-07": "indicateurs d'alerte : vérifiés sur la carte",
    "ACQ-06": "capteur « mains sales » absent du matériel actuel",
    "ACQ-07": "capteur « mains sales » absent du matériel actuel",
    "ACQ-08": "capteur « mains sales » absent du matériel actuel",
    "ACQ-09": "capteur « mains sales » absent du matériel actuel",
    "ERR-05": "capteur « mains sales » absent du matériel actuel",
    "ETA-02": "état sans transition propre, couvert par ETA-10 à ETA-13",
    "ETA-03": "couvert par DEM-01 à DEM-04",
    "ETA-04": "couvert par ECH et MOD",
    "ETA-06": "couvert par ECH-04",
    "HP-01": "hors périmètre",
    "HP-02": "hors périmètre",
    "HP-03": "hors périmètre",
}

# Exigences pas encore implémentées, avec l'étape qui les attend (docs/PLAN.md).
SPEC_NOT_YET = {
    "PLG-04": "étape 14 (filtre de cohérence)",
    "REG-05": "étape 14 (filtre de cohérence)",
    "DEM-05": "étape 16 (machine : réglage et décompte)",
    "DEM-06": "étape 16 (machine : réglage et décompte)",
    "MOD-05": "étape 16 (décompte suspendu pendant un réglage)",
    "ETA-31": "étape 16 (machine : réglage et décompte)",
    "ECH-09": "étape 17 (chronomètre de dépassement)",
    "ACQ-10": "étape 17 (dépassement)",
    "ETA-09": "étape 17 (dépassement)",
    "ETA-22": "étape 17 (dépassement)",
    "ETA-24": "étape 17 (dépassement)",
    "ETA-25": "étape 17 (dépassement)",
    "ETA-26": "étape 17 (dépassement)",
    "ETA-27": "étape 17 (dépassement)",
    "ETA-28": "étape 17 (dépassement)",
    "ERR-10": "étape 17 (dépassement)",
    "DEM-07": "étape 19 (dernier programme)",
    "CMD-09": "étape 19 (dernier programme)",
    "ERR-09": "étape 19 (dernier programme)",
    "ETA-32": "étape 19 (dernier programme)",
    "ETA-23": "étape 20 (extinction automatique)",
    "ETA-29": "étape 20 (extinction automatique)",
    "ETA-30": "étape 20 (extinction automatique)",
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

# Besoins pas encore implémentés, avec ce qui les attend (docs/PLAN.md).
INK_NOT_YET = {
    "INK-22": "étape 9 (complet toutes les 24 h), reportée après la logique d'extinction",
    "INK-23": "étape 9 (journal des rafraîchissements de 24 h), reportée avec INK-22",
    "INK-60": "étape 16 (machine à états explicite)",
    "INK-61": "étape 15 (action à l'appui, délais au relâchement)",
    "INK-62": "étape 16 (jauge au relâchement)",
    "INK-63": "étape 14 (réglage lié)",
    "INK-64": "étape 14 (règle normale du rappel)",
    "INK-65": "étape 16 (temps précis 15 s)",
    "INK-66": "étapes 17 et 18 (zone du rappel multifonction)",
    "INK-67": "étape 17 (dépassement)",
    "INK-68": "étape 18 (veille assumée)",
    "INK-69": "étape 20 (écran d'arrêt)",
    "INK-70": "étape 18 (batterie par état)",
    "INK-71": "étape 15 (pas d'extinction manuelle)",
    "INK-72": "étape 19 (dernier programme)",
    "INK-73": "étape 16 (révélation sans suspension)",
}

PREFIXES = "GEN|CMD|PLG|REG|DEM|ECH|MOD|ACQ|ETA|ERR|HP"

spec = (root / "SPEC.md").read_text(encoding="utf-8")
part1 = spec.split("# Partie 2")[0]
# Identifiants définis : en gras, ou en première colonne d'un tableau.
ids = set(re.findall(r"(?<!~~)\*\*((?:%s)-\d\d)\b" % PREFIXES, part1))
ids |= set(re.findall(r"^\|\s*((?:%s)-\d\d)\s*\|" % PREFIXES, part1, re.M))

tests = ""
for f in sorted((root / "test/host").glob("test_*.c")):
    tests += f.read_text(encoding="utf-8")
covered = {m.replace("_", "-")
        for m in re.findall(r"(?<![A-Z])(?:%s)_\d\d(?!\d)" % PREFIXES, tests)}

elsewhere = {i for i in ids if i in NOT_ON_HOST}
missing = sorted(i for i in ids if i not in covered and i not in NOT_ON_HOST
                 and i not in SPEC_NOT_YET)
spec_stale = sorted(i for i in SPEC_NOT_YET if i in covered)
spec_unknown = sorted(i for i in {**NOT_ON_HOST, **SPEC_NOT_YET}
                      if i not in ids)
print(f"{len(ids)} exigences en partie 1 : {len(ids & covered)} testées sur "
      f"l'hôte, {len(elsewhere - covered)} vérifiées ailleurs, "
      f"{len((ids & SPEC_NOT_YET.keys()) - covered)} pas encore implémentées.")
failed = False
if missing:
    print("Sans test :", ", ".join(missing))
    failed = True
if spec_stale:
    print("Testées mais encore dans SPEC_NOT_YET (à retirer) :",
          ", ".join(spec_stale))
    failed = True
if spec_unknown:
    print("Exceptions qui ne sont pas des exigences de la partie 1 :",
          ", ".join(spec_unknown))
    failed = True
if not (missing or spec_stale or spec_unknown):
    print("Toutes les exigences applicables ont un test ou une exception.")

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
