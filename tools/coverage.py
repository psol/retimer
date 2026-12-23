#!/usr/bin/env python3
"""Liste les exigences de la partie 1 de SPEC.md, et les besoins INK-xx de
docs/EINK.md, qui n'ont aucun test.

Un test « couvre » une exigence quand son nom contient l'identifiant, par
exemple test_ECH_05_ETA_16_reminder_restarts_from_ack couvre ECH-05
(docs/DEVELOPMENT.md, section 1.2).

Certaines exigences ne se vérifient pas sur l'hôte (matériel, principes) :
elles sont listées dans NOT_ON_HOST avec la raison, et vérifiées sur la carte ou
en essai. Une exigence pas encore implémentée figure dans SPEC_NOT_YET avec
l'étape de docs/PLAN.md qui l'attend ; comme pour INK_NOT_YET, une exigence
encore listée alors qu'un test la cite fait échouer le script.

Les transitions ETA-10 à ETA-32 de SPEC.md sont dans la table des
transitions de docs/EINK.md, section 14 : les identifiants ETA cités dans
cette table comptent comme des exigences de la partie 1.

Pour docs/EINK.md, les besoins sont les lignes « - **INK-xx.** ». Un besoin sans test doit figurer
dans l'une des trois listes d'exceptions ci-dessous, avec sa raison. La liste
INK_NOT_YET se vide à mesure qu'on implémente : on y retire un besoin en même
temps qu'on ajoute son test, et un besoin encore listé alors qu'un test le
cite fait échouer le script.

Identifiants retirés (docs/identifiants-retires.md) : le script échoue si
un identifiant du journal est de nouveau défini dans SPEC.md ou EINK.md
(réemploi d'un numéro), ou s'il est encore cité dans le code ou les tests
(components/, main/, test/host/). Il affiche le prochain numéro libre de
chaque thème, compté sur les identifiants vivants et retirés.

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
    "CMD-07": "indicateurs d'alerte : vérifiés sur la carte",
    "ETA-02": "état sans transition propre, couvert par ETA-10 à ETA-13",
    "ETA-03": "couvert par DEM-01 à DEM-04",
    "ETA-04": "couvert par ECH et MOD",
    "ETA-06": "couvert par ECH-04",
    "HP-01": "hors périmètre",
    "HP-02": "hors périmètre",
    "HP-03": "hors périmètre",
    "HP-04": "hors périmètre",
}

# Exigences pas encore implémentées, avec l'étape qui les attend (docs/PLAN.md).
SPEC_NOT_YET = {
    "REG-08": "étape 7 (réglage par jalons)",
    "REG-09": "étape 7 (réglage par jalons)",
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
}

PREFIXES = "GEN|CMD|PLG|REG|DEM|ECH|MOD|ACQ|ETA|ERR|HP"

spec = (root / "SPEC.md").read_text(encoding="utf-8")
part1 = spec.split("# Partie 2")[0]
# Identifiants définis : en gras, ou en première colonne d'un tableau.
ids = set(re.findall(r"(?<!~~)\*\*((?:%s)-\d\d)\b" % PREFIXES, part1))
ids |= set(re.findall(r"^\|\s*((?:%s)-\d\d)\s*\|" % PREFIXES, part1, re.M))
# Les transitions ETA-10 à ETA-32 sont dans la table des transitions de
# docs/EINK.md, section 14 (SPEC.md, section 9) : chaque identifiant ETA cité
# dans cette table est une exigence comme celles de la partie 1.
eink = args.eink.read_text(encoding="utf-8")
transitions = eink.split("### Transitions", 1)[-1]
ids |= set(re.findall(r"\b(ETA-\d\d)\b", transitions))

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
print(f"{len(ids)} exigences en partie 1 et transitions : {len(ids & covered)} testées sur "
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

# ---- Identifiants retirés (docs/identifiants-retires.md) ----------------

ALL_PREFIXES = PREFIXES + "|MAT|CST|OUV|INK"
retired_text = (root / "docs" / "identifiants-retires.md").read_text(
    encoding="utf-8")
retired = set(re.findall(r"^\|\s*((?:%s)-\d\d)\s*\|" % ALL_PREFIXES,
                         retired_text, re.M))
# Tous les identifiants définis, parties 1 et 2 de SPEC.md comprises.
defined = set(re.findall(r"\*\*((?:%s)-\d\d)\b" % ALL_PREFIXES, spec))
defined |= set(re.findall(r"^\|\s*((?:%s)-\d\d)\s*\|" % ALL_PREFIXES,
                          spec, re.M))
defined |= ids | ink_ids
reused = sorted(defined & retired)
code = tests
for folder in ("components", "main"):
    for f in sorted((root / folder).rglob("*.[ch]")):
        code += f.read_text(encoding="utf-8")
cited = {m.replace("_", "-")
         for m in re.findall(r"(?<![A-Z])(?:%s)[-_]\d\d(?!\d)" % ALL_PREFIXES,
                             code)}
# Retirés dont le code cite encore l'identifiant, en attendant que
# l'étape 7 de docs/PLAN.md (réglage par jalons) remplace ce code. À vider
# à cette étape.
RETIRED_STILL_CITED = {"REG-03", "CST-04"}
stale_citations = sorted((cited & retired) - RETIRED_STILL_CITED)
if reused:
    print("Identifiants retirés réutilisés (docs/identifiants-retires.md) :",
          ", ".join(reused))
    failed = True
if stale_citations:
    print("Identifiants retirés encore cités dans le code ou les tests :",
          ", ".join(stale_citations))
    failed = True
if not (reused or stale_citations):
    print(f"{len(retired)} identifiants retirés : aucun réemploi, aucune "
          "citation dans le code.")
used = defined | retired
next_free = []
for prefix in ALL_PREFIXES.split("|"):
    numbers = [int(i.split("-")[1]) for i in used
               if i.split("-")[0] == prefix]
    next_free.append(f"{prefix}-{max(numbers, default=0) + 1:02d}")
print("Prochains numéros libres :", ", ".join(next_free))

sys.exit(1 if failed else 0)
