# Durées usuelles en cuisine : synthèse

Recherche du sujet 3 du plan de la molette (section 5) : quelles durées
règle-t-on vraiment, pour choisir les seuils et les jalons éventuels, et
pour vérifier la liste du rappel (REG-06). Ce document est un résultat de
recherche, pas un besoin : il ne modifie ni SPEC.md ni EINK.md.

Les chiffres complets sont dans [chiffres.md](chiffres.md), produit par
`outils/synth.py` à partir de [durees.csv](durees.csv). La consigne donnée
aux agents est dans [consigne.md](consigne.md).

## Méthode

- **Date de collecte** : toutes les pages (sites français et API du Guardian)
  ont été téléchargées le 20 décembre 2026, et extraites le même jour. Les
  sites changent leurs pages : un nouveau téléchargement ne redonnera pas
  exactement les mêmes textes.
- **Sources** : 1 520 recettes françaises (Marmiton, 750g, Cuisine AZ, Journal
  des Femmes, Ricardo ; 300 par site, plus 20 recettes du lot pilote) et
  237 recettes d'Yotam Ottolenghi publiées dans le Guardian, tirées de
  217 articles signés par lui seul. En tout, 1 757 recettes et 5 245 lignes.
- **Ottolenghi** : l'objectif de 400 recettes n'est pas atteint. L'API du
  Guardian ne rend que 252 articles sous son nom, presque tous de 2006 à 2012,
  dont plusieurs collectifs ou sans recette. Benoît a accepté de s'en tenir là.
- **Recettes françaises** : les URL viennent des plans de site ou des pages de
  catégories (`outils/discover.py`). Les étapes sont lues dans le bloc
  schema.org `Recipe` (`outils/fetch.py`). L'échantillon est stratifié par
  catégorie devinée sur le titre (`outils/stratify.py`).
- **Extraction** : des agents (petit modèle) traitent des lots de 20 recettes, soit
  75 lots français, 11 lots Ottolenghi et le pilote `fr-00`. Le prompt est
  construit par `outils/mkprompt.py` à partir de `outils/modele-prompt.md`.
  Les lots sont dans [lots/](lots/).
- **Publication** : les agents notent pour chaque durée le passage exact du
  texte (colonne `citation`), qui sert à l'extraction et au contrôle. Ce
  passage reprend le texte des sites : il n'est pas publié.
  `outils/publish.py` retire cette colonne des lots, du contrôle et de
  l'agrégat. L'URL et le numéro d'étape suffisent pour retrouver le passage.
  La chaîne complète est décrite dans [outils/README.md](outils/README.md).
- **Contrôle** : un modèle plus fort réextrait environ 5 % des recettes, sans
  voir le résultat des agents ([controle/](controle/)) :

  | Échantillon | Recettes | Accord des lignes | Lignes chiffrées | Valeurs seules |
  |---|---:|---:|---:|---:|
  | Pilote français | 20 | 93,2 % | — | — |
  | Production française | 75 | 91,1 % | 94,1 % | 99,3 % |
  | Ottolenghi | 14 | 85,4 % | 87,3 % | 93,0 % |

  Accord = 2 × lignes identiques ÷ (lignes de l'agent + lignes de la
  référence). « Valeurs seules » ne compare que les bornes. Le seuil de 90 %
  est atteint pour les recettes françaises. Pour Ottolenghi, l'échantillon est
  petit (46 lignes). Les écarts portent sur un rappel ou une répétition
  oubliés (« à mi-cuisson », « ×3 »), et sur des lignes `sans_duree`
  ajoutées ou omises. Deux durées diffèrent vraiment : « 1–2 min » lue
  « 25 min », et une nuit au réfrigérateur découpée autrement. Ces écarts ne déplacent pas le classement des durées.
  On n'a donc pas relancé de lot.

## 1. Les durées les plus fréquentes

**Cuisson** (2 756 durées, borne basse) : 10 min (12,6 %), 5 min (12,5 %),
2 min, 15 min, 20 min (8,3 à 8,4 % chacune), 1 min (7,5 %), 30 min, 3 min
(6 %), puis 25 min et 4 min (3,4 %), 8 min, 1 h, 40 min, 45 min, 35 min et
12 min. À elles seules, les huit premières valeurs font 76 % des cuissons.

En prenant la borne haute, les mêmes valeurs restent en tête. 5 min passe
devant 10 min, et une seule valeur entre dans les 30 : 22 min (10 fois). Une
fourchette se ferme presque toujours sur une valeur ronde (« 20–25 min »,
« 8–10 min »).

Les recettes d'Ottolenghi sont plus courtes en tête : 2 min, 1 min et 10 min
(12 % chacune), puis 5 min. Il fait beaucoup griller, toaster ou blanchir
brièvement, alors que les recettes françaises mijotent et passent au four
plus longtemps. Les valeurs dominantes sont pourtant les mêmes.

**Attente** (821 durées) : 1 h (17 %), 30 min (16 %), 2 h (10 %), 5, 10 et
15 min (9 à 10 % chacune), 8 h (une nuit, 5,5 %), 20 min, 3 h, 4 h, 24 h, puis
12 h. Les attentes se comptent en heures rondes, et une nuit est notée en
fourchette de 8 à 12 h.

## 2. Répartition par tranches

| Tranche | Cuisson | Attente |
|---|---:|---:|
| < 1 min | 1,6 % | 0,1 % |
| 1–5 min | 25,6 % | 2,9 % |
| 5–20 min | 42,0 % | 28,4 % |
| 20–60 min | 25,3 % | 21,3 % |
| 1–3 h | 4,6 % | 29,1 % |
| > 3 h | 0,9 % | 18,1 % |

Ce qu'on en tire pour les seuils du réglage :

- **Sous 1 min** (1,6 %) : 30 s, 15 s et 10 s. Le pas de 5 s n'est presque
  jamais utile, sauf pour les tout premiers crans.
- **De 1 à 20 min** (68 % des cuissons) : tout tombe sur la minute entière.
  Aucune des 1 157 cuissons de 5 à 20 min n'a de secondes, et les rares
  « 1 min 30 » sont sous 5 min. Au-delà de 5 min, un pas d'une minute suffit.
- **De 20 à 60 min** : 848 cuissons de 20 min et plus, dont 6 seulement ne
  sont pas un multiple de 5 min (22, 23, 24, 27, 28 min). Un pas de 5 min
  au-delà de 20 min perd 0,7 % des cuissons longues.
- **Au-delà d'une heure** (5,5 %) : 1 h, 1 h 15, 1 h 30, 2 h, 2 h 30, 3 h. Le
  quart d'heure suffit.

## 3. Couverture

Part des durées atteintes exactement (borne basse ; borne haute entre
parenthèses) :

| Liste | Cuisson | Attente |
|---|---:|---:|
| Pas actuels (crans depuis 0) | 99,7 % (99,6 %) | 100 % |
| Pas candidats de la section 4 | 99,8 % (99,5 %) | 100 % |
| Jalons candidats de R3 (17 valeurs) | 82,7 % (81,7 %) | 84,4 % |

Les deux profils de pas atteignent presque tout. Le profil candidat, avec un
pas d'une minute dès 5 min et de 5 min dès 20 min, perd les 22, 23, 24, 27 et
28 min ; le profil actuel ne les perd pas. Si une fourchette est donnée, le
profil candidat atteint l'une de ses valeurs dans 99,9 % des cas.

Les jalons de R3 laissent 17 % des cuissons à finir par crans courts. Les
valeurs fréquentes qui manquent sont : 4 min (95), 8 min (78), 35 min (51),
12 min (47), 6 min (37), 7 min (33), 30 s (25), 18 min (23) et 50 min (23).
Couverture des cuissons si l'on ajoute des jalons (calcul fait à part sur
`durees.csv`) :

| Jalons | Nombre | Cuisson |
|---|---:|---:|
| R3 | 17 | 82,6 % |
| R3 + 4 et 8 min | 19 | 88,9 % |
| R3 + 4, 8, 12 et 35 min | 21 | 92,5 % |
| R3 + 4, 6, 7, 8, 12, 35 et 50 min | 24 | 95,8 % |

Chaque jalon ajouté allonge le parcours d'une image. Ajouter 4 et 8 min
coûte deux images et gagne 6 points, parce que ces jalons tombent là où les
cuissons sont les plus denses.

## 4. Intervalles de rappel

Peu de recettes en donnent un : 59 lignes dans 58 recettes, soit 3 %. La
plupart, 42, sont un « retourner à mi-cuisson ». Pour celles-là, l'intervalle
calculé (moitié de la cuisson) n'est pas une valeur ronde : 12 min 30 s,
7 min 30 s, 2 min 30 s. 33 intervalles sur 59 sont dans la liste de REG-06.
Les intervalles explicites (« arroser toutes les 15 min », « remuer toutes
les 5 min ») sont tous dans REG-06 : 5 min (9), 15 min (9), 10 min (6),
3 min (4), 2, 20, 45 min et 1 h. Ceux qui en sortent viennent tous d'une
mi-cuisson ou d'un « N fois pendant D », et la valeur de REG-06 la plus
proche convient au geste (retourner vers la moitié).

Répétitions relevées : surtout « ×2 par côté » (86 lignes), puis des cuissons
en plusieurs fournées (×2, ×3).

**Pour REG-06** : la liste convient. Aucune valeur fréquente n'y manque.
Aucune recette ne demande 1 ou 30 min, et 45 min n'apparaît qu'une fois,
mais ces valeurs restent cohérentes avec les cuissons longues.

## 5. Cuissons mesurées par recette

| Cuissons mesurées | Recettes |
|---:|---:|
| 0 | 20,4 % |
| 1 | 38,8 % |
| 2 | 20,1 % |
| 3 | 10,8 % |
| 4 ou plus | 10,0 % |

Seulement 39 % des recettes ont une cuisson unique. 41 % en ont plusieurs,
souvent enchaînées (saisir, puis four ; faire revenir, puis mijoter). Les
soupes et les volailles en ont le plus, environ 2 par recette. Par ailleurs,
41 % des recettes ont au moins une cuisson sans durée (« jusqu'à ce que ce
soit doré »), et 7 % n'ont aucune durée (130 recettes). La minuterie sert
donc **une étape à la fois** : la globale se règle pour une étape, puis se
relance (DEM-07, dernier programme), plutôt que pour toute la recette.

## Conclusions pour la molette

1. **Seuils** : pas fin sous 1 min, d'une minute jusqu'à 20 min, de 5 min
   jusqu'à 1 h, d'un quart d'heure au-delà. Tout cela est compatible avec
   les deux profils de la section 4. Le profil candidat perd moins de 1 % des
   cuissons, celles de 22 à 28 min qui ne sont pas un multiple de 5.
2. **Jalons (R3)** : la liste candidate couvre 83 % des cuissons. Ajouter
   4 et 8 min la porte à 89 % pour deux images de plus. Ajouter aussi 12 et
   35 min la porte à 92,5 %. Au-delà, le gain par jalon devient faible.
3. **Rappel (REG-06)** : la liste convient, sans changement.
4. **Durées longues** : les attentes (levée, réfrigérateur, nuit) vont
   jusqu'à 12 h et au-delà. Elles se règlent rarement à la minuterie de
   cuisine, et rien n'oblige à en tenir compte dans les jalons.

## Limites

- Les sites français mélangent des recettes d'auteurs et de particuliers.
  Les durées y sont arrondies et parfois recopiées des champs `cookTime`.
- Quelques pages sources sont défectueuses : étapes en double chez Cuisine AZ
  (recettes `cuisineaz-06-10`, `cuisineaz-14-05` et `cuisineaz-15-11`, dont
  les durées ne sont comptées qu'une fois), une recette tronquée
  (`cuisineaz-15-08`), et environ 17 % des pages Ricardo sans bloc
  `Recipe`, écartées du tirage.
- Le classement entre `sans_duree`, attente et préparation est en partie
  subjectif. C'est là que se trouvent la plupart des écarts du contrôle.
- Les recettes d'Ottolenghi datent surtout de 2006 à 2012 et sont en anglais.
  Ses livres récents ne sont pas dans l'échantillon.
- Ni les textes des recettes ni les passages cités par les agents ne sont
  conservés dans le dépôt. `outils/fetch.py` permet de retélécharger les
  pages, mais pas forcément dans leur version du 20 décembre 2026.
