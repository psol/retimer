#!/usr/bin/env python3
"""Essai de tools/coverage.py (CI).

Vérifie que le contrôle de couverture des besoins INK-xx passe sur le dépôt,
échoue quand un besoin n'a ni test ni exception, et quand un identifiant
retiré (docs/identifiants-retires.md) est réutilisé.

    python3 tools/test_coverage.py     code de sortie 1 si un essai échoue
"""
import pathlib
import subprocess
import sys
import tempfile

root = pathlib.Path(__file__).resolve().parent.parent
script = root / "tools" / "coverage.py"
eink = (root / "docs" / "EINK.md").read_text(encoding="utf-8")


def run(text=None):
    """Lance coverage.py, sur EINK.md ou sur le texte donné."""
    command = [sys.executable, str(script)]
    with tempfile.TemporaryDirectory() as folder:
        if text is not None:
            path = pathlib.Path(folder) / "EINK.md"
            path.write_text(text, encoding="utf-8")
            command += ["--eink", str(path)]
        result = subprocess.run(command, capture_output=True, text=True)
    return result.returncode, result.stdout


failures = []

code, out = run()
if code != 0:
    failures.append("le dépôt devrait passer :\n" + out)

code, out = run(eink + "\n- **INK-99. Besoin d'essai.** Sans test.\n")
if code != 1 or "INK-99" not in out:
    failures.append("un besoin sans test ni exception devrait échouer :\n"
                    + out)

code, out = run(eink + "\n- **INK-35. Réemploi.** Numéro retiré.\n")
if code != 1 or "réutilisés" not in out or "INK-35" not in out:
    failures.append("un identifiant retiré réutilisé devrait échouer :\n"
                    + out)

for failure in failures:
    print("ÉCHEC :", failure)
if failures:
    sys.exit(1)
print("Contrôle de couverture : 3 essais réussis.")
