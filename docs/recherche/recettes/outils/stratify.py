"""Choisit N recettes par source, stratifiées par catégorie devinée (titre et catégorie du site),
puis les découpe en lots de 20. Les recettes du lot pilote sont exclues.
Usage : python3 -I stratify.py <dossier_pages> <source> <N> <premier_lot> <exclure.txt> <dossier_lots_in>"""
import os, re, sys, glob, random, unicodedata
random.seed(20261220)

STRATES = [
    ("pain", r"\bpains?\b|brioche|baguette|focaccia|fougasse|pita|naan|bagel|levain|petits? pains?"),
    ("soupe", r"soupe|veloute|potage|bouillon|gaspacho|minestrone|creme de (?!marron)"),
    ("oeufs", r"oeuf|omelette|quiche|frittata|flan sale|souffle"),
    ("poisson", r"poisson|saumon|cabillaud|thon|crevette|moule|lotte|truite|sardine|maquereau|bar\b|dorade|colin|merlu|saint-jacques|crabe|calamar|homard|gambas|fruits de mer|morue|haddock|lieu"),
    ("viande", r"poulet|boeuf|veau|porc|agneau|canard|dinde|lapin|jambon|saucisse|lard|magret|roti|steak|bourguignon|blanquette|filet mignon|cotes?\b|gigot|chorizo|viande|volaille|pintade|caille|hachis|boulette|burger|carbonnade"),
    ("patisserie", r"tarte|gateau|cake|cookie|biscuit|madeleine|muffin|brownie|financier|macaron|choux|eclair|buche|cheesecake|crumble|clafoutis|sable|galette des rois|pate a|feuillete|meringue|cupcake|beignet|crepe|gaufre|pancake|far\b|kouign|charlotte|entremets|fondant"),
    ("dessert", r"dessert|mousse|creme|panna|tiramisu|compote|glace|sorbet|riz au lait|fruits?|chocolat|caramel|confiture|truffe|verrine sucree|salade de fruits|poire|pomme|fraise"),
    ("feculents", r"pates|spaghetti|lasagne|risotto|\briz\b|gnocchi|pomme de terre|pommes de terre|puree|gratin dauphinois|semoule|couscous|quinoa|lentille|pois chiche|haricot|tagliatelle|penne|ravioli|nouille|polenta|boulgour|frites"),
    ("legumes", r"legume|courgette|aubergine|tomate|carotte|chou|poireau|epinard|brocoli|champignon|poivron|potiron|courge|butternut|salade|ratatouille|tian|endive|haricots verts|asperge|petits pois|betterave|celeri|fenouil|navet|panais|artichaut|avocat"),
]

def strip(s):
    return unicodedata.normalize("NFKD", s.lower()).encode("ascii", "ignore").decode()

def guess(path):
    head = open(path, encoding="utf-8").read(600)
    t = re.search(r"TITRE: (.*)", head); c = re.search(r"CATEGORIE_SITE: (.*)", head)
    title = strip(t.group(1) if t else ""); cat = strip(c.group(1) if c else "")
    for name, rx in STRATES:
        if re.search(rx, title):
            return name
    if "dessert" in cat: return "dessert"
    return "autre"

def main():
    pages, src, n, first, excl, outdir = sys.argv[1], sys.argv[2], int(sys.argv[3]), int(sys.argv[4]), sys.argv[5], sys.argv[6]
    exclude = set(l.strip() for l in open(excl)) if os.path.exists(excl) else set()
    files = sorted(f for f in glob.glob(os.path.join(pages, src, f"{src}-*.txt")) if f not in exclude)
    groups = {}
    for f in files:
        groups.setdefault(guess(f), []).append(f)
    for g in groups.values():
        random.shuffle(g)
    order = [s for s, _ in STRATES] + ["autre"]
    chosen = []
    while len(chosen) < n and any(groups.get(s) for s in order):
        for s in order:
            if groups.get(s) and len(chosen) < n:
                chosen.append(groups[s].pop())
    random.shuffle(chosen)
    counts = {}
    for f in chosen:
        g = guess(f); counts[g] = counts.get(g, 0) + 1
    os.makedirs(outdir, exist_ok=True)
    for i in range(0, len(chosen), 20):
        lot = first + i // 20
        open(os.path.join(outdir, f"{src}-{lot:02d}.txt"), "w").write("\n".join(chosen[i:i+20]) + "\n")
    print(src, len(files), "disponibles,", len(chosen), "choisies", dict(sorted(counts.items())))

main()
