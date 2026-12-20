"""Prépare les articles d'Ottolenghi (API du Guardian, déjà téléchargés) en fichiers texte
et en listes de lots de 20 articles. Usage : python3 -I guardian_prep.py <dossier_raw> <dossier_pages> <dossier_lots_in>"""
import json, glob, re, os, sys, html, random
raw, pages, lots = sys.argv[1:4]
random.seed(20261220)
arts = {}
for f in glob.glob(os.path.join(raw, "p*.json")) + glob.glob(os.path.join(raw, "q", "q*.json")):
    for a in json.load(open(f))["response"].get("results", []):
        by = (a.get("fields", {}).get("byline") or "").strip()
        if by.lower() in ("yotam ottolenghi",):
            arts[a["id"]] = a
RX = r"(?:Serves|Makes|Feeds)\s+(?:\d|about|up|a|two|four|six|eight)"
keep = [a for a in arts.values() if re.search(RX, a["fields"].get("body", ""))]
keep.sort(key=lambda a: a["webPublicationDate"])
os.makedirs(pages, exist_ok=True)
files = []
for i, a in enumerate(keep, 1):
    body = a["fields"]["body"]
    paras = re.split(r"</p>|<br\s*/?>|</h2>|</li>", body)
    out, n = [], 0
    for p in paras:
        t = re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", " ", p))).strip()
        if t:
            n += 1
            out.append(f"{n}. {t}")
    fn = os.path.join(pages, f"guardian-{i:04d}.txt")
    open(fn, "w").write(f"URL: {a['webUrl']}\nTITRE: {a['webTitle']}\nDATE: {a['webPublicationDate'][:10]}\n"
                        f"RECETTES ESTIMEES DANS L'ARTICLE: {len(re.findall(RX, body))}\n"
                        "TEXTE (paragraphes numérotés ; ingrédients et étapes mêlés, comme dans l'article) :\n"
                        + "\n".join(out) + "\n")
    files.append(fn)
random.shuffle(files)
os.makedirs(lots, exist_ok=True)
for k in range(0, len(files), 20):
    open(os.path.join(lots, f"guardian-{k // 20 + 1:02d}.txt"), "w").write("\n".join(files[k:k + 20]) + "\n")
est = sum(len(re.findall(RX, a["fields"]["body"])) for a in keep)
print(len(arts), "articles signés Ottolenghi seul,", len(keep), "avec recette,", est, "recettes estimées,", (len(files) + 19) // 20, "lots")
