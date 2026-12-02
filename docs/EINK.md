# EINK.md

Comportement attendu de l'affichage sur l'écran e-ink du M5Stack CoreInk. À lire
avec [SPEC.md](../SPEC.md) (besoins indépendants du matériel) et
[CLAUDE.md](../CLAUDE.md) (guide de travail). La fiche matérielle de l'écran est
dans [coreink.md](coreink.md).

## Introduction

### Pourquoi ce document

L'écran e-ink garde l'image sans consommer, mais il est lent (0,33 s pour une
mise à jour partielle, 0,66 s pour une mise à jour complète, mesuré sur la
carte), il clignote mal et il s'use avec le nombre de rafraîchissements. Une
minuterie qui décompte demande des mises à jour fréquentes : l'affichage doit
donc être adapté à l'écran. SPEC.md reste indépendant du matériel et ne dit pas
comment ; ce document dit comment, pour cet écran, et définit les valeurs
retenues des constantes que SPEC.md laisse ouvertes (CST-07, CST-08).

Il traite : la précision de l'affichage selon le temps restant, les règles
de rafraîchissement, le démarrage imminent, les alertes à l'écran, les
commandes de la molette et des boutons, les recommandations du fabricant et
nos écarts. L'état d'avancement de l'implémentation n'est pas suivi ici : les
étapes à faire sont dans [PLAN.md](PLAN.md). Il ne traite ni la logique de la
minuterie (SPEC.md), ni l'électronique (`docs/coreink.md`).

### Comment le lire

- Chaque besoin porte un identifiant **`INK-xx`**, stable : jamais réutilisé ni
  renuméroté, comme dans SPEC.md. On le cite dans les commits, les tests et les
  commentaires du code (« Implémente INK-04 »). Un besoin retiré est barré, pas
  supprimé.
- Un besoin qui précise une exigence de SPEC.md la cite entre parenthèses.
- Ce document ne modifie pas SPEC.md. Les retouches de SPEC.md qu'il appelle
  sont dans la section 13.
- Ce document est provisoire comme le matériel : si l'e-ink est abandonné
  (CLAUDE.md, « La question ouverte »), il disparaît avec lui.

### Vocabulaire

| Terme | Sens |
|---|---|
| **Valeur précise** | Le temps restant d'une minuterie, arrondi à la seconde supérieure (9,3 s restantes s'affichent `00:10`). C'est la seule valeur arrondie ; les niveaux dizaine et minute ne font que masquer des chiffres de cette valeur (INK-03). |
| **Niveau** | Précis, dizaine ou minute : combien de chiffres de la valeur précise on affiche. |
| **Tiret** | Caractère `-` qui remplace un chiffre masqué. |
| **Rémanence du réglage** | Le temps pendant lequel l'affichage reste précis après un réglage (INK-12). À ne pas confondre avec la rémanence de l'image de l'écran (traces, INK-20). |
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
  seconde n'économise rien et déroute (essai I2 du 29 novembre 2026, décision
  de Benoît). L'inverse ne vaut pas : un rappel en précis laisse la globale à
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
  plus que `20:--` (essai I1 du 29 novembre 2026, décision de Benoît). Le seuil de 2 min de la globale est
  validé en essai ; les autres valeurs sont à valider.
  Le rappel est une tâche (retourner, arroser) qui n'a pas besoin de la même
  précision que la globale.
  Valeurs retenues pour CST-08 (section 11).

- **INK-06. Les niveaux partiels n'existent qu'en Décompte (ETA-04).** En
  Réglage, en Démarrage imminent et en Terminé, l'affichage est précis. Une
  minuterie sans temps restant à montrer (rappel à l'arrêt, rappel consommé
  par ECH-07, `00:00`) n'a pas de niveau partiel.

## 2. Précision temporaire

- **INK-10. Départ du décompte.** Les 15 premières secondes du décompte sont en
  précis sur les deux minuteries (par exemple 5:00, 4:59, 4:58…), puis chaque
  minuterie reprend son niveau (`CST_FULL_DISPLAY_AT_START_MS`).

- **INK-11. Pourquoi les 15 s.** Après avoir réglé, on s'attend à voir les
  secondes tourner un instant ; un passage immédiat à `05:--` surprend.

- **INK-12. Rémanence du réglage.** Après chaque réglage ou révélation (INK-14),
  les **deux** minuteries restent en précis pendant 5 s
  (`CST_FULL_DISPLAY_AFTER_ADJUST_MS`). Chaque nouvel appui relance les 5 s.
  Quand on règle, on voit la valeur précise : sans cela, certains changements
  du réglage seraient invisibles (un pas de 10 s sur `12:5-`). Les deux
  minuteries suivent la même logique pour que l'écran reste cohérent.

- **INK-13. Retour au niveau.** À la fin du délai, chaque minuterie reprend son
  niveau selon INK-05, sans autre action de l'utilisateur.

## 3. Premier cran : la révélation

- **INK-14. Révélation.** Un cran sur une minuterie dont l'affichage est
  **partiel** (dizaine ou minute) montre le précis sans changer la valeur
  (déclenche INK-12). Un cran sur une minuterie en précis règle tout de suite.
  La molette règle la globale ; le bouton sous la molette règle le rappel :
  c'est le niveau de la minuterie réglée qui décide si le cran est consommé
  par la révélation.

- **INK-15. Pendant la rémanence, tout règle.** Puisque les deux minuteries sont
  alors en précis, les crans suivants règlent directement, quelle que soit la
  commande. Exemple : globale `35:--`, rappel `05:2-`. Un cran de molette
  montre `35:12` et `05:23` sans régler ; un cran de bouton dans la foulée
  règle le rappel.

  **Molette tenue.** Les répétitions du même appui, tant qu'il est tenu, ne
  règlent pas non plus après une révélation (essai E18 : `44:02` devenait
  `44:00`). Validé en essai.

  **Rappel à l'arrêt.** Le premier cran de bouton sur un rappel à l'arrêt
  (INK-06) règle tout de suite, même si la globale est en niveau partiel.

## 4. Cadence de rafraîchissement

- **INK-16. Mise à jour sur changement.** L'écran n'est mis à jour que lorsque
  le texte à afficher change, ou lors d'un événement (réglage, échéance,
  acquittement, alerte). Une minuterie en niveau minute change au plus une
  fois par minute, en niveau dizaine au plus toutes les 10 s, en niveau précis
  toutes les secondes. Le changement se calcule sur l'échéance, pas sur
  l'horloge murale (INK-03).

- **INK-17. Prochain réveil.** Le matériel se réveille à la prochaine date de
  changement d'affichage parmi les deux minuteries : changement de la valeur
  affichée, changement de niveau (INK-05), fin de la rémanence du réglage
  (INK-12), échéance, motif d'alerte (GEN-05, ETA-04). Chaque minuterie
  contribue indépendamment : une seule période unique de rafraîchissement
  n'existe pas.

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
  aujourd'hui). Valeur validée en essai : à ce rythme, aucune rémanence de
  l'image n'est apparue. Un rafraîchissement complet est aussi fait au
  démarrage, à la sortie de la Veille et à l'allumage : il remet le compteur à
  zéro, quel que soit le mode de veille traversé.

- **INK-21. Complet aux alertes.** Un rafraîchissement complet est fait à
  l'entrée et à la sortie d'une alerte inversée (noir et blanc inversés), pour
  éviter la rémanence vue à l'essai B5
  (`eink_refresh_choose`). Validé en essai.

- **INK-22. Complet toutes les 24 h.** Besoin nouveau. Quand la carte est
  éteinte (sur batterie), l'écran est rafraîchi (complet) au moins toutes les
  24 h, sinon rémanence (« ghosting » ou « image collée », fiche du
  GDEY0154D67, section 16). Cela concerne l'image laissée affichée des jours
  (ETA-08, MAT-12). Le rafraîchissement est **silencieux** : la carte se
  rallume seule, rafraîchit l'écran et se rééteint, sans son ni LED, sans
  démarrer de décompte ; qu'elle se rallume la nuit n'est pas un problème. Le
  mécanisme est l'alarme quotidienne de l'horloge BM8563, qui seule peut
  réveiller une carte éteinte (essais F1, F2 et G du 2 décembre 2026 ;
  description détaillée dans [coreink.md](coreink.md), section 4, « Mise en
  œuvre future du complet de 24 h »). Hors périmètre : la **Veille**, qui dure
  moins d'une heure avant l'extinction dans l'évolution envisagée (point ouvert 3) ;
  l'**USB**, où la carte reste alimentée et où rien ne la réveille. **Non
  implémenté** : l'étape 9 attend la logique d'extinction.

- **INK-23. Journal des rafraîchissements de 24 h.** Besoin nouveau. Chaque
  armement de l'alarme à l'extinction, chaque réveil par l'alarme et chaque
  anomalie (heure invalide, alarme non armée, batterie faible) est noté en flash
  (50 dernières entrées, tampon circulaire : le plus ancien est écrasé), avec la
  date et l'heure de l'horloge, la tension de la batterie et la nature de
  l'événement, pour comprendre après coup ce qui s'est passé à l'usage. Il
  s'écrit sur la console série à chaque démarrage. Les complets d'alerte
  (INK-21) et les allumages ordinaires n'y sont pas. Non implémenté.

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
| Rafraîchir au moins toutes les 24 h | fiche, section 16, point 5 (lue le 2 décembre 2026, en anglais) : « If the EPD Panel / Module is not refreshed every 24 hours, a phenomena known as "Ghosting" or "Image Sticking" may occur. » et « It is recommended to refreshed the ESL / EPD Tag every 24 hours in use case. » ; le guide la limite aux écrans couleur | **Suivi**, à l'arrêt seulement : INK-22 (non implémenté). La fiche ne distingue pas écran alimenté et écran stocké, et recommande de stocker l'écran avec une image entièrement blanche. Le texte parle d'étiquettes (« ESL / EPD Tag ») : il ressemble à un passage repris d'une autre gamme. Observation de Benoît (2 décembre 2026) : la carte est restée plusieurs années coupée avec une image affichée sans qu'elle s'incruste, et 3 à 4 rafraîchissements complets l'ont nettoyée : le risque est plutôt théorique sur cet écran neuf ; il peut augmenter avec l'âge. |
| Veille profonde de l'écran entre deux mises à jour espacées | guide (« Deep Sleep Mode ») | Appliqué en pratique entre les mises à jour. |
| 0 à 50 °C en fonctionnement | fiche, section 7-1 | Une cuisine convient, pas un four ouvert. |
| Durée de vie : 1 000 000 de cycles ou 5 ans | fiche, section 8.1 | Non mesurée chez nous (INK-19). |
| Éviter chaleur, humidité, soleil, néons prolongés | fiche, section 16 | Aucune mesure prévue. |

## 7. Démarrage imminent

- **INK-30. Pas de clignotement.** Le clignotement (DEM-02) n'est pas retenu sur
  l'e-ink : trop lent pour se voir (soirée 2), et chaque rafraîchissement
  consomme. Le clignotement a été retiré du code à l'étape 6 de PLAN.md.
- ~~**INK-31.** Libellé fixe « AVANT DÉPART » à la place de « TOTAL ».~~
  Retiré : la globale n'a plus de libellé (INK-50). La jauge (INK-32 à INK-37) signale
  le démarrage imminent.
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
  ligne pour un délai de 4 s.
- **INK-35. Toute action vide la jauge.** Tant que l'utilisateur règle (molette ou
  bouton, DEM-03), le délai est relancé : la jauge se vide aussitôt (on ne voit
  plus que la ligne), et elle se remplit de nouveau quand le délai repart. Le
  remplissage compte donc depuis le dernier réglage.
- **INK-36. Rafraîchissement.** Chaque cran et chaque vidage est une mise à jour
  de l'écran (INK-16, INK-17 : un réveil par seconde pendant le délai). Ces mises
  à jour sont partielles, y compris au vidage et à la disparition de la jauge :
  l'essai du 29 novembre 2026 (verifications-carte.md, K1 à K3) n'a montré ni
  trace ni mauvais rendu, un rafraîchissement complet n'est pas nécessaire.
- **INK-37. Place et disparition de la jauge.** La jauge occupe la zone libre en
  haut de l'écran (INK-52). Elle est visible pendant le Réglage (ligne seule) et
  le Démarrage imminent (INK-35). Quand le décompte démarre, elle disparaît
  entièrement, ligne comprise.
- **INK-38. Pas de jauge sans démarrage.** Quand la minuterie globale est à
  zéro (par exemple quand on ne règle que le rappel), le décompte ne démarrera
  pas (ERR-01) : aucune jauge n'est affichée, pas même la ligne. La jauge
  n'annonce que ce qui va réellement se produire.

### Décision d'implémentation : dessin de la jauge

*Ce n'est pas un besoin : c'est le dessin retenu pour INK-34, choisi par
Benoît le 29 novembre 2026 sur les planches ci-dessous (étape 6 de
[PLAN.md](PLAN.md)). Un autre dessin qui respecte INK-32 à INK-37 resterait
conforme.*

Trois variantes ont été dessinées sur les écrans de référence, avec les mêmes
points communs : 90 px de long, en haut à gauche de la bande libre (x = 6),
entre y = 6 et y = 17, sur la même ligne que l'icône de pile ; vide pendant le
réglage, vidée par toute action, effacée au démarrage. Repère de taille : 1 px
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
  (vérifié sur la carte) : elle n'est pas utilisée (`CST_ALERT_LED` à `false`,
  CMD-07, MAT-05).
- **INK-41. Inversion.** Le signal passe par l'écran, en inversant le noir et le
  blanc :
  - alerte de rappel : seule la zone du rappel (en bas) est inversée ;
  - alerte de fin : tout l'écran est inversé.
- **INK-42. Persistance.** L'image inversée reste affichée sans consommer, ce
  qui convient à une alerte persistante et non intrusive (GEN-04). Le motif est
  fixe (`CST_REMINDER_ALERT_PERIOD_MS` et `CST_END_ALERT_PERIOD_MS` à 0) ; un
  motif clignotant lent est à décider en essai (CST-06).
- **INK-43. À vérifier en essai.** L'inversion est visible de loin et ne
  laisse pas de traces (INK-21).

## 9. Disposition de l'écran et batterie

- **INK-50. Disposition.** La minuterie globale s'affiche en grand, en haut ; la
  minuterie rappel s'affiche plus petit, en dessous, séparée par une barre
  horizontale. La taille et la place suffisent à comprendre que le grand
  chiffre est le total : **la minuterie globale n'a pas de libellé**. Les
  libellés des autres éléments restent utiles et sont conservés : « RAPPEL »
  devant la minuterie rappel, « FIN » à l'échéance, les messages de veille.
  Chaque commande est à côté de la valeur qu'elle règle (section 10).
- ~~**INK-51.**~~ Retiré : retirer les libellés « TOTAL » et « AVANT DÉPART » est
  une étape du plan (PLAN.md, étape 3), le besoin étant dans INK-50.
- **INK-52. Zone libre.** L'absence de libellé pour la globale libère une bande en haut de l'écran. À
  gauche, la jauge de démarrage (INK-32, INK-34) ; à droite, l'indicateur de
  batterie (INK-53), à la même hauteur que la jauge.
- **INK-53. Indicateur de batterie.** Quand l'information est disponible (CMD-08),
  l'écran affiche, en haut à droite comme sur un téléphone, une icône classique
  de batterie dont seul le remplissage varie, sans chiffre. Le CoreInk ne lit
  que la tension de la batterie, pas l'état du chargeur (docs/coreink.md,
  section 3) : l'icône a donc quatre niveaux, tirés de la tension (pleine,
  66 %, 33 %, moins de 10 %), et pas les niveaux « en charge » et « chargée »
  de CMD-08. Sur USB, la tension lue est celle de la charge : l'icône se
  remplit à mesure. Le niveau « moins de 10 % » est l'icône vide (batterie
  faible, ERR-07). L'icône n'est affichée que hors de la Veille. Comme l'e-ink
  garde l'image, elle n'est mise à jour que lorsque le niveau change, jamais à
  chaque seconde ; une hystérésis sur les seuils évite qu'une mesure qui
  oscille autour d'un seuil la fasse changer d'une minute à l'autre.

## 10. Interface réduite (CoreInk, option 3)

*Section déplacée de CLAUDE.md. Le texte est inchangé, sauf l'affichage
réduit, remplacé par les sections 1 à 3.*

Le CoreInk n'a pas les deux encodeurs prévus par CMD-01 et CMD-02. Ses
commandes sont une molette à trois positions (haut, appui, bas), le bouton
marche situé sous la molette (GPIO 27), un bouton au-dessus de l'écran (GPIO 5,
inutilisé : il ne réveille pas de la veille profonde) et un bouton de
réinitialisation (vérifié sur la carte le 23 novembre 2026). L'interface
retenue pour cette étape est « molette pour la globale, intervalles prédéfinis
pour le rappel ».

La disposition physique guide l'écran : la molette est au-dessus du bouton, donc
la minuterie globale s'affiche en haut de l'écran et la minuterie rappel en
dessous. Chaque commande se trouve ainsi à côté de la valeur qu'elle règle.

| Commande CoreInk | Fonction | Remplace |
|---|---|---|
| Molette haut / bas | Augmente / diminue la minuterie globale, à partir de la valeur affichée. | CMD-01 |
| Molette maintenue en haut ou en bas | Répétition dont le pas grandit avec la durée du maintien. | REG-03 (rotation continue) |
| Bouton sous la molette (bouton marche), appui court | Chaque appui passe à l'intervalle de rappel suivant dans une liste prédéfinie, puis revient à « arrêt » après le dernier. | CMD-02 |
| Appui sur la molette | Acquitte l'échéance en attente. | CMD-03 |
| Bouton sous la molette, maintenu 3 s | Extinction de l'appareil ; le même bouton l'allume (circuit d'alimentation). L'appui d'allumage ne compte pas comme un réglage du rappel. | — |

La liste des intervalles de rappel est une table de constantes (GEN-06), par
exemple : arrêt, 1, 2, 3, 5, 10, 15, 20, 30, 45, 60, 90, 120 min. La liste
s'arrête aux intervalles inférieurs à la minuterie globale affichée : avec
2:00, seul 1 min est proposé (soirée 2).

Sur un affichage partiel, le premier cran de molette ou de bouton ne règle rien :
il montre les secondes (INK-14, INK-15).

Ce qui reste conforme à SPEC.md :

- pas de modes (GEN-03) : chaque commande garde toujours la même fonction ;
- démarrage automatique après le délai de démarrage, relancé par toute action
  de réglage (DEM-01 à DEM-04) ;
- ramener la globale à zéro arrête le décompte et acquitte tout (ACQ-01) ;
  choisir « arrêt » dans la liste du rappel vaut ACQ-02 ;
- modification pendant le décompte (MOD-01 à MOD-03), les règles d'échéance
  (ECH), les états (ETA) et les erreurs (ERR) sont inchangés.

Écarts assumés :

- le rappel se règle par valeurs discrètes et non en continu (PLG-02, REG-01 à
  REG-03 pour le rappel) ; pour diminuer, il faut faire le tour de la liste ;
- l'accélération du réglage dépend de la durée du maintien de la molette, pas
  d'une rotation continue ;
- pas de clignotement pendant le délai de démarrage (DEM-02) : voir INK-30 ;
- les alertes ne reposent pas sur la seule LED : voir INK-40 ;
- pas de capteur « mains sales » dans cette étape (CMD-04 est souhaitable) ; un
  capteur pourra être branché plus tard sur le port Grove.

Cette interface permet de commencer les essais d'utilisation tout de suite, en
une main, avec des doigts sales : en cuisine, le rappel se règle presque
toujours sur quelques valeurs rondes.

## 11. Constantes

Valeurs retenues. Elles vivent dans `components/constants` (GEN-06).

| Constante | Valeur | Besoin |
|---|---|---|
| seuil précis ↔ dizaine, globale | 2 min | INK-05, CST-08 |
| seuil dizaine ↔ minute, globale | 20 min | INK-05, CST-08 |
| seuil précis ↔ dizaine, rappel | 20 s | INK-05, CST-08 |
| seuil dizaine ↔ minute, rappel | 10 min | INK-05, CST-08 |
| `CST_FULL_DISPLAY_AT_START_MS` | 15 s | INK-10 |
| `CST_FULL_DISPLAY_AFTER_ADJUST_MS` | 5 s | INK-12 |
| `CST_DISPLAY_PARTIALS_BEFORE_FULL` | 300 | INK-20 |
| période du complet à l'arrêt (alarme de l'horloge, carte éteinte sur batterie) | 24 h | INK-22 |
| entrées du journal des rafraîchissements | 50 | INK-23 |
| `CST_START_DELAY_MS` | 4 s (CST-01 de SPEC.md), soit 3 crans | INK-33 |
| `CST_ALERT_LED` | `false` | INK-40 |
| `CST_BATTERY_66_MV`, `CST_BATTERY_33_MV`, `CST_BATTERY_10_MV` | 4 000, 3 830, 3 750 mV mesurés, calibrés sur une décharge (docs/mesures.md) | INK-53, CST-09, CST-11 |
| `CST_BATTERY_HYSTERESIS_MV` | 40 mV | INK-53 |

## 12. Points ouverts et à observer

1. ~~Rendu de la jauge de démarrage en essai : partiel suffisant ou complet
   nécessaire (INK-36).~~ Partiel suffisant (essai du 29 novembre 2026).
   ~~Reste : dessin exact de l'icône de batterie (INK-53).~~ Contour de
   24 × 12 points et borne, trois segments de 4 × 4 (étape 8 du plan).
2. ~~Recherche sur l'intervalle minimal entre mises à jour : 180 s contre 15 s.~~
   Faite le 26 novembre 2026, voir la table de la section 6 : les deux chiffres
   viennent de sources différentes (15 s : M5Stack, formule ambiguë ; 180 s :
   Good Display et Waveshare, pour le complet). Le manuel Waveshare 1,54" n'a pas
   pu être lu. Les deux sont dépassés par notre rythme en précis, sans
   rémanence constatée.
3. Complet de 24 h (INK-22) : **mécanisme validé aux essais, implémentation
   reportée.** Essais F1, F2 et G du 2 décembre 2026 : l'alarme de la BM8563
   rallume la carte éteinte, le drapeau doit être effacé avant l'extinction (sinon
   la carte reste alimentée), et une alarme qui sonne pendant que la carte
   tourne ne la redémarre pas. Mise en œuvre détaillée dans
   [coreink.md](coreink.md), section 4. Elle suppose une logique d'extinction
   qui n'existe pas encore : aujourd'hui, la Veille est une veille profonde
   sans limite de durée, que l'alarme de l'horloge ne réveille pas. Évolution
   envisagée (Benoît, 2 décembre 2026) : en dehors d'un décompte, veille de
   30 à 60 min (à régler à l'usage), puis extinction ; la minuterie reste prête
   tant qu'on cuisine, et s'endort quand on n'en a plus besoin ; la carte
   n'a alors à se rallumer que pour le rafraîchissement de 24 h. Aucun
   rafraîchissement n'est utile en Veille, qui dure moins d'une heure.
   **À décider** : écran d'extinction « RETIMER ÉTEINT » ou écran blanc, que la
   fiche recommande pour le stockage ; ce que montre la carte quand l'alarme
   la rallume (aucun son, aucune LED) ; seuil de batterie sous lequel on ne
   rafraîchit pas.
4. À observer en essai : traces après des heures de mises à jour fréquentes
   (INK-19), lisibilité des niveaux dizaine et minute, rendu de l'inversion
   (INK-43).
5. Voir aussi CLAUDE.md, « La question ouverte : e-ink ou Sharp Memory LCD ».
6. **Point d'attention : l'indicateur de batterie est mal testé (INK-53).**
   Ses seuils (section 11) viennent d'une seule décharge accélérée, en 2 h 55
   à ~120 mA (`test/board/discharge`, 30 novembre 2026, docs/mesures.md),
   et non d'un usage réel de plusieurs jours, à quelques mA, qui demanderait
   une campagne trop longue. La courbe à faible courant est un peu plus
   haute : « moins de 10 % » devrait prévenir plutôt tôt que tard. Seuls la
   logique (niveaux, hystérésis) et le dessin sont testés sur l'hôte. À
   observer pendant les essais d'utilisation : la durée passée à chaque
   niveau, et la tension lue (journal série) quand la carte s'éteint.

## 13. Retouches de SPEC.md appelées par ce document

Faites avec l'accord de Benoît (26 et 29 novembre 2026) :

- **DEM-02** : le signal de démarrage imminent n'est plus forcément un
  clignotement, selon l'écran (INK-30 à INK-37) ;
- **ETA-03** : même retouche, par cohérence ;
- **ETA-04** : les réveils programmés suivent le prochain changement de valeur
  affichée de chacune des deux minuteries (INK-17) ;
- **MAT-03** : la possibilité de clignoter devient un plus, non une obligation ;
- **MAT-04** : trois niveaux, minuteries indépendantes (INK-01 à INK-05) ;
- **CST-08** : seuil aligné sur INK-05. CST-07 reste tel quel : il indique que
  le choix dépend du matériel, la valeur retenue est dans ce document ;
- **CMD-08, CST-09, CST-11, ERR-07** : indicateur de batterie (INK-53) ;
- **CMD-05** : renvoi vers CMD-08 et vocabulaire « affichage moins précis ». Le
  reste de CMD-05 est inchangé : l'affichage couvre par nature des éléments
  définis ailleurs, et la disposition (grands et petits chiffres) ne figure que
  dans ce document (INK-50).
