# Retimer : plan de réalisation

Ce plan ne garde que ce qui reste à faire. L'archivage du prototype de 2020, le
README et les étapes 0 à 4 (chaîne, logique métier, pilotes CoreInk,
assemblage) sont faits. La méthode de test, d'essai et de versions est dans
[DEVELOPMENT.md](DEVELOPMENT.md). Les besoins sont dans [SPEC.md](../SPEC.md),
le matériel provisoire et l'architecture dans [CLAUDE.md](../CLAUDE.md),
l'affichage e-ink et les commandes dans [EINK.md](EINK.md).

Chaque étape a sa case : on la coche quand l'étape est réalisée, c'est-à-dire
fusionnée dans `master` avec ses tests sur l'hôte et, si elle touche le
matériel, sa vérification sur la carte (`verifications-carte.md`). Une étape =
une pull request. Les commits, les tests et le code citent les identifiants
`INK-xx`, `CMD-xx`… concernés. Les étapes se font dans l'ordre : la première
simplifie toutes les autres.

**Tests automatiques, pour chaque étape** : tout changement qui peut se tester
sur l'hôte met à jour les tests de `test/host` dans la même pull request (tests
nouveaux ou modifiés, images de référence du rendu relues par Benoît, noms de
tests portant l'identifiant du besoin). Le test doit échouer sans le
changement. Seule exception prévue : le rafraîchissement toutes les 24 h
(étape 9), qui ne se teste pas tel quel. Ce qui ne se teste que sur la carte a sa
vérification dans `verifications-carte.md`. À partir de l'étape 2, chaque étape
retire aussi de `tools/coverage.py` les besoins `INK-xx` qu'elle implémente.

## 1. Étapes d'implémentation

- [x] **1. Rendu directement dans le tampon d'affichage** (changement technique,
  remarque de Benoît du 24 novembre 2026).
  Aujourd'hui `render` dessine en « 1 = noir » et le pilote `eink_display`
  recopie chaque ligne en l'inversant pour le contrôleur, et en produit un
  négatif pour le rafraîchissement complet.
  - Passer à `render` une option de rendu (polarité des points, rendu en
    négatif). Le pilote déclare sa polarité ; `main` fait le branchement ;
    `render` reste indépendant du contrôleur.
  - Le pilote envoie le tampon tel quel (plus de copie inversée ligne à
    ligne) ; le négatif du rafraîchissement complet est un second rendu.
  - Tests sur l'hôte : le rendu dans chaque polarité est le complément bit à
    bit de l'autre ; les images de référence existantes ne changent pas.
  - Carte : les écrans sont identiques avant et après (complet, partiel,
    alerte inversée).
  - Fin : plus aucune inversion dans `eink_display.c`.

- [x] **2. Contrôle de couverture des besoins `INK-xx`** (`tools/coverage.py`,
  CI). Placé tôt pour servir de filet à toutes les étapes suivantes.
  - Le script lit les besoins de `docs/EINK.md` (les lignes `- **INK-xx.**`, hors
    besoins barrés) comme il lit déjà ceux de la partie 1 de SPEC.md, et
    échoue si un besoin n'est cité par aucun nom de test (`test_INK_03_…`).
  - Trois exceptions, chacune avec sa raison dans le script : les besoins de
    pure description (par exemple INK-02), ceux qui ne se vérifient que sur la
    carte (renvoi vers `verifications-carte.md`), et ceux **pas encore
    implémentés**, avec le numéro de l'étape qui les couvre. Chaque étape
    retire ses besoins de cette dernière liste en même temps qu'elle ajoute
    leurs tests : la liste se vide au fil du plan, et un besoin oublié fait
    rougir la CI.
  - Les besoins `INK-xx` **déjà implémentés** sont marqués comme tels : leurs
    tests existants sont renommés ou complétés pour citer l'identifiant (par
    exemple INK-10, INK-21, INK-30, INK-40, INK-41) ; ils ne figurent dans
    aucune liste d'exceptions. Exception : la borne de 300 partiels (INK-20) est
    comptée dans le pilote `eink_display`, qui n'a pas de test sur l'hôte ; INK-20
    reste donc « pas encore implémenté » (étape 7), qui sort ce compteur du
    pilote.
  - Tests : le script affiche le décompte comme pour SPEC.md ; vérifier qu'un
    besoin sans test et hors liste le fait échouer.
  - Fin : la CI est verte avec la liste initiale, qui contient tous les INK
    non encore couverts.

- [x] **3. Disposition sans libellé pour la globale** (INK-50, INK-52).
  - Retirer les libellés « TOTAL » et « AVANT DÉPART » de `render` ; les
    libellés « RAPPEL », « FIN » et ceux de la veille restent.
  - **Régression temporaire acceptée** : sans « AVANT DÉPART », le test de
    DEM-02 de `test_render.c` échoue jusqu'à l'étape 6, qui rétablit un signal
    de démarrage imminent avec la jauge. Pour que la CI reste verte, ce test
    est ignoré explicitement (`TEST_IGNORE_MESSAGE` d'Unity, avec le numéro de
    l'étape 6 dans le message) et réactivé à l'étape 6. C'est une exception
    décidée par Benoît, pas un test supprimé.
  - Réserver en haut de l'écran une bande libre, à gauche pour la jauge, à
    droite pour la batterie, à la même hauteur (INK-52).
  - Tests : images de référence du rendu mises à jour et relues par Benoît.
  - Carte : lisibilité de la disposition sans libellé.

- [x] **4. Trois niveaux d'affichage par minuterie** (INK-01 à INK-06, INK-13,
  INK-16, INK-17 ; MAT-04, CST-08).
  - `kitchen_timer` rend, pour chaque minuterie, son niveau (précis, dizaine,
    minute) à la place de l'indicateur unique « réduit » ; niveaux seulement
    en Décompte ; rappel à l'arrêt ou consommé : pas de niveau.
  - Constantes : seuils de la globale (2 min, 20 min) et du rappel (20 s,
    10 min) ; retrait de `CST_REDUCED_ABOVE_MS` et de l'ancien seuil commun.
  - `render_format_duration` : format dizaine (`05:2-`), format minute
    (`32:--`, `1:32:--`), règle des tirets sur la valeur précise (INK-03).
  - Prochain réveil : pour chaque minuterie, prochain changement de la valeur
    affichée (toutes les 10 s en dizaine) et prochain changement de niveau.
  - Tests : exemples d'INK-03 et INK-05 (`32:--`, `04:1-`, `20:0-`, `02:00`),
    indépendance des deux minuteries (`01:59` et `00:5-`), réveils.
  - Carte : remplacer C9 et E16 de `verifications-carte.md`.

- [x] **5. Précision temporaire et première pression** (INK-10, INK-12,
  INK-14, INK-15).
  - Rémanence du réglage de 5 s et 15 s de départ : les deux minuteries en
    précis, relancées à chaque réglage.
  - Première pression : décidée par le niveau de la minuterie réglée (molette :
    globale ; bouton : rappel) ; rappel à l'arrêt : règle tout de suite ; les
    répétitions d'une molette tenue ne règlent pas après une révélation.
  - Tests : exemples d'INK-15 (globale `35:--` et rappel `05:2-`).
  - Carte : adapter E17 et E18.

- [x] **6. Jauge de démarrage** (INK-32 à INK-37 ; DEM-02, ETA-03 ; CST-01).
  - Délai de démarrage porté à 4 s (`CST_START_DELAY_MS`, CST-01 de SPEC.md) :
    la jauge pleine compte un cran de moins que de secondes, donc 3 crans.
  - `kitchen_timer` rend le cran de la jauge (un par seconde ; la jauge
    pleine compte « délai en secondes − 1 » crans), remis à zéro à chaque réglage ;
    prochain réveil chaque seconde pendant le délai.
  - `render` dessine la ligne et son remplissage dans la bande libre de
    gauche ; pas de jauge pendant le décompte.
  - Tests : 3 crans pour 4 s, 5 crans pour 6 s, jauge qui disparaît au
    démarrage, vidage par un réglage ; réactiver le test de DEM-02 ignoré à
    l'étape 3.
  - Carte : traces et lisibilité ; décider si un complet est nécessaire au
    vidage ou à la fin du délai (INK-36), puis ajuster EINK.md.
  - Ensuite : retirer le clignotement devenu inutile (`CST_BLINK_PERIOD_MS`,
    phases éteintes dans `kitchen_timer` et `render`).

- [x] **7. Complet à l'allumage et à la sortie de la Veille** (INK-20).
  - Sortir du pilote le compteur de mises à jour partielles et la
    décision « complet » (CLAUDE.md : la logique testable ne reste pas dans un
    pilote) : fait dans `eink_display/eink_refresh.c`, sans matériel (choix de
    Benoît : la règle vient de l'e-ink, pas de `controller`), qui décide, avec la borne `CST_DISPLAY_PARTIALS_BEFORE_FULL`
    (300), et le pilote reçoit seulement l'ordre complet ou partiel.
  - Le premier affichage après un allumage ou un réveil de la veille profonde
    est un rafraîchissement complet, qui remet le compteur de partiels à zéro.
  - Tests sur l'hôte : le complet à la 300e mise à jour partielle (borne
    ramenée à une petite valeur dans le test), au démarrage, à la sortie de la
    Veille, aux entrées et sorties d'alerte ; INK-20 sort de la liste « pas
    encore implémentés » de `coverage.py`.
  - Carte : constater le complet au réveil ; vérifier l'effet sur le « premier
    appui perdu au réveil » de la section 3.

- [x] **8. Indicateur de batterie** (CMD-08, CST-09, CST-11, ERR-07 ;
  INK-53).
  - Constater ce que la carte fournit : la tension est mesurée ; les états
    « en charge » et « chargée » (accord de Benoît) sont-ils lisibles (chargeur
    TP4057, schéma, tension du port USB) ? Sinon, le dire à Benoît avant de
    continuer (CMD-08 est conditionnelle à l'information disponible).
  - `controller` : niveaux de CST-11 (en charge, chargée, 66 %, 33 %, moins de
    10 %) à la place du seul seuil `CST_LOW_BATTERY_MV` ; CST-09 aligné.
  - **Calibrage sur la carte** des seuils en millivolts pour 66 %, 33 % et 10 % :
    mesurer la tension de la batterie LiPo de 390 mAh à ces niveaux de charge
    (ou prendre la courbe de décharge, vérifiée par une mesure), puis inscrire
    les valeurs dans la table de constantes (CST-11). Les niveaux « en charge »
    et « chargée » ne dépendent pas de ces seuils.
  - `render` : icône de batterie en haut à droite, sans chiffre, hors Veille,
    mise à jour seulement au changement de niveau.
  - Retirer CMD-08 de `NOT_ON_HOST` dans `tools/coverage.py` et le tester.
  - Carte : branché, chargé, sur batterie.

- [ ] **9. Rafraîchissement complet toutes les 24 h** (INK-22).
  - Choisir le mécanisme, d'abord en Veille (réveil de la veille profonde par
    la minuterie de l'ESP32) puis à l'arrêt (réveil par l'alarme du BM8563,
    à mesurer : section 3, options A à C et essais F de
    `verifications-carte.md`). Si l'arrêt ne peut pas réveiller la carte, le
    dire à Benoît avant de continuer.
  - Test : un délai de 24 h ne se teste pas tel quel. Définir un test ad hoc à
    cette étape (par exemple la décision « 24 h écoulées » avec un temps
    simulé sur l'hôte, et une durée réduite sur la carte).
  - Carte : réveil après 24 h (ou durée réduite en essai), puis retour en
    veille.
  - **Report (2 décembre 2026).** Cette étape n'est pas implémentée maintenant :
    elle sera faite **après la mise en place d'une logique d'extinction**
    (Veille de 30 à 60 min, puis extinction complète). La préparation est
    faite (essais F1, F2, G ; mise en œuvre décrite dans `docs/coreink.md`,
    section 4 ; INK-22 et INK-23 dans EINK.md).

- [ ] **10. Vérification d'ensemble et mise à jour des documents.**
  - Tous les tests de `test/host` à jour et au vert ; recette technique
    complète (DEVELOPMENT.md, section 1.4) sur la carte.
  - `verifications-carte.md` et `docs/coreink.md` à jour ; renvois vers
    EINK.md corrects.
  - Version d'essai suivante taguée (DEVELOPMENT.md, section 4) : numéro à
    décider avec Benoît.

## 2. Étapes suivantes

- [ ] **11. Essais d'utilisation, tour suivant.** Quelques jours en cuisine
  (DEVELOPMENT.md, section 2). Livrable : rapport d'essai.
- [ ] **12. Correctifs.** Tri du rapport, corrections, constantes, évolutions
  de SPEC.md avec l'accord de Benoît (DEVELOPMENT.md, section 3).
- [ ] **13. Bilan matériel.** Décision e-ink ou Sharp Memory LCD, à partir des
  points d'observation de DEVELOPMENT.md, section 2.1. Livrable : note de décision.

## 3. Évolutions et ajustements déjà notés

Notés pendant les vérifications sur la carte (soirée 1, 23 novembre 2026), à
traiter dans une étape suivante, après les essais :

- **Relancer le dernier programme** (évolution, proposée par Benoît) : un
  bouton relance toute la minuterie avec la globale et le rappel réglés la
  dernière fois, pour refaire la recette précédente sans tout régler de
  nouveau. Sur le CoreInk, le bouton au-dessus de l'écran (GPIO 5) est libre.
  Il ne réveille pas de la veille profonde : en Veille, il faudrait d'abord
  réveiller la carte, ou choisir un autre geste (appui long sur la molette,
  par exemple). À rédiger dans SPEC.md avec `/spec` : quel programme est
  gardé, s'il survit à l'extinction (ERR-08 dit aujourd'hui que rien n'est
  conservé après une coupure), et le retour à l'écran.
- **Accélération de la molette** (ajustement, CST-04) : elle accélère trop vite
  sur les petites valeurs. Pistes : faire dépendre l'accélération de la valeur
  (petits pas sous 1 à 2 min), ou allonger les paliers de maintien.
- **Campagne d'essais du réglage à la molette** (demande de Benoît, soirée 2) :
  molette maintenue, « ça saute ultra vite ». Préparer un firmware d'essai où
  les constantes du réglage (CST-03 paliers, CST-04 accélération, délai et
  période de répétition) se changent sans recompiler, par exemple par des
  jeux de valeurs choisis au bouton au-dessus de l'écran ou par la console
  série, avec un journal de chaque essai. Puis une soirée dédiée pour choisir
  les valeurs.
- **Consommation** (demande de Benoît, 24 novembre 2026), par ordre de gain
  estimé, non mesuré :
  1. veille légère de l'ESP32 pendant que l'écran se met à jour (environ
     330 ms par mise à jour, aujourd'hui passées éveillé à 160 MHz à
     attendre la broche BUSY) ;
  2. éteindre le contrôleur de l'écran après chaque mise à jour pendant le
     décompte (il n'est éteint qu'avant la veille profonde) ;
  3. journaux série coupés dans la version d'essai (y compris ceux du
     démarrage à chaque réveil de veille profonde), gardés dans une version
     de développement ;
  4. fréquence du CPU à 80 MHz au lieu de 160 MHz ;
  5. ~~couper la sortie 32 kHz de l'horloge BM8563 par I2C au démarrage~~ :
     abandonné le 24 novembre 2026, la broche CLKOUT n'est pas connectée
     (schéma lu par Benoît) : rien à gagner côté carte ;
  6. **aligner le rappel sur la seconde de la globale** (remarque de Benoît
     du 29 novembre 2026) : après un acquittement, le rappel repart de
     l'instant de l'appui (ECH-05), décalé de quelques centaines de
     millisecondes sur la grille des secondes de la globale. Les deux
     minuteries changent alors d'affichage à des instants différents
     (INK-17) : jusqu'à deux mises à jour de l'écran (et deux réveils) par
     seconde au lieu d'une. Caler les échéances du rappel sur la grille de
     la globale.
  Éléments chiffrés trouvés depuis (calculs d'après le schéma, non mesurés,
  détail dans `docs/coreink.md`, section 6) : le pont de mesure de la batterie
  (R41 + R42, 25,1 kΩ) consomme ~170 µA, plus de quinze fois l'ESP32 en veille
  profonde, mais seulement carte allumée (il est alimenté derrière Q4, lu par
  Benoît le 24 novembre 2026) ; R32 ajoute ~42 µA tant que le maintien GPIO 12
  est actif ; le plancher théorique en veille profonde est d'environ 230 µA
  avant les convertisseurs (de l'ordre de 70 jours sur la batterie de
  390 mAh), contre quelques µA en extinction complète. La lecture de l'ADC,
  elle, est négligeable. Le courant de repos des convertisseurs et les fuites
  du chargeur sont inconnus. Priorité de la mesure d'autonomie : courant total
  sur batterie en veille profonde et éteint, avant toute optimisation du
  logiciel.
  Pour le point 1 : l'attente est dans `wait_ready()` (eink_display.c), une
  boucle sur BUSY avec `vTaskDelay(2 ms)` ; sans gestion d'énergie
  (`CONFIG_PM_ENABLE=n`), le cœur s'arrête entre deux tics mais la PLL et les
  périphériques restent alimentés. Remplacer par un réveil sur BUSY à 1 et
  `esp_light_sleep_start()`.
  **Implémentation obligatoire** (décision de Benoît, 24 novembre 2026) :
  toute mise en veille passe par `power`, qui reste le seul module à appeler
  les fonctions de veille d'ESP-IDF. `power` offre un service unique
  `power_wait_until(broche, niveau, délai max)` qui met en veille légère
  jusqu'au changement de la broche ou au délai. Le pilote d'écran ne connaît
  pas `power` : il reçoit une fonction d'attente à l'initialisation
  (`eink_config_t`), qu'il appelle à la place de sa boucle `vTaskDelay`.
  `main` fait le branchement. Même mécanisme pour les notes du buzzer
  (`signals`).
  Puis mesurer l'autonomie sur batterie pour chiffrer le gain. Déjà en place :
  WiFi et Bluetooth jamais démarrés, veille légère entre deux changements
  d'affichage avec réveil par les boutons, veille profonde en Veille, écran
  jamais redessiné à l'identique.
- **Pistes d'utilisation de l'horloge BM8563** (discussion du 24 novembre 2026,
  aucune mise en œuvre décidée ; détail et réserves dans `docs/coreink.md`,
  section 4, « La BM8563 »). Schéma lu par Benoît : VDD sur SYS_BAT (l'horloge
  compte carte éteinte), CLKOUT non connectée, INT en parallèle sur GPIO 19 et
  sur PWR_TRIG. Trois options à comparer après mesure :
  - **A** : veille profonde actuelle (horloge lente 8MD256, broches RTC) ;
  - **B** : veille légère pendant les décomptes, réveil par INT sur GPIO 19
    (alarme ou minuterie programmée par I²C dans le BM8563) ;
  - **C** : extinction complète, l'alarme du BM8563 rallume la carte par
    PWR_TRIG. Réserves : effacer le drapeau d'alarme avant d'éteindre (sinon la
    carte ne s'éteint pas) ; seuls le bouton marche et l'alarme rallument (pas
    la molette) ; état de la minuterie à garder en flash (la BM8563 n'a pas de
    mémoire libre) ; démarrage à
    froid plus long (coûteux pour des réveils chaque minute, ~0,7 mA de moyenne
    estimés) ; en revanche ~230 µA de la veille profonde tombent à quelques µA
    (pont de batterie coupé avec Q4), donc intéressant pour des réveils rares.
  Mesures proposées (`docs/verifications-carte.md`, soirée F) : alarme à
  1 minute, effacement du drapeau, réveil de la veille légère par GPIO 19,
  courant dans chaque mode, dérive de l'horloge lente sur 30 min à deux
  températures.
- **Extinction automatique en Veille** (idée de Benoît, 24 novembre 2026, à
  étudier, aucun développement maintenant) : une minuterie de cuisine sert une
  fois par jour, voire une fois tous les deux jours. Après un délai
  d'inactivité en Veille, on affiche « RETIMER ÉTEINT » avec le bouton qui
  rallume (l'écran garde le message sans alimentation) et on coupe
  l'alimentation (GPIO 12 à 0), au lieu de la veille profonde. Estimation
  non mesurée (`docs/coreink.md`, section 6) : veille profonde ~230 µA, soit
  ~5,5 mAh par jour ; éteinte, quelques µA, soit ~0,1 mAh par jour ; pour une
  heure de décompte tous les deux jours, ~65 jours d'autonomie contre
  plusieurs mois (limite : l'auto-décharge de la batterie, état de la batterie
  de 2023 inconnu). À étudier : délai d'inactivité ; seul le bouton marche
  rallume (la molette non) ; rien à conserver en Veille ; démarrage à froid
  plus long qu'un réveil de veille profonde ; rafraîchir le message toutes les
  24 h par une alarme du BM8563 (recommandation de la fiche du D67, voir
  ci-dessous) ; effacer le drapeau d'alarme avant d'éteindre ; vérifier sur
  batterie que l'extinction tient (essais F1 à F5, `docs/verifications-carte.md`).
  Décision d'ergonomie à poser à Benoît : ne rien inscrire dans SPEC.md sans son
  accord (ERR-08 dit aujourd'hui que rien n'est conservé après une coupure).
  **Version affinée (Benoît, 2 décembre 2026)** : en dehors d'un décompte, veille
  de 30 à 60 min (selon les essais d'usage), puis extinction ; la minuterie reste
  prête tant qu'on cuisine (lancer une cuisson, la finir, préparer la suite),
  et s'endort quand on ne l'utilise plus, jusqu'à la cuisson du lendemain ou du
  surlendemain. Le seul rallumage automatique serait alors le rafraîchissement de
  24 h de l'écran (INK-22), par l'alarme de la BM8563 (essais F1, F2, G du
  2 décembre 2026, mise en œuvre décrite dans `docs/coreink.md`, section 4).
- **Rafraîchissement de l'écran** : déplacé dans [EINK.md](EINK.md)
  (INK-19 à INK-22 : usure, complet périodique, complet toutes les 24 h).
- **Délai de démarrage** (ajustement, CST) : porté à 4 s avec la jauge
  (étape 6) ; à réévaluer en essai, car il reste court pour régler plusieurs
  minutes.
- **Premier appui perdu au réveil** (défaut) : depuis la Veille, il faut
  appuyer, attendre, puis appuyer de nouveau.

**Critères de sortie** des essais : aucun défaut bloquant ou gênant ouvert, les
OUV et CST concernés tranchés, les points d'observation du CoreInk renseignés.
On passe alors au bilan matériel (étape 13).
