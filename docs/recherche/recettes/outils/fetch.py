"""Télécharge des recettes et en extrait le texte utile (schema.org Recipe).
Usage : python3 -I fetch.py <urls.txt> <dossier_sortie> <prefixe>
Écrit <prefixe>-NNNN.txt (titre, catégorie, ingrédients, étapes, récapitulatifs)
et index.tsv (fichier, url, statut). Une requête par seconde au plus."""
import json, re, sys, time, os, html, urllib.request, gzip

UA = "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 Chrome/120 Safari/537.36"

def get(url):
    req = urllib.request.Request(url, headers={"User-Agent": UA, "Accept-Encoding": "gzip"})
    with urllib.request.urlopen(req, timeout=30) as r:
        data = r.read()
        if data[:2] == b"\x1f\x8b":
            data = gzip.decompress(data)
        return data.decode("utf-8", "replace")

def find_recipe(obj):
    if isinstance(obj, list):
        for o in obj:
            r = find_recipe(o)
            if r: return r
    elif isinstance(obj, dict):
        t = obj.get("@type")
        if t == "Recipe" or (isinstance(t, list) and "Recipe" in t):
            return obj
        for k in ("@graph", "mainEntity"):
            if k in obj:
                r = find_recipe(obj[k])
                if r: return r
    return None

def clean(s):
    s = html.unescape(re.sub(r"<[^>]+>", " ", str(s)))
    return re.sub(r"\s+", " ", s).strip()

def steps(ins):
    out = []
    if isinstance(ins, str):
        parts = [p for p in re.split(r"(?:\n|<br\s*/?>|</p>|</li>)", ins) if clean(p)]
        return [clean(p) for p in parts]
    for it in ins or []:
        if isinstance(it, str):
            out.append(clean(it))
        elif isinstance(it, dict):
            if it.get("@type") == "HowToSection":
                name = clean(it.get("name", ""))
                sub = steps(it.get("itemListElement", []))
                if name and sub:
                    sub[0] = f"[{name}] " + sub[0]
                out += sub
            else:
                out.append(clean(it.get("text") or it.get("name") or ""))
    return [s for s in out if s]

def extract(page):
    for block in re.findall(r'<script[^>]*application/ld\+json[^>]*>(.*?)</script>', page, re.S):
        try:
            data = json.loads(block.strip())
        except Exception:
            continue
        r = find_recipe(data)
        if r:
            return r
    return None

def as_list(v):
    if v is None: return []
    return v if isinstance(v, list) else [v]

def main():
    urls = [u.strip() for u in open(sys.argv[1]) if u.strip()]
    outdir, prefix = sys.argv[2], sys.argv[3]
    os.makedirs(outdir, exist_ok=True)
    idx = open(os.path.join(outdir, "index.tsv"), "a")
    for i, url in enumerate(urls, 1):
        fn = f"{prefix}-{i:04d}.txt"
        path = os.path.join(outdir, fn)
        if os.path.exists(path):
            continue
        t0 = time.time()
        try:
            r = extract(get(url))
        except Exception as e:
            idx.write(f"{fn}\t{url}\terreur {e}\n"); idx.flush()
            time.sleep(1); continue
        st = steps(r.get("recipeInstructions")) if r else []
        if not r or not st:
            idx.write(f"{fn}\t{url}\tsans_recette\n"); idx.flush()
        else:
            lines = [f"URL: {url}", f"TITRE: {clean(r.get('name',''))}",
                     f"CATEGORIE_SITE: {clean(', '.join(map(str, as_list(r.get('recipeCategory')))))}",
                     f"RECAPITULATIF (contrôle seulement): prepTime={r.get('prepTime','')} cookTime={r.get('cookTime','')} totalTime={r.get('totalTime','')}",
                     "INGREDIENTS:"]
            lines += ["- " + clean(x) for x in as_list(r.get("recipeIngredient"))]
            lines.append("ETAPES:")
            lines += [f"{n}. {s}" for n, s in enumerate(st, 1)]
            open(path, "w").write("\n".join(lines) + "\n")
            idx.write(f"{fn}\t{url}\tok\n"); idx.flush()
        time.sleep(max(0, 1.0 - (time.time() - t0)))

main()
