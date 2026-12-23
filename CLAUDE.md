# CLAUDE.md

Guide de travail pour le dépôt Retimer. À lire avant toute intervention, avec
[SPEC.md](SPEC.md).

## Le projet

Retimer est une minuterie de cuisine physique : une minuterie globale décompte le
temps total, une minuterie rappel facultative sonne à intervalle régulier pendant
le décompte (retourner les légumes, arroser la viande). Le prototype de 2020
(CircuitPython sur Adafruit PyBadge) est archivé sous le tag `v1.1`
(`git checkout v1.1`) ; il n'est plus maintenu. Le plan de réalisation est
dans [docs/PLAN.md](docs/PLAN.md) (ce qui reste à faire), la méthode de test, d'essai
et de versions dans [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

On écrit en français : documentation, messages de commit, commentaires.

## Rôle de SPEC.md

[SPEC.md](SPEC.md) est la référence des besoins. Il décrit le comportement
attendu de la minuterie telle qu'elle est réalisée sur le CoreInk : ses
commandes (molette, boutons) y sont nommées, mais pas l'écran ni la solution
technique. Jusqu'au 12 décembre 2026, il se voulait indépendant du matériel ;
il a été aligné sur le CoreInk quand on a décidé d'y rester, pour ne plus
documenter d'écarts.

- **Partie 1** : ce qui est établi, dont le matériel (CoreInk) et les
  constantes retenues. **Partie 2** : ce qui reste à définir (constantes
  `CST` et comportements `OUV` à valider en essai).
- Chaque exigence porte un **identifiant stable** (`DEM-01`, `ACQ-04`…), jamais
  réutilisé ni renuméroté. On les cite dans les commits, les pull requests, les
  tests et les commentaires du code (« Implémente DEM-01 »). Une exigence
  reformulée sans changer de comportement (par exemple pour nommer la
  commande réelle) garde son identifiant ; une exigence dont le comportement
  change est retirée et remplacée. Un identifiant retiré quitte le document
  et passe au [journal des identifiants retirés](docs/identifiants-retires.md) ;
  `tools/coverage.py` échoue si un numéro du journal est réutilisé ou encore
  cité dans le code, et donne le prochain numéro libre de chaque thème.
- Les `OUV-xx` sont réservés aux questions qu'on ne peut trancher qu'en essai
  d'utilisation. Une question qui se tranche sans essai se pose directement à
  Benoît.
- **On ne modifie pas SPEC.md sans l'accord de Benoît.** La commande
  `/spec` (`.claude/commands/spec.md`) sert à le faire évoluer.
- Ce que SPEC.md ne fixe pas lui-même (affichage, valeurs propres à l'écran)
  est renvoyé vers EINK.md : voir « Où va chaque information » ci-dessous.

## Où va chaque information

Un fait n'est écrit qu'à **un seul** endroit ; les autres fichiers y renvoient.

| Fichier | Contient | Ne contient pas |
|---|---|---|
| [SPEC.md](SPEC.md) | Les besoins **fonctionnels** de la minuterie sur le CoreInk : ce que fait chaque commande (molette, boutons), réglage, démarrage, échéances, acquittements, les six états, erreurs, constantes. | Ce que montre l'écran et comment (niveaux, jauge, rafraîchissements), carte, mécanisme. |
| [docs/EINK.md](docs/EINK.md) | Les besoins de **l'écran e-ink** : disposition, niveaux de précision, jauge, rafraîchissements, alertes, particularités des commandes de la carte (révélation, réveil), et la **machine à états des écrans** (section 14), numérotés `INK-xx`, dont la table des transitions est la seule de la minuterie (elle porte ETA-10 à ETA-32 de SPEC.md) ; les valeurs retenues des constantes que SPEC.md lui renvoie (CST-07, CST-08). Il ne contredit pas SPEC.md et le cite. | La solution technique (composant, registre, GPIO, mécanisme), l'avancement, les essais. |
| [docs/identifiants-retires.md](docs/identifiants-retires.md) | Les identifiants **retirés** de SPEC.md et d'EINK.md : libellé d'origine, date, ce qui les remplace. Il empêche de réutiliser un numéro et permet de retrouver ce que désigne un ancien identifiant (commit, PR, essai daté). | Un besoin vivant. |
| [docs/coreink.md](docs/coreink.md) | Les **capacités de la carte** (brochage, alimentation, horloge, consommation) et les **décisions de solution** : mécanismes, séquences, cas limites, conception future, avec leur degré de certitude et la date des essais. | Un besoin : on y renvoie à son identifiant. |

Autour : `docs/verifications-carte.md` (essais et résultats datés),
`tools/coverage.py` (quels besoins sont implémentés), et [docs/PLAN.md](docs/PLAN.md),
le planning : **que du temporaire**, ce qui est fait et ce qui reste à faire
dans l'itération en cours. Son contenu est effacé quand les étapes sont
réalisées, pour accueillir un nouveau plan : on n'y met donc **aucune
connaissance durable** (elle va dans `coreink.md`, EINK.md ou
`verifications-carte.md`), et on n'y reporte pas les découvertes, qui
reflètent la compréhension au moment de la planification.

Un besoin (SPEC.md, EINK.md) ne change pas quand on l'implémente : ni
« nouveau », ni « à étudier », ni « vérifié », ni date, ni mécanisme, ni
périmètre technique (USB, Veille), ni avancement. **Test** : si on change de
solution sans changer de besoin, le texte reste-t-il vrai ? Sinon, c'est de la
solution : `docs/coreink.md`. Ce que fait la minuterie quand on agit sur une
commande va dans SPEC.md (avec l'accord de Benoît) ; ce que montre l'écran va
dans EINK.md. Aucun des deux ne documente d'écart entre eux : si un besoin de
SPEC.md ne convient plus au CoreInk, on le corrige (avec l'accord de Benoît).
En cas de doute sur le fichier, on demande à Benoît.

## Choix du matériel : M5Stack CoreInk

La [comparaison du matériel](docs/comparaison-materiel.md) (critères,
solutions retenues, sources) recommandait un autre produit :

- **à construire** : une carte Seeed XIAO nRF52840 avec un écran Sharp Memory
  LCD, deux encodeurs rotatifs et deux piles AA (~70 €), la plus sobre en veille ;
- **packagé** : un M5Stack PaperMono (e-paper tactile, NFC) ou un PaperS3.

Le CoreInk a d'abord été un choix **tactique** : un appareil excédentaire,
disponible tout de suite et sans surcoût, pour vérifier qu'un écran e-ink
convient à une minuterie (traces et usure d'un rafraîchissement chaque
seconde). Sa forme compacte et tout-en-un (écran, molette, boutons, buzzer,
horloge, batterie et boîtier dans un seul appareil) s'est révélée en fin de
compte un excellent choix, et l'écran n'a pas laissé de traces à l'usage :
Benoît a décidé d'y rester et de l'ajuster, sans évaluer l'écran Sharp. La
comparaison reste une référence si la question revenait.

Le CoreInk : ESP32-PICO-D4 (cœur Xtensa LX6), e-ink 1,54" 200×200
GDEW0154M09, molette trois positions, deux boutons, buzzer, horloge BM8563,
batterie LiPo de 390 mAh, boîtier. Limites connues et acceptées : écran petit,
buzzer faible, pas de piles du commerce, une molette au lieu de deux
encodeurs. L'écran GDEW0154M09 est arrêté (remplacé par le GDEY0154D67, même
brochage mais autres commandes) et fonctionne de 0 à 50 °C : une cuisine
convient, pas un four ouvert. Détails, durée de vie et consommation : voir
[docs/coreink.md](docs/coreink.md).

Les points à observer sur le CoreInk pendant les essais sont dans
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md), section 2.1.

## Commandes et affichage e-ink (résumé)

Les commandes du CoreInk (molette pour la globale, intervalles prédéfinis
pour le rappel) sont décrites dans SPEC.md (CMD-01 à CMD-09, REG-06). La
logique d'affichage de l'écran e-ink (niveaux précis, dizaine et minute,
rémanence du réglage, rafraîchissements, démarrage imminent, alertes à
l'écran) et la machine à états des écrans sont décrites dans
[docs/EINK.md](docs/EINK.md), avec des besoins numérotés `INK-xx`. Même règle que pour SPEC.md : on cite ces identifiants dans les
commits, les tests et le code, et on ne les renumérote pas.

Commandes, en résumé : molette haut / bas pour la globale, bouton sous la
molette pour le rappel suivant (depuis 00:00, il règle aussi la globale),
appui sur la molette pour acquitter, bouton au-dessus de l'écran pour le
dernier programme ; pas d'extinction manuelle, l'arrêt est automatique. La
minuterie globale s'affiche en haut, le rappel en dessous. L'enchaînement des
écrans est la machine à états de [docs/EINK.md](docs/EINK.md), section 14.

## Chaîne de développement

### Contrainte

Toute la chaîne (compilateur, flashage, débogage) doit tourner nativement sur un
Mac Apple Silicon, sans Rosetta (GEN-07). C'est d'autant plus important
qu'Apple a annoncé que macOS 27 est la dernière version à prendre pleinement en
charge les applications Intel : à partir de macOS 28 (vers septembre 2027), un
outil qui dépend de Rosetta doit être considéré comme cassé.

### Choix : ESP-IDF

- **ESP-IDF v5.x** avec `idf.py` et CMake. Ses outils sont publiés en
  `macos-arm64` : compilateur `xtensa-esp-elf`, gdb, `openocd-esp32`.
- **esptool v5** pour le flashage, natif arm64 (paquet Python, ou archive
  `macos-arm64`).
- **Langage : C (C11).** Python, adapté au prototype, est exclu : la V2
  vise une gestion fine de l'énergie qui demande un langage compilé de bas
  niveau. La logique métier n'utilise que la bibliothèque
  standard, pour rester portable vers une autre plateforme (Zephyr sur nRF52,
  Pico SDK, STM32).
- **Débogage** : journaux série (`idf.py monitor`). L'ESP32-PICO-D4 du CoreInk
  n'a pas de JTAG par USB ; un JTAG externe est possible mais ses broches ne
  sont pas accessibles dans le boîtier.

### À éviter, et pourquoi

| Outil | Problème |
|---|---|
| IDE Arduino 2, arduino-cli | Compilent les `.ino` avec `ctags`, encore x86 uniquement : Rosetta obligatoire. |
| M5Burner | Application Intel uniquement. Inutile : esptool suffit. |
| PlatformIO | Peut installer silencieusement des chaînes x86 (compilateur ARM, `mkspiffs`, `mklittlefs`). |

Pour vérifier qu'un outil est natif : `file $(which <outil>)` doit indiquer
`arm64`.

## Architecture logicielle

Le code est **modulaire** : la logique sans matériel est séparée des pilotes,
pour être testée sur l'hôte, et chaque dépendance au matériel passe par une
interface courte. Sans viser un portage (on reste sur le CoreInk), les
composants purs (`adjust`, `render`, `constants`) restent réutilisables tels
quels. `kitchen_timer`, lui, réalise la machine à états du CoreInk (EINK.md,
section 14) : une seule machine, lisible d'un bloc, plutôt qu'une machine
générique doublée d'une couche propre aux commandes du CoreInk.

Règles :

- la logique métier ne dépend ni d'ESP-IDF ni du CoreInk ; le temps et les
  événements lui sont fournis de l'extérieur ;
- chaque dépendance au matériel passe par une interface courte (en-tête C) ;
  un portage ne réécrit que l'implémentation ;
- la logique métier se compile et se teste aussi sur le Mac (tests sur l'hôte),
  sans carte ;
- **tout bogue qui peut se tester sans la carte a un test automatique** sur
  l'hôte (`test/host`), ajouté avec sa correction. Si la logique en cause est
  dans `main` ou dans un pilote, on la sort d'abord dans un composant sans
  dépendance au matériel. Le test doit échouer sans la correction. Un bogue
  qui ne se teste que sur la carte (veille, broches, horloge, tâches
  FreeRTOS) a une vérification dans `docs/verifications-carte.md` ;
- le code est en anglais (noms de fichiers, de composants, de fonctions, de
  types, de variables, de constantes), les commentaires et la documentation
  restent en français. Les identifiants d'exigences restent tels quels, y
  compris dans les noms des tests (`test_ECH_05_ETA_16_reminder_restarts_from_ack`).

Découpage (composants ESP-IDF sous `components/`). Quand un composant a une
part matérielle, elle est dans son sous-dossier `coreink/`, ou dans un fichier
`*_nvs.c` ; le reste du composant est sans matériel et testé sur l'hôte.

| Composant | Rôle | Dépend du matériel |
|---|---|---|
| `kitchen_timer` (minuterie) | La machine à états des écrans d'EINK.md, section 14 (INK-60), qui réalise les états ETA, échéances ECH, acquittements ACQ et modifications MOD de SPEC.md. Codée comme une table de données (état × événement → garde, effet, état suivant). Reçoit les actions abstraites (G+, G−, R, M, P), le relâchement et l'heure ; rend l'état abstrait à afficher (`ktimer_view`), les signaux (sonnerie, dernier programme changé) et la date du prochain réveil nécessaire. Garde aussi le dernier programme en mémoire (DEM-07). | Non |
| `adjust` (réglage) | Pas de réglage selon la valeur de départ, jalons de la molette tenue (REG, CST-03, CST-13), liste des intervalles de rappel, filtre de cohérence entre le rappel et la globale (PLG-04, REG-05, INK-63, INK-64 : fonction pure, testée seule). | Non |
| `constants` | Tables de constantes (GEN-06, CST), et durées réduites pour les essais sur la carte (`RETIMER_FAST_TIMINGS`). | Non |
| `render` (rendu) | Construit l'image à afficher dans un tampon, au format déclaré par le pilote (polarité, négatif), sans connaître l'écran : temps restants et leurs niveaux, jauge de démarrage, alertes inversées, cloche et chronomètre, lune, écran d'arrêt, indicateur de batterie. | Non |
| `controller` (commande) | Transmet les événements de saisie à la minuterie, sans logique d'état propre (la révélation est un état de la machine), et prend les petites décisions de `main` qui ne dépendent pas du matériel : réveil de la Veille par un bouton (`controller_wake`), jauge masquée après un appui bref (INK-62), sonnerie à jouer, niveau de batterie, lecture et écriture du dernier programme (interface `program_store_t`), prochain réveil compté depuis l'image affichée, repos de l'écran au calme (`controller_display_rest`), et façon de l'attendre : éveillé, veille légère ou veille profonde (`controller_wait`). | Non |
| `input` (saisie) | Traduit la molette et les boutons en actions abstraites (G+, G−, R, M, P) et en relâchement (INK-61) : anti-rebond, répétition au maintien de la molette, filtrée par la file `event_queue` au rythme de l'écran (INK-76 ; l'accélération du pas est dans `adjust`), bouton ignoré jusqu'à son relâchement (allumage, réveil). `coreink/input_coreink.c` lit les broches. | `coreink/` seulement |
| `eink_display` | Écran e-ink. `eink_refresh.c` (sans matériel, testé sur l'hôte) choisit entre partiel et complet contre les traces : allumage, sortie de Veille, alertes inversées, sortie du grisé du rappel, borne de partiels (INK-20, INK-21, INK-78). `eink_controller.c` (sans matériel, bus injecté, testé avec un contrôleur simulé) enchaîne les commandes du contrôleur : initialisation, mise à jour, pompes de charge éteintes au calme, sommeil profond. `coreink/eink_display.c` parle au bus. | `coreink/` seulement |
| `signals` (signaux) | Sonnerie sur le buzzer (CST-05) ; LED, désactivée (INK-40). Les alertes à l'écran sont dans `render`. | Oui (CoreInk) |
| `power` (veille, alimentation) | Maintien de l'alimentation (GPIO 12), horloge monotone, veille légère et veille profonde de l'ESP32 jusqu'au prochain réveil (minuterie, broches), cause du réveil, mesure de la batterie, extinction (`power_off`). | Oui (ESP32) |
| `boot_cause` (cause du démarrage) | Décide, avant la machine, ce que vaut un démarrage : mise sous tension (ZÉRO), bouton ou minuterie depuis la Veille ou l'Arrêt (état repris en mémoire RTC), réveil par la RTC pour le complet de 24 h (ETA-30, ERR-09, INK-22). | Non |
| `program_store` (dernier programme) | Garde le dernier programme en flash (NVS) : réalise `program_store_t` de `controller` (DEM-07, ERR-09). | Oui (ESP32) |
| `rtc_alarm` (alarme de la RTC) | Arme, désarme et relit l'alarme quotidienne de la BM8563, par relecture vérifiée (INK-22) ; bus I²C injecté, testé avec une BM8563 simulée. `coreink/rtc_bus_i2c.c` parle au bus. | `coreink/` seulement |
| `refresh_log` (journal de 24 h) | Journal circulaire des rafraîchissements de 24 h et motif d'extinction (INK-23) ; stockage injecté. `refresh_sequence.c` enchaîne les séquences du complet de 24 h : extinction, démarrage normal, réveil par l'alarme (quoi armer, quoi noter, quel motif). `coreink/refresh_store_nvs.c` garde journal et motif en flash. | `coreink/` seulement |
| `main` | Branche les composants : cause du démarrage, tâche de saisie, appel de `controller`, rendu, affichage, sonnerie, prochain réveil, mise en veille, extinction ; état gardé en mémoire RTC (machine et image affichée) ; rafraîchissement silencieux de l'écran d'arrêt au réveil par l'alarme (`silent_refresh`). Les décisions sont dans les composants sans matériel : `main` ne fait que les appeler. | Oui |

Points de conception :

- en veille profonde, l'ESP32 perd sa RAM sauf la mémoire RTC : l'état de
  `kitchen_timer` tient dans une structure simple (`ktimer_t`), que `main`
  garde en mémoire RTC avec l'image affichée ; à l'extinction, tout est
  perdu sauf le dernier programme, en flash (ERR-09) ;
- le prochain réveil est calculé par `kitchen_timer` (échéance, changement de
  l'affichage, délai de l'état), combiné par `controller` avec la répétition
  de la saisie, et appliqué par `power` (GEN-05) ;
- veilles : hors VEILLE, l'ESP32 est en veille légère (RAM conservée, réveil
  par minuterie ou par n'importe quelle commande) ; en VEILLE, il passe en
  veille profonde, l'état tenant en mémoire RTC (seuls la molette haut et le
  bouton R réveillent) ; 30 min après la dernière action (CST-12), il
  s'éteint, et la BM8563 le rallume toutes les 24 h pour le rafraîchissement
  complet. Détail : `docs/coreink.md`, section 4, « Conséquences pour les
  commandes du CoreInk », « Extinction automatique en Veille » et « Complet
  de 24 h ».
