# EINK.md

Comportement attendu de l'affichage sur l'écran e-ink du M5Stack CoreInk. À lire
avec [SPEC.md](../SPEC.md) (besoins fonctionnels de la minuterie, commandes comprises) et
[CLAUDE.md](../CLAUDE.md) (guide de travail). La fiche matérielle de l'écran est
dans [coreink.md](coreink.md).

## Introduction

### Pourquoi ce document

L'écran e-ink garde l'image sans consommer, mais il est lent (0,33 s pour une
mise à jour partielle, 0,66 s pour une mise à jour complète, mesuré sur la
carte), il clignote mal et il s'use avec le nombre de rafraîchissements. Une
minuterie qui décompte demande des mises à jour fréquentes : l'affichage doit
donc être adapté à l'écran. SPEC.md dit ce que fait la minuterie ; ce
document dit comment cet écran le montre, et définit les valeurs retenues des
constantes que SPEC.md lui renvoie (CST-07, CST-08).

Il traite : la précision de l'affichage selon le temps restant, les règles
de rafraîchissement, le démarrage imminent, les alertes à l'écran, les
particularités des commandes du CoreInk, l'enchaînement des écrans (machine à
états, section 14), les recommandations du fabricant et nos écarts. L'état d'avancement de l'implémentation n'est pas suivi ici : les
étapes à faire sont dans [PLAN.md](PLAN.md). Il ne traite ni la logique de la
minuterie (SPEC.md), ni l'électronique (`docs/coreink.md`).

### Comment le lire

- Chaque besoin porte un identifiant **`INK-xx`**, stable : jamais réutilisé ni
  renuméroté, comme dans SPEC.md. On le cite dans les commits, les tests et les
  commentaires du code (« Implémente INK-04 »). Un besoin retiré est
  supprimé du document et inscrit au
  [journal des identifiants retirés](identifiants-retires.md).
- Un besoin qui précise une exigence de SPEC.md la cite entre parenthèses.
- Ce document ne contredit pas SPEC.md et ne le modifie pas : une retouche
  de SPEC.md se fait avec l'accord de Benoît (CLAUDE.md).
- Ce document vaut pour l'écran e-ink retenu (CLAUDE.md, « Choix du
  matériel »).

### Vocabulaire

| Terme | Sens |
|---|---|
| **Valeur précise** | Le temps restant d'une minuterie, arrondi à la seconde supérieure (9,3 s restantes s'affichent `00:10`). C'est la seule valeur arrondie ; les niveaux dizaine et minute ne font que masquer des chiffres de cette valeur (INK-03). |
| **Niveau** | Précis, dizaine ou minute : combien de chiffres de la valeur précise on affiche. |
| **Tiret** | Caractère `-` qui remplace un chiffre masqué. |
| **Rémanence du réglage**, **temps précis** | Le temps pendant lequel l'affichage reste précis après un départ, une reprise ou une révélation (INK-65, état DÉCOMPTE PRÉCIS). À ne pas confondre avec la rémanence de l'image de l'écran (traces, INK-20). |
| **Révélation** | Le premier cran sur un affichage partiel : il montre le précis sans régler (INK-14). |
| **Partiel / complet** | Mise à jour partielle (sans clignotement, rapide) ou complète (inversion de tous les pixels, clignote, efface les traces). À ne pas confondre avec « niveau partiel » : un affichage en dizaine ou en minute. |

## 1. Niveaux de précision

- **INK-01. Trois niveaux.** Chaque minuterie affiche son temps restant à l'un
  des trois niveaux suivants. Le niveau dépend du temps restant (INK-05), pas du
  réglage ni de l'état de l'autre minuterie.

  | Niveau | Affichage | Exemples |
  |---|---|---|
  | précis | toutes les secondes | `01:43`, `00:12`, `1:32:07` |
  | dizaine | les dizaines de secondes, un tiret | `05:2-`, `12:5-` |
  | minute | les minutes, deux tirets | `32:--`, `59:--`, `1:32:--` |

  Il n'y a pas de niveau supplémentaire : le niveau minute s'écrit déjà
  `h:mm:--` au-delà d'une heure, et chaque niveau ajouté multiplie les
  transitions à documenter et à tester.

- **INK-02. Pourquoi.** Plus le temps restant est long, moins on a besoin de
  précision : en fin de cuisson on veut les secondes, en milieu de cuisson une
  précision grossière suffit. Un niveau grossier évite des rafraîchissements
  inutiles (INK-16). Le gain d'énergie propre à l'écran est modeste
  (`docs/coreink.md`, section 6) ; le gain principal vient du nombre de
  réveils du processeur.

- **INK-03. Règle des tirets.** Un tiret remplace un chiffre de la valeur
  précise ; il ne l'arrondit pas. Les chiffres affichés sont ceux de la valeur
  précise du moment, les autres sont masqués :
  - `32:--` : le temps restant est compris entre 32:00 et 32:59 ;
  - `04:1-` : entre 4:10 et 4:19 ;
  - `1:32:--` : entre 1:32:00 et 1:32:59.

  La valeur précise est le temps restant arrondi à la seconde supérieure
  (9,3 s restantes → `00:10`). Les tirets s'appliquent à cette valeur, donc
  `04:1-` ne devient `04:0-` que lorsque la valeur précise passe de `04:10` à
  `04:09`. Une version antérieure arrondissait l'affichage vers le haut ou vers
  le bas : cela dérouta à l'usage et c'est exclu.

- **INK-04. Les minuteries suivent chacune leur règle, le rappel jamais moins
  précis que la globale.** Chaque minuterie suit sa règle de niveau selon son
  propre temps restant (INK-05), avec une exception : quand la globale est en
  précis, le rappel l'est aussi. L'écran se met alors à jour chaque seconde de
  toute façon ; un rappel en dizaine à côté d'une globale qui défile à la
  seconde n'économise rien et déroute (essai I2, décision de Benoît). L'inverse ne vaut pas : un rappel en précis laisse la globale à
  son niveau. Exemples : globale `05:4-` (dizaine) avec rappel `00:12`
  (précis) ; globale `01:59` avec rappel `00:54`, et non `00:5-`.

- **INK-05. Seuils de niveau.** Le niveau se détermine sur la valeur précise s
  (en secondes). Le seuil du précis appartient au précis ; le seuil de la
  minute appartient à la minute, pour que le passage à la dizaine tombe sur un
  changement de minute.

  | Minuterie | précis | dizaine | minute |
  |---|---|---|---|
  | globale | s ≤ 2 min | 2 min < s < 20 min | s ≥ 20 min |
  | rappel | s ≤ 20 s | 20 s < s < 10 min | s ≥ 10 min |

  Exemple : la globale s'affiche `20:--` jusqu'à 20:00 inclus, puis `19:5-` à
  19:59 ; à 2:00 elle s'affiche `02:00`, donc en précis. Un passage à 20:00
  vers `20:0-` ne montrait ce texte qu'une seconde, sans rien apprendre de
  plus que `20:--` (décision de Benoît). Les seuils sont à valider en
  essai d'utilisation.
  Le rappel est une tâche (retourner, arroser) qui n'a pas besoin de la même
  précision que la globale.
  Valeurs retenues pour CST-08 (section 11).

- **INK-06. Les niveaux partiels n'existent qu'en Décompte (ETA-04).** En
  Réglage, en Démarrage imminent et en Dépassement (pour la globale à
  `00:00`), l'affichage est précis ; le chronomètre de dépassement a ses
  propres niveaux (INK-67). Une
  minuterie sans temps restant à montrer (rappel à l'arrêt, y compris après
  ECH-07, `00:00`) n'a pas de niveau partiel.

## 2. Précision temporaire

- **INK-10. Départ du décompte.** Les 15 premières secondes du décompte, et de
  chaque reprise après une modification (MOD-05), sont en précis sur les deux
  minuteries (par exemple 5:00, 4:59, 4:58…), puis chaque
  minuterie reprend son niveau (`CST_PRECISE_DISPLAY_MS`).

- **INK-11. Pourquoi les 15 s.** Après avoir réglé, on s'attend à voir les
  secondes tourner un instant ; un passage immédiat à `05:--` surprend. De
  même, pendant un réglage, on voit la valeur précise, sinon certains
  changements seraient invisibles (un pas de 10 s sur `12:5-`).

- **INK-13. Retour au niveau.** À la fin du temps précis (INK-65), chaque minuterie reprend son
  niveau selon INK-05, sans autre action de l'utilisateur.

## 3. Premier cran : la révélation

- **INK-14. Révélation.** Un cran sur une minuterie dont l'affichage est
  **partiel** (dizaine ou minute) montre le précis sans changer la valeur
  (déclenche INK-65, sans suspendre le décompte : INK-73). Un cran sur une minuterie en précis règle tout de suite.
  La molette règle la globale ; le bouton sous la molette règle le rappel :
  c'est le niveau de la minuterie réglée qui décide si le cran est consommé
  par la révélation.

- **INK-15. Pendant le temps précis, tout règle.** Puisque les deux minuteries sont
  alors en précis, les crans suivants règlent directement, quelle que soit la
  commande. Exemple : globale `35:--`, rappel `05:2-`. Un cran de molette
  montre `35:12` et `05:23` sans régler ; un cran de bouton dans la foulée
  règle le rappel.

  **Molette tenue.** Les répétitions du même appui, tant qu'il est tenu, ne
  règlent pas non plus après une révélation (essai E18 : `44:02` devenait
  `44:00`).

  **Rappel à l'arrêt.** Le premier cran de bouton sur un rappel à l'arrêt
  (INK-06) règle tout de suite, même si la globale est en niveau partiel.

## 4. Cadence de rafraîchissement

- **INK-16. Mise à jour sur changement.** L'écran n'est mis à jour que lorsque
  le texte à afficher change, ou lors d'un événement (réglage, échéance,
  acquittement, alerte). Une minuterie en niveau minute change au plus une
  fois par minute, en niveau dizaine au plus toutes les 10 s, en niveau précis
  toutes les secondes. Le changement se calcule sur l'échéance, pas sur
  l'horloge murale (INK-03).

- **INK-74. Prochain réveil, au plus une mise à jour par seconde.** Le
  matériel se réveille à la prochaine date de changement d'affichage parmi
  les deux minuteries : changement de la valeur affichée, changement de
  niveau (INK-05), fin du temps précis (INK-65), échéance, motif d'alerte
  (GEN-05, ETA-04). Les deux minuteries sont **toujours synchronisées** :
  leurs secondes changent au même instant, y compris quand le rappel repart
  d'un acquittement, d'une reprise ou d'une modification (ECH-05, MOD-06,
  qui valent à la seconde près). Hors geste de l'utilisateur, affiché
  aussitôt, l'écran est donc mis à jour **au plus une fois par seconde**,
  même quand les deux minuteries sont précises.

  Pourquoi : deux minuteries décalées d'une fraction de seconde changent
  d'affichage à des instants différents. Quand elles sont précises, l'écran
  se met alors à jour deux fois par seconde au lieu d'une, et réveille deux
  fois le processeur : la consommation de ces moments double. Ce décalage n'a
  aucun effet pratique : une cuisson ne se mène pas à la fraction de seconde,
  et l'utilisateur ne peut pas le voir.

- **INK-18. Mise à jour partielle, au niveau du pixel.** La mise à jour de
  décompte est partielle (sans clignotement) : le contrôleur compare l'ancienne
  et la nouvelle image et ne commande que les pixels qui changent. Le pilote
  envoie à chaque fois **toute l'image** (fenêtre de 200 × 200, ancienne et
  nouvelle image) et ne limite pas la mise à jour à une zone : « rafraîchi
  localement » vaut pour les pixels, pas pour une fenêtre. Une image identique
  à celle déjà affichée ne déclenche aucun rafraîchissement. Un rafraîchissement
  complet est fait en deux mises à jour successives (négatif, puis image).
  Limiter la fenêtre à la zone qui change est possible, sans besoin identifié.

- **INK-19. Écart assumé avec la recommandation du fabricant.** Les niveaux de
  l'INK-05 provoquent davantage de mises à jour que ce que recommande le
  fabricant (section 6). L'écran s'usera plus vite ; c'est un coût accepté vu
  l'usage (précision utile en fin de cuisson). La fiche du GDEY0154D67 annonce
  « 1 000 000 de cycles ou 5 ans » (conditions non précisées) ; cette limite
  n'a pas été mesurée sur notre écran et on ne donne pas de durée de vie chiffrée.
  Si l'écran de remplacement (GDEY0154D67) montre des traces, cette règle sera
  réexaminée.

## 5. Rafraîchissement complet et rémanence de l'image

- **INK-20. Complet périodique.** Le nombre de mises à jour partielles
  consécutives est borné : un rafraîchissement complet est fait au plus tard
  après `CST_DISPLAY_PARTIALS_BEFORE_FULL` mises à jour partielles (300
  aujourd'hui) : à ce rythme, aucune rémanence de l'image n'est apparue
  à l'essai. Un rafraîchissement complet est aussi fait à la
  mise sous tension, à la sortie de la Veille et à l'allumage : il remet le compteur à
  zéro, quel que soit le mode de veille traversé.

- **INK-21. Complet aux alertes.** Un rafraîchissement complet est fait à
  l'entrée et à la sortie d'une alerte inversée (noir et blanc inversés), pour
  éviter la rémanence vue à l'essai B5.

- **INK-78. Complet à la sortie du grisé du rappel.** Un rafraîchissement
  complet est fait quand la zone du rappel cesse d'être grisée (INK-75), par
  exemple quand la globale passe de 0:59 à 1:00 au réglage : sinon la trame
  grise laisse une rémanence qui rend le texte noir peu lisible (vue à
  l'essai). L'entrée dans le grisé n'en demande pas.

- **INK-22. Complet toutes les 24 h.** Une image qui reste affichée sans
  changement est rafraîchie (complet) au moins toutes les 24 h, sinon
  rémanence (« ghosting » ou « image collée », fiche du GDEY0154D67,
  section 16). Cela concerne l'image laissée affichée des jours (ETA-08). Ce rafraîchissement est silencieux : ni son, ni alerte, ni
  décompte démarré ; qu'il ait lieu la nuit n'est pas un problème. Le
  mécanisme est décrit dans [coreink.md](coreink.md), section 4.

- **INK-23. Journal des rafraîchissements de 24 h.** Les rafraîchissements de
  INK-22, et les anomalies qui les concernent, sont journalisés : les 50
  derniers sont gardés hors tension (le plus ancien est écrasé) avec leur date,
  l'état de la batterie et leur nature, et peuvent être relus par la
  liaison USB, pour comprendre après coup ce qui s'est passé à l'usage. Les
  complets d'alerte (INK-21) n'y figurent pas.

## 6. Recommandations du fabricant et écarts

Sources lues le 26 novembre 2026 :
[guide d'usage Good Display](https://buyepaper.com/pages/epaper-display-usage-guidelines-1)
(mars 2025) et
[fiche du GDEY0154D67](https://evelta.com/content/datasheets/496-GDEY0154D67.pdf)
(rév. 1.2, avril 2024). Elles concernent le GDEY0154D67 (modèle de
remplacement) ; elles valent pour notre GDEW0154M09 (arrêté, fiche non
obtenue) par hypothèse : même fabricant, même génération.

| Recommandation | Source | Notre position |
|---|---|---|
| Un complet après 5 partiels consécutifs, contre l'accumulation de rémanence | guide (« Partial Update ») ; fiche, section 7-2 | **Écart assumé** : 300 partiels (INK-20), validé en essai. |
| Au moins 180 s d'intervalle « après une série de mises à jour » | guide Good Display (« Update Intervals ») ; absent de la fiche. Même chiffre dans la [FAQ Waveshare 1,54"](https://docs.waveshare.com/1.54inch_e-Paper_E/FAQ), qui le limite au rafraîchissement complet (« sauf les produits qui gèrent le partiel ») | **Écart assumé**, surtout pour le complet : on met à jour chaque seconde en précis (INK-19). |
| « Intervalle recommandé : (15s / time) » ; « éviter les rafraîchissements fréquents prolongés » | [documentation M5Stack CoreInk](https://docs.m5stack.com/en/core/coreink), Tutorial > Notes. Formule ambiguë (nous la lisons « une mise à jour toutes les 15 s »), sans distinction complet / partiel, sans raison chiffrée | **Écart assumé** (INK-19). C'est l'origine du « 15 s » de `docs/coreink.md`. |
| Rafraîchir au moins toutes les 24 h | fiche, section 16, point 5 (lue le 2 décembre 2026, en anglais) : « If the EPD Panel / Module is not refreshed every 24 hours, a phenomena known as "Ghosting" or "Image Sticking" may occur. » et « It is recommended to refreshed the ESL / EPD Tag every 24 hours in use case. » ; le guide la limite aux écrans couleur | **Suivi** : INK-22. La fiche ne distingue pas écran alimenté et écran stocké, et recommande de stocker l'écran avec une image entièrement blanche. Le texte parle d'étiquettes (« ESL / EPD Tag ») : il ressemble à un passage repris d'une autre gamme. Observation de Benoît (2 décembre 2026) : la carte est restée plusieurs années coupée avec une image affichée sans qu'elle s'incruste, et 3 à 4 rafraîchissements complets l'ont nettoyée : le risque est plutôt théorique sur cet écran neuf ; il peut augmenter avec l'âge. |
| Veille profonde de l'écran entre deux mises à jour espacées | guide (« Deep Sleep Mode ») | **Adapté** : au calme, seules les pompes de l'écran sont éteintes entre deux mises à jour (INK-77) ; le contrôleur n'est endormi qu'en VEILLE et à l'arrêt. |
| 0 à 50 °C en fonctionnement | fiche, section 7-1 | Une cuisine convient, pas un four ouvert. |
| Durée de vie : 1 000 000 de cycles ou 5 ans | fiche, section 8.1 | Non mesurée chez nous (INK-19). |
| Éviter chaleur, humidité, soleil, néons prolongés | fiche, section 16 | Aucune mesure prévue. |

## 7. Démarrage imminent

- **INK-30. Pas de clignotement.** Le clignotement (DEM-02) n'est pas retenu sur
  l'e-ink : trop lent pour se voir (soirée 2), et chaque rafraîchissement
  consomme.
- **INK-32. Jauge de démarrage.** À la place du clignotement, une jauge se
  remplit au fur et à mesure du délai de démarrage. Elle montre que le décompte
  va démarrer et dans combien de temps, sans clignoter. Elle est pleine pendant
  la dernière seconde du délai, puis elle disparaît au moment où le décompte
  démarre (DEM-04) : la jauge pleine et le démarrage ne se confondent pas.
- **INK-33. Proportionnelle au délai.** La jauge est proportionnelle à la durée
  du délai de démarrage, qui est donnée par SPEC.md (CST-01) et non par ce
  document. Elle gagne **un cran par seconde**, et sa version pleine compte
  **un cran de moins que le nombre de secondes du délai** : le dernier cran
  serait affiché au moment même où la jauge disparaît. Exemples, sans les
  imposer : un délai de 4 s donne une jauge de 3 crans (1/3, 2/3, 3/3) ; un
  délai de 6 s, une jauge de 5 crans (1/5 à 5/5). Un délai de 3 s ne donnerait
  que 2 crans, trop peu pour être lisible : CST-01 est fixé à 4 s. La longueur
  de la jauge doit permettre de lire chaque cran, quel que soit le délai.
  Exemple de lisibilité : une jauge de 60 pixels de long se remplit par crans de
  20 pixels pour 4 s et de 12 pixels pour 6 s.
- **INK-34. Forme.** Non imposée. Piste envisagée : une ligne d'un ou deux pixels
  d'épaisseur, d'une longueur fixe, en haut à gauche de l'écran (dans la zone
  libre, INK-52), qui représente la jauge vide ; le remplissage est un
  rectangle jointif à la ligne, dont la longueur vaut 1/3, 2/3 puis 3/3 de la
  ligne pour un délai de 4 s. Quelle que soit sa forme, la jauge occupe la
  zone libre en haut de l'écran (INK-52) et disparaît entièrement, ligne
  comprise, quand le décompte démarre ; quand elle apparaît : INK-62.
- **INK-36. Rafraîchissement.** Chaque cran, l'apparition et la disparition de la jauge sont une mise à jour
  de l'écran (INK-16, INK-74 : un réveil par seconde pendant le délai). Ces mises
  à jour sont partielles, y compris à la disparition de la jauge :
  les essais K1 à K3 (verifications-carte.md) n'ont montré ni
  trace ni mauvais rendu, un rafraîchissement complet n'est pas nécessaire.
- **INK-38. Pas de jauge sans démarrage.** Quand la minuterie globale est à
  zéro (par exemple quand on ne règle que le rappel), le décompte ne démarrera
  pas (ERR-01) : aucune jauge n'est affichée, pas même la ligne. La jauge
  n'annonce que ce qui va réellement se produire.

### Décision d'implémentation : dessin de la jauge

*Ce n'est pas un besoin : c'est le dessin retenu pour INK-34, choisi par
Benoît sur les planches ci-dessous. Un autre dessin qui respecte INK-32 à INK-34, INK-36, INK-38 et INK-62 resterait
conforme.*

Trois variantes ont été dessinées sur les écrans de référence, avec les mêmes
points communs : 90 px de long, en haut à gauche de la bande libre (x = 6),
entre y = 6 et y = 17, sur la même ligne que l'icône de pile ; masquée tant qu'un
bouton est tenu, vide au relâchement, effacée au départ du décompte (INK-62). Repère de taille : 1 px
mesure environ 0,14 mm, la jauge environ 12,5 × 1,7 mm.

- **A. Ligne et barre jointive** (la piste d'INK-34) : ligne de 2 px, barre de
  10 px posée dessus, qui avance de 30 px par cran. Simple, mais on lit une
  longueur : les crans ne se distinguent pas entre eux.
- **B. Ligne et crans séparés** (**retenue**) : même ligne de 2 px ; chaque cran
  est un bloc de 9 px de haut, séparé du suivant par 4 px et de la ligne par
  1 px. On compte les crans d'un coup d'œil.
- **C. Cadre rempli de l'intérieur** : contour de 2 px, remplissage de 4 px.
  Forme classique d'une barre de progression, mais le remplissage est fin, et
  le cadre ressemble à l'icône de pile voisine.

![Les trois variantes pour un délai de 4 s (3 crans)](img/jauge-variantes-4s.png)

![Les trois variantes pour un délai de 6 s (5 crans)](img/jauge-variantes-6s.png)

Dessin retenu (B), en pixels de l'écran :

| Élément | Position et taille |
|---|---|
| Ligne (jauge vide) | x = 6 à 95, y = 16 et 17 (90 × 2) |
| Crans | y = 6 à 14 (9 px de haut) ; 4 px entre deux crans ; le dernier finit à x = 95 |
| Largeur d'un cran | (90 + 4) / n − 4 px, arrondie : 27 ou 28 px pour 3 crans, 14 ou 15 px pour 5 |

**Contrainte** : la largeur des crans diminue avec leur nombre. Au-delà de 6 à
7 crans (délai de 7 à 8 s), les blocs deviennent trop étroits pour être lus :
il faudrait revoir le dessin (jauge plus longue, écart plus petit, ou autre
forme).

## 8. Alertes à l'écran

- **INK-40. Pas de LED.** La LED du CoreInk est trop petite pour être vue
  : elle n'est pas utilisée (CMD-07) ; le firmware se contente de
  l'éteindre au démarrage.
- **INK-41. Inversion.** Le signal passe par l'écran, en inversant le noir et le
  blanc :
  - alerte de rappel : seule la zone du rappel (en bas) est inversée ;
  - alerte de fin : tout l'écran est inversé.
- **INK-42. Persistance.** L'image inversée reste affichée sans consommer, ce
  qui convient à une alerte persistante et non intrusive (GEN-04). Le motif est
  fixe, sans clignotement (CST-06).
- **INK-43. À vérifier en essai.** L'inversion est visible de loin et ne
  laisse pas de traces (INK-21).

## 9. Disposition de l'écran et batterie

- **INK-50. Disposition.** La minuterie globale s'affiche en grand, en haut ; la
  minuterie rappel s'affiche plus petit, en dessous, séparée par une barre
  horizontale. La taille et la place suffisent à comprendre que le grand
  chiffre est le total : **la minuterie globale n'a pas de libellé**. Les
  libellés des autres éléments restent utiles et sont conservés : « RAPPEL »
  devant la minuterie rappel ; la cloche, la lune et l'écran d'arrêt
  remplacent « FIN » et les messages de veille (INK-66 à INK-69).
  Chaque commande est à côté de la valeur qu'elle règle (section 10).
- **INK-52. Zone libre.** L'absence de libellé pour la globale libère une bande en haut de l'écran. À
  gauche, la jauge de démarrage (INK-32, INK-34) ; à droite, l'indicateur de
  batterie (INK-53), à la même hauteur que la jauge.
- **INK-53. Indicateur de batterie.** Quand l'information est disponible (CMD-08),
  l'écran affiche, en haut à droite comme sur un téléphone, une icône classique
  de batterie dont seul le remplissage varie, sans chiffre. Elle a quatre
  niveaux, tirés de la tension de la batterie : pleine, 66 %, 33 % et moins
  de 10 % (seuils : section 11). Le CoreInk ne lit pas l'état du chargeur
  (docs/coreink.md, section 3) : pas de niveau « en charge » ni
  « chargée ». Sur USB, la tension lue est celle de la charge : l'icône se
  remplit à mesure. Le niveau « moins de 10 % » est l'icône vide (batterie
  faible, ERR-07). Les états où elle est affichée sont dans INK-70. Comme l'e-ink
  garde l'image, elle n'est mise à jour que lorsque le niveau change, jamais à
  chaque seconde ; une hystérésis sur les seuils évite qu'une mesure qui
  oscille autour d'un seuil la fasse changer d'une minute à l'autre.
- **INK-75. Rappel indisponible, grisé.** Quand le bouton du rappel est sans
  effet (REG-07 : rappel à l'arrêt, globale trop courte pour en régler un),
  la zone du rappel (libellé « RAPPEL » et `00:00`) est grisée : une trame
  d'un point noir sur deux. Partout ailleurs, la zone du rappel est en noir
  plein : rappel réglé, rappel en cours même quand la globale ne laisse plus
  d'intervalle réglable (un appui l'annulerait, REG-07), rappel à l'arrêt
  quand la globale permet encore d'en régler un. Le passage au grisé se fait
  avec la mise à jour de la seconde où la condition devient vraie : il ne
  demande aucune mise à jour de plus. Le retour du grisé au noir, lui,
  demande un rafraîchissement complet (INK-78).

## 10. Commandes du CoreInk

*Les commandes et leurs fonctions sont décrites dans SPEC.md (CMD-01 à
CMD-09, REG-06) ; cette section garde ce qui tient à la carte.*

Le CoreInk a une molette à trois positions (haut, appui, bas), le bouton marche
situé sous la molette (GPIO 27), un bouton au-dessus de l'écran (GPIO 5, il ne
réveille pas de la veille profonde) et un bouton de réinitialisation.

La disposition physique guide l'écran : la molette est au-dessus du bouton, donc
la minuterie globale s'affiche en haut de l'écran et la minuterie rappel en
dessous. Chaque commande se trouve ainsi à côté de la valeur qu'elle règle.

| Commande CoreInk | Fonction | Besoin |
|---|---|---|
| Molette haut / bas | Augmente / diminue la minuterie globale, à partir de la valeur affichée. | CMD-01, REG-01 |
| Molette maintenue en haut ou en bas | Répétition de jalon en jalon (CST-13) ; chaque valeur est affichée avant la suivante. | REG-08, INK-76 |
| Bouton sous la molette (bouton marche), appui court | Chaque appui passe à l'intervalle de rappel suivant dans une liste prédéfinie, puis revient à « arrêt » après le dernier ; sans effet quand la globale ne laisse plus d'intervalle réglable, sauf pour annuler un rappel en cours. | CMD-02, REG-06, REG-07, INK-64, INK-75 |
| Appui sur la molette (M) | Acquitte l'échéance en attente ; pendant la jauge de démarrage, ajoute 30 min si le dernier cran montait, les retire s'il descendait ; ignoré pendant le réglage. | CMD-03, REG-09 |
| Bouton sous la molette, depuis 00:00 / 00:00 | Réglage lié : le rappel monte et la globale vaut deux fois le rappel. | REG-06, INK-63 |
| Bouton au-dessus de l'écran | Recharge le dernier programme. | CMD-09, INK-72 |

La liste des intervalles de rappel est une table de constantes (GEN-06, valeur
en section 11). Elle s'arrête aux intervalles inférieurs à la minuterie globale
affichée : avec 2:00, seul 1 min est proposé (soirée 2), sauf en réglage lié
(INK-63, INK-64).

- **INK-76. Molette tenue : chaque valeur est vue.** Tant qu'on tient la
  molette, la globale ne passe à la valeur suivante qu'une fois la valeur en
  cours dessinée à l'écran et restée visible un court instant (section 11).
  On voit ainsi chacune des valeurs par lesquelles passe le réglage, et on
  peut relâcher sur celle qu'on lit : la valeur réglée au relâchement est
  celle qui est affichée. Le rythme de la répétition suit donc celui de
  l'écran. Les appuis brefs ne sont jamais perdus : chacun change la valeur,
  même s'il arrive pendant que l'écran se dessine (quatre appuis brefs,
  quatre pas).

Particularités de la carte :

- sur un affichage partiel, le premier cran de molette ou de bouton ne règle
  rien : il montre les secondes (INK-14, INK-15, INK-73) ;
- en veille profonde, seuls la molette haut et le bouton marche réveillent la
  carte, et le premier appui réveille seulement (INK-68) ;
- le bouton marche allume aussi la carte (circuit d'alimentation) : l'appui
  d'allumage ne compte pas comme un réglage du rappel ; le maintenir n'éteint
  pas la carte, l'arrêt est automatique (INK-71) ;
- la LED n'est pas utilisée (INK-40) ;
- l'enchaînement des écrans qui réalise les états de SPEC.md est la machine à
  états de la section 14.

## 11. Constantes

Valeurs retenues. Elles vivent dans `components/constants` (GEN-06).

| Constante | Valeur | Besoin |
|---|---|---|
| seuil précis ↔ dizaine, globale | 2 min | INK-05, CST-08 |
| seuil dizaine ↔ minute, globale | 20 min | INK-05, CST-08 |
| seuil précis ↔ dizaine, rappel | 20 s | INK-05, CST-08 |
| seuil dizaine ↔ minute, rappel | 10 min | INK-05, CST-08 |
| `CST_PRECISE_DISPLAY_MS` | 15 s | INK-10, INK-65 |
| liste du rappel | arrêt, 1, 2, 3, 5, 10, 15, 20, 30, 45, 60 min | REG-06, PLG-02, INK-63 |
| seuils du chronomètre de dépassement | précis sous 1 min, dizaine jusqu'à 5 min, minute jusqu'à 10 min, à essayer | INK-67 |
| durée du chronomètre de dépassement | 10 min (CST-10 de SPEC.md) | INK-67 |
| délai d'inactivité avant l'arrêt | 30 min depuis la dernière action (CST-12 de SPEC.md) ; Veille de 28 min après ZÉRO, de 20 min après un dépassement | INK-71 |
| seuil de batterie sous lequel la RTC n'est plus réarmée | 3 750 mV (niveau « moins de 10 % ») | INK-22 |
| `CST_DISPLAY_PARTIALS_BEFORE_FULL` | 300 | INK-20 |
| période du complet à l'arrêt (réveil par la RTC, carte éteinte sur batterie) | 24 h | INK-22 |
| entrées du journal des rafraîchissements | 50 | INK-23 |
| `CST_START_DELAY_MS` | 4 s (CST-01 de SPEC.md), soit 3 crans | INK-33 |
| `CST_DISPLAY_REST_DELAY_MS`, délai avant l'extinction des pompes de l'écran, compté depuis la dernière action | 10 s | INK-77 |
| `CST_HOLD_READ_MS`, temps de lecture d'une valeur, molette tenue | 200 ms, retenu après l'essai du 22 décembre 2026 | INK-76 |
| `CST_BATTERY_66_MV`, `CST_BATTERY_33_MV`, `CST_BATTERY_10_MV` | 4 000, 3 830, 3 750 mV mesurés, calibrés sur une décharge (docs/mesures.md) | INK-53, CST-09 |
| `CST_BATTERY_HYSTERESIS_MV` | 40 mV | INK-53 |

## 12. Points ouverts et à observer

1. À observer en essai : traces après des heures de mises à jour fréquentes
   (INK-19), lisibilité des niveaux dizaine et minute, rendu de l'inversion
   (INK-43).
2. Voir aussi CLAUDE.md, « Choix du matériel ».
3. **Point d'attention : l'indicateur de batterie est mal testé (INK-53).**
   Ses seuils (section 11) viennent d'une seule décharge accélérée, en 2 h 55
   à ~120 mA (`test/board/discharge`, docs/mesures.md),
   et non d'un usage réel de plusieurs jours, à quelques mA, qui demanderait
   une campagne trop longue. La courbe à faible courant est un peu plus
   haute : « moins de 10 % » devrait prévenir plutôt tôt que tard. Seuls la
   logique (niveaux, hystérésis) et le dessin sont testés sur l'hôte. À
   observer pendant les essais d'utilisation : la durée passée à chaque
   niveau, et la tension lue (journal série) quand la carte s'éteint.

## 13. (Section retirée)

*SPEC.md décrit la minuterie sur le CoreInk : il n'y a plus d'écart entre les
deux documents à reporter ici. La section reste vide pour ne pas renuméroter
la suivante, citée dans le code.*

## 14. Machine à états des écrans

*Cette section détaille, geste par geste et écran par écran, les six états
de SPEC.md (section 9, ETA) : SPEC.md dit ce que fait la minuterie, cette
machine dit dans quel écran elle le fait. Les deux utilisent les mêmes noms ;
un changement de comportement se fait d'abord dans SPEC.md (avec l'accord de
Benoît), puis ici.*

### Correspondance avec les états de SPEC.md

| État de SPEC.md | États des écrans | Ce qui distingue les états des écrans |
|---|---|---|
| Réglage (ETA-02) | ZÉRO, RÉGLAGE, RÉGLAGE LIÉ | ZÉRO : minuteries à zéro, rien n'est tenu. RÉGLAGE : un bouton est tenu. RÉGLAGE LIÉ : réglage lié depuis zéro (REG-06, INK-63). |
| Démarrage imminent (ETA-03) | DÉMARRAGE, DÉMARRAGE LIÉ | La jauge monte ; DÉMARRAGE LIÉ garde le réglage lié tant qu'on n'appuie que sur R. |
| Décompte (ETA-04, ETA-06) | DÉCOMPTE PRÉCIS, DÉCOMPTE, RAPPEL, RAPPEL PRÉCIS | RAPPEL : alerte de rappel active (ETA-06). PRÉCIS : les 15 s d'affichage précis (INK-65). |
| Dépassement (ETA-22) | DÉPASSEMENT | — |
| Veille (ETA-01) | VEILLE | — |
| Arrêt (ETA-23) | ARRÊT, RÉVEIL RTC | RÉVEIL RTC : rallumage silencieux pour le complet de 24 h (INK-22). |

La table des transitions ci-dessous est la seule de la minuterie : SPEC.md
n'en a pas d'autre (section 9). Une ligne qui réalise une transition entre
deux états de SPEC.md porte son identifiant `ETA` (ETA-10 à ETA-16, ETA-24
à ETA-32, déplacés de SPEC.md), cité dans les tests
comme les autres. Une ligne entre deux états des écrans qui réalisent le
même état de SPEC.md (par exemple ZÉRO vers RÉGLAGE) n'en porte pas, sauf
quand SPEC.md en faisait une transition (ETA-15, ETA-16).

### Vocabulaire de la machine

| Terme | Sens |
|---|---|
| **N/B** | Texte noir sur fond blanc : l'affichage normal. |
| **B/N** | Texte blanc sur fond noir : l'affichage inversé des alertes (INK-41). |
| **Écran vide** | Rien n'est affiché. |
| **Jauge masquée, vide, N crans** | Masquée : rien n'est dessiné. Vide : la ligne seule (INK-34). N crans : la ligne et N crans remplis ; pleine pendant la dernière seconde du délai (INK-32). |
| **Actions abstraites** | G+ et G− : molette haut et bas (minuterie globale). R : bouton sous la molette (rappel suivant). M : appui sur la molette (acquitter, ou ±30 min pendant la jauge de démarrage, REG-09). P : bouton au-dessus de l'écran (dernier programme, DEM-07). |
| **Relâché** | Plus aucun bouton n'est enfoncé. |
| **RTC** | L'horloge BM8563 et le réveil de la carte qu'elle provoque. On ne dit pas « alarme », réservé à la fin de la minuterie. |

### Besoins

- **INK-60. Une machine explicite** (exigence non fonctionnelle, assumée :
  lisibilité et maintenance). L'enchaînement des écrans suit une
  machine à états unique, dont tous les états et toutes les transitions sont
  écrits ci-dessous, sans sous-machine cachée (drapeau, boucle implicite) :
  un geste dans un état a toujours le même effet, et un état sans case pour
  un geste veut dire « aucun effet ». La logique reçoit des actions
  abstraites (G+, G−, R, M, P), le relâchement et le temps, et rend un état
  abstrait ; l'écran, la sonnerie et la veille se déduisent de cet état.
- **INK-61. Action à l'appui, délais au relâchement.** Un geste agit dès
  l'appui (réaction immédiate, répétition quand on tient la molette, passage
  visible du niveau dizaine au précis). Tous les délais qui suivent un geste
  (jauge, temps précis, inactivité) comptent depuis le relâchement (DEM-05).
- **INK-62. Jauge au relâchement.** La jauge est masquée tant qu'un bouton est
  tenu (RÉGLAGE). Au relâchement, elle apparaît vide, puis gagne un cran par
  seconde (INK-33) jusqu'au départ ou à la reprise du décompte. Elle termine
  chaque réglage, y compris pendant un décompte, qui est alors suspendu
  (DEM-06, MOD-05). Un appui plus bref qu'une mise à jour de l'écran (environ 0,3 s) remet lui aussi la jauge à zéro : la nouvelle valeur est dessinée sans jauge, qui apparaît vide une seconde après le relâchement puis suit son cours.
- **INK-63. Réglage lié.** Depuis ZÉRO (00:00 / 00:00), le bouton R suffit
  pour régler les deux minuteries : tant qu'on n'appuie que sur R, chaque
  appui monte le rappel d'un cran de la liste (section 10) et règle la
  globale à **deux fois le rappel** (1:00 et 2:00, puis 2:00 et 4:00, puis
  3:00 et 6:00…). Après 60 min, l'appui suivant remet le rappel et la globale
  à 00:00. G+, G−, P, ou le départ du décompte, font revenir à la règle
  normale (INK-64). Le réglage lié respecte PLG-04. **Une seule porte
  d'entrée : l'état ZÉRO.** Le réglage lié ne commence jamais ailleurs, ni
  depuis RÉGLAGE ou DÉMARRAGE, même si les deux valeurs y sont revenues à
  `00:00` (G+ puis G− sans relâcher), ni pendant un décompte, suspendu ou non :
  c'est l'état de la machine qui décide, non les valeurs affichées. Hors
  réglage lié, R suit toujours la règle normale (INK-64).
- **INK-64. Règle normale du rappel.** Hors du réglage lié, la liste du rappel
  s'arrête aux intervalles inférieurs à la globale (PLG-04) : une erreur sur le
  rappel ne touche jamais la globale. Quand la globale descend au niveau du
  rappel, le rappel prend la plus grande valeur de la liste encore inférieure
  à la globale, ou l'arrêt (REG-05). Le bouton R passe à l'intervalle qui
  suit, dans la liste, l'intervalle réglé (et non le temps restant affiché).
  Pendant un décompte, la nouvelle valeur vaut pour le temps restant et pour
  les échéances suivantes, qui repartent de la reprise du décompte (MOD-06).
- **INK-65. Temps précis : 15 s.** Après un départ, une reprise (INK-10) ou une
  révélation (INK-14), les deux minuteries restent en précis pendant 15 s
  (DÉCOMPTE PRÉCIS, RAPPEL PRÉCIS), puis chacune reprend son niveau (INK-13). Une seule durée,
  par simplicité : ces gestes sont rares, l'effet sur l'écran et la batterie est
  négligeable.
- **INK-66. Zone du rappel multifonction.** Sous la globale, la zone du rappel
  montre, selon l'état : le rappel (« RAPPEL » et son temps restant, INK-50) ;
  en DÉPASSEMENT, une **cloche** et le chronomètre (INK-67) ; en VEILLE, un
  **croissant de lune** (INK-68) ; à l'arrêt, le
  symbole de veille (INK-69). La globale
  reste toujours en haut.
- **INK-67. Dépassement.** À l'échéance de la globale, avec la sonnerie de
  fin (CST-05), tout l'écran passe en B/N (INK-41) : la globale affiche
  `00:00`, la zone du rappel une cloche et le chronomètre de dépassement
  (ECH-09). Le chronomètre suit la règle des tirets (INK-03), appliquée au
  temps écoulé arrondi à la seconde **inférieure** (59,7 s écoulées
  s'affichent `00:59`, jamais `01:00` avant la minute pleine). Niveaux, seuils
  à essayer : précis sous 1 min, dizaine de 1 min à 5 min, minute de 5 min à
  10 min ; chaque seuil appartient au niveau qui commence (à 1:00 pile,
  `01:0-`). Puis `>10:00` au bout de CST-10, et la minuterie passe en VEILLE ; ce texte, plus long, s'affiche en chiffres légèrement plus petits que le chronomètre, ce qui aide à distinguer cet état des précédents (essai sur la carte). La cloche
  (IEC 60417-5013, « Bell ») est plus parlante que le mot « FIN » quand des
  chiffres défilent à côté ; aucun symbole normalisé ne veut dire « temps
  écoulé ».
- **INK-68. Veille assumée.** En VEILLE (veille profonde), le dernier affichage
  reste ; seul s'y ajoute un croissant de lune plein
  (symbole de sommeil d'IEEE 1621, Unicode U+23FE) apparaît à gauche de la
  zone du rappel, à la place de la cloche après un DÉPASSEMENT, et à la place
  du libellé « RAPPEL » après ZÉRO. La lune dit que
  la carte dort : **le premier appui la réveille seulement** et ramène à ZÉRO,
  sans rien régler ; le geste suivant agit normalement (P compris). Seuls la
  molette haut et le bouton R réveillent la carte de la veille profonde ; la
  molette bas, l'appui sur la molette et P ne la réveillent pas
  (docs/coreink.md, section 4). L'icône de batterie reste figée à sa dernière
  valeur : sur 28 min de veille, la charge ne change pas de façon visible.
- **INK-69. Écran d'arrêt.** À l'arrêt, en N/B : `00:00` dans la zone de la
  globale, ni jauge ni batterie ; dans la zone du rappel, le symbole
  IEC 60417-5009 (« Standby ») à droite, comme les autres icônes de cette
  zone, donc près du bouton marche : sans flèche, la place suffit à dire que
  ce bouton rallume (décision de Benoît). On retient 5009 plutôt que 5010
  (marche et arrêt complet) : l'horloge reste alimentée et rallume la carte
  pour le complet de 24 h (INK-22), et le bouton ne sert qu'à rallumer. Le
  symbole ne change pas sur USB. Cet écran est celui que rafraîchit INK-22.
- **INK-70. Batterie par état.** L'icône de batterie (INK-53) est affichée en
  ZÉRO, RÉGLAGE, DÉMARRAGE, RÉGLAGE LIÉ, DÉMARRAGE LIÉ, DÉCOMPTE PRÉCIS,
  DÉCOMPTE, RAPPEL, RAPPEL PRÉCIS et DÉPASSEMENT (en B/N avec l'écran) ; figée en VEILLE (INK-68) ; absente à l'arrêt (INK-69).
- **INK-71. Pas d'extinction manuelle.** Maintenir le bouton marche n'éteint
  plus la carte : en cuisine, une fois la cuisson finie, on sert le plat, on
  n'éteint pas la minuterie. L'arrêt est automatique, CST-12 après la dernière action
  (ETA-29), donc 28 min de VEILLE après ZÉRO.
- **INK-72. Dernier programme (P).** Le bouton au-dessus de l'écran recharge
  le dernier programme (DEM-07) en ZÉRO, en DÉMARRAGE et en DÉMARRAGE LIÉ
  avant tout départ, et en DÉPASSEMENT ; sans programme mémorisé, il ramène
  les deux minuteries à `00:00` / `00:00` (DEM-07). Au relâchement, la jauge
  démarre (INK-62), ou l'on revient à ZÉRO si la globale est nulle. Ailleurs,
  P n'a pas d'effet. En VEILLE, il faut d'abord réveiller
  la carte (INK-68).
- **INK-73. Révélation sans suspension.** En DÉCOMPTE et en RAPPEL, le
  premier appui sur une minuterie en niveau partiel la révèle (INK-14) **sans
  régler, sans suspendre le décompte et sans acquitter** ; le réglage, et donc
  la suspension (MOD-05) et l'acquittement (ACQ-03), commencent à l'appui
  suivant. Sur une minuterie déjà en précis, ou sur un rappel sans temps
  restant (INK-15), le premier appui suspend et règle. Un rappel est sans
  temps restant quand il est à l'arrêt (y compris après ECH-07) ou en
  alerte : il s'affiche alors `00:00`. Un seul geste
  sert ainsi deux besoins : voir les secondes, ou préparer un réglage. Le
  niveau qui décide est celui de la minuterie visée (G+ et G− : la globale ;
  R : le rappel), INK-04 restant tel quel.
- **INK-77. Pompes de l'écran éteintes au calme.** Pour déplacer les
  pigments, l'écran a besoin de hautes tensions, que son contrôleur produit
  avec des pompes de charge et qui ne servent que pendant une mise à jour.
  Comme le processeur se met en veille entre deux événements (colonne
  « Carte » des états ci-dessous, GEN-05), ces pompes ne restent pas
  allumées entre deux mises à jour : au calme, elles sont éteintes. Seules
  les pompes s'arrêtent : le contrôleur, lui, reste alimenté et garde ses
  réglages, et une mise à jour rallume les pompes sans le réinitialiser.
  L'extinction ne ralentit pas la réponse aux gestes : tant que
  l'utilisateur agit sur les commandes, et pendant un court délai après sa
  dernière action (section 11), les pompes restent allumées et chaque cran
  s'affiche sans attendre leur rallumage ; seules les mises à jour
  automatiques du décompte, que personne n'attend, le paient. Ce délai ne
  dépend pas de l'état de la machine, seulement des actions de
  l'utilisateur. En VEILLE et à l'arrêt, le contrôleur lui-même est endormi.
  Mécanisme, délais mesurés et variantes écartées : [coreink.md](coreink.md),
  section 6.

### Diagramme

Le diagramme est maintenu en Mermaid, dans ce fichier : GitHub l'affiche
directement. La table qui suit fait foi en cas de doute.

```mermaid
stateDiagram-v2
    direction TB
    state "ARRÊT" as ARRET
    state "RÉVEIL RTC" as REVEIL
    state "ZÉRO" as ZERO
    state "RÉGLAGE" as REGLAGE
    state "DÉMARRAGE" as DEMARRAGE
    state "RÉGLAGE LIÉ" as RLIE
    state "DÉMARRAGE LIÉ" as DLIE
    state "DÉCOMPTE PRÉCIS" as DPREC
    state "DÉCOMPTE" as DECOMPTE
    state "RAPPEL" as RAPPEL
    state "RAPPEL PRÉCIS" as RPREC
    state "DÉPASSEMENT" as DEPASS
    state "VEILLE" as VEILLE

    [*] --> ZERO : mise sous tension
    ARRET --> ZERO : bouton marche
    ARRET --> REVEIL : RTC (24 h)
    REVEIL --> ARRET : complet, RTC réarmée
    ZERO --> REGLAGE : G+ ou P
    ZERO --> RLIE : R
    ZERO --> VEILLE : 2 min sans action
    REGLAGE --> DEMARRAGE : relâché, globale non nulle
    REGLAGE --> ZERO : relâché, globale nulle
    DEMARRAGE --> REGLAGE : G+ G− R, ou P avant départ
    DEMARRAGE --> DPREC : 4 s après le relâchement
    RLIE --> DLIE : relâché
    DLIE --> RLIE : R
    DLIE --> ZERO : R après 60 min
    DLIE --> REGLAGE : G+ G− P M
    DLIE --> DPREC : 4 s après le relâchement
    DPREC --> REGLAGE : G+ G− R
    DPREC --> DECOMPTE : fin des 15 s
    DECOMPTE --> REGLAGE : G+ G− R, minuterie visée en précis
    DECOMPTE --> DPREC : G+ G− R, minuterie visée en partiel
    DECOMPTE --> RAPPEL : échéance du rappel
    DPREC --> RPREC : échéance du rappel
    RAPPEL --> DECOMPTE : M, ou R sans intervalle réglable
    RAPPEL --> REGLAGE : G+ G− globale en précis, R
    RAPPEL --> RPREC : G+ G− globale en partiel
    RPREC --> REGLAGE : G+ G− R
    RPREC --> DPREC : M, ou R sans intervalle réglable
    RPREC --> RAPPEL : fin des 15 s
    RPREC --> DEPASS : échéance de la globale
    DECOMPTE --> DEPASS : échéance de la globale
    DPREC --> DEPASS : échéance de la globale
    RAPPEL --> DEPASS : échéance de la globale
    DEPASS --> ZERO : M, G+ G− R
    DEPASS --> REGLAGE : P
    DEPASS --> VEILLE : 10 min
    VEILLE --> ZERO : molette haut ou bouton R
    VEILLE --> ARRET : 30 min après la dernière action
```

### États

| État | Écran | Jauge | Batterie | Carte |
|---|---|---|---|---|
| ARRÊT | Écran d'arrêt, N/B (INK-69) | Masquée | Non | Coupée ; RTC armée si la batterie dépassait le seuil (section 11). Sur USB, la carte ne peut pas être coupée : elle dort, et le bouton marche la réveille (coreink.md, section 3) |
| RÉVEIL RTC | Écran d'arrêt, redessiné en complet (INK-22) | Masquée | Non (mesurée) | Allumée quelques secondes, sans son |
| ZÉRO | `00:00` / `00:00`, N/B | Masquée (INK-38) | Oui | Veille légère |
| RÉGLAGE | Un bouton est tenu : valeurs en précis, N/B ; décompte suspendu s'il y en avait un ; zone du rappel grisée quand R est sans effet (INK-75) | Masquée | Oui | Éveillée |
| DÉMARRAGE | Relâché, globale non nulle : valeurs en précis ; zone du rappel grisée quand R est sans effet (INK-75) | Vide, puis un cran par seconde | Oui | Veille légère |
| RÉGLAGE LIÉ | Comme RÉGLAGE (bouton R tenu) | Masquée | Oui | Éveillée |
| DÉMARRAGE LIÉ | Comme DÉMARRAGE | Comme DÉMARRAGE | Oui | Veille légère |
| DÉCOMPTE PRÉCIS | Le décompte tourne, les deux minuteries en précis (15 s) ; zone du rappel grisée quand R est sans effet (INK-75) | Masquée | Oui | Veille légère |
| DÉCOMPTE | Chaque minuterie à son niveau (INK-04, INK-05), N/B ; zone du rappel grisée quand R est sans effet (INK-75) | Masquée | Oui | Veille légère |
| RAPPEL | Comme DÉCOMPTE, zone du rappel en B/N | Masquée | Oui | Veille légère |
| RAPPEL PRÉCIS | Comme RAPPEL, les deux minuteries en précis (15 s) | Masquée | Oui | Veille légère |
| DÉPASSEMENT | Tout l'écran en B/N : `00:00`, cloche et chronomètre (INK-67) | Masquée | Oui, en B/N | Veille légère |
| VEILLE | Dernier affichage figé, lune à gauche de la zone du rappel (INK-68) | Masquée | Figée | Veille profonde |

RÉGLAGE LIÉ et DÉMARRAGE LIÉ s'affichent comme RÉGLAGE et DÉMARRAGE, mais
leurs transitions diffèrent (bouton R, sortie par G±, P ou le départ).

La colonne « Carte » dit comment dort le processeur. Les pompes de l'écran,
elles, s'éteignent au calme selon INK-77, quel que soit l'état ; en VEILLE
et à l'arrêt, le contrôleur de l'écran est lui-même endormi.

### Transitions

| Depuis | Événement | Effet | Vers |
|---|---|---|---|
| Mise sous tension | Reset, coupure, branchement de l'USB, flashage | Minuteries à zéro ; seul le dernier programme est conservé (ERR-09) | ZÉRO |
| ARRÊT | Bouton marche | Désarme la RTC ; l'appui ne règle rien (ETA-30) | ZÉRO |
| ARRÊT | RTC (24 h) | — | RÉVEIL RTC |
| RÉVEIL RTC | Fin | Efface le drapeau de la RTC. Batterie au-dessus du seuil (section 11) : complet de l'écran d'arrêt et RTC réarmée pour 24 h ; sinon, pas de nouvelle RTC | ARRÊT |
| ZÉRO | G+ | Règle la globale | RÉGLAGE |
| ZÉRO | R | Seule entrée du réglage lié : rappel 1:00, globale 2:00 (INK-63) | RÉGLAGE LIÉ |
| ZÉRO | P | Charge le dernier programme ; sans programme mémorisé, `00:00` / `00:00` (INK-72, ETA-32) | RÉGLAGE |
| ZÉRO | G+ ou G−, répétition de la molette tenue (l'appui qui a ramené à ZÉRO, ETA-27) | Aucun effet, sauf le délai d'inactivité, relancé (ETA-33) | ZÉRO |
| ZÉRO | G−, M | Aucun effet, sauf le délai d'inactivité, relancé (ETA-33) | ZÉRO |
| ZÉRO | 2 min sans action (CST-02) | Retour en Veille (ETA-12, ERR-01) | VEILLE |
| RÉGLAGE | Répétition (molette tenue) | Règle | RÉGLAGE |
| RÉGLAGE | R, aucun intervalle réglable (REG-07) | Annule le rappel d'un décompte suspendu s'il y en a un ; sinon aucun effet | RÉGLAGE |
| RÉGLAGE | R | Règle le rappel, règle normale (INK-64) ; jamais de réglage lié (INK-63) | RÉGLAGE |
| RÉGLAGE | Relâché, globale non nulle | Jauge vide (ETA-11) | DÉMARRAGE |
| RÉGLAGE | Relâché, globale nulle | Arrêt du décompte s'il y en avait un (ACQ-01, ETA-25) ; rappel à l'arrêt | ZÉRO |
| DÉMARRAGE | R, aucun intervalle réglable (REG-07) | Annule le rappel d'un décompte suspendu s'il y en a un ; sinon aucun effet ; la jauge continue | DÉMARRAGE |
| DÉMARRAGE | G+, G−, R | Règle ; jauge masquée (ETA-13) | RÉGLAGE |
| DÉMARRAGE | M | Ajoute 30 min à la globale si le dernier cran montait (ou s'il n'y en a pas), les retire s'il descendait, entre 0 et 24 h (REG-09, CST-13) ; jauge masquée | RÉGLAGE |
| DÉMARRAGE | P, aucun décompte suspendu | Charge le dernier programme ; sans programme mémorisé, `00:00` / `00:00` (INK-72, ETA-32) | RÉGLAGE |
| DÉMARRAGE | 4 s après le relâchement (CST-01) | Le décompte part, ou reprend s'il était suspendu ; au premier départ, le programme est mémorisé (DEM-07, ETA-14) | DÉCOMPTE PRÉCIS |
| RÉGLAGE LIÉ | Relâché | Jauge vide (ETA-11) | DÉMARRAGE LIÉ |
| DÉMARRAGE LIÉ | R | Rappel suivant, globale à deux fois le rappel (ETA-13) | RÉGLAGE LIÉ |
| DÉMARRAGE LIÉ | R après 60 min | Rappel et globale à 00:00 | ZÉRO |
| DÉMARRAGE LIÉ | G+, G−, M | Règle, règle normale (INK-64, ETA-13) ; M ajoute ou retire 30 min comme en DÉMARRAGE (REG-09) | RÉGLAGE |
| DÉMARRAGE LIÉ | P | Charge le dernier programme ; sans programme mémorisé, `00:00` / `00:00` (INK-72, ETA-32) | RÉGLAGE |
| DÉMARRAGE LIÉ | 4 s après le relâchement | Le décompte part ; programme mémorisé (ETA-14) | DÉCOMPTE PRÉCIS |
| DÉCOMPTE PRÉCIS, DÉCOMPTE | R, aucun intervalle réglable (REG-07) | Annule le rappel en cours s'il y en a un, sans suspendre ni révéler, et la zone du rappel passe en grisé (INK-75) ; sinon aucun effet | inchangé |
| DÉCOMPTE PRÉCIS | G+, G−, R | Suspend le décompte et règle (MOD-05, ETA-31) | RÉGLAGE |
| DÉCOMPTE PRÉCIS | 15 s après le départ, la reprise ou le relâchement de la révélation (INK-65) | Chaque minuterie reprend son niveau | DÉCOMPTE |
| DÉCOMPTE | G+ ou G−, globale en précis ; R, rappel en précis ou sans temps restant (`00:00`, INK-73) | Suspend le décompte et règle (INK-73, MOD-05, ETA-31) | RÉGLAGE |
| DÉCOMPTE | G+ ou G−, globale en partiel ; R, rappel en partiel | Révélation : montre les secondes sans régler ni suspendre ; les répétitions du même appui ne règlent pas (INK-14, INK-15, INK-73) | DÉCOMPTE PRÉCIS |
| DÉCOMPTE | Échéance du rappel | Sonnerie de rappel, zone du rappel en B/N (ECH-01, ETA-15) | RAPPEL |
| DÉCOMPTE PRÉCIS | Échéance du rappel | Sonnerie de rappel, zone du rappel en B/N ; le temps précis continue jusqu'au même instant (ETA-15) | RAPPEL PRÉCIS |
| RAPPEL | M | Le rappel repart de l'appui (ECH-05), ou passe à l'arrêt si sa prochaine échéance tomberait à la fin ou après (ECH-07) (ETA-16) | DÉCOMPTE |
| RAPPEL, RAPPEL PRÉCIS | R, aucun intervalle réglable (REG-07) | Acquitte le rappel (ACQ-03) et l'annule, sans suspendre ni régler ; zone du rappel grisée (INK-75) | DÉCOMPTE, DÉCOMPTE PRÉCIS |
| RAPPEL | G+ ou G−, globale en précis ; R (rappel sans temps restant) | Acquitte le rappel (ACQ-03) ; suspend le décompte, rappel compris (MOD-05), et règle ; le rappel repartira de la reprise (ECH-05) (ETA-31) | RÉGLAGE |
| RAPPEL | G+ ou G−, globale en partiel | Révélation : montre les secondes sans régler, sans suspendre et sans acquitter (INK-73) | RAPPEL PRÉCIS |
| RAPPEL PRÉCIS | G+, G−, R | Comme RAPPEL en précis : acquitte, suspend et règle (ETA-31) | RÉGLAGE |
| RAPPEL PRÉCIS | M | Comme RAPPEL (ECH-05, ECH-07) ; le temps précis continue jusqu'au même instant (ETA-16) | DÉCOMPTE PRÉCIS |
| RAPPEL PRÉCIS | 15 s après le relâchement de la révélation ou le départ (INK-65) | Chaque minuterie reprend son niveau | RAPPEL |
| DÉCOMPTE, DÉCOMPTE PRÉCIS, RAPPEL, RAPPEL PRÉCIS | Échéance de la globale | Sonnerie de fin ; le rappel s'arrête (ECH-04) ; le chronomètre part de zéro (ECH-09, ETA-24) | DÉPASSEMENT |
| DÉPASSEMENT | M, G+, G−, R | Arrête le chronomètre, sans régler : M acquitte la fin (ACQ-10, ETA-26) ; G+, G−, R ne règlent rien (ETA-27) | ZÉRO |
| DÉPASSEMENT | P | Arrête le chronomètre, charge le dernier programme; sans programme mémorisé, `00:00` / `00:00` (INK-72, ETA-32) | RÉGLAGE |
| DÉPASSEMENT | 10 min (CST-10) | Affiche `>10:00` (ECH-09, ETA-28) | VEILLE |
| VEILLE | Molette haut ou bouton R | Réveille seulement (INK-68, ETA-10) | ZÉRO |
| VEILLE | 30 min après la dernière action (CST-12) | Écran d'arrêt ; RTC armée pour 24 h si la batterie est au-dessus du seuil (section 11) (ETA-29) | ARRÊT |
| Tout état | M hors RAPPEL, RAPPEL PRÉCIS, DÉPASSEMENT, DÉMARRAGE et DÉMARRAGE LIÉ | Aucun effet (ACQ-05) ; en RÉGLAGE et RÉGLAGE LIÉ, M est ignoré : on ne tient pas deux commandes à la fois (REG-09) | — |
| Tout état | P hors des cas ci-dessus | Aucun effet | — |
| Tout état allumé | Bouton marche maintenu | Aucun effet (INK-71) | — |

Tout passage par RÉGLAGE mène à DÉMARRAGE ou à ZÉRO : un réglage se termine
toujours par la jauge, ou par le retour à zéro.

La correspondance avec les états de SPEC.md est au début de cette section.
