# Outils de la recherche sur les durées de cuisson

Scripts Python 3 (bibliothèque standard seulement) qui ont produit les
données de [../synthese.md](../synthese.md). On les lance avec `python3 -I`,
depuis un dossier de travail hors du dépôt : les pages téléchargées et les
CSV de travail n'ont pas à y entrer (voir « Ce qui est publié »).

## La chaîne

1. **Collecte des URL** : `discover.py <source> <urls.txt> <nombre_max>`
   (sources `marmiton`, `750g`, `cuisineaz`, `jdf`, `ricardo`), par les plans
   de site ou les pages de catégories.
2. **Téléchargement** : `fetch.py <urls.txt> <dossier_pages> <préfixe>` lit le
   bloc schema.org `Recipe` de chaque page et en écrit le texte utile.
   Débit : une requête par seconde. Pour le Guardian, les réponses de l'API
   (`content.guardianapis.com`, tag `profile/yotamottolenghi`, champ
   `bodyText`) ont été téléchargées directement, une page de résultats par
   fichier `p*.json` (et `q/q*.json` pour la recherche plein texte), avec une clé de développeur personnelle (non fournie).
3. **Tirage des lots** : `stratify.py` pour les sites français (300 recettes
   par source, stratifiées par catégorie devinée, découpées en lots de 20),
   `guardian_prep.py` pour les articles d'Ottolenghi.
4. **Prompt des agents** : `mkprompt.py <liste.txt> <lot> <sortie.csv>`
   assemble [modele-prompt.md](modele-prompt.md) et
   [../consigne.md](../consigne.md). Chaque agent écrit un CSV de travail.
5. **Vérification** : `validate.py <lot.csv>...` (colonnes, nombre de
   recettes, natures, catégories, durées).
6. **Contrôle** : `compare.py <agent.csv> <référence.csv> [ids.txt]` mesure
   l'accord entre les agents et la réextraction de référence.
7. **Agrégation et chiffres** : `synth.py <dossier_lots> <agrégat.csv> >
   chiffres.md`.
8. **Publication** : `publish.py <source> <destination>` (fichier ou dossier)
   écrit les CSV publiés, sans la colonne `citation`.

Les scripts tirent au sort avec une graine fixe (`20261220`) : le même jeu de
pages donne les mêmes lots. Les sites, eux, changent : les pages de la
recherche ont été téléchargées le 20 décembre 2026.

## Ce qui est publié

Les CSV de travail ont une colonne `citation`, le passage exact du texte
(25 mots au plus), qui sert à l'extraction et au contrôle. Ce passage reprend
le texte des sites et du Guardian, qui ne nous appartient pas : il ne
quitte pas le dossier de travail. `publish.py` retire cette colonne des
lots ([../lots/](../lots/)), des références du contrôle
([../controle/](../controle/)) et de l'agrégat
([../durees.csv](../durees.csv)). Les pages téléchargées ne sont pas
publiées non plus.

`validate.py`, `compare.py` et `synth.py` lisent les deux formats : les
chiffres de `synth.py` sont les mêmes sur les fichiers de travail et sur les
fichiers publiés.

Pour la recherche :

    python3 -I publish.py <lots_de_travail> ../lots
    python3 -I publish.py <contrôle_de_travail> ../controle
    python3 -I synth.py <lots_de_travail> durees_travail.csv > ../chiffres.md
    python3 -I publish.py durees_travail.csv ../durees.csv
