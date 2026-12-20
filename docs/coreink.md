# Fiche technique : M5Stack CoreInk

Fiche rédigée le 23 novembre 2026, sans la carte, à partir de la documentation
de M5Stack et du code de ses bibliothèques, puis corrigée d'après les
vérifications sur la carte des 23 et 24 novembre 2026 (soirées 1 et 2), puis
complétée au fil des étapes jusqu'au 19 décembre 2026 (voir « Historique »
ci-dessous). Elle sert d'entrée aux pilotes (`input`, `eink_display`,
`signals`, `power`, `rtc_alarm`). Son rôle : les **capacités de la carte** et les **décisions de
solution** ; les besoins sont dans [SPEC.md](../SPEC.md) et
[EINK.md](EINK.md) (CLAUDE.md, « Où va chaque information »). Chaque information porte son degré de certitude :

- **doc** : écrit dans la documentation officielle ;
- **code** : déduit du code des bibliothèques de M5Stack, qui fonctionne sur
  la carte ;
- **schéma** : lu sur le schéma. Le texte seul ne donne pas les liaisons : le
  24 novembre 2026, Benoît a lu les dessins des pages « RTC » et « PWR_SW &
  ADC » (captures) ; ce qui en est tiré porte « schéma (Benoît) » ;
- **lecture Claude** : interprétation du dessin ou calcul à partir du schéma,
  jamais testé sur la carte ;
- **fiche** : tiré d'une fiche technique ou d'une page de revendeur lue le
  24 novembre 2026 ;
- **général** : connaissance générale des composants, non relue dans une
  source (à confirmer) ;
- **carte** : mesuré ou observé sur la carte de Benoît (soirées 1 et 2,
  puis essais des étapes suivantes, datés) ;
- **à vérifier** : hypothèse, à confirmer sur la carte (voir
  [verifications-carte.md](verifications-carte.md)).

Sources en fin de fiche.

### Historique

Ce qui a changé la compréhension de la carte, par date ; le détail des essais
est dans [verifications-carte.md](verifications-carte.md).

- 23/11/2026 : première version, sans la carte, corrigée après la soirée 1
  (boutons, LED, dérive de l'horloge).
- 24/11/2026 : maintien du GPIO 12 en veille profonde (soirée 2, B13) ;
  schéma de l'horloge et de l'alimentation lu par Benoît ; consommation
  calculée ; durée de vie et températures de l'écran ; la BM8563 n'est pas
  une mémoire.
- 29/11/2026 : chargeur et état de charge lus sur le schéma.
- 30/11/2026 : seuils de batterie calibrés sur une décharge ;
  **extinction** : le GPIO 12 à 0 ne suffit pas, il faut finir par une
  veille profonde (section 3, « À retenir pour l'extinction ») ; SY7088
  écarté.
- 02/12/2026 : l'alarme de la BM8563 rallume la carte éteinte sur batterie
  (essais F1, F2 et G, section 4).
- 06/12/2026 : machine à états des écrans (EINK.md, section 14) : extinction
  automatique, plus d'extinction manuelle, premier appui qui réveille
  seulement, dernier programme en NVS ; on reste sur le CoreInk ; le GPIO 19
  n'est pas un GPIO RTC (pas de réveil par INT sur USB).
- 12/12/2026 : Veille, dernier programme, extinction automatique et complet
  de 24 h réalisés et vérifiés sur la carte ; une alarme armée sur la minute
  en cours se déclenche aussitôt (essai H) ; section 4, « Complet de 24 h »,
  réécrite d'après la réalisation.
- 14/12/2026 : étude de la consommation restante (calcul et simulation, non
  mesurés) : l'attente éveillée pendant les mises à jour de l'écran domine ;
  le contrôleur de l'écran reste allumé entre deux mises à jour (section 6).
- 19/12/2026 : décisions de Benoît sur ces pistes : veille légère pendant
  la mise à jour, contrôleur endormi entre deux mises à jour, journal
  désactivable ; 80 MHz non entrepris (sections 6 et 7).

## 1. Brochage

| GPIO | Fonction | Sens | Certitude | Remarques |
|---|---|---|---|---|
| 37 | Molette haut (bouton A) | entrée, actif bas | doc, code | GPIO d'entrée seule, résistance de tirage externe 10 kΩ (R23 à R25, schéma). GPIO RTC : peut réveiller de la veille profonde. |
| 38 | Molette appui (bouton B) | entrée, actif bas | doc, code | Idem. |
| 39 | Molette bas (bouton C) | entrée, actif bas | doc, code | Idem. |
| 5 | Bouton utilisateur (« EXT », « top button » dans M5Unified), **au-dessus de l'écran** | entrée, actif bas | carte (23/11/2026) | **Pas un GPIO RTC** : ne peut pas réveiller de la veille profonde (voir 4). Retimer s'en sert pour le dernier programme (P, EINK.md, INK-72). |
| 27 | Bouton marche (« PWR »), **sous la molette** | entrée, actif bas | carte (23/11/2026) | GPIO RTC. Le même bouton allume la carte par le circuit d'alimentation (schéma : S1, D5, D6). Retimer s'en sert aussi pour le rappel (CLAUDE.md). |
| 12 | Maintien de l'alimentation (« HOLD ») | sortie | doc, code, schéma (Benoît) | À mettre à 1 dès le démarrage, sinon la carte s'éteint quand on relâche le bouton marche. À 0 puis veille profonde : extinction complète sur batterie ; à 0 seul, la carte reste alimentée (voir 3, « À retenir pour l'extinction »). Commande la grille de Q5 par la diode D14 (voir 3, « Circuit d'alimentation »). Broche de configuration (MTDI) de l'ESP32 : la diode D14 l'isole du circuit (lecture Claude) ; le réveil marche depuis la correction du maintien (carte, B13 résolu). |
| 2 | Buzzer | sortie MLI | doc, code | Piloté par un transistor S8050 (Q1, schéma). M5Stack le commande par une fréquence (LEDC), donc buzzer **passif** : à vérifier. |
| 10 | LED verte | sortie | doc, code | Active à l'état bas (vérifié, B7). Trop petite et peu visible sur le boîtier : Retimer ne l'utilise pas (EINK.md, INK-40). |
| 35 | Mesure de la batterie | entrée analogique (ADC1, canal 7) | code, schéma (Benoît) | Pont diviseur 20 kΩ / 5,1 kΩ (R41, R42) : V_bat = V_adc × 25,1 / 5,1. Le pont est alimenté **derrière Q4** (schéma, Benoît) : il consomme environ 170 µA seulement carte allumée, veille profonde comprise, et rien carte éteinte (voir 6). |
| 19 | Interruption de l'horloge BM8563 (INT) | entrée, actif bas | code, schéma (Benoît) | Retimer le relit pour vérifier qu'INT est relâchée (`rtc_alarm`). Pas un GPIO RTC : réveille la veille légère, pas la profonde. Rappelée vers MCU_VDD par R37 (10 kΩ), derrière la diode D12. La même ligne INT agit sur l'allumage (`PWR_TRIG`, diode D13) : voir 4, « La BM8563 ». |
| 21, 22 | I²C interne (SDA, SCL) : horloge BM8563, adresse 0x51 | — | doc, code, schéma (Benoît) | |
| 9 | Écran : CS | sortie | doc, code | |
| 15 | Écran : D/C | sortie | doc, code | |
| 18 | Écran : SCK | sortie | doc, code | |
| 23 | Écran : MOSI | sortie | doc, code | |
| 0 | Écran : RST | sortie | doc, code | Aussi broche de démarrage (BOOT) de l'ESP32. |
| 4 | Écran : BUSY | entrée | doc, code | Polarité selon le contrôleur (voir 2). |
| 1, 3 | Console série (puce WCH CH9102 sur la carte de Benoît, CP2104 selon la doc) | — | carte | `idf.py monitor`. Pas de pilote à installer sur macOS. |
| 32, 33 | Port Grove (PORT.CUSTOM) | libres | doc | Pour un futur capteur « mains sales » (HP-04). |

Toutes les commandes sont actives à l'état bas avec tirage externe : pas besoin
des résistances internes (les GPIO 34 à 39 n'en ont pas de toute façon).

## 2. Écran e-ink

### Deux modèles selon la date de fabrication

La documentation signale un changement le 25 octobre 2024 : l'écran
**GDEW0154M09** a été remplacé par le **GDEY0154D67**. Les deux font 1,54",
200 × 200 points, noir et blanc, mais **leurs contrôleurs n'ont pas le même jeu
de commandes**. Le CoreInk excédentaire peut avoir l'un ou l'autre.

| | GDEW0154M09 (avant fin 2024) | GDEY0154D67 (depuis fin 2024) |
|---|---|---|
| Contrôleur | Fitipower JD79653A (famille UC8151) | Solomon SSD1681 (d'après le jeu de commandes) |
| Écriture de l'image | `0x10` (ancienne image), `0x13` (nouvelle) | `0x24` (noir et blanc), `0x26` (image de référence) |
| Fenêtre partielle | `0x91` (entrée), `0x90` (fenêtre), `0x92` (sortie) | `0x44`, `0x45` (fenêtre), `0x4E`, `0x4F` (curseur) |
| Rafraîchissement | `0x12` | `0x22` (séquence) puis `0x20` |
| Mode partiel | formes d'onde chargées par `0x20` à `0x24` | séquence `0x22` = `0xFF` (mode 2, OTP) |
| BUSY | actif **bas** | actif **haut** |
| Veille de l'écran | `0x02` puis `0x07` `0xA5` | `0x10` `0x01` |

Qui fabrique quoi (général, non relu dans une source) : le **film
électrophorétique** vient d'un seul fournisseur, **E Ink** (E Ink Holdings) ;
**Good Display** (références GDEW et GDEY) assemble les dalles et les modules ;
les **contrôleurs** viennent d'autres entreprises (Fitipower pour le JD79653A).
Le nom « SSD1681 » du contrôleur du GDEY0154D67 vient du jeu de commandes de
M5GFX : la fiche Good Display ne nomme pas le circuit (fiche du 24/11/2026, non
confirmé). Le Sharp Memory LCD n'est pas de l'e-ink : autre technologie, autre
chaîne d'approvisionnement.

Le bus est en SPI 4 fils sans lecture (pas de broche de données en retour sur
le connecteur, schéma) : on ne peut pas identifier le contrôleur par lecture.

**La carte de Benoît a été livrée en 2023 : c'est a priori le GDEW0154M09.**
Le pilote `eink_display` ne gère que celui-là (décision du 23 novembre 2026).
Si un jour une carte plus récente est utilisée, il faudra ajouter le
GDEY0154D67 en s'inspirant de M5GFX. Première vérification du soir : que
l'image s'affiche bien (sinon, c'est l'autre écran).

Le code de M5Stack (M5GFX, qui reprend LovyanGFX) contient les séquences
d'initialisation des deux écrans ; le pilote s'en inspire.

**Compatibilité des deux modèles.** Côté matériel, rien ne change (SPI 4 fils,
même brochage sur le CoreInk, 200 × 200, noir et blanc). Côté logiciel, le
jeu de commandes (écriture de l'image, fenêtre partielle, veille de l'écran) et
la polarité de BUSY diffèrent : seule la partie de `eink_display` propre au
contrôleur est à réécrire. La fiche du GDEY0154D67 confirme BUSY actif **haut**
(broche 9) ; elle ne permet pas de confirmer les codes de commande (tableau
illisible à l'extraction). Le GDEW0154M09 est **arrêté** (page du revendeur,
24/11/2026) : une carte de remplacement aura très probablement le GDEY0154D67.

### Forme d'onde

Une **forme d'onde** est la séquence de tensions appliquée à chaque pixel pour
déplacer les particules noires et blanches de sa microcapsule. Les particules
sont lentes (quelques centaines de millisecondes) et restent en place sans
tension : c'est pourquoi l'image tient hors alimentation.

- Le rafraîchissement **complet** (0,66 s mesuré sur la carte) inverse d'abord
  tous les pixels, puis écrit l'image : il clignote et efface la rémanence.
- Le rafraîchissement **partiel** (0,33 s mesuré) ne touche que les pixels qui
  changent entre l'ancienne et la nouvelle image : pas de clignotement, mais
  des erreurs s'accumulent (traces, contraste en baisse).
- Le contrôleur garde deux images (ancienne et nouvelle) pour savoir quels
  pixels changent. Sur le GDEW0154M09, les tables de formes d'onde du mode
  partiel sont chargées par les commandes `0x20` à `0x24` ; sur le
  GDEY0154D67, elles sont en mémoire OTP et on choisit un mode.
- Le blanc sur noir (alerte) est la transition la plus difficile : rémanence
  vue en B5, d'où le rafraîchissement complet à l'entrée et à la sortie d'une
  alerte (E7).

Certitude : principe général (général) ; durées (carte).

### Rafraîchissement partiel et traces

- Durée annoncée : 2 s pour un rafraîchissement complet, 0,26 s pour un partiel
  (doc, GDEY0154D67).
- La documentation recommande d'**éviter les rafraîchissements fréquents
  prolongés** et d'espacer (page M5Stack CoreInk, Tutorial > Notes :
  « The recommended refresh interval is (15s / time) », formule ambiguë que
  nous lisons « toutes les 15 s »). Le guide d'usage Good Display et la FAQ
  Waveshare donnent 180 s, pour le rafraîchissement complet (voir EINK.md,
  section 6). Une minuterie qui affiche les
  secondes rafraîchit chaque seconde : c'est exactement le point 1 des essais
  de DEVELOPMENT.md, section 2.1. Les niveaux dizaine et minute de l'affichage (« 05:2- », « 12:-- », EINK.md, INK-01 à INK-05) ramènent le rythme à une
  fois par minute pendant l'essentiel du décompte.
- Un rafraîchissement complet périodique efface les traces : sa période est une
  constante (`CST_DISPLAY_PARTIALS_BEFORE_FULL`, nombre de partiels avant un complet ; valeur retenue : EINK.md, INK-20).
- Éviter l'exposition prolongée aux UV (doc).
- L'image reste affichée hors tension (doc) : utile pour l'écran de veille
  (ETA-08) et pour les alertes persistantes.

### Caractéristiques, durée de vie, usure

Valeurs du **GDEW0154M09** (page du revendeur buyepaper.com, lue le
24/11/2026 ; la fiche PDF du M09 n'a pas été obtenue) :

- fonctionnement **0 à 50 °C**, stockage −25 à 70 °C : une cuisine convient,
  pas un four ouvert ni un congélateur ;
- rafraîchissement complet 0,82 s, partiel 0,3 s (mesuré sur la carte : 0,66 s
  et 0,33 s) ;
- 6,6 mW pendant un rafraîchissement, 0,0165 mW en veille ;
- produit arrêté, échantillons seulement ;
- **aucune durée de vie ni recommandation de rafraîchissement** sur cette page.

Recommandations de la fiche du **GDEY0154D67** (Good Display, rév. 1.2, avril
2024), valables pour le M09 par hypothèse (même fabricant, même génération) :

- durée de vie **« 1 000 000 de cycles ou 5 ans »** (conditions non précisées) ;
- **rafraîchir au moins toutes les 24 h**, sinon rémanence ou « image collée » :
  concerne l'écran d'arrêt laissé affiché des jours (EINK.md, INK-22 ; mise
  en œuvre en section 4, « Complet de 24 h ») ;
- **un rafraîchissement complet après 5 partiels consécutifs** : bien plus
  strict que `CST_DISPLAY_PARTIALS_BEFORE_FULL` ; écart assumé, tranché en
  essai à 300 partiels (EINK.md, INK-20 et section 6) ;
- chaleur, humidité, soleil et lumière fluorescente dégradent la dalle.

Estimation (lecture Claude, non mesurée) : à un partiel par seconde, une heure
de cuisson fait 3 600 rafraîchissements ; avec l'affichage par niveaux (« :-- » : un
par minute, voir EINK.md), 60. Si la limite d'un million de cycles est exacte, l'usure par
nombre de cycles n'est pas le premier risque : la rémanence, les UV et la
température passent avant. Aucune mesure directe n'est prévue (décision de
Benoît, 29/11/2026).

### Molette tenue et mises à jour de l'écran (INK-76)

*Décidé le 20 décembre 2026, avant l'implémentation (planification de la
molette, étape 3 de docs/PLAN.md).*

**Pourquoi un mécanisme fondé sur l'état.** Une mise à jour partielle prend
environ 330 ms (455 à 503 ms si les pompes de charge étaient éteintes, essai
C2, section 6), alors que la molette tenue répétait toutes les 150 ms
(`CST_REPEAT_PERIOD_MS`) : une valeur sur deux n'était jamais dessinée, et
avec l'accélération (×6 au-delà de 20 min, +6 min par répétition) on lâchait
au hasard, 10 à 20 min trop loin. Régler la période de répétition sur une
durée mesurée serait fragile : l'autre modèle du CoreInk (GDEY0154D67, voir
« Deux modèles selon la date de fabrication ») ou un autre écran aurait
d'autres durées. On se fonde donc sur l'état de l'écran, et non sur une
durée.

**Algorithme.** Décidé le 20 décembre 2026, après relecture de l'implémentation
avec Benoît : le mécanisme initial (`main` signalait à `input` « écran
occupé » et l'instant de la fin) laissait une fenêtre entre l'émission d'une
répétition et le début de sa mise à jour, qu'il fallait combler par une garde
de temps, dépendante de la vitesse du matériel. Il est remplacé par un filtre
dans la file d'événements entre `input` et la boucle principale
(`event_queue.c`, sans matériel, testée sur l'hôte).

1. Molette tenue : la première répétition attend toujours
   `CST_REPEAT_DELAY_MS` après l'appui (elle distingue l'appui bref de
   l'appui long). Ensuite, `input` signale une répétition à chaque lecture
   des boutons : il n'y a plus de période de répétition fixe
   (`CST_REPEAT_PERIOD_MS` disparaît) et `input` ne connaît pas l'écran.
2. La file ne garde qu'**une** répétition en attente : les suivantes sont
   écartées. Elle ne peut donc pas déborder (16 éléments suffisent) et
   plusieurs valeurs ne sont jamais appliquées d'un coup, sans avoir été
   vues.
3. La file numérote les répétitions gardées 1, 2, 3… : l'accélération
   (CST-04) compte les valeurs réellement appliquées, quelle que soit la
   cadence de `input`.
4. Temps de lecture : la boucle principale signale à la file la fin de
   chaque dessin de l'écran (`event_queue_hold_repeats`) ; la file ne livre
   pas de répétition avant `CST_HOLD_READ_MS` après cet instant. La boucle
   principale est bloquée pendant le dessin : elle ne prélève rien, et il n'y
   a pas besoin d'un indicateur « écran occupé ». La cadence est celle de
   l'écran, quelle qu'elle soit.
5. Un appui distinct (relâché puis appuyé de nouveau) est toujours livré tout
   de suite, dans l'ordre, que l'écran soit occupé ou non (INK-61) : quatre
   appuis brefs, quatre pas. Un relâchement écarte la répétition en
   attente, qui n'a été ni appliquée ni dessinée : la valeur réglée au
   relâchement est celle qui est affichée.
6. `input` et la file restent sans matériel : l'état de l'écran n'est passé
   que comme l'instant de la fin du dernier dessin, ce qui se teste sur
   l'hôte (`test_event_queue.c`, avec un écran simulé de durée variable).

**Le temps de lecture.** Sans lui, la valeur suivante serait demandée dès la
fin du dessin, et chaque valeur ne resterait visible que le temps de la mise
à jour suivante. C'est lui qui laisse le temps de décider de relâcher.
Valeur de départ : 200 ms, à régler pendant la soirée d'essais comparatifs ;
la valeur retenue est dans docs/EINK.md, section 11.

## 3. Alimentation

- Batterie LiPo 390 mAh, 3,7 V (doc). Chargeur TP4057 (schéma, `TP40P57`).
- Régulateur 3,3 V à découpage SY8089 ; convertisseur élévateur SY7088 pour le
  5 V du port et du HAT (schéma).
- Allumage : appui long sur le bouton marche latéral (doc). Le logiciel doit
  alors mettre le GPIO 12 à 1 pour garder l'alimentation.
- Extinction : bouton de réinitialisation à l'arrière, ou par logiciel en
  mettant le GPIO 12 à 0 (doc). **Sur la carte, le GPIO 12 à 0 seul ne
  suffit pas** : il faut ensuite entrer en veille profonde (essais du
  30/11/2026, voir plus bas « À retenir pour l'extinction »). Sur USB, la
  carte reste alimentée. Jusqu'au 6 décembre 2026, Retimer s'éteignait quand
  on maintenait le bouton marche (`POWER_OFF_HOLD_MS`, 3 s) ; ce geste est
  retiré (EINK.md, INK-71) : l'extinction est automatique, après la Veille.
- Sur USB, la mesure de la batterie donne 4,29 à 4,33 V (carte, 23/11/2026).
- **Mesure de la batterie** : ADC1 canal 7 (GPIO 35), atténuation 11 dB,
  V_bat = V_adc × 25,1 / 5,1 (code M5Unified, cohérent avec R41 et R42 du
  schéma). Seuils de l'indicateur (CST-09, INK-53) : calibrés sur une seule
  décharge accélérée (docs/mesures.md), voir docs/EINK.md, sections 11 et 12. Schéma lu par Benoît le 24/11/2026 : **R41 (20 kΩ)** de la sortie de Q4 (donc carte allumée seulement) à
  GPIO 35, **R42 (5,1 kΩ)** de GPIO 35 à la masse, **C30 (1 µF)** en
  parallèle. Le pont est derrière Q4 : sous tension seulement carte allumée (voir 6 pour son coût).

### Circuit d'alimentation (page « PWR_SW & ADC » du schéma)

Lu par Benoît sur le schéma le 24/11/2026 (composants et liaisons) ; le
fonctionnement décrit est une **lecture Claude**, non testée.

- **Q4 (SI2301, MOSFET canal P)** : interrupteur côté haut. Source sur SYS_BAT,
  grille rappelée à SYS_BAT par **R32 (100 kΩ)** (donc ouvert au repos) et
  reliée à la ligne **PWR_TRIG** par **R36 (47 Ω)**. Quand PWR_TRIG est tiré
  vers le bas, Q4 conduit. Son drain alimente, par **R50 (10 kΩ)**, le réseau
  **PS_EN**, l'entrée d'activation des convertisseurs 3,3 V et 5 V.
- **Q5 (SI2302, MOSFET canal N)** : grille commandée par **GPIO 12 à travers la
  diode D14**, rappelée à la masse par **R33 (10 kΩ)** ; drain sur PWR_TRIG,
  source à la masse.
- **Verrou** : GPIO 12 à 1 → Q5 conduit → PWR_TRIG bas → Q4 conduit → la
  carte est alimentée. GPIO 12 à 0, ou en l'air, → Q5 ouvert → R32 remonte la
  grille de Q4 → extinction, sauf si une autre source tire PWR_TRIG vers le
  bas (le bouton marche, ou l'interruption de la BM8563, voir 4).
- Explique B13 : en veille profonde sans `gpio_hold`, GPIO 12 retombe, R33
  ouvre Q5 et la carte s'éteint. Cohérent avec la correction du maintien
  (carte, B13 résolu).
- **Branche USB** : **USB_5V → D19 → R51 (5,1 kΩ)** va sur la grille de Q5
  (schéma, lecture Claude du 29/11/2026). Avec R33, elle fait conduire Q5 tant
  que l'USB est branché : c'est ce qui garde la carte allumée sur USB. Aucun
  GPIO ne la lit : le GPIO 12 est derrière la diode D14.
- **À retenir pour l'extinction** (établi sur la carte le 30/11/2026,
  essais M7 et N1 à N4 de docs/verifications-carte.md ; ne pas refaire) :
  1. Séquence qui marche (`power_off`, components/power/power.c) : bouton
     relâché, écran mis en sommeil, GPIO 12 à 0 (maintien `gpio_hold`
     désactivé), puis **veille profonde** réveillée par le bouton marche
     (ext1, GPIO 27). Sur batterie, le 3,3 V tombe à 0 ; le bouton marche
     rallume la carte (démarrage à froid).
  2. À ne pas faire : couper par le GPIO 12 et continuer à tourner. La carte
     reste alimentée (3,3 V), et selon le firmware elle repart (M7) ou
     l'ESP32 se bloque, au point que le bouton marche ne le relance plus
     (N1). Seul un Reset en sort.
  3. Le bouton marche doit être relâché avant la veille profonde : tenu, il
     tient lui-même PWR_TRIG bas, et réveillerait aussitôt la veille.
  4. Sur USB, la carte reste alimentée : elle dort (écran d'arrêt, EINK.md, INK-69) et le
     bouton marche la réveille. Aucun GPIO ne sait si l'USB est branché.
  5. Pistes écartées : élévateur SY7088 (déconnexion à l'arrêt, fiche
     technique), ligne INT de la BM8563 (inactive, registre de contrôle 2 à
     0x00), bouton tenu (attente du relâchement sans effet).
  6. Vérifier une coupure sans démonter : tension entre la broche 6 (3V3)
     et la broche 1 (GND) du bus à 16 broches à l'arrière ; BAT en broche 2.
     Un Reset coupe aussi la carte sur batterie (3,3 V à 0). Coupée par
     Reset pendant une mesure, l'écran a montré un texte noir qui « grise »
     (pixels en partie changés) : l'écran perd son alimentation sans avoir
     été mis en sommeil (observation de Benoît, 30/11/2026, sans
     conséquence).
- **Extinction par le logiciel, sur batterie** (essais M7 et N1 à N4,
  30/11/2026, mesures de Benoît sur la broche 3V3 du bus arrière) :
  - mettre le GPIO 12 à 0 pendant que l'ESP32 tourne **ne coupe pas** la
    carte : le 3,3 V reste à 3,3 V. Libérer aussi la sortie série (GPIO 1)
    n'y change rien, et l'ESP32 reste alors bloqué : le bouton marche ne le
    relance plus, seul un Reset le fait ;
  - un Reset coupe la carte (3,3 V à 0) : l'ESP32 en réinitialisation ne
    pilote plus aucune broche ;
  - mettre le GPIO 12 à 0 puis entrer en **veille profonde** coupe la carte
    (3,3 V à 0), et le bouton marche la rallume (N3).
  - Conclusion : une broche encore pilotée par l'ESP32 en marche tient la
    carte sous tension, par un chemin non identifié. Lecture Claude du
    schéma, non vérifiée : la puce USB (CP2104, U2, sur le schéma ; WCH
    CH9102 sur la carte de Benoît, dont le schéma n'est pas connu),
    alimentée seulement par USB_5V, serait alimentée par ses broches
    reliées à l'ESP32 (RXD, DTR, RTS) et remonterait USB_5V, qui fait
    conduire Q5 par D19 et R51. Sous la forme « GPIO 1 seul », la piste est
    infirmée par N1. `power_off` finit donc par une veille profonde, comme
    M5Stack. Sur batterie, c'est le circuit d'alimentation (bouton marche →
    PWR_TRIG) qui rallume la carte coupée ; le réveil ext1 par le bouton
    marche ne sert que si la carte est restée alimentée (USB).
- **SY7088** (U5, élévateur, entrée BST_IN = SYS_BAT par D10 ou CHG par D9,
  EN = PS_EN rappelé à la masse par R35) : sa sortie SYS_P050 alimente le
  SY8089 (3,3 V, EN relié à son entrée, donc toujours actif). La fiche du
  SY7088 annonce « Load disconnect during shutdown » : à l'arrêt, la sortie
  est déconnectée de l'entrée. La piste d'un passage de la batterie par
  l'élévateur arrêté est donc écartée.
- **M5Stack** : M5Unified (base d'UIFlow 2) éteint le CoreInk par cinq
  impulsions du GPIO 12 (0 puis 1), puis une **veille profonde** sans
  réveil ; l'ancienne bibliothèque M5Core-Ink appelle la veille profonde
  avant même de mettre le GPIO 12 à 0. Dans les deux cas, la coupure a
  lieu pendant la veille profonde, broches libérées : c'est ce qui la
  rend effective (N3).

### Chargeur et état de charge (page « CHARGER » du schéma)

Lu par Claude sur le schéma fourni par Benoît le 29/11/2026 :

- Le chargeur est **U6, `TP40P57`** (TP4057). Son entrée VCC est le réseau
  **CHG** : USB_5V à travers la diode D8 et le fusible réarmable FU1 (page
  « PMU »). Sa sortie BAT est SYS_BAT ; R45 (5,1 kΩ) fixe le courant de charge.
- **CHRG** (broche 1) n'allume que la LED rouge LED1, à travers R34
  (2,2 kΩ) : aucun GPIO n'y est relié.
- **STDBY** (broche 5) n'est pas connectée.
- **Conséquence pour CMD-08** : la carte ne fournit ni l'état « en charge »,
  ni l'état « chargée », ni la présence de l'USB. Seule la tension de la
  batterie (GPIO 35) est lisible. Même constat dans M5Unified, la
  bibliothèque sur laquelle repose UIFlow 2 : pour le CoreInk, `isCharging()`
  et la tension USB ne sont pas pris en charge ; son niveau en pourcentage
  est linéaire entre 3,3 et 4,15 V. L'indicateur de Retimer a donc quatre
  niveaux tirés de la tension (docs/EINK.md, INK-53).
- Deviner la charge par la tension ne marche pas : sur USB, on lit la
  tension de la batterie, qui peut être basse pendant la charge.

## 4. Veille et réveil

C'est le point le plus délicat, et la documentation n'en dit presque rien.

### Ce que permet l'ESP32

| Mode | Consommation de l'ESP32 seul (fiche Espressif) | Réveil possible par | RAM |
|---|---|---|---|
| Veille légère | ~0,8 mA | minuterie, **n'importe quel GPIO** (niveau) | conservée |
| Veille profonde | ~10 µA | minuterie, GPIO RTC seulement (`ext0` : une broche ; `ext1` : plusieurs broches, réveil si **toutes** à 0 ou si une à 1) | perdue, sauf la mémoire RTC (8 Ko) |
| Extinction (GPIO 12 à 0, puis veille profonde : section 3) | 0 pour l'ESP32 (la BM8563 reste alimentée par SYS_BAT) | bouton marche ; alarme de la BM8563 par `PWR_TRIG` (vérifié, essai F1) | perdue |

La consommation du reste de la carte (régulateur, pont diviseur de la batterie,
tirages) s'ajoute et pèse plus que celle de l'ESP32 en veille profonde : voir 6.
C'est la mesure du point 6 des essais.

### Conséquences pour les commandes du CoreInk

- Les trois positions de la molette (GPIO 37, 38, 39) et le bouton marche
  (27) sont des GPIO RTC. Mais les boutons sont actifs à l'état bas, et sur
  l'ESP32 d'origine `ext1` ne sait réveiller « dès qu'une broche passe à 0 »
  que pour une seule broche. En veille profonde, on peut donc surveiller **deux
  commandes** : une par `ext0`, une par `ext1`. Choix : molette haut (`ext0`)
  et bouton sous la molette, celui du rappel (`ext1`, ETA-10). La molette bas
  ne sert à rien en Veille : la globale y est à zéro.
- Le **bouton au-dessus de l'écran (GPIO 5) ne peut pas réveiller de la veille
  profonde.** Le coprocesseur ULP ne peut pas non plus le lire (ce n'est pas un
  GPIO RTC). Il sert au dernier programme (P, EINK.md, INK-72), lu seulement
  hors de la veille profonde (en veille légère, il réveille).
- Vérifié sur la carte le 23 novembre 2026 : en veille légère, le GPIO 5 et la
  molette réveillent (cause 7) ; en veille profonde, la molette haut réveille
  (`ext0`).
- En **veille légère**, toutes les commandes réveillent la carte.

**Pourquoi deux commandes seulement, et lesquelles** ([documentation
d'ESP-IDF v5.5, « Sleep Modes »](https://docs.espressif.com/projects/esp-idf/en/v5.5.6/esp32/api-reference/system/sleep_modes.html),
lue le 6 décembre 2026). Sur l'ESP32 d'origine, `ext1` n'a
que deux modes : `ESP_EXT1_WAKEUP_ALL_LOW` (réveil quand **toutes** les
broches du masque sont à 0) et `ESP_EXT1_WAKEUP_ANY_HIGH` (dès qu'**une**
broche est à 1). Le mode « une broche à 0 » (`ANY_LOW`) n'existe que sur les
ESP32 récents (S2, S3, C6), pas sur le PICO-D4. Les boutons étant au repos à 1,
un masque de plusieurs boutons demanderait de les enfoncer tous ensemble
(`ALL_LOW`), ou réveillerait tout de suite (`ANY_HIGH`). Ce n'est pas une
question d'identification : `esp_sleep_get_ext1_wakeup_status()` dit quelle
broche a réveillé. Le choix des deux commandes est libre parmi les GPIO RTC
(molette haut, appui, bas, bouton marche) ; seul le GPIO 5 est exclu. Pour
surveiller les quatre commandes en veille profonde, la voie est un programme
du coprocesseur ULP, qui scrute les GPIO RTC et réveille le processeur :
possible, non entrepris.

**Premier appui au réveil (décision de Benoît, 6 décembre 2026).** L'étape 7
rejouait l'appui qui avait réveillé la carte (`input_wake_press`, essais L2
et L5) : il réglait déjà (00:05, ou le rappel). Cela masquait la veille
profonde, et bloquait le bouton du dernier programme (P, GPIO 5, qui ne
réveille pas) : en sortie de Veille, on n'était jamais à 00:00. La Veille est
désormais **assumée** à l'écran (croissant de lune, EINK.md, INK-68) et le
premier appui **réveille seulement** : retour à 00:00 / 00:00, puis P et tous
les gestes agissent normalement. Le rejeu est retiré (étape 5, 12 décembre 2026) : au réveil, `main` passe la molette haut ou le bouton R à `controller_wake`, qui les traduit en G+ ou R, et la table de la VEILLE les réduit à un retour à ZÉRO ; le bouton tenu est ensuite ignoré jusqu'à son relâchement (`input_ignore_until_release`).

Stratégie retenue (`power`) :

- dans **tous les états sauf la Veille** (ZÉRO, réglage, démarrage, décompte,
  dépassement) : veille légère entre deux réveils programmés, pour que
  toutes les commandes agissent aussitôt, P (GPIO 5), la molette bas et
  l'appui compris ; seul ZÉRO pourrait dormir plus profondément, mais il ne
  dure que CST-02 (2 min) avant la Veille ;
- en **Veille** (aucun décompte) : veille profonde, réveil par la molette haut
  ou le bouton du rappel, et par la minuterie de l'ESP32 à l'instant de l'arrêt
  (30 min après la dernière action, CST-12 de SPEC.md) pour l'extinction ; l'état tient dans la mémoire RTC ;
- l'**extinction** (après la Veille, EINK.md, INK-71) finit par une veille
  profonde (section 3, « À retenir pour l'extinction ») ; le réveil
  quotidien par la BM8563 depuis l'extinction (complet de 24 h, INK-22) est
  décrit plus bas (« Complet de 24 h ») ; vérifié sur la carte (essais F1
  et S8).

Si la veille légère consomme trop pendant les décomptes, deux pistes : lire le
bouton du rappel uniquement aux réveils programmés (appui long nécessaire), ou
un programme ULP qui surveille la molette pendant la veille profonde.

### Maintien de l'alimentation pendant la veille

Le GPIO 12 doit rester à 1 pendant la veille profonde, sinon la carte s'éteint
(sur batterie). Il faut donc le figer avec `gpio_hold_en()` et
`gpio_deep_sleep_hold_en()`. Au réveil, il faut configurer la broche en sortie
à 1 **avant** de la libérer avec `gpio_hold_dis()` : ses registres sont revenus
à l'état de démarrage, et la libérer d'abord coupe l'alimentation sur
batterie (soirée 2 : au réveil par le bouton sous la molette, la carte
redémarrait à froid ; sur USB, rien ne se voyait).

### Exactitude du temps

En veille profonde, l'ESP32 compte le temps avec son horloge lente interne
(« RTC_SLOW_CLK »), étalonnée au démarrage contre le quartz de 40 MHz. Le
CoreInk n'a pas de quartz 32 kHz sur l'ESP32 (le seul quartz 32,768 kHz est
celui de la BM8563, schéma). Trois sources de temps existent sur la carte :

1. le **quartz de 40 MHz** de l'ESP32 : précis, mais coupé en veille ;
2. l'**horloge lente interne** de l'ESP32, un oscillateur RC qui tourne pendant
   les veilles ; variantes d'ESP-IDF : environ 150 kHz (la plus grossière), ou
   le 8 MHz interne divisé par 256 (« 8MD256 », environ 33 kHz) ;
3. la **BM8563**, avec son propre quartz de 32,768 kHz (voir ci-dessous).

La veille légère utilise la même horloge lente : le quartz de 40 MHz est coupé
pendant la veille. Mesure de la soirée 1 (C8) avec l'ancien réglage : environ
3 s d'avance sur 10 min (0,5 %), départ du chronomètre imprécis. Depuis,
l'horloge lente est le 8 MHz interne divisé par 256
(`CONFIG_RTC_CLK_SRC_INT_8MD256`), plus stable selon Espressif, pour environ
5 µA de plus en veille profonde. **Mesure de la soirée 2 (E12, commit
37b2390) : 10:00,06 pour 10 minutes**, soit 0,06 s d'écart (0,01 %). C'est une
seule mesure, à température ambiante : la dérive en température, et en veille
profonde sur une longue durée, reste à mesurer (essais). La BM8563 n'est pas
lue par le code. Si la dérive dépasse 0,1 % sur de longues cuissons, on recale
sur la BM8563 à chaque réveil (précision à la seconde).

Pour un développeur C++ : l'horloge lente interne joue le rôle d'une
`steady_clock` (une durée écoulée qui repart de zéro à chaque démarrage à
froid), la BM8563 celui d'une `system_clock` (une date réelle qui survit à
l'extinction). La minuterie compte des durées : la première suffit au principe.

### La BM8563 (horloge temps réel)

Page « RTC » du schéma, lue par Benoît le 24/11/2026 (schéma) :

- **U4 BM8563**, quartz **X1 de 32,768 kHz** avec deux condensateurs de 6 pF
  sur OSCI et OSCO, découplage C25 (100 nF) ;
- **VDD (broche 8) sur SYS_BAT** : la puce reste alimentée carte éteinte, tant
  que la batterie ou l'USB est présent, et continue de compter ;
- **SDA sur GPIO 21, SCL sur GPIO 22** (adresse 0x51) ;
- **CLKOUT (broche 7) n'est pas connectée.** Pas de signal périodique (1 Hz,
  32 Hz, 1 kHz, 32 kHz) vers l'ESP32 : l'ancienne piste « CLKOUT comme horloge
  lente » est supprimée, et couper la sortie 32 kHz ne fait rien gagner à la
  carte ;
- **INT (broche 3)**, à collecteur ouvert, rappelée vers SYS_BAT par **R38
  (10 kΩ)**, est reliée **en parallèle** à deux endroits : **GPIO 19** par la
  diode **D12** (rappelé vers MCU_VDD par **R37, 10 kΩ**), et **PWR_TRIG** par
  la diode **D13**. Dans les deux cas l'anode est du côté d'INT : INT à 0 tire
  GPIO 19 et PWR_TRIG vers le bas ; elle ne peut pas les relever. Les diodes
  isolent le domaine 3,3 V de l'ESP32 et le domaine batterie (lecture Claude :
  ce n'est pas un OU câblé entre sources différentes).

**Trois usages possibles** (fonctionnement de la famille PCF8563, dont la
BM8563 est un équivalent : général, **à confirmer dans la fiche du BM8563, non
lue**) :

1. **Lecture par I²C** : le processeur lit l'heure quand il est éveillé. Rien
   ne réveille.
2. **Minuterie à rebours ou alarme programmée par I²C, puis INT sur GPIO 19** :
   la puce décompte seule et tire INT vers le bas à l'échéance. Réveille la
   **veille légère** (tout GPIO le peut), **pas la veille profonde** (GPIO 19
   n'est pas un GPIO RTC). Alarme à la **minute** près ; minuterie sur 8 bits
   (4096 Hz à 1/60 Hz, jusqu'à 255 minutes en mode lent), éventuellement avec
   impulsions répétées. INT reste bas tant que le drapeau n'est pas effacé par
   I²C.
3. **Réveil depuis l'extinction complète** : INT à 0 → D13 → PWR_TRIG bas →
   Q4 conduit → les convertisseurs démarrent (voir 3). **Vérifié sur la
   carte le 2 décembre 2026 (F1)**, voir plus bas. L'extinction elle-même doit
   finir par une veille profonde (section 3, « À retenir pour l'extinction »).

Le mode « CLKOUT + interruption » n'existe pas sur cette carte.

**Réserves pour l'extinction complète** (lecture Claude ; la première est
confirmée par l'essai F2, les autres restent à tester) :

- **effacer le drapeau d'alarme avant d'éteindre** : sinon INT maintient
  PWR_TRIG bas et la carte **ne s'éteint pas** (confirmé, F2) ;
- **seuls le bouton marche (GPIO 27) et l'alarme rallument** : la molette
  (GPIO 37, 38, 39) ne passe pas par PWR_TRIG ;
- **l'état de la minuterie est perdu** (mémoire RTC de l'ESP32 coupée) : il
  faut le garder ailleurs. La BM8563 n'est **pas** une mémoire : dans la
  famille PCF8563, ses 16 registres ne contiennent que l'heure, l'alarme, la
  minuterie et le contrôle, sans octet libre (à confirmer dans la fiche, non
  lue) ; ses registres sont volatils (conservés tant que SYS_BAT est présent).
  Options : la **mémoire flash de l'ESP32** (NVS, non volatile, quelques
  écritures par cuisson, usure sans souci), ou la date de fin placée dans
  l'alarme de la BM8563 (résolution à la minute) ;
- **démarrage à froid** plus long (initialisation de l'écran), à mesurer ;
- le gain d'énergie est important : le pont de batterie est coupé avec Q4, il
  ne reste que la BM8563 et les fuites du chargeur (voir 6).

**Coût de la BM8563** : de l'ordre de 0,25 µA (général), déjà payé puisque la
puce est toujours alimentée. Chaque échange I²C (quelques octets) dure de
0,2 à 1 ms (estimation) : négligeable.

**Options comparées** (24 novembre 2026) : (A) veille profonde, réveil par
l'horloge lente et les broches RTC ; (B) veille légère pendant les décomptes,
réveil par INT sur GPIO 19 (alarme ou minuterie de la BM8563) ; (C)
extinction complète avec alarme de la BM8563 (réserves ci-dessus). Retenu
(6 décembre 2026) : (A) en Veille, puis (C) après CST-12, l'alarme ne
servant qu'au complet de 24 h ; les échéances d'un décompte restent comptées
par l'ESP32 en veille légère, sans la BM8563. Voir « Extinction automatique
en Veille » et « Complet de 24 h » ci-dessous.

### Essais de l'alarme du 2 décembre 2026 (F1, F2, G)

Application `test/board/rtc_alarm` (PR #14), carte sur **batterie**, USB
débranché ; 3,3 V mesuré par Benoît à la broche 6 du bus arrière. L'alarme
compare la **minute seule** (heure, jour et jour de semaine désactivés par le
bit AE de leurs registres) et la carte l'arme à la minute suivante. Journal
daté par la BM8563, gardé en flash (NVS) par l'application d'essai.

| Essai | Faire | Observé |
|---|---|---|
| **F1** | Alarme armée, drapeau effacé, `power_off` | L'écran se fige au moment de l'extinction ; le 3,3 V tombe à 0 ; la carte **se rallume seule** à la minute de l'alarme. Journal : extinction à 06:55:32, démarrage « cause=allumage » à **06:56:00**, soit 28 s plus tard, à la seconde pile de l'alarme : le **démarrage à froid prend moins d'une seconde** avant la première lecture de l'heure. Au démarrage, AF=1 et INT=0 (ctrl2=0x0a). |
| **F2** | Alarme armée, on attend qu'elle sonne **carte allumée** (AF=1), puis `power_off` sans effacer le drapeau | La carte **ne s'éteint pas** : 3,3 V maintenu à 1 min et à 5 min. Il a fallu plusieurs appuis sur Reset pour la relancer. Confirme la déduction du schéma : INT tient PWR_TRIG bas. |
| **G** | Alarme armée, la carte « mesure » pendant 150 s (compteur) | AF=1 s'affiche à 60 s (« l'alarme sonne », sans aucun son : l'application n'a pas de buzzer) ; le compteur **continue sans redémarrer** ; « G FINI SANS REDEMARRAGE », 3,3 V maintenu. Une alarme qui lève son drapeau alors que la carte est **déjà allumée** est inoffensive : rien ne se passe, sauf que INT reste à 0 (consommation de R37 et R38, section 6) tant que le drapeau n'est pas effacé. |

À retenir :

- **Le réveil de la carte éteinte par la BM8563 fonctionne**, avec l'ESP32
  complètement hors tension : la BM8563 reste alimentée par SYS_BAT (batterie).
- **Le drapeau doit être effacé avant `power_off`** et l'effacement vérifié
  (F2).
- **L'alarme levée pendant que la carte tourne ne la redémarre pas** (G) : la
  crainte d'un redémarrage pendant une mesure ne se vérifie pas. Mais on ne
  compte pas dessus : la conception ci-dessous n'arme l'alarme qu'à
  l'extinction.
- **L'horloge de la BM8563 est restée juste** : réglée à 20:00:00 le 30
  novembre vers 20:38 (heure de Bruxelles), elle lisait 06:54 le 2 décembre à
  07:32, soit 34 h 54 min écoulées de part et d'autre, sans écart visible à la
  minute (carte restée sur batterie entre-temps, USB débranché une partie du
  temps). Une seule mesure, à température ambiante.
- **Au premier démarrage après flashage, le drapeau d'alarme était déjà levé**
  (AF=1, INT=0, ctrl2=0x0a) alors qu'aucune alarme n'avait été armée par
  l'utilisateur. **Non expliqué.** Hypothèse à vérifier : des registres
  d'alarme à leur valeur d'origine (zéro, donc actifs) et qui finissent par
  correspondre à l'heure. D'où la règle ci-dessous : au démarrage, on écrit
  explicitement les quatre registres d'alarme (désactivés) et on efface le
  drapeau, au lieu de supposer un état initial.
- **Pas encore testé** : l'essai V (alarme pendant une veille profonde, 3,3 V
  maintenu : seul le coût de INT à 0 serait à mesurer) ; l'alarme avec
  l'interruption d'alarme désactivée (AIE à 0) et le drapeau levé : la carte
  devrait alors s'éteindre, à vérifier (sert de secours si l'effacement du
  drapeau échoue). Tranchés depuis : l'alarme armée dans la minute même qui
  porte son heure se déclenche aussitôt (essai H, 12 décembre 2026) ;
  l'alarme quotidienne et l'USB branché sont couverts par les essais S8.

### Extinction automatique en Veille (décidée le 6 décembre 2026)

Idée de Benoît (24 novembre 2026), affinée le 2 décembre 2026, décidée avec la
machine à états le 6 décembre 2026 (SPEC.md, ETA-29 et CST-12 : 30 min d'inactivité depuis la dernière action ;
EINK.md, section 14). Une minuterie de cuisine sert une fois par jour, voire
une fois tous les deux jours.

- **Logique retenue** : en dehors d'un décompte, 30 min d'inactivité (CST-12, Veille
  comprise ; à revoir à l'usage), puis extinction ; la minuterie reste prête tant qu'on
  cuisine (lancer une cuisson, la finir, préparer la suite) et s'endort quand
  on ne l'utilise plus, jusqu'à la cuisson du lendemain ou du surlendemain.
  À l'extinction, l'écran affiche l'écran d'arrêt (EINK.md, INK-69 : symbole de
  veille près du bouton qui rallume ; l'écran le garde sans
  alimentation) et la carte est coupée
  (GPIO 12 à 0, puis veille profonde : section 3, « À retenir pour
  l'extinction »), au lieu de la veille profonde sans limite d'avant l'étape 7.
- **Gain estimé** (non mesuré, section 6) : veille profonde ~230 µA, soit
  ~5,5 mAh par jour ; éteinte, quelques µA, soit ~0,1 mAh par jour ; pour une
  heure de décompte tous les deux jours, ~65 jours d'autonomie contre
  plusieurs mois (limite : l'auto-décharge de la batterie, état de la batterie
  de 2023 inconnu). Le pont de mesure de la batterie, alimenté derrière Q4,
  fait de la veille profonde un mode « gourmand » : ~170 µA sur ~230 µA.
- **Points de mise en œuvre** : seul le bouton marche rallume (la molette
  non) ; seul le dernier programme est conservé, en NVS (section suivante) ;
  démarrage à froid plus long qu'un réveil de veille profonde ; effacer le
  drapeau d'alarme avant d'éteindre.
- **Le seul rallumage automatique** est le rafraîchissement de l'écran
  toutes les 24 h (INK-22), par l'alarme de la BM8563 : voir « Complet de
  24 h ». Un rafraîchissement en Veille n'a pas de sens, puisqu'elle dure
  moins d'une heure.
- **Décisions d'ergonomie** (6 décembre 2026) : 30 min d'inactivité depuis la dernière action (CST-12, qui englobe CST-02 ; décision du 12 décembre 2026) ;
  plus d'extinction manuelle (INK-71) ; seul le dernier programme survit à
  l'extinction (ERR-09).
- **Mise en œuvre** (étape 7, 12 décembre 2026 ; vérifiée sur la carte,
  essais S7, sur batterie et sur USB) :
  - la Veille est un état de la machine, avec sa propre fin de délai
    (CST-12, `limit_ms`) ; `ktimer_next_wakeup` le rend à `main`, qui le passe
    à `power_sleep` : la veille profonde est réveillée par la minuterie de
    l'ESP32 à cet instant, au lieu de dormir sans limite. L'instant est
    CST-12 après la dernière action, ou après l'échéance de la globale
    après un dépassement : CST-12 englobe le délai qui précède la Veille
    (CST-02, CST-10), qui n'est que retranché à sa durée ;
  - au réveil par la minuterie, `main` ne redessine pas (écran figé) tant que
    la machine reste en Veille ; sinon la machine passe à ARRÊT, `main`
    dessine l'écran d'arrêt (complet : premier affichage après un réveil),
    arrête le contrôleur d'écran puis appelle `power_off` ;
  - la cause du démarrage est décidée avant la machine, dans le composant
    sans matériel `boot_cause` : mise sous tension (ZÉRO), bouton (VEILLE ou
    ARRÊT : la machine reprend son état en mémoire RTC), minuterie. Sur
    batterie, l'extinction coupe l'ESP32 : la mémoire RTC est perdue, le
    bouton marche est un démarrage à froid, donc ZÉRO ; sur USB, la carte
    dort avec la mémoire RTC, et le bouton marche (ext1) la réveille en
    ARRÊT : R ramène à ZÉRO sans régler (la machine ne tient que cette
    ligne). Dans les deux cas, l'appui d'allumage est ignoré jusqu'à son
    relâchement (`input_ignore_until_release`) ;
  - le rafraîchissement de 24 h ne passe pas par la machine : un réveil par
    l'alarme de la BM8563 est un démarrage à froid, reconnu par `boot_cause`
    avant la machine (« Complet de 24 h » ci-dessous).

### Mémorisation du dernier programme (DEM-07)

- Le dernier programme (globale et rappel au départ du décompte) doit survivre
  à l'extinction et aux coupures (ERR-09). La mémoire RTC de l'ESP32 ne
  survit qu'à la veille profonde, pas à l'extinction (l'ESP32 n'est plus
  alimenté) ; la BM8563 n'a pas de mémoire libre pour l'utilisateur. Reste la
  **flash (NVS)**.
- Une écriture au premier départ de chaque décompte (pas à chaque reprise),
  et seulement si le programme a changé : l'usure est négligeable (quelques
  écritures par jour, NVS répartit les écritures sur ses pages).
- Lecture au démarrage à froid (`controller_load_program`). Au réveil de la
  veille profonde, il n'y a rien à relire : le programme fait partie de
  l'état de la machine (`ktimer_t`), gardé en mémoire RTC.
- Écrit par `components/program_store` (espace NVS propre) derrière
  l'interface `program_store_t` de `controller`, simulée dans les tests sur
  l'hôte. Vérifié sur la carte : il survit au Reset et à l'extinction
  complète (essais S6 et S7-3).

### Complet de 24 h (INK-22, INK-23)

Réalisé à l'étape 8 (12 décembre 2026), vérifié sur la carte (essais H et S8,
`verifications-carte.md`). Préparé le 2 décembre 2026 (essais F1, F2 et G
ci-dessus), puis reporté par Benoît jusqu'à la logique d'extinction (section
précédente), dont il dépend : sans extinction, la Veille durait indéfiniment
en veille profonde, où la BM8563 ne réveille pas l'ESP32.

**En bref.** Quand la carte s'éteint, elle arme une alarme quotidienne de la
BM8563. Le lendemain, l'alarme rallume la carte seule ; elle rafraîchit
l'écran d'arrêt en complet, sans son ni LED ni décompte, le note au journal,
réarme l'alarme et se rééteint. Le drapeau d'alarme est toujours effacé avant
l'extinction (sinon la carte reste alimentée, F2) et à chaque démarrage
(aucune alarme n'est armée pendant la Veille, un décompte ou une alerte).
**Périmètre** : la carte éteinte sur batterie ; pas la Veille (moins d'une
heure avant l'extinction, un rafraîchissement n'y a pas de sens), pas l'USB
(la carte y reste alimentée et rien ne la réveille).

**Pourquoi un seul mécanisme** (décision de Benoît, 2 décembre 2026). La
première proposition choisissait entre la minuterie de l'ESP32 (Veille) et
l'alarme de la BM8563 (arrêt) selon l'état de la carte. Écartée : un
rafraîchissement toutes les 24 h est rare, on ne teste pas deux chemins de
façon exhaustive, et en cas de problème à l'usage on ne saurait pas quel
chemin a été pris. La Veille durant moins d'une heure, **seule la carte
éteinte** est concernée, et pour elle **seule la BM8563 peut réveiller** :
l'ESP32 est hors tension, sa minuterie avec lui.

**Aucun son, aucune LED** (règle de Benoît, 2 décembre 2026) : la minuterie
**ne sonne jamais** à cause de la BM8563 ; un allumage silencieux de nuit pour
un rafraîchissement n'est pas un problème. Le réveil de 24 h ne démarre aucun
décompte et ne touche à aucun état (seul le dernier programme est conservé,
ERR-09). Les échéances d'une cuisson (fin, rappel) restent comptées par
l'ESP32 et ne passent jamais par la BM8563.

**Composants.** `rtc_alarm` (registres de la BM8563, bus I²C injecté, sans
matériel, testé avec une BM8563 simulée ; `coreink/rtc_bus_i2c.c` parle au
bus), `refresh_log` (journal et motif, sans matériel ;
`coreink/refresh_store_nvs.c` les garde en NVS ; `refresh_sequence.c`
enchaîne les séquences ci-dessous), `boot_cause` (cause `BOOT_RTC_REFRESH`),
`main` (appels, dessin et complet de l'écran d'arrêt dans `silent_refresh`).

**Registres de la BM8563** (adresse 0x51, I²C sur GPIO 21 et 22 ; famille
PCF8563, confirmé par F1, F2 et G) :

| Registre | Adresse | Contenu |
|---|---|---|
| Contrôle 2 | 0x01 | bit 3 AF (drapeau d'alarme, à effacer par écriture), bit 1 AIE (INT sur alarme) |
| Secondes | 0x02 | bit 7 VL (heure non fiable) |
| Alarme minute, heure, jour, jour de semaine | 0x09 à 0x0C | BCD ; le bit 7 AE à 1 désactive la comparaison de ce champ |

**Heure de l'alarme : 24 h moins une minute.** L'alarme compare la minute et
l'heure (AE à 0), jour et jour de semaine désactivés (AE à 1) : elle revient
chaque jour. Elle est armée sur **la minute qui précède** celle de
l'extinction, jamais sur la minute même : l'essai H (12 décembre 2026) a
montré qu'une alarme armée sur la minute en cours se déclenche aussitôt
(armée à 23:31:06, AF levé à 23:31:07, même résultat en fin de minute). Le
complet a donc lieu entre 23 h 58 et 23 h 59 après l'extinction. La date et
l'exactitude de l'horloge ne comptent pas : seule l'heure relative de la
BM8563 sert. Pour l'essai, `CST_REFRESH_PERIOD_MIN` se réduit à la
compilation (`-DCST_REFRESH_PERIOD_MIN=3`, ou `-DRETIMER_FAST_TIMINGS`) :
l'alarme tombe alors à `minute + 3`, sur la minute entière (2 à 3 min plus
tard).

**Séquences.**

- **À chaque démarrage, avant tout** (`app_main`) : lire contrôle 2, VL et
  l'heure (`rtc_alarm_read`) ; seul AF distingue un réveil par l'alarme d'un
  allumage (la cause du reset est « allumage » dans les deux cas, F1).
- **Cause du démarrage** (`boot_decide`) : réveil par l'alarme si AF est
  levé, le motif « éteinte pour rafraîchissement » présent en NVS, le bouton
  marche relâché, et s'il s'agit d'un **démarrage à froid** (une sortie de
  veille profonde, donc sur USB, n'en est jamais un). Le bouton marche tenu a
  la priorité : démarrage normal.
- **Démarrage normal** (`refresh_on_normal_boot`) : désarmer (`rtc_alarm_disarm` : les quatre champs
  d'alarme à AE, AIE à 0, AF effacé, puis relecture d'AF et du GPIO 19, trois
  essais), effacer le motif, écrire le journal complet sur la console. Un AF
  levé qui n'a pas servi est noté : « alarme sans motif » (reste d'un
  essai, premier démarrage après un flashage), « alarme manquée » avec motif
  (carte sur USB à l'échéance, ou bouton marche tenu). Écrire les registres
  d'alarme à chaque démarrage, au lieu de supposer leur état, règle aussi
  le drapeau levé constaté au premier démarrage après un flashage (F1).
- **Extinction** (`refresh_on_power_off`, juste avant `power_off`) : si la batterie
  dépasse `CST_BATTERY_10_MV` (3 750 mV, EINK.md, section 11), armer
  (`rtc_alarm_arm` : champs d'alarme, AIE à 1 et AF à 0, puis relecture des
  champs, d'AF et du GPIO 19, trois essais), écrire le motif et une entrée
  « armée ». Si l'armement échoue, désarmer, noter l'anomalie et s'éteindre
  quand même, sans rafraîchissement de 24 h. **Jamais d'extinction avec le
  drapeau levé et AIE à 1** (F2). Sous le seuil : pas d'alarme, entrée
  « batterie faible », pour ne pas vider la batterie par des
  rafraîchissements.
- **Réveil par l'alarme** (`silent_refresh`, appelé tôt dans `app_main`) :
  n'initialise ni le buzzer, ni la LED, ni la saisie, ni la machine à états.
  Il lit la batterie ; au-dessus du seuil, il dessine l'écran d'arrêt et
  l'affiche en **complet**, puis met l'écran en veille ; `refresh_after_wake`
  note « complet fait » (ou « batterie faible ») et réarme comme à
  l'extinction ; puis `power_off`. Une erreur de l'écran n'empêche pas la réextinction : un
  rafraîchissement raté ne doit pas laisser la carte allumée.
- **Heure invalide** (VL levé : batterie retirée ou vidée) : `rtc_alarm_arm`
  règle une heure arbitraire avant d'armer, puisque seule compte l'heure
  relative, et l'entrée de journal porte « heure réglée ». La variante
  prudente (ne pas armer et laisser l'écran vieillir) n'est pas retenue
  (Benoît, 12 décembre 2026). Si VL reste levé malgré le réglage, l'alarme
  n'est pas armée (armement impossible, noté).
- **Durée du réveil** : au journal de l'essai F1 (160 MHz), l'écran est
  initialisé environ 0,45 s après le début de `app_main` et le complet se
  termine vers 1,4 s : environ 2 s au total, bootloader compris. Coût estimé
  (~2 s à ~40 mA) : de l'ordre de 0,03 mAh par jour, non mesuré (F5).

**Journal des rafraîchissements** (INK-23, demande de Benoît du 30 novembre
2026) :

- **un seul blob NVS** (espace `refresh`, clé `log`) : tampon circulaire de 50
  entrées de 16 octets, la plus ancienne écrasée, et le compteur d'entrées
  écrites ; le motif d'extinction est la clé `motive`. Un blob plutôt que
  50 clés : une seule écriture par entrée ;
- une entrée : numéro de séquence, date et heure de la BM8563 (année à
  secondes), nature (armée, complet fait, batterie faible au réveil, armement
  impossible, extinction sans alarme pour batterie faible, alarme égarée,
  alarme manquée), tension de la batterie en mV, drapeaux (AF levé, heure
  réglée) ;
- **on journalise** les armements, les réveils par l'alarme et les
  anomalies ; **pas** les complets des alertes ni les allumages ordinaires,
  trop fréquents. Deux à trois entrées par jour : 50 entrées couvrent environ
  trois semaines ;
- **usure** : NVS répartit l'usure des secteurs ; la documentation Espressif
  cite une endurance typique de 100 000 cycles d'effacement par secteur, et
  l'exemple de sa FAQ (4 octets par minute pendant 10 ans) reste dans cette
  limite : quelques écritures par jour ne posent pas de problème ;
- **lecture** : à chaque démarrage normal, le journal complet est écrit sur la
  console série ; l'ouverture du port par le Mac redémarre la carte, il
  suffit donc d'ouvrir `idf.py monitor`. Pas de commande console ;
- **limite** : les dates ne sont pas réelles tant que la BM8563 n'est pas
  mise à l'heure (aucun réglage n'est prévu) ; seuls les écarts entre
  entrées comptent.

**Tests.** Sur l'hôte : la BM8563 simulée reproduit F1 (INT à 0 et AF levé à
l'échéance), F2 (drapeau levé et AIE à 1 : la carte reste alimentée) et G ;
les tests couvrent la cause du démarrage, l'heure de l'alarme, l'armement et
le désarmement avec relecture (échecs d'écriture, drapeau qui ne s'efface
pas), l'heure invalide, le seuil de batterie, le tampon circulaire et les
trois séquences (`test_refresh_sequence.c` : extinction, démarrage normal,
deux réveils de suite par l'alarme). Le délai de 24 h lui-même ne se
teste pas tel quel (PLAN.md) : sur la carte, période réduite à 3 min (essais
S8). Les 24 h réelles sont observées par le journal après quelques jours
d'usage en cuisine (décision de Benoît, 12 décembre 2026). Seuls le dessin
et l'envoi de l'écran d'arrêt dans `silent_refresh` restent dans `main`,
vérifiés par les essais S8.

**Pourquoi effacer le drapeau à chaque démarrage** (rappel du 5 décembre
2026). Tant que AF est levé, INT reste à 0 : (1) la carte ne peut pas se
couper, INT tenant PWR_TRIG (essai F2), c'est la raison principale ; (2) R37
et R38 tirent plusieurs centaines de µA (section 6) ; (3) un réveil suivant
par le bouton serait pris pour un réveil par l'alarme. On lit donc AF pour
connaître la cause du démarrage, puis on l'efface, quelle que soit la cause.

**Sur USB.** `power_off` ne coupe rien (section 3) et le GPIO 19 n'est pas un
GPIO RTC : l'alarme ne réveille pas l'ESP32 en veille profonde. La séquence
est **la même** (on arme quand même, pour n'avoir qu'un chemin) mais **rien
ne se rafraîchit** ; le drapeau levé reste tel quel jusqu'à l'appui suivant,
qui le note (« alarme manquée ») et l'efface (essai S8-6). Cas limites :

- *Débrancher l'USB pendant l'extinction* : l'écran d'arrêt reste, la carte
  se coupe (essai S7-7). Le redémarrage observé au rebranchement sur le Mac
  vient de l'ouverture du port série (RTS) ; sur un chargeur, la carte ne
  redémarre pas.
- *Rebrancher l'USB alors que AF est levé* (carte éteinte, motif présent) :
  démarrage à froid, donc rafraîchissement silencieux, puis réextinction ;
  le bouton marche rallume la carte. Non essayé.
- *Alarme pendant l'extinction sur USB, puis débranchement sans appui* : AF
  reste levé, la carte ne pourrait pas se couper (F2) et consommerait.
  Piste : réveiller aussi cette veille profonde par la minuterie de l'ESP32,
  une fois par 24 h, pour lire AF, l'effacer, réarmer et se rendormir. Non
  réalisée.

**Reste à observer.** Alarme avec AIE à 0 et drapeau levé (la carte devrait
s'éteindre : secours si l'effacement échoue) ; consommation du réveil
quotidien (F5) ; 24 h réelles (journal, après l'usage en cuisine).

## 5. Buzzer

Buzzer passif sur GPIO 2, derrière un transistor : on le commande par une
fréquence (périphérique LEDC de l'ESP32). M5Stack utilise 1 kHz par défaut ;
un buzzer de ce type est en général plus fort vers sa fréquence de résonance
(souvent 2 à 4 kHz). La fréquence des bips est donc une constante, à régler à
l'oreille (point 5 des essais).

## 6. Consommation : ce qu'on sait

Calculs d'après le schéma lu le 24/11/2026 (**lecture Claude**, non mesurés sur
la carte) et chiffres typiques de fiches (**général**). Seule une mesure du
courant sur batterie, mode par mode, tranchera (CLAUDE.md, point 6 des essais).

| Poste | Courant ou puissance | Quand | Certitude |
|---|---|---|---|
| ESP32, veille profonde | ~10 µA, plus ~5 µA avec l'horloge 8MD256 | en Veille | fiche Espressif ; mesure à faire |
| ESP32, veille légère | ~0,8 mA | hors Veille (décompte, réglage, dépassement) | fiche Espressif ; mesure à faire |
| ESP32, CPU actif à 160 MHz | 27 à 44 mA (20 à 31 mA à 80 MHz), radio coupée, deux cœurs | à chaque réveil, attentes d'écran | fiche Espressif v5.3, tableau 4-2 ; non mesuré |
| **Pont de mesure de la batterie** (R41 + R42 = 25,1 kΩ) | **~170 µA à 4,2 V**, ~150 µA à 3,7 V, ~130 µA à 3,3 V | **carte allumée seulement** (derrière Q4), veille profonde comprise ; rien carte éteinte | schéma (Benoît) + calcul |
| R32 (100 kΩ) | ~42 µA à 4,2 V | tant que GPIO 12 est à 1 (maintien), donc aussi en veille profonde | schéma + calcul |
| R38 puis R37 (10 kΩ chacune) | jusqu'à ~420 µA (R38, 4,2 V) et ~270 µA (R37, via D12) | **seulement tant qu'INT est à 0**, c'est-à-dire tant que le drapeau d'alarme n'est pas effacé | schéma + calcul |
| BM8563 | ~0,25 µA | en permanence | général |
| Écran GDEW0154M09 | 6,6 mW pendant un rafraîchissement (0,3 s), 0,0165 mW en veille | à chaque mise à jour | page du revendeur ; périmètre de la valeur non précisé |
| Contrôleur JD79653A, pompes de charge éteintes (POF) ou sommeil profond | ~1,5 µA au plus (logique 0 à 1 µA, entrées-sorties 0,4 à 1 µA, haute tension 0 à 0,2 µA) | entre deux mises à jour (POF) ; en Veille (sommeil profond) | fiche Fitipower rév. 0.01, § 10.2 et 10.3 ; valeurs « à confirmer » par le fabricant |
| Contrôleur JD79653A, pompes de charge allumées | logique 0,5 mA typique (2 mA max) ; haute tension 0,7 à 0,9 mA par alimentation, en charge | pendant une mise à jour | même fiche ; courant à vide des pompes non publié |
| SY8089 (3,3 V) | ~50 µA de repos | carte allumée | fiche (page Silergy) ; non mesuré |
| Convertisseur 5 V, chargeur, buzzer | courant de repos inconnu | | à mesurer |

Ce que l'on en tire :

- **Le coût de la mesure de la batterie, c'est le pont diviseur, pas la
  lecture.** Lire l'ADC est négligeable ; mais le pont de 25,1 kΩ consomme
  ~170 µA, soit **plus de quinze fois** l'ESP32 en veille profonde. Il est
  alimenté par la sortie de Q4 (lu par Benoît le 24/11/2026) : il ne coûte
  donc que **carte allumée**, y compris pendant toute la veille profonde, et
  rien carte éteinte. Pas d'interrupteur dédié pour le couper par logiciel
  carte allumée. Les valeurs basses (20 kΩ et 5,1 kΩ, avec C30 de 1 µF) sont
  typiques d'un choix pour l'ADC de l'ESP32, qui supporte mal une source à
  haute impédance (général, supposition de conception).
- **Plancher en veille profonde (hors convertisseurs)** : 10 + 5 + 170 + 42 ≈
  230 µA. À 390 mAh, cela donne de l'ordre de 70 jours de veille profonde en
  théorie, avant courant de repos des convertisseurs et auto-décharge.
- **Plancher en extinction complète** : seulement la BM8563 (~0,25 µA) et les
  fuites carte éteinte (chargeur TP4057 notamment, non chiffrées), soit de
  l'ordre de quelques µA, **à mesurer**. Le gain par rapport à la veille
  profonde est donc d'environ **deux ordres de grandeur** (~230 µA contre
  quelques µA), ce qui rend l'extinction complète intéressante pour les
  réveils rares (toutes les dix minutes ou plus), mais pas pour les réveils
  chaque minute, dont le coût est celui du démarrage à froid (~0,7 mA de
  moyenne, estimation).
- Pendant un décompte en veille légère, le total est de l'ordre de 1 mA
  (0,8 mA + 0,2 mA), soit une autonomie de l'ordre de 16 jours de décompte
  continu. Le pont pèse environ un cinquième de ce total.
- **L'écran pèse peu.** Un partiel (0,33 s à 6,6 mW) coûte environ 2 mJ. À un
  par seconde, la moyenne reste de l'ordre de 2 mW, à comparer à ~150 mW pour
  le processeur éveillé à 160 MHz. Le gain d'énergie de l'affichage réduit
  « :-- » est donc modeste (remarque 8 de la soirée 2) ; ce qui coûte, c'est
  de **garder le processeur éveillé** pendant les 330 ms d'attente de l'écran,
  d'où la priorité donnée à la veille légère pendant l'attente (étude du
  14 décembre 2026 ci-dessous).
- **Une alarme non acquittée coûte cher** : tant que le drapeau d'alarme du
  BM8563 n'est pas effacé, INT reste à 0 et les rappels R38 et R37 tirent
  plusieurs centaines de µA. Effacer le drapeau tout de suite après le réveil.
- Pistes d'optimisation : voir « Pistes d'optimisation de la consommation »
  ci-dessous.

### Estimation d'une séance de cuisson (étude du 14 décembre 2026)

Calcul, **non mesuré** (lecture Claude). Scénario : une séance par jour,
programme de 60 min avec rappel de 5 min, chaque rappel acquitté après 5 s,
fin acquittée après 30 s, puis ZÉRO, Veille et extinction (CST-12) ; le
reste du temps éteinte, avec le complet de 24 h.

- **Nombre de mises à jour** : simulé sur l'hôte avec les composants sans
  matériel (`kitchen_timer`, `controller`, `render`, `eink_refresh`) rejouant
  la boucle de `main.c` : 785 réveils, **758 partiels et 26 complets** par
  séance, 11 sonneries de rappel et celle de la fin. Un seul réveil ne
  change pas l'image : le prochain réveil est déjà calculé au plus juste.
  La plupart des partiels viennent du rappel : dizaines toutes les 10 s,
  et précis pendant ses 20 dernières secondes. Un rappel au niveau minute
  au-dessus de 2 min (au lieu de 10 min) donnerait 633 partiels, au-dessus
  de 1 min 537 (simulé) ; c'est un choix d'affichage (CST-08, EINK.md,
  section 11), pas une décision prise.
- **Hypothèses** : 30 mA pendant une mise à jour (ESP32 éveillé à 160 MHz,
  fourchette de la fiche, plus ~2 mA d'écran) ; partiel 325 ms, complet
  648 ms (carte, G2, G4, L4) ; veille légère ~1,06 mA, veille profonde
  ~0,28 mA (tableau ci-dessus) ; 10 ms de calcul par réveil, 60 mA pendant
  une sonnerie (supposés).

| Poste, par séance | mAh | Part |
|---|---|---|
| Attente éveillée pendant les mises à jour de l'écran (263 s à 30 mA) | 2,19 | ~60 % |
| Plancher de la veille légère pendant 1 h | 1,06 | ~30 % |
| Après la séance (ZÉRO, Veille, extinction) | 0,19 | ~5 % |
| Sonneries | 0,13 | ~4 % |
| Calcul aux réveils | 0,07 | ~2 % |
| **Séance** | **~3,6** (3,1 à 5,2) | |

Par jour, avec ~0,14 mAh carte éteinte (quelques µA et le complet de
24 h) et ~0,3 mAh d'auto-décharge de la batterie (de l'ordre de 2 à 3 % par
mois, général) : **~4 mAh**, soit **~80 jours** pour 300 à 350 mAh utiles
(décharge du 30/11, `mesures.md` ; batterie de 2023 d'état inconnu). Avec la
veille légère pendant les mises à jour, une mise à jour ne coûte plus que
l'écran et le plancher (~3 mA) : ~1,7 mAh par séance, ~2 mAh par jour,
~150 jours ; au-delà, l'auto-décharge et l'âge de la batterie dominent.

Constats du code lors de l'étude :

- `wait_ready()` (`eink_display.c`) boucle sur BUSY avec `vTaskDelay(2 ms)` :
  sans gestion d'énergie (`CONFIG_PM_ENABLE=n`), le cœur s'arrête entre deux
  tics, mais la PLL et les périphériques restent alimentés : on reste dans
  la plage « modem-sleep » de la fiche (27 à 44 mA à 160 MHz), pas en veille
  légère (0,8 mA).
- Le contrôleur de l'écran est allumé (`CMD_POWER_ON` dans la séquence
  d'initialisation) et n'est éteint que par `eink_sleep()`, avant la veille
  profonde ou l'extinction : pendant tout le décompte, ses pompes de charge
  restent probablement en marche. Courant de repos inconnu. (Corrigé par la
  piste 2, réalisée ci-dessous.)
- Le journal série (~5 ms par ligne à 115 200 bauds, attendu avant chaque
  veille légère) pèse ~2 %. **À vérifier** : sur batterie, la broche TX
  (GPIO 1) au repos à 1 pourrait alimenter la puce USB non alimentée, par le
  chemin soupçonné en N1 (section 3), et fuir en permanence.

### Pistes d'optimisation de la consommation

Demande de Benoît (24 novembre 2026), reprise par l'étude du 14 décembre
2026 ci-dessus, **non mesurée**. Décisions de Benoît du 19 décembre 2026 :
les pistes 1 à 3 et 6 sont réalisées sans campagne de mesure (PLAN.md,
section 1) ; la 4 n'est pas entreprise.

1. **Veille légère de l'ESP32 pendant que l'écran se met à jour** :
   **retenue**, ~-55 % d'une séance. Remplacer la boucle de `wait_ready()`
   par un réveil sur BUSY à 1 (ou par un bouton, pour que la saisie reste
   lue pendant la mise à jour) et `esp_light_sleep_start()`, par
   `power` (décision ci-dessous). La durée de la mise à jour est
   fixée par la forme d'onde de l'écran, pas par le processeur : elle ne
   change pas.
2. **Endormir le contrôleur de l'écran** après chaque mise à jour pendant le
   décompte : **retenue**. Deux niveaux : extinction des pompes de charge
   (`CMD_POWER_OFF`, registres conservés, rallumage par `CMD_POWER_ON`) ou
   sommeil profond (`CMD_DEEP_SLEEP`, qui demande une réinitialisation et
   toute la séquence d'initialisation, dont une attente de 160 ms). Gain
   inconnu (courant de repos du contrôleur allumé non publié) ; coût : le
   délai de rallumage, ajouté à chaque mise à jour.
3. **Journal série désactivable** : **retenue**. Les écritures passent déjà
   presque toutes par le journal d'ESP-IDF (`ESP_LOGx`) ; un seul réglage
   de configuration (`CONFIG_LOG_DEFAULT_LEVEL`, et celui du chargeur
   d'amorçage) coupe tout, sans modifier le code. Les messages de la ROM au
   démarrage à froid restent (sur l'ESP32 d'origine, seul l'état du GPIO 15
   au démarrage les fait taire, et c'est la broche DC de l'écran).
4. **Fréquence du CPU à 80 MHz** : **non entreprise** (section 7).
5. ~~Couper la sortie 32 kHz de la BM8563 par I²C au démarrage~~ : abandonné le
   24 novembre 2026, la broche CLKOUT n'est pas connectée (schéma lu par
   Benoît) : rien à gagner côté carte.
6. **Aligner le rappel sur la seconde de la globale** (remarque de Benoît du 29
   novembre 2026) : après un acquittement, le rappel repart de l'instant de
   l'appui (ECH-05), décalé de quelques centaines de millisecondes sur la
   grille des secondes de la globale. Les deux minuteries changent alors
   d'affichage à des instants différents : jusqu'à deux mises à jour
   de l'écran (et deux réveils) par seconde au lieu d'une, seulement quand
   les deux sont précises. **Retenue** le 19 décembre 2026 (demande de
   Benoît : au plus une mise à jour par seconde, garantie par un test ;
   INK-74 remplace INK-17) :
   avec des acquittements à des instants quelconques, la simulation d'une
   séance donne ~10 % de partiels en plus et 42 mises à jour à moins d'une
   seconde de la précédente.

Écartées par l'étude du 14 décembre 2026 : réduire le nombre de partiels en
changeant les niveaux d'affichage (un changement de besoin, ~-6 % aujourd'hui
et négligeable après la piste 1) ; la gestion d'énergie automatique
d'ESP-IDF (contraire à la décision ci-dessous) ; le coprocesseur ULP et le
pont de mesure de la batterie (non commutable par logiciel ; la Veille, seule
concernée, pèse peu).

**Niveau d'affichage du rappel (Benoît, 19 décembre 2026)** : on garde le
niveau « dizaine » du rappel jusqu'à 10 min (CST-08 inchangé). C'est le seuil
où « ce n'est plus très long » pour une cuisson courte ; après la veille légère
de la piste 1, le gain d'un niveau plus grossier est faible.

**Réalisation de la piste 1** (étape 1 du plan, 19 décembre 2026, corrigée
le même jour) : l'attente de BUSY (`eink_wait.c`, testée sur l'hôte) dort en
veille légère par `power_light_sleep(broche, niveau, délai)` (réveil par la
broche, le délai ou une commande), et reboucle jusqu'à BUSY relâché. Elle ne
dort pas, et cède la main à la tâche de saisie (lecture toutes les 5 ms),
tant qu'une commande est enfoncée **ou que l'anti-rebond n'a pas tranché**
(`stay_awake`, branché par `main` sur `power_buttons_pressed` et
`input_busy`) ; ensuite, une commande réveille au prochain appui. Le pilote
reçoit ces deux fonctions dans `eink_config_t` (`eink_wait.h`) ; sans elles,
il scrute BUSY. Si BUSY est déjà relâché, on ne dort pas.

Correctif du 19 décembre 2026 (essai C2) : la première version ne regardait
que les broches des boutons. Une commande relâchée, elle se rendormait alors
que l'anti-rebond, qui mesure le temps écoulé entre deux lectures, n'avait
pas tranché ; la saisie ne lisait plus les boutons qu'aux réveils, et deux
rebonds réveillant la carte à plus de 20 ms (CST_DEBOUNCE_MS) d'écart
pouvaient compter un second appui. La boucle principale, elle, attendait
déjà la fin de l'anti-rebond (`input_busy`) avant la veille légère.

**Pompes de charge** : pour déplacer les pigments, l'écran e-ink demande des
tensions bien plus hautes que les 3,3 V de la carte (±15 V sur les colonnes,
+15 à +20 V et −15 à −20 V sur les lignes, fiche du JD79653A, § 10.3). Le
contrôleur les fabrique lui-même avec des pompes de charge, petits
convertisseurs à condensateurs commutés (voir
<https://fr.wikipedia.org/wiki/Pompe_de_charge>). `POWER_ON` les démarre,
`POWER_OFF` les arrête ; elles ne servent que pendant une mise à jour.

**Réalisation de la piste 2** (INK-77 ; étape 2 du plan, 19 décembre 2026) : au calme,
le contrôleur dort pompes de charge éteintes (`EINK_CMD_POWER_OFF`, précédé de
la polarité « sans ancienne image » 0xF7, comme `setPowerSave` de M5GFX) ;
une mise à jour le rallume (polarité 0xD7 de B3, puis `EINK_CMD_POWER_ON`,
attendu sur BUSY par l'attente de la piste 1) et le laisse allumé. `main`
l'éteint `CST_DISPLAY_REST_DELAY_MS` (10 s) après la dernière action de
l'utilisateur, ou dès la mise à jour faite s'il n'y en a pas eu
(`controller_display_rest`, testé sur l'hôte) : pendant un réglage, la
molette garde la réactivité de l'étape 1 ; pendant un décompte au calme,
chaque mise à jour automatique paie le rallumage, que personne n'attend.
L'extinction n'est pas attendue : le contrôleur la mène seul, et la commande
suivante attend BUSY. Un complet garde les pompes allumées pour ses deux
passes. Le sommeil profond reste réservé à la veille profonde de l'ESP32 et
à l'extinction ; au démarrage, le contrôleur n'est réinitialisé qu'à la
première mise à jour, de sorte qu'un réveil de la Veille sans rien à
redessiner le laisse dormir. Les séquences sont dans `eink_controller.c`,
sans matériel, testées sur l'hôte contre un JD79653A simulé d'après sa fiche
(commande refusée pendant BUSY ou en sommeil profond, registres effacés par
la réinitialisation, mise à jour refusée pompes éteintes ou avec la mauvaise
polarité).

**Délais de rallumage mesurés** (essai C2-1 et C2-2 du 19 décembre 2026,
journal « dont rallumage … ms ») : **130 à 180 ms** depuis les pompes
éteintes (partiels de 455 à 503 ms au lieu de 322 à 325 ms), **317 ms**
depuis le sommeil profond (complet d'allumage de 965 ms). Le plan comptait
« quelques dizaines de ms » pour le premier : c'est le temps que met le
contrôleur à remonter ses hautes tensions. Éteindre les pompes après chaque
mise à jour, comme dans la première version de l'étape, retardait donc
chaque cran de molette de 40 à 55 % : d'où le repos au calme seulement.

Variantes écartées (Benoît, 19 décembre 2026) : allumer ou éteindre les
pompes selon l'état de la machine (réglage, démarrage, précis : allumées ;
ailleurs : éteintes) gagnerait moins de 2 % des rallumages, laisserait des
trous (ZÉRO dure 2 min ; un réglage juste après un acquittement paierait le
rallumage) et mettrait un détail de l'écran dans la machine de
`kitchen_timer`, qui ne connaît pas le matériel. **Hypothèse non évaluée** : ne
pas éteindre les pompes quand la mise à jour suivante tombe dans moins de
~1,5 s (le prochain réveil est déjà connu de `controller_display_rest`)
éviterait ~40 % des rallumages d'une séance, mais les laisserait allumées à
vide ~6 min par heure. Ni l'énergie d'un rallumage ni le courant à vide des
pompes ne sont publiés : le bilan peut être neutre, positif ou négatif.
Faute de données, et de temps et de matériel pour les mesurer, elle n'a pas
été faite ; aucun gain de réactivité n'est à en attendre (mises à jour
automatiques, que personne n'attend).

Pourquoi pas le sommeil profond entre deux mises à jour : d'après la fiche du
JD79653A, pompes éteintes et sommeil profond sont tous deux au plus ~1,5 µA
(tableau ci-dessus), soit moins de 0,2 % du plancher de la veille légère
(~1 mA) ; le sommeil profond ne gagnerait donc presque rien, et coûterait à
chaque mise à jour la réinitialisation et toute la séquence d'initialisation
(317 ms mesurés), plus que le rallumage des pompes.

**Décision d'implémentation (Benoît, 24 novembre 2026), obligatoire** : toute
mise en veille passe par `power`, qui reste le seul module à appeler les
fonctions de veille d'ESP-IDF. `power` offre un service unique
`power_wait_until(broche, niveau, délai max)` qui met en veille légère jusqu'au
changement de la broche ou au délai. Le pilote d'écran ne connaît pas `power` :
il reçoit une fonction d'attente à l'initialisation (`eink_config_t`), qu'il
appelle à la place de sa boucle `vTaskDelay`. `main` fait le branchement. Même
mécanisme pour les notes du buzzer (`signals`).

Déjà en place : WiFi et Bluetooth jamais démarrés, veille légère entre deux
changements d'affichage avec réveil par les boutons, veille profonde en Veille,
extinction complète après CST-12, écran jamais redessiné à l'identique, LED
d'alerte désactivée (EINK.md, INK-40). Les chiffres du pont de batterie, de R32
et des planchers de veille sont dans le tableau ci-dessus ; le courant de repos
des convertisseurs et les fuites du chargeur sont inconnus.

## 7. Processeur et fréquence

- L'ESP32-PICO-D4 est un ESP32 d'origine : cœurs **Xtensa LX6**, deux cœurs
  (général). Ni ARM ni RISC-V. Les ESP32-C3, C6 et H2 sont en RISC-V ; les S2
  et S3 en Xtensa LX7. ESP-IDF et son API C sont communs aux familles : la
  logique métier reste portable.
- Fréquence du CPU : 80, 160 ou 240 MHz (aussi 40, 20 ou 10 MHz avec le quartz
  de 40 MHz). Elle se fixe au démarrage (`CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ`)
  ou peut changer en cours d'exécution : à la main par `esp_pm_configure()`, ou
  automatiquement par la gestion d'énergie d'ESP-IDF (PM), qui monte la
  fréquence quand une tâche en a besoin et entre en veille légère pendant les
  attentes (général, documentation ESP-IDF). État actuel (audit du 24/11) :
  160 MHz fixe, PM désactivée.
- **80 MHz : question posée, non entreprise** (étude du 14 décembre 2026,
  décision de Benoît du 19 décembre 2026). La fiche (v5.3, tableau 4-2)
  donne, radio coupée, 27 à 44 mA à 160 MHz et 20 à 31 mA à 80 MHz, contre
  0,8 mA en veille légère : dormir fait gagner ~26 mA, ralentir ~7 mA.
  Aujourd'hui, le processeur est éveillé ~4 min par séance (attentes de
  l'écran) et 80 MHz gagnerait ~14 % d'une séance ; avec la veille légère
  pendant ces attentes (section 6, piste 1), il ne reste que ~15 s
  d'éveil par séance (calcul, sonneries), et le gain tombe sous 1 %. Aucune
  mesure publiée et fiable ne compare les deux sur un ESP32 d'origine ; le
  raisonnement se déduit des chiffres de la fiche. Côté réactivité, rien à
  craindre non plus : la durée d'une mise à jour vient de la forme d'onde de
  l'écran, le dessin prend quelques millisecondes, et le bus APB, donc le
  SPI, reste à 80 MHz quelle que soit la fréquence du processeur (ESP-IDF,
  « Power Management »). On garde 160 MHz.

## 8. Sources

- Page revendeur du GDEW0154M09 (buyepaper.com) et fiche Good Display du
  GDEY0154D67, rév. 1.2 (evelta.com), lues le 24/11/2026 ; schéma du CoreInk,
  pages « RTC » et « PWR_SW & ADC » lues par Benoît le 24/11/2026.

- Documentation M5Stack CoreInk : <https://docs.m5stack.com/en/core/coreink>
  (brochage, changement d'écran du 25 octobre 2024, batterie, conseils de
  rafraîchissement).
- Schéma : <https://m5stack.oss-cn-shenzhen.aliyuncs.com/resource/docs/schematic/Core/coreink/coreink_sch.pdf>
  (le texte donne les composants et les noms de réseaux ; les liaisons ont
  été lues par Benoît sur les dessins le 24/11/2026).
- Bibliothèque Arduino M5Core-Ink, `src/utility/config.h` :
  <https://github.com/m5stack/M5Core-Ink> (brochage, GPIO 12 de maintien).
- M5Unified, `src/utility/Power_Class.inl` :
  <https://github.com/m5stack/M5Unified> (batterie sur GPIO 35, rapport
  25,1 / 5,1 ; interruption de l'horloge sur GPIO 19 ; bouton marche sur 27).
- M5GFX, `src/lgfx/v1/panel/Panel_GDEW0154M09.*` et `Panel_GDEW0154D67.*`, et
  `extras/board_spec/boards/m5stack_coreink.json` :
  <https://github.com/m5stack/M5GFX> (séquences des deux écrans, polarité de
  BUSY, tirages externes des boutons). Licence MIT, code dérivé de LovyanGFX
  (licence FreeBSD).
- Fiche du contrôleur Fitipower JD79653A, rév. 0.01 du 6 mai 2019, lue le
  19/12/2026 : commandes POF (8.2.3), PON (8.2.5), DSLP (8.2.8), séquences
  (9.1), courants (10.2, 10.3) :
  <https://github.com/CursedHardware/epd-driver-ic> (`JD79653A.pdf`).
- ESP-IDF, guide des modes de veille de l'ESP32 :
  <https://docs.espressif.com/projects/esp-idf/en/v5.4.1/esp32/api-reference/system/sleep_modes.html>
  (sources de réveil, limites d'`ext1`).
- Fiche technique de l'ESP32, v5.3, tableau 4-2 « Power Consumption by
  Power Modes » (lue le 14/12/2026) :
  <https://documentation.espressif.com/esp32_datasheet_en.pdf>.
- ESP-IDF, gestion d'énergie et modes de veille (fréquence du bus APB,
  verrous des pilotes, flash en veille légère), lus le 14/12/2026 :
  <https://raw.githubusercontent.com/espressif/esp-idf/master/docs/en/api-reference/system/power_management.rst>
  et
  <https://raw.githubusercontent.com/espressif/esp-idf/master/docs/en/api-reference/system/sleep_modes.rst>.
- SY8089 (Silergy, page produit) : courant de repos de 50 µA. TP4057 (fiche
  recopiée par firefly.app) : moins de 2 µA sur BAT sans USB.
