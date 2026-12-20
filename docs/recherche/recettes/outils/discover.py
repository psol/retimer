"""Collecte des URL de recettes par source (sitemaps ou pages de catégories).
Usage : python3 -I discover.py <source> <sortie.txt> <nombre_max>
Débit : une requête par seconde au plus."""
import re, sys, time, random, urllib.request, gzip

UA = "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 Chrome/120 Safari/537.36"
random.seed(20261220)

def get(url):
    time.sleep(1.0)
    req = urllib.request.Request(url, headers={"User-Agent": UA, "Accept-Encoding": "gzip"})
    try:
        with urllib.request.urlopen(req, timeout=30) as r:
            data = r.read()
            if r.headers.get("Content-Encoding") == "gzip" or data[:2] == b"\x1f\x8b":
                data = gzip.decompress(data)
            return data.decode("utf-8", "replace")
    except Exception as e:
        print("ERR", url, e, file=sys.stderr)
        return ""

def locs(xml):
    return [l.replace("&amp;", "&") for l in re.findall(r"<loc>\s*([^<\s]+)\s*</loc>", xml)]

def from_sitemaps(index, keep, files=4, subkeep=lambda s: True):
    subs = [x for x in locs(get(index)) if subkeep(x)]
    random.shuffle(subs)
    urls = set()
    for s in subs[:files]:
        urls.update(u for u in locs(get(s)) if keep(u))
    return list(urls)

def crawl(start_pages, link_re, base, page_param=None, pages=(1,)):
    urls = set()
    for p in start_pages:
        for n in pages:
            url = p if n == 1 or not page_param else f"{p}{page_param}{n}"
            html = get(url)
            for m in re.findall(link_re, html):
                urls.add(m if m.startswith("http") else base + m)
    return list(urls)

def main():
    src, out, nmax = sys.argv[1], sys.argv[2], int(sys.argv[3])
    if src == "marmiton":
        urls = from_sitemaps("https://www.marmiton.org/wsitemap_recipes_index.xml",
                             lambda u: "/recettes/recette_" in u, files=3)
    elif src == "cuisineaz":
        urls = from_sitemaps("https://www.cuisineaz.com/xml/sitemap.xml",
                             lambda u: "/recettes/" in u and u.endswith(".aspx"), files=3, subkeep=lambda s: "recette" in s)
    elif src == "jdf":
        urls = from_sitemaps("https://cuisine.journaldesfemmes.fr/sitemap/",
                             lambda u: "/recette/" in u, files=40)
    elif src == "750g":
        cats = ["/recettes-plats/legumes/", "/recettes-plats/viandes/", "/recettes-plats/volailles/",
                "/recettes-plats/poissons/", "/recettes-plats/pates/", "/recettes-plats/riz/",
                "/recettes-plats/oeufs/", "/recettes-entrees/soupes/", "/recettes-desserts/gateaux/",
                "/recettes-desserts/tartes/", "/recettes-desserts/biscuits/", "/recettes-pains/",
                "/recettes-plats/fruits-de-mer/", "/recettes-desserts/cremes-desserts/"]
        urls = crawl(["https://www.750g.com" + c for c in cats],
                     r'href="(https://www\.750g\.com/[a-z0-9-]+-r\d+\.htm)"', "",
                     page_param="?page=", pages=(1, 2, 3, 5, 8))
    elif src == "ricardo":
        idx = get("https://www.ricardocuisine.com/recettes")
        cats = set(re.findall(r'href="(/recettes/(?:plats-principaux|desserts|entrees|soupes|accompagnements|pains|dejeuners|ingredients)[a-z/-]*)"', idx))
        for c in list(cats)[:12]:
            cats.update(re.findall(r'href="(/recettes/(?:plats-principaux|desserts|entrees|soupes|accompagnements|pains|dejeuners|ingredients)/[a-z-]+)"', get("https://www.ricardocuisine.com" + c)))
        urls = crawl(["https://www.ricardocuisine.com" + c for c in sorted(cats)],
                     r'"(https://www\.ricardocuisine\.com/recettes/\d+-[a-z0-9-]+)"', "")
    else:
        sys.exit("source inconnue")
    urls = sorted(set(urls))
    random.shuffle(urls)
    with open(out, "w") as f:
        f.write("\n".join(urls[:nmax]) + "\n")
    print(src, len(urls), "trouvées,", min(len(urls), nmax), "gardées")

main()
