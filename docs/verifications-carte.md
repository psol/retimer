# Vérifications sur la carte

Liste à suivre le soir, avec le Mac et le CoreInk. Chaque vérification dit
quoi faire, ce qu'on attend, et ce qu'il faut noter. Les réponses vont dans la
colonne « Résultat », puis dans la pull request ou le fil de discussion :
c'est ce qui permet de corriger les pilotes le lendemain.

Les pilotes ont été écrits sans la carte, d'après [coreink.md](coreink.md) :
il faut s'attendre à des écarts. Un écart n'est pas un échec, c'est
l'information qui manquait.

Durée estimée : 1 h 30 pour la soirée 1.

## Soirée 1

### A. Chaîne de développement (étape 1 du plan)

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| A1 | Installer ESP-IDF v5.4.1 : `mkdir -p ~/esp && cd ~/esp && git clone -b v5.4.1 --recursive https://github.com/espressif/esp-idf.git && cd esp-idf && ./install.sh esp32` | Installation sans erreur. | |
| A2 | `. ~/esp/esp-idf/export.sh`, puis `file $(which xtensa-esp32-elf-gcc)` | `Mach-O 64-bit executable arm64` (GEN-07). | |
| A3 | `file $(which python3)` et `esptool.py version` | Python `arm64` ; esptool répond. | |
| A4 | Dans le dépôt : `cmake -S test/host -B test/host/build && cmake --build test/host/build && ctest --test-dir test/host/build` | Tous les tests passent sur le Mac. | |
| A5 | Brancher le CoreInk en USB-C. `ls /dev/cu.*` | Un port `/dev/cu.usbserial-…`. Sur la carte de Benoît, puce WCH CH9102, sans pilote à installer. | |

Si `export.sh` échoue sur `ruamel.yaml` (Python 3.9 d'Apple), installer dans l'environnement d'ESP-IDF : `~/.espressif/python_env/idf5.4_py3.9_env/bin/pip install ruamel.yaml==0.18.16 ruamel.yaml.clib==0.2.8` (soirée 1).

### B. Diagnostic des pilotes

```
cd test/board/diagnostic
idf.py set-target esp32
idf.py -p /dev/cu.usbserial-XXXX build flash monitor
```

Pour quitter le moniteur : `Ctrl-]`. L'application avance d'une étape à
chaque appui sur la molette ; les messages commencent par `diag:`.

| # | Étape | Attendu | À noter | Résultat |
|---|---|---|---|---|
| B1 | Flashage | Le flashage réussit, le moniteur affiche `==== diagnostic Retimer ====`. | Si le flashage échoue : maintenir le bouton marche pendant le flashage. | |
| B2 | 1. alimentation | `batterie : …` entre 3300 et 4200 mV (sur USB, plutôt 4100 à 4300). | Les trois valeurs. | |
| B3 | 2. écran, complet | « TOTAL 12:34 » en haut, « RAPPEL 05:00 » en bas, sans négatif. | Image correcte, en négatif (alors la polarité est inversée), ou rien (BUSY, ou autre écran que le GDEW0154M09). Durée du rafraîchissement. | |
| B4 | 2. écran, partiels | Le décompte 00:20 → 00:01 s'affiche, une mise à jour par seconde. | Durée affichée de chaque partielle (ms). Traces visibles ? Clignotement noir à chaque mise à jour ? | |
| B5 | 2. écran, alerte | Écran inversé : fond noir, « 00:00 » et « FIN » en blanc. | Lisible à 2 m ? Traces de l'image précédente ? | |
| B6 | 3. buzzer | Cinq bips de 1000 à 4000 Hz, puis la sonnerie de rappel (3 bips) et de fin (2 × 3 bips). | La fréquence la plus forte. Audible depuis une autre pièce ? | |
| B7 | 4. LED | La LED verte s'allume pendant l'une des deux phases. | « allumée à 0 » ou « allumée à 1 », et où elle se trouve sur le boîtier. | |
| B8 | 5. boutons | Chaque appui affiche `GPIO n (…) : 0`, puis `: 1` au relâchement. | **Quel GPIO pour chaque commande**, en particulier le bouton sous la molette (attendu : GPIO 5) et le bouton marche (attendu : GPIO 27). Rebonds (plusieurs lignes pour un appui) ? | |
| B9 | 6. veille légère, sans toucher | Réveil après environ 10 000 ms, cause 4. | Durée mesurée. | |
| B10 | 6. veille légère, avec un bouton | Relancer (Reset), refaire jusqu'à l'étape 6, appuyer sur le bouton sous la molette pendant la veille : réveil immédiat, cause 7. | Le bouton sous la molette réveille-t-il ? Et la molette ? | |
| B11 | 7. veille profonde, sur USB | Après 30 s, `réveil de veille profonde n° 1 après ~30000 ms, bouton 0`. | Durée. | |
| B12 | 7. veille profonde, molette haut puis bas | Réveil immédiat, `bouton 1` (haut) ou `bouton 4` (bas). | Le réveil marche-t-il ? L'image reste-t-elle à l'écran pendant la veille ? | |
| B13 | 7. veille profonde, **sur batterie** | Débrancher l'USB pendant la veille, attendre 30 s, rebrancher et relancer le moniteur sans Reset (`idf.py -p … monitor`). | La carte s'est-elle éteinte (GPIO 12 mal maintenu) ou réveillée ? Le compteur de veilles a-t-il augmenté ? | |

### C. Firmware Retimer

```
cd ../../..        (racine du dépôt)
idf.py set-target esp32
idf.py -p /dev/cu.usbserial-XXXX build flash monitor
```

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| C1 | Allumer. | Écran « RETIMER EN VEILLE », puis veille profonde (`veille profonde` dans le journal). | |
| C2 | Molette haut, un cran. | Réveil, « TOTAL 00:05 » qui clignote (DEM-02), puis départ du décompte après 3 s (DEM-04). | |
| C3 | Maintenir la molette haut 5 s. | La valeur monte de plus en plus vite (REG-03). Noter si le rythme convient. | |
| C4 | Bouton sous la molette, plusieurs appuis. | Le rappel passe 1, 2, 3, 5 min… puis « 00:00 » (rappel désactivé). | |
| C5 | Régler 2 min et un rappel de 1 min, attendre. | À 1 min : sonnerie de rappel et zone du bas inversée (ECH-01). Appui sur la molette : la zone redevient normale (ACQ-04). | |
| C6 | Laisser finir. | À la fin : sonnerie de fin, écran entier inversé, « 00:00 » et « FIN » (ECH-02, ETA-07). Appui sur la molette : retour à la veille (ETA-19). | |
| C7 | Pendant un décompte, molette bas jusqu'à 0. | Arrêt et retour à la veille (ACQ-01). | |
| C8 | Décompte de 10 min chronométré au téléphone. | Écart à la fin, en secondes (dérive de l'horloge, coreink.md section 4). | |
| ~~C9~~ | ~~Pendant un décompte, regarder l'écran en affichage réduit (« 09:-- »).~~ | Remplacée par I1 à I4 (étape 4 du plan, trois niveaux). | |

### D. Pour la suite

- Laisser la carte en veille, sur batterie, toute la nuit. Le lendemain :
  allume-t-elle encore ? Tension de la batterie au réveil (journal) ?
- Noter toute remarque sur la lisibilité, le bruit, la prise en main.

## Soirée 2

Résultats de la soirée 1 : `resultats-soiree-1.md` dans la bibliothèque du
projet. Corrections faites depuis : le rappel est passé sur le bouton sous la
molette (GPIO 27, aussi bouton marche), l'écran fait un rafraîchissement complet
à l'entrée et à la sortie d'une alerte inversée, le diagnostic affiche l'étape
à l'écran.

Avant la soirée : **charger la batterie** (câble USB branché, au moins 2 h).
Flasher de nouveau le diagnostic, puis le firmware.

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| E1 | Diagnostic, étape 5 : appuyer sur le bouton sous la molette. | `GPIO 27 (bouton sous la molette (marche, rappel)) : 0`, puis `: 1`. | |
| E2 | Diagnostic, étape 7 : pendant la veille profonde, appuyer sur le bouton sous la molette. | Réveil immédiat, `bouton 8`. | |
| E3 | Diagnostic, étape 7, **sur batterie chargée** : débrancher l'USB pendant la veille, attendre 30 s, rebrancher, `idf.py -p … monitor` sans Reset. | `réveil de veille profonde n° 2` (la carte ne s'est pas éteinte). | |
| E4 | Firmware, carte éteinte sur batterie : allumer avec le bouton sous la molette. | Écran « RETIMER EN VEILLE » ; le rappel n'a pas bougé (l'appui d'allumage ne compte pas) ; la carte ne s'éteint pas au bout de 3 s. | |
| E5 | Firmware, en Veille : appui court sur le bouton sous la molette. | Réveil, réglage avec « RAPPEL 01:00 » (ETA-10). | |
| E6 | Firmware : maintenir le bouton sous la molette 3 s. | Écran « RETIMER ÉTEINT », puis extinction sur batterie (3,3 V à 0). Sur USB, « ÉTEINT » reste affiché (la carte dort) jusqu'à un appui sur le bouton marche, qui ramène la Veille (N4, 30/11/2026). | |
| E7 | Firmware : laisser venir une alerte de rappel, puis l'acquitter ; puis l'alerte de fin. | Un rafraîchissement complet (clignotement) à l'entrée et à la sortie de chaque alerte ; plus de rémanence en blanc sur noir. | |
| E9 | Firmware : régler une valeur, puis pendant le clignotement donner des crans rapides de molette, en haut puis en bas. | Chaque cran est pris en compte et relance le délai de 3 s : le décompte ne part qu'après 3 s sans action (DEM-03). | |
| E10 | Firmware : total 2 min, rappel 1 min ; acquitter le rappel à 1 min. | Le rappel affiche « 00:00 » (plus d'échéance avant la fin, ECH-07), plus « APRÈS LA FIN ». Avant le départ, un rappel désactivé affiche aussi « 00:00 ». | |
| E11 | Firmware : régler 20 s, laisser partir le décompte, puis maintenir la molette en haut. | La valeur monte au-delà de 30 s (1:00, puis plus), elle ne reste plus bloquée (REG-03, C3). | |
| E12 | Firmware : régler 10:00 ; lancer le chronomètre du téléphone **à la fin du clignotement** (départ du décompte), l'arrêter au bip de fin. | 10:00 au chronomètre, à 1 s près (C8, nouvelle horloge lente). Au-delà, recaler sur la BM8563. | |
| E13 | Diagnostic, étape 7 : appuyer sur la molette bas pendant la veille profonde. | Pas de réveil : c'est voulu, seuls la molette haut et le bouton sous la molette réveillent (coreink.md, section 4). Le réveil de B12 par la molette bas (`bouton 0` après 3,4 s) date de l'ancien réglage et n'est plus possible. | |
| E14 | Firmware, sur batterie : lancer un décompte de 5 min, puis brancher l'USB **sur un chargeur secteur** (pas le Mac). Refaire en branchant sur le Mac, `monitor` fermé. | Le décompte continue. Soirée 1 : au branchement sur le Mac, l'écran est revenu à « RETIMER EN VEILLE », sans doute une remise à zéro par la puce USB (broche EN), ce qui expliquerait aussi B13. | |
| E15 | Firmware : globale à 2:00, puis appuyer plusieurs fois sur le bouton sous la molette. | Le rappel passe à 01:00, puis revient à 00:00 ; il ne dépasse jamais la globale. | |
| ~~E16~~ | ~~Firmware : décompte de 5 min. Regarder l'affichage à 4:30, puis sous 2:00.~~ | Remplacée par I1 à I4 (étape 4 du plan, trois niveaux). | |
| ~~E17~~ | Remplacée par J1 (étape 5 du plan). ~~Firmware : pendant un décompte en « 04:-- », donner un cran de molette.~~ | Les secondes réapparaissent tout de suite avec la nouvelle valeur, pendant 5 s, puis retour à « mm:-- ». Rappel : une fois le décompte parti, un cran modifie le temps sans relancer le délai de 3 s (MOD-01). | |
| ~~E18~~ | Remplacée par J2 (étape 5 du plan). ~~Firmware : décompte de 45 min.~~ Regarder au départ, à 44:30, puis donner un cran de molette, puis un deuxième. | Complet pendant 15 s, puis « 44:-- ». Le premier cran montre les secondes sans rien changer, même si la molette reste tenue un moment ; le deuxième règle. | |
| E19 | Firmware : décompte de 25 min. | Toujours en affichage complet (réduit seulement au-delà de 30 min). | |
| E20 | Firmware, en Veille, **USB débranché** : attendre 1 min, puis molette haut. Recommencer avec le bouton sous la molette. | Molette haut : réglage « 00:05 ». Bouton : « RAPPEL 01:00 ». Pas de redémarrage à froid (correction du maintien du GPIO 12 au réveil). | |
| E21 | Firmware : régler une valeur. | « AVANT DÉPART » remplace « TOTAL » pendant le délai de 3 s, sans clignotement ; « TOTAL » revient au départ du décompte. | |
| E8 | Bloc C de la soirée 1 (C1 à C9), avec le bouton sous la molette pour le rappel. | Voir C1 à C9. | |

## Étape 1 du plan : rendu directement dans le tampon d'affichage

`render` dessine désormais au format du contrôleur (bit à 1 = blanc,
`EINK_ONE_IS_WHITE`) et le pilote envoie le tampon tel quel ; le négatif du
rafraîchissement complet est un second rendu. Rien ne doit changer à l'écran :
chaque vérification compare à ce qu'on voyait avant.

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| G1 | Diagnostic, étape 2 : rafraîchissement complet. | Comme B3 : « 12:34 » en haut, « RAPPEL 05:00 » en bas, noir sur blanc, pas de négatif ; le complet clignote (négatif, puis image). || OK (29/11/2026) : complet de 646 ms, noir sur blanc. |
| G2 | Diagnostic, étape 2 : 20 partielles. | Comme B4 : décompte 00:20 → 00:01, sans clignotement ; durée de chaque partielle comparable (environ 330 ms). || OK : 20 partielles de 323 ms, sans clignotement ni traces. |
| G3 | Diagnostic, étape 2 : alerte de fin. | Comme B5 : fond noir, « 00:00 » et « FIN » en blanc. || Non visible dans le diagnostic : l'écran « 3. buzzer » remplace l'alerte 320 ms après (partielle). Vérifiée dans G4 : OK. |
| G4 | Firmware : veille, réglage, décompte avec rappel, alerte de rappel acquittée, alerte de fin, extinction (bouton maintenu 3 s). | Mêmes écrans qu'avant ; un complet à l'entrée et à la sortie de chaque alerte (INK-21) ; « RETIMER ÉTEINT » noir sur blanc. || OK : veille (complet 647 ms), alerte de fin et alerte de rappel nettes avec un complet à l'entrée et à la sortie (648 ms), extinction propre. |
| G5 | Firmware : en Veille (veille profonde), molette haut. | L'écran passe au réglage par une partielle propre, sans image fantôme ni négatif : l'image gardée en mémoire RTC est bien au format du contrôleur. || OK : partielle propre de 324 ms au réveil, sans fantôme ni négatif. |

## Étape 3 du plan : disposition sans libellé pour la globale

La globale n'a plus de libellé (INK-50) : « TOTAL » et « AVANT DÉPART »
disparaissent, et une bande libre reste en haut de l'écran (INK-52). Pendant
le délai de démarrage, plus rien ne le signale jusqu'à la jauge de l'étape 6
(régression temporaire acceptée).

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| H1 | Firmware : régler une globale de quelques minutes avec un rappel, et regarder l'écran à 1 m, puis à 2 m. | Le grand chiffre se lit tout de suite comme le temps total, sans libellé ; le rappel se distingue bien en dessous. || OK (29/11/2026) : lisible, le grand chiffre se lit comme le total ; écrans de référence relus par Benoît. |
| H2 | Laisser partir le décompte. | Pendant le délai de démarrage, l'écran reste celui du réglage (attendu à cette étape) ; le décompte part comme avant. Bande du haut vide. || OK. |

## Étape 4 du plan : trois niveaux d'affichage par minuterie

Chaque minuterie affiche son temps restant au niveau précis (`01:43`), dizaine
(`05:2-`) ou minute (`32:--`), selon son propre temps restant (INK-01 à
INK-05), le rappel jamais moins précis que la globale (INK-04) : globale précise jusqu'à 2 min, minute à partir de 20 min ; rappel
précis jusqu'à 20 s, minute à partir de 10 min ; dizaine entre les deux. Les 15 premières secondes du
décompte et les 5 s après un réglage restent en précis (INK-10, INK-13). La
première pression sur un affichage partiel montre encore les secondes sans
régler, dès qu'une des deux minuteries est partielle : la règle par minuterie
arrive à l'étape 5.

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| I1 | Firmware : globale 25 min (ou 21 min : au-delà de 20 min, la molette va par pas de 1 min), sans rappel. Regarder au départ, après 15 s, puis vers 20:00 restantes. | Précis pendant 15 s, puis « 24:-- » ; une mise à jour par minute (journal) ; « 20:-- » jusqu'à 20:00, puis directement « 19:5- » au passage de 19:59, et une mise à jour toutes les 10 s. | Premier essai (29/11/2026) : conforme, mais « 20:0- » pendant une seconde à 20:00 ne servait à rien ; règle d'INK-05 changée (commit suivant). Refait avec 21 min : OK, « 20:-- » puis « 19:5- ». |
| I2 | Firmware : globale 2:30, rappel 1 min. Regarder après 15 s, puis vers 2:00 restantes. | Globale « 02:1- », rappel « 00:4- » ; à 2:00, la globale passe à « 02:00 » et le rappel passe en précis en même temps (INK-04 : jamais moins précis que la globale). | Premier essai (29/11/2026) : conforme à la règle d'alors (rappel en dizaine à côté d'une globale précise), jugé déroutant ; INK-04 changé. Refait (29/11/2026) : OK, les deux passent en précis à 2:00. |
| I3 | Firmware : même réglage ; laisser venir le rappel, l'acquitter, regarder le rappel repartir. | Rappel inversé et « 00:00 » pendant l'alerte ; après l'acquittement, la globale est précise (vers 1:29) : le rappel repart en précis aussi (« 01:00 », « 00:59 »…). | OK (29/11/2026) : rappel à 01:00 au premier appui, puis précis 5 s (rémanence du réglage, INK-12). |
| I4 | Lisibilité, à 1 m puis à 2 m : « 24:-- », « 07:4- », « 00:5- ». | Les tirets se comprennent comme des chiffres masqués, pas comme un défaut d'écran ; pas de trace après le passage d'un niveau à l'autre. | Vu pendant I1 à I3 : lisible, rien de signalé. |

## Étape 5 du plan : précision temporaire et première pression

Le premier cran ne montre les secondes sans régler que si la minuterie qu'il
règle est en niveau partiel : la molette regarde la globale, le bouton
regarde le rappel (INK-14). Les deux minuteries passent alors en précis pendant
5 s, relancées à chaque appui (INK-12), et tout cran pendant ces 5 s règle
(INK-15). Un rappel à l'arrêt se règle au premier appui.

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| J1 | Firmware : globale 36 min, rappel 10 min (la liste n'a pas 6 min). Après 15 s (« 35:-- », « 09:4- »), un cran de molette, puis dans la foulée un appui sur le bouton. | Le cran de molette montre les secondes des deux minuteries sans rien changer ; l'appui sur le bouton change le rappel tout de suite. 5 s après le dernier appui, retour aux niveaux. | OK (29/11/2026) : révélation, puis rappel 10 → 15 min tout de suite, retour aux niveaux 5 s après le dernier appui (journal). Pendant la rémanence, une mise à jour toutes les 0,5 s (rappel décalé sur la grille de la globale, `coreink.md`, section 6, « Pistes d'optimisation de la consommation », point 6), sans clignotement visible. |
| J2 | Molette tenue en haut après le cran de révélation (globale en « mm:-- »), puis relâchée. | Rien ne change tant que la molette reste tenue ; 5 s après le cran, retour à « mm:-- » ; un nouvel appui règle (E18). | Premier essai (29/11/2026) : rien ne change pendant le maintien (OK), mais l'écran reste figé sur « 35:45 » jusqu'au changement de minute : la fin de la rémanence tombait pendant la mise à jour de l'écran et le réveil, compté depuis l'heure présente, la sautait. Corrigé (prochain réveil compté depuis l'image affichée, test GEN_05_INK_13_J2). Refait (29/11/2026) : OK. |
| J3 | Firmware : globale 36 min, sans rappel. Après 15 s, un appui sur le bouton. | Le rappel passe à 01:00 au premier appui, sans révélation. | OK (29/11/2026). |
| J4 | Firmware : globale 1:30, rappel 1 min. Après 15 s (globale précise « 01:1x », donc rappel précis aussi, INK-04), un cran de molette, puis un appui sur le bouton. | Le cran de molette règle la globale tout de suite et l'appui sur le bouton règle le rappel tout de suite : aucune révélation quand la globale est précise. | OK (29/11/2026). |

## Étape 6 du plan : jauge de démarrage

Délai de démarrage de 4 s (CST-01). Pendant ce délai, une jauge en haut à
gauche (dessin B de docs/EINK.md, section 7) : une ligne seule juste après
l'action, puis un cran par seconde, pleine (3 crans) pendant la dernière
seconde ; toute action la vide ; elle disparaît, ligne comprise, quand le
décompte démarre (INK-32 à INK-37) ; pas de jauge avec la globale à zéro (INK-38).
Chaque cran est une mise à jour partielle.

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| K1 | Firmware : depuis la Veille, régler la globale à 2 min, sans rappel, puis ne plus toucher. Regarder la bande du haut. | Ligne seule, puis 1, 2, 3 crans à une seconde d'écart (journal : une mise à jour par seconde) ; à 4 s, la jauge disparaît et le décompte part de « 02:00 ». | OK (29/11/2026) : ligne seule puis 3 crans, disparition complète au départ, aucune trace. |
| K2 | Même réglage ; quand la jauge a 2 crans, un cran de molette ; puis laisser partir. | La jauge revient à la ligne seule au cran de molette, puis se remplit de nouveau depuis cet instant ; idem avec un appui sur le bouton (rappel). | OK (29/11/2026) : vidage immédiat et net, sans trace. Pendant le décompte, une modification n'affiche pas de jauge : conforme à MOD-03 (le décompte continue), comportement gardé par Benoît. |
| K3 | Après K1 et K2, regarder de près la bande du haut pendant le décompte. | Aucune trace de crans ni de ligne après la disparition ; crans nets, sans grisé ni bavure. Sinon, noter à quel moment (vidage ou disparition) : il faudra un complet à ce moment-là (INK-36). | OK (29/11/2026), vu pendant K1 et K2 : le partiel suffit, pas de complet nécessaire. |
| K4 | Lisibilité à bout de bras, d'un coup d'œil, pendant le délai (on règle toujours à côté de la carte). | On voit que la jauge se remplit et on compte les crans sans effort ; le démarrage imminent se comprend sans libellé (DEM-02). | OK (29/11/2026) : lisible d'assez loin. |
| K5 | Depuis la Veille, régler seulement le rappel (globale à zéro). | Aucune jauge, pas même la ligne (INK-38). | OK (29/11/2026). |

## Étape 7 du plan : complet à l'allumage et à la sortie de la Veille

Le compteur de mises à jour partielles et la décision « complet » sont sortis
du pilote vers `eink_refresh.c`, la partie sans matériel du composant
`eink_display` (testée sur l'hôte : `test_eink_refresh.c`). Un complet
(négatif, puis image : l'écran passe brièvement en noir) est fait au premier
affichage après l'allumage ou un réveil de la veille profonde, à la sortie de
la Veille même sans veille profonde, aux entrées et sorties d'alerte inversée
(inchangé, INK-21) et après 300 partiels consécutifs (INK-20). Le journal dit
« mise à jour complète » ou « mise à jour partielle » à chaque affichage.

L2 à L7 ont été faits avec la première version de la PR #11 (décision dans
`controller`), L1 aussi avec la version finale ; le comportement est le même.

Avant chaque ligne, lire les questions de la colonne « Faire » : elles disent
quoi regarder pendant l'essai.

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| L1 | Firmware : carte éteinte, allumer (sur USB, le bouton marche ne coupe pas la carte : débrancher et rebrancher l'USB, ou reset). Regarder : l'écran passe-t-il par le noir avant le message de veille ? Combien de « mise à jour complète » dans le journal ? | Un complet (passage par le noir), puis le message de veille ; journal : « allumage », une « mise à jour complète ». Comme avant l'étape 7. || OK (29/11/2026), redémarrage par le port série (RTS) : « POWERON_RESET », « allumage », un seul complet (647 ms), puis veille profonde. Refait avec la version finale (variante A, `eink_refresh.c`) : complet au démarrage vu et dans le journal. Sur USB, le bouton marche ne coupe pas la carte ; sur batterie, débrancher l'USB ne la redémarre pas. |
| L2 | Depuis la Veille (carte en veille profonde depuis au moins 10 s), un seul cran de molette vers le haut, puis ne plus toucher. Regarder : l'écran passe-t-il par le noir ? Le cran a-t-il réglé la globale (« 00:05 ») ou seulement réveillé la carte ? Combien de temps entre le cran et l'image ? | Journal : « réveil de veille profonde », puis « mise à jour complète » (environ 660 ms, deux mises à jour) ; ensuite des partiels (jauge). Le cran règle la globale. || OK (29/11/2026) : « réveil de veille profonde », cran pris (un cran depuis zéro donne 00:05, pas 01:00 : texte corrigé), complet de 650 ms environ 2 s après le début du réveil (dont ~0,8 s de démarrage), puis partiels. |
| L3 | Même chose avec un appui court sur le bouton sous la molette (rappel). Mêmes questions. | Complet au réveil ; le rappel passe à 01:00 sans révélation (rappel à l'arrêt, INK-15). || OK (29/11/2026) : « réveil ext1 », rappel 0 → 01:00 sans révélation, complet de 652 ms (lu en retard par le Mac), environ 1 s entre l'appui et l'image. |
| L4 | Pendant L2, regarder la suite : jauge, départ du décompte, premières secondes. Un complet apparaît-il ailleurs qu'au réveil ? | Plus aucun complet : crans de la jauge, disparition de la jauge et décompte en partiels (INK-36). || OK (29/11/2026) : uniquement des partiels (325 ms) entre le réveil et l'alerte, réglage de 00:05 à 01:00 compris. |
| L5 | « Premier appui perdu au réveil » (PLAN.md, section 3) : depuis la Veille, un cran de molette, puis un second cran dès que l'écran a changé. Comparer avec avant. Le premier cran est-il pris ? Le second est-il pris, ou perdu pendant le complet ? | Les deux crans sont pris (la tâche de saisie lit les boutons pendant la mise à jour de l'écran). Si le premier cran est perdu, noter si c'est plus ou moins gênant qu'avant : le complet rallonge l'attente de 330 ms. || OK (29/11/2026) : premier cran pris (00:05), complet, second cran pris dès la fin du complet (00:10), aucun perdu ; pas plus gênant qu'avant (Benoît). |
| L6 | Fin d'alerte : globale 1 min, sans rappel ; à la fin, acquitter (appui sur la molette), puis le plus vite possible un cran de molette. Le journal dit-il « réveil de veille profonde » avant le cran ? | Complet à l'entrée de l'alerte, complet à l'acquittement, puis complet au cran qui quitte la Veille. Après le relâchement de l'appui, la carte passe vite en veille profonde : on retombe en général sur L2. La sortie de Veille sans veille profonde est surtout couverte par les tests sur l'hôte (`test_INK_20_full_when_leaving_idle_…`). || OK (29/11/2026) : complets à l'entrée de l'alerte (647 ms), à l'acquittement (648 ms) et au cran suivant ; la carte s'était rendormie dès l'acquittement (« réveil de veille profonde » avant le cran), donc cas L2. Sortie de Veille éveillée couverte par les tests sur l'hôte. |
| L7 | Sur USB, bouton maintenu 3 s (extinction). Regarder : « ÉTEINT », puis le message de veille. | « ÉTEINT » en complet ; sur USB, la carte reste alimentée et repart comme après une coupure : le message de veille est aussi un complet (nouveau, voulu). || OK (29/11/2026), deux fois : « ÉTEINT » en complet, « toujours alimentée (USB) : retour en veille », message de veille en complet, puis veille profonde. *Comportement remplacé le 30/11/2026 : sur USB, la carte dort en affichant « ÉTEINT » jusqu'au bouton marche (N4).* |
| L8 | Facultatif, compilation temporaire non publiée : `CST_DISPLAY_PARTIALS_BEFORE_FULL` à 10 dans `constants.h`. Globale 1:30 (précis : une mise à jour par seconde). Compter dans le journal. Remettre 300 et reflasher après. | Un complet après chaque série de 10 partiels (11e mise à jour) ; pas de trace après le complet. Avec 300, ce serait toutes les 5 min environ en précis. || Non fait (facultatif). |

## Étape 8 du plan : indicateur de batterie

Le CoreInk ne lit que la tension de la batterie (docs/coreink.md, section 3,
« Chargeur et état de charge ») : l'icône en haut à droite a quatre niveaux
(trois, deux, un ou aucun segment), hors Veille seulement (INK-53). La
tension est mesurée au plus une fois par minute ; le journal dit « batterie
… mV, niveau N » (0 inconnu, 1 moins de 10 %, 2 33 %, 3 66 %, 4 pleine). Les
seuils sont provisoires : leur calibrage demanderait une décharge de
plusieurs jours, non faite (point d'attention, docs/EINK.md, section 12).

Avant chaque ligne, lire les questions de la colonne « Faire » : elles disent
quoi regarder pendant l'essai.

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| M1 | Sur USB, depuis la Veille, régler la globale (quelques crans). Regarder le coin haut droit, et le journal. L'icône est-elle nette, à la hauteur de la jauge ? | Icône pleine (trois segments), à droite de la jauge, même hauteur ; journal : « batterie 4 2xx-4 3xx mV, niveau 4 ». | OK (30/11/2026) : trois segments, nets, à la hauteur de la jauge ; dessin assez différent de la jauge pour ne pas les confondre (Benoît). Journal : « batterie 4050 mV, niveau 4 » (sur USB, batterie en charge après la décharge). |
| M2 | Laisser finir ou ramener la globale à zéro, jusqu'au message de veille. | Pas d'icône en Veille. | OK (30/11/2026). Doublon du test sur l'hôte `test_CMD_08_INK_53_no_battery_in_idle` (remarque de Benoît). |
| M3 | Sur USB, globale 3 min sans toucher, en regardant le journal à chaque mesure (une par minute). L'icône change-t-elle ? Y a-t-il une mise à jour de l'écran due à la seule mesure ? | Icône inchangée ; aucune mise à jour en plus de celles du décompte (une image inchangée n'est pas envoyée). | Non fait : couvert sur l'hôte (hystérésis, `test_CMD_08_INK_53_battery_level_hysteresis` ; image inchangée non envoyée, tests INK-20 de l'étape 7). |
| M4 | Débrancher l'USB (sur batterie, la carte ne redémarre pas), régler une globale. Regarder l'icône. | Une icône est affichée (niveau selon la charge, sans doute pleine ou 66 %) ; noter le niveau. Pas de journal sur batterie. | OK (30/11/2026), batterie rechargée : trois segments. |
| M5 | Facultatif : pendant l'alerte de fin (écran inversé), regarder l'icône. | Icône inversée avec le reste de l'écran, segments en blanc. | Non fait : couvert sur l'hôte (`test_CMD_08_INK_52_battery_in_every_state_but_idle`). |

### Décharge pour calibrer les seuils (M6)

Application `test/board/discharge` (mode d'emploi en tête de
`discharge.c`) : elle consomme le plus possible (Wi-Fi qui balaie les canaux,
deux cœurs à 240 MHz, environ 120 mA attendus), vide la batterie de 390 mAh en
3 à 4 h, et note chaque minute la tension au repos (charge arrêtée 3 s) et en
charge, en flash. Sous 3 300 mV au repos, elle s'éteint d'elle-même.

| # | Faire | Attendu | Résultat |
|---|---|---|---|
| M6a | Batterie chargée (LED rouge éteinte), sur USB : `cd test/board/discharge`, `idf.py set-target esp32`, `idf.py -p … -b 115200 build flash monitor`. Regarder l'écran et la console. | Écran « JOURNAL / 0 MESURES » ; console : journal vide, puis la tension de la batterie (4 2xx-4 3xx mV sur USB). | OK (29/11/2026, 23 h) : journal vide, 4 301 mV. Un ancien lecteur de journal tenait le port série (flash en échec, « returned no data ») : l'arrêter. |
| M6b | Fermer la console, débrancher l'USB, appuyer sur la molette. Regarder l'écran pendant 2 min. | « DÉCHARGE / EN COURS », puis chaque minute la tension au repos et la durée (« 0:01 EN COURS »). La carte tiédit un peu. | OK (29/11/2026, vers 23 h 20). |
| M6c | Le soir : noter l'écran (dernière tension et durée, ou « FIN »), puis rebrancher l'USB et ouvrir la console, sans flasher. | Le journal CSV, entre « DÉBUT DU JOURNAL » et « FIN DU JOURNAL » (réécrit toutes les 30 s). Le copier dans `docs/mesures.md`. | Fait (30/11/2026) : 175 mesures, fin « seuil atteint » (2 h 55), copiées dans `docs/mesures.md`. **Écran le matin : « FINIE SUR USB »** : sur batterie, l'extinction par le GPIO 12 n'a pas coupé la carte, qui a continué à consommer (voir M7). |
| M6d | Analyse (Claude) : durée totale = 100 % ; seuils de CST-11 lus au tiers (66 %), aux deux tiers (33 %) et à 90 % (10 %) de la durée, sur la tension au repos. Les inscrire dans `constants.h` et EINK.md, section 11. | Seuils calibrés ; le point d'attention de EINK.md, section 12, est mis à jour. | Fait (30/11/2026) : 4 000, 3 830, 3 750 mV (avant : 3 970, 3 870, 3 790). |
| M7 | Extinction sur batterie, avec le firmware Retimer : batterie chargée, USB débranché, maintenir 3 s le bouton sous la molette, relâcher. Attendre 1 min, puis appuyer brièvement sur la molette. | « ÉTEINT », puis la carte est coupée : la molette ne la réveille pas, seul le bouton marche la rallume. Si la molette la réveille, l'extinction a échoué comme pendant M6 (piste : INT de la BM8563 tirant PWR_TRIG, docs/coreink.md, section 4). | **Échec** (30/11/2026), trois fois : « ÉTEINT », puis retour à l'écran de veille (chemin « toujours alimentée »), sur batterie. Pas le bouton tenu : refait en relâchant dès « ÉTEINT », après une correction qui attend le relâchement. Pas la BM8563 : diagnostic temporaire, INT inactive (GPIO 19 à 1) et registre de contrôle 2 à 0x00, GPIO 12 relu à 0. Piste restante, matérielle : l'élévateur SY7088, désactivé par PS_EN, laisserait passer la batterie vers le 5 V et donc vers le 3,3 V de l'ESP32 (à vérifier). Défaut hors de l'étape 8, suivi à part. **Suite (30/11/2026) : voir N1 à N4.** SY7088 écarté (fiche technique) ; le GPIO 12 à 0 ne coupe pas tant que l'ESP32 tourne ; corrigé par une veille profonde finale (N3). |

### Extinction sur batterie (N)

Suite de M7. Piste (lecture Claude du schéma, 30/11/2026, docs/coreink.md,
section 3) : la sortie série de l'ESP32 (GPIO 1, au repos à 1) alimente la
puce USB (CP2104 sur le schéma, CH9102 sur la carte de Benoît) par sa
broche RXD ; la puce remonte USB_5V, qui fait
conduire Q5 par D19 et R51 et tient la carte allumée. L'élévateur SY7088 est
écarté : sa fiche annonce une déconnexion de la sortie à l'arrêt. Correction
essayée : `power_off` libère le GPIO 1 avant de mettre le GPIO 12 à 0.
Infirmée par N1 (la carte reste alimentée) ; correction retenue : N3.

| # | Étape | Questions | Résultat |
|---|---|---|---|
| N1 | Firmware corrigé, batterie chargée, USB débranché : régler une globale, maintenir 3 s le bouton sous la molette, relâcher. Attendre 1 min, puis appuyer brièvement sur la molette, puis sur le bouton marche. | « ÉTEINT » reste affiché ; la molette ne fait rien ; le bouton marche rallume la carte (écran de veille, démarrage à froid). Si la carte revient à l'écran de veille seule, la piste est fausse. | Extinction réussie en apparence, rallumage échoué (30/11/2026, firmware d2c74bd, GPIO 1 libéré) : « ÉTEINT » reste affiché plus d'une minute, la carte ne revient pas seule à la Veille, la molette haut ne fait rien. Mais le bouton marche ne la rallume pas (appui court puis maintenu), Reset seul non plus ; Reset appuyé en tenant le bouton marche ramène la Veille. Mesure de Benoît : le 3,3 V (broche 6 du bus arrière) **reste à 3,3 V** : la carte n'était pas coupée, l'ESP32 était bloqué. Coupure par Reset : 3,3 V à 0. BAT : 4,3 V. |
| N2 | Sur USB (Mac, console ouverte) : même manœuvre. Puis débrancher l'USB, régler une globale. | Journal « toujours alimentée (USB) », retour à la Veille, la console écrit encore. Après débranchement, la carte reste allumée (maintien rétabli). | OK (30/11/2026, firmware d2c74bd) : sur USB, « ÉTEINT », journal « extinction » puis « toujours alimentée (USB) : retour en veille », retour à la Veille, la console écrit encore. Sur batterie ensuite, la carte reste allumée et décompte. *Comportement remplacé le 30/11/2026 : sur USB, la carte dort en affichant « ÉTEINT » jusqu'au bouton marche (N4).* |

Essai N3, après N1 (Benoît, 30/11/2026) : coupée par le firmware, la carte
ne se rallumait plus par le bouton marche, seulement par un Reset appuyé en
tenant le bouton marche ; coupée par Reset, elle se rallume au bouton.
L'ESP32 restait donc bloqué. Correction : `power_off` finit, comme
M5Stack, par une veille profonde réveillée par le bouton marche.

| # | Étape | Questions | Résultat |
|---|---|---|---|
| N3 | Firmware corrigé (veille profonde), batterie chargée, USB débranché : régler une globale, maintenir 3 s le bouton sous la molette, relâcher. Attendre 1 min, molette haut, puis maintenir le bouton marche 2 s. Recommencer deux fois. | « ÉTEINT » reste ; la molette ne fait rien ; le bouton marche rallume la carte à chaque fois (rafraîchissement complet, Veille), sans Reset. | OK (30/11/2026, firmware 25f2fa1), 3 essais sur 3 sur batterie : « ÉTEINT » affiché, le 3,3 V tombe à 0, la molette haut ne fait rien, le bouton marche rallume la carte (3,3 V de retour, Veille) sans Reset. |
| N4 | Sur USB : même extinction, attendre 10 s, puis appuyer sur le bouton marche. | « ÉTEINT » reste affiché tant qu'on n'appuie pas (la carte dort) ; l'appui ramène la Veille ; journal « extinction », puis « allumage ». | OK (30/11/2026) : sur USB, « ÉTEINT » reste affiché (la carte dort), le bouton marche ramène la Veille. Journal : « extinction » à 18:39:20, réveil par le bouton à 18:39:32, puis « allumage ». Le 3,3 V reste à 3,3 V : l'USB alimente, attendu. |

Réserves : la décharge à ~120 mA est bien plus rapide que l'usage réel
(quelques mA), ce qui abaisse un peu la courbe ; la tension au repos après
3 s n'est pas tout à fait la tension à vide. Les seuils obtenus restent bien
meilleurs que la courbe typique.

## Soirée suivante : alimentation et horloge BM8563 (propositions, à valider par Benoît)

Issues de la lecture du schéma du 24 novembre 2026 (`coreink.md`, sections 3,
4 et 6). F1 et F2 sont faites (voir l'étape 9 ci-dessous) ; les autres restent à
valider. Elles servent à décider des options A, B et C de
`coreink.md`, section 4, « La BM8563 ». Un montage de mesure du courant sur la batterie est
nécessaire pour F5 (multimètre en série, ou sonde de courant).

| # | Faire | Attendu / à noter | Résultat |
|---|---|---|---|
| F1 | Lire l'heure et le drapeau d'alarme du BM8563 par I²C (adresse 0x51), programmer une alarme à 1 minute, **effacer le drapeau**, puis éteindre par `power_off` (GPIO 12 à 0, puis veille profonde ; docs/coreink.md, section 3, « À retenir pour l'extinction »). | La carte se rallume-t-elle à la minute ? Durée du redémarrage à froid ? | **OK** (2/12/2026, `rtc_alarm`, batterie, USB débranché) : la carte éteinte (3,3 V à 0) se rallume seule à 06:56:00, à la seconde de l'alarme, 28 s après l'extinction. Démarrage à froid : moins d'une seconde avant la première lecture de l'heure. Au démarrage, AF=1 et INT=0. |
| F2 | Comme F1, **sans effacer le drapeau** avant l'extinction. | Déduction du schéma : INT maintient PWR_TRIG bas et la carte ne s'éteint pas. Confirmé ou non ? | **Confirmé** (2/12/2026) : drapeau levé, le 3,3 V reste à 3,3 V à 1 et à 5 min : la carte ne s'éteint pas. Plusieurs appuis sur Reset pour la relancer. Le firmware doit donc effacer le drapeau (et le vérifier) avant chaque extinction. |
| F3 | Carte éteinte complètement, tourner la molette haut, puis bas. | Pas de réveil attendu : seuls le bouton marche et l'alarme rallument. | |
| F4 | Alarme ou minuterie du BM8563, ESP32 en veille légère, écoute de GPIO 19. | Réveil à l'échéance ? Durée mesurée. En veille profonde, pas de réveil attendu (GPIO 19 n'est pas RTC). | |
| F5 | Mesurer le courant sur batterie : veille profonde, veille légère, décompte actif, extinction complète avec alarme programmée. | Tableau en µA. Comparer à ~230 µA (veille profonde) et quelques µA (extinction) calculés ; vérifier le pont de batterie (coupé carte éteinte ?), le chargeur et le courant de repos des convertisseurs. | |
| F6 | Mesurer la dérive de l'horloge lente 8MD256 sur 30 minutes, à température ambiante puis dans un endroit plus chaud (hors UV, jamais près d'une flamme). | Écart en secondes, par température. | |
| F7 | Rôle de la branche USB_5V → D19 → R51 : brancher l'USB carte éteinte. | La carte s'allume-t-elle seule ? | |
| F8 | Compter les rafraîchissements de l'écran (complets et partiels) pendant plusieurs jours, et photographier le contraste (blanc, puis noir) avant et après plusieurs heures de décompte. | Compteur affiché au diagnostic ; traces ou perte de contraste. | |

### Étape 9 : essais de l'alarme du BM8563 (F1, F2, G, V)

Application `test/board/rtc_alarm` (`idf.py set-target esp32`, `build flash
monitor`). Elle écrit chaque événement, daté par le BM8563, dans un journal en
flash (30 lignes) : un redémarrage ne le perd pas. Sur batterie, on le relit en
rebranchant l'USB et en ouvrant la console (la carte redémarre et réécrit le
journal). L'écran donne l'état principal. Choix de l'essai au démarrage :
molette haut = F1, molette bas = F2, appui molette = G, bouton au-dessus de
l'écran = V. L'alarme se déclenche à la minute suivante.

Faire F1, F2 et G **sur batterie, USB débranché** (sur USB, `power_off` ne coupe
rien), puis G de nouveau sur USB. Mesurer à chaque fois le 3,3 V (broche 6 du
bus arrière) quand la carte devrait être éteinte.

Les lignes F1 et F2 du tableau suivant sont le mode d'emploi des essais F1 et F2
de la section précédente, dont les résultats sont inscrits là-haut.

| # | Faire | Attendu / à noter | Résultat |
|---|---|---|---|
| F1 | Lancer F1, débrancher l'USB si besoin, attendre 1 à 2 min. | Écran : « F1 ALARME ». Le 3,3 V tombe à 0, puis la carte se rallume seule à la minute (écran « ALARME RECUE »). Noter le délai et la ligne « DÉMARRAGE cause=… AF=… » du journal. | |
| F2 | Lancer F2, attendre l'alarme (écran « F2 ETEINT »). | Hypothèse : INT tient PWR_TRIG bas, la carte **ne s'éteint pas** (3,3 V reste à 3,3 V). Noter 3,3 V à 1 puis 5 min, et si un bouton ou le reset la rend. | |
| G | Lancer G (compteur de 150 s, alarme à +1 min) : la carte est allumée quand l'alarme sonne. | Le compteur continue-t-il, ou la carte redémarre-t-elle (le journal montre alors un deuxième « DÉMARRAGE », et le compteur repart de zéro) ? Noter INT et le drapeau, avant et après. Refaire sur USB. | |
| V | Lancer V, attendre 2 min, puis réveiller par la molette haut. | La carte reste endormie (GPIO 19 n'est pas RTC) ; au réveil, le journal montre AF=1, donc INT est resté à 0 : le coût est celui de R37/R38 (coreink.md, section 6). | |

Résultats du 2 décembre 2026 (batterie, USB débranché ; carte flashée avec le
commit 7ce963b) : **F1 OK, F2 confirmé, G OK** (tableau de F1 et F2 ci-dessus).
**G** : l'alarme lève AF à 60 s pendant la « mesure » de 150 s ; le compteur
continue sans redémarrer, le 3,3 V reste à 3,3 V, l'écran finit sur « G FINI SANS
REDEMARRAGE ». Aucun son : l'application n'a pas de buzzer, « sonner » veut
dire que le drapeau se lève. **V non fait** : avec une alarme armée seulement
à l'extinction (docs/coreink.md, section 4), la Veille n'est jamais concernée ;
à faire si l'on veut chiffrer la consommation d'INT à 0 en veille profonde
(F5). Observation hors essai : au premier démarrage après flashage, AF=1 et
INT=0 sans alarme armée (non expliqué ; hypothèse : registres d'alarme à leur
valeur d'origine). Par précaution, la mise en œuvre future réécrit les
registres d'alarme à chaque démarrage.

**Relire le journal** (`rtc_alarm`) : il est en flash, donc rien ne se perd
quand la carte s'éteint, mais **flasher le remet à zéro** : le relire avant de
reflasher. Sur batterie, rebrancher l'USB puis ouvrir la console série ; avec
pyserial, l'ouverture du port ne redémarre pas toujours la carte, il faut une
impulsion sur RTS (le script de la session Mac le fait). Chaque relecture ajoute
une entrée « DÉMARRAGE » parasite, à ignorer. **Heure du BM8563** : si elle est
non fiable (bit VL), l'application la règle à 20:00:00 (30/11/2026), pas à
l'heure de compilation : elle n'a donc aucun rapport avec l'heure de
Bruxelles ou UTC, seule compte sa progression. Les lignes de F2 et G sont
celles des observations de Benoît ; les entrées du journal restent à relire pour
les archiver. **G reste à refaire sur USB** (essai de la carte allumée sur USB, où
l'alarme ne devrait rien changer non plus).

Si G avait montré un redémarrage, une alarme quotidienne aurait pu interrompre
une mesure ; ce n'est pas le cas, mais l'alarme ne sera de toute façon armée
qu'à l'extinction.

## Itération machine à états, étape 2 : saisie (INK-61, INK-71, INK-72)

Nouveau seulement ; les vérifications d'entrée des campagnes précédentes ne
sont pas rejouées (PLAN.md). P et le relâchement sont lus et transmis, mais la
machine qui les emploie vient à l'étape 3 : l'écran ne doit donc rien montrer
de plus qu'avant.

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| S2-1 | Firmware en Veille légère (globale réglée, décompte lancé), journal série ouvert : appuyer sur le bouton au-dessus de l'écran. | La carte se réveille (veille légère) ; le journal montre « P (dernier programme) » puis « relâché » ; aucun effet à l'écran. | Lecture de P OK (6/12/2026, 5bc097b, décompte de 4:00) : « P (dernier programme) » puis « relâché » 0,4 s plus tard, aucun effet à l'écran. Le réveil de la veille légère par P n'est pas distingué : la carte était éveillée en décompte (S2-1b). |
| S2-2 | Décompte en cours : tenir le bouton marche 3 s, puis plus longtemps (10 s). | Pas d'extinction, pas d'écran « ÉTEINT » ; la carte reste allumée ; le relâchement apparaît au journal. | OK (6/12/2026, 5bc097b) : bouton tenu plus de 8 s (journal : de 19:07:28 à 19:07:36), pas d'extinction ni d'écran « ÉTEINT », « relâché » au journal. L'appui lance un rappel (comportement actuel, l'étape 3 le change). |
| S2-1b | Décompte long (30 min : l'écran ne change qu'une fois par minute, la carte dort en veille légère entre deux mises à jour). Attendre la fin d'une mise à jour, puis un appui sur le bouton au-dessus de l'écran. | Le journal montre « P (dernier programme) » aussitôt (moins de 100 ms), sans attendre la mise à jour suivante : P réveille la veille légère. | Premier essai (6/12/2026) : essai non valable. Après l'acquittement de la fin, la carte est en Veille (veille profonde, écran « Retimer en veille ») : P, qui ne réveille pas la veille profonde (docs/coreink.md, section 4), n'a eu aucun effet, comme prévu. La veille légère n'existe qu'en décompte. Second essai OK (6/12/2026, 5bc097b, décompte de 30 min) : carte endormie depuis la dernière partielle (19:14:36, aucun signe de vie pendant 24,5 s), puis « P (dernier programme) » à 19:15:01,164 (38 ms de carte après la partielle du réveil), « relâché » 0,4 s plus tard, puis la carte se rendort et le décompte continue : P réveille la veille légère aussitôt. |

## Itération machine à états, étape 3 : réglage et décompte (INK-60 à INK-65, INK-73)

Nouveau seulement ; les vérifications des campagnes précédentes ne sont pas
rejouées (PLAN.md). La logique est testée sur l'hôte ; il reste à voir sur la
carte ce que les tests ne montrent pas. Au démarrage, la carte est maintenant en
ZÉRO (`00:00` / `00:00`, éveillée, sans jauge) : elle ne passe en Veille qu'après
2 min sans action. Les écarts aux comportements précédents (P sans effet, pas de
dépassement ni de lune) sont ceux des étapes 4 à 6.

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| S3-1 | Allumer (Reset) : écran de départ. | `00:00` / `00:00` sans jauge, avec la batterie ; pas d'écran « EN VEILLE ». | OK (12/12/2026) |
| S3-2 | Depuis ZÉRO, tenir la molette haut 6 s (valeur qui monte). | Pas de jauge pendant que la molette est tenue (INK-62). | OK (12/12/2026) |
| S3-3 | Relâcher. | La jauge apparaît vide, puis un cran par seconde, puis le décompte part (4 s). | OK (12/12/2026) |
| S3-4 | Depuis ZÉRO, tenir le bouton R 3 s. | Rappel 1:00 et globale 2:00, sans jauge tant qu'il est tenu, jauge au relâchement. | OK (12/12/2026) |
| S3-5 | Appuyer sur R plusieurs fois (réglage lié), puis une fois sur la molette haut. | Chaque appui monte le rappel et fait la globale double ; la molette sort du réglage lié (globale réglable seule). | OK (12/12/2026) |
| S3-6 | Décompte en cours sous 2 min, appuyer sur la molette haut. | La valeur se règle tout de suite, le temps cesse de s'écouler ; la jauge au relâchement, puis le décompte reprend de la valeur réglée. | OK (12/12/2026) |
| S3-7 | Décompte à plus de 20 min, un cran de molette. | Les secondes apparaissent (15 s après le relâchement), sans régler ni suspendre ; un second appui règle. | OK (12/12/2026) |
| S3-8 | Rappel sonnant (alerte), un cran de molette (globale en niveau partiel), puis A. | Les secondes apparaissent, l'alerte reste ; A l'acquitte. | OK (12/12/2026) |
| S3-9 | Depuis ZÉRO, plusieurs chiquenaudes rapides sur la molette (haut puis bas). | La valeur change sans que la barre reste affichée ; une seconde après la dernière, la barre apparaît vide, puis monte d'un cran par seconde ; le décompte part 4 s après le relâchement. | OK (12/12/2026) |

## Étape 4 du plan (itération du 6 décembre 2026) : dépassement et chronomètre

Nouveau seulement : la cloche et le chronomètre en B/N, les niveaux du
chronomètre, les actions qui ramènent à ZÉRO et le passage en Veille au bout de
10 min (CST-10). La sonnerie de fin, l'inversion des alertes et leurs
rafraîchissements complets (E7, G4) ne sont pas rejoués : on vérifie seulement
qu'ils n'ont pas bougé. Au bout de CST-10, l'écran reste figé sur « >10:00 »
(sans lune : elle vient à l'étape 5) et la carte entre en veille profonde.

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| S4-1 | Globale 10 s sans rappel. À l'échéance, regarder l'écran. | Sonnerie de fin ; écran entier en B/N : `00:00` en haut, une cloche à gauche et `00:00`, `00:01`… à droite, une mise à jour par seconde. Un seul complet à l'entrée. La cloche est reconnaissable à 1 m, le chronomètre lisible. | OK (12/12/2026). |
| S4-2 | Laisser tourner le chronomètre jusqu'à 1:10. | Précis jusqu'à `00:59`, puis `01:0-`, `01:1-` : une mise à jour toutes les 10 s (journal) ; jamais `01:00` avant la minute pleine. | OK (12/12/2026). |
| S4-3 | Continuer jusqu'à 5:10. | `04:5-`, puis `05:--` à 5:00 pile ; une mise à jour par minute ensuite. | OK (12/12/2026). |
| S4-4 | À 9:00, 9:50, puis 10:00. | `09:--` jusqu'à 9:59 ; à 10:00, `>10:00` lisible dans l'espace de droite, écran figé (B/N), pas de nouveau complet ; la carte entre en veille profonde. | OK (12/12/2026). |
| S4-5 | Depuis la veille profonde de S4-4 : molette haut. | La carte se réveille et règle (comportement de l'étape 5 à venir : la lune et le retour à ZÉRO sans réglage). | Reporté à l'étape 5 : repris par S5-3. |
| S4-6 | Refaire S4-1, puis un appui sur la molette (A) pendant le chronomètre. | Retour à `00:00` / `00:00` en N/B (un complet à la sortie), sans rien régler. | OK (12/12/2026). |
| S4-7 | Refaire S4-1, puis tenir la molette haut 2 s pendant le chronomètre. | Retour à ZÉRO à l'appui ; la valeur ne monte pas pendant que la molette est tenue (ETA-27) ; un nouvel appui règle. | OK (12/12/2026) : journal : retour à ZÉRO à l'appui, molette tenue 3,7 s sans réglage, un seul complet, nouvel appui règle. |
| S4-8 | Refaire S4-1, puis la molette bas, puis (nouvel essai) le bouton R. | Même retour à ZÉRO sans réglage dans les deux cas (R : pas de réglage lié). | OK (12/12/2026). |
| S4-9 | Rappel sonnant, globale arrivant à l'échéance sans acquitter le rappel. | La fin sonne ; la zone du rappel devient cloche et chronomètre ; plus d'alerte de rappel (ECH-04). | OK (12/12/2026). |
| S4-10 | Regarder la batterie pendant le dépassement. | L'icône de batterie reste affichée, en blanc sur noir (INK-70). | OK (12/12/2026). |

## Étape 5 du plan (itération du 6 décembre 2026) : veille assumée

À observer : INK-66, INK-68, INK-70, et S4-5 reporté de l'étape 4. Ne sont pas
rejoués : sonnerie, inversion des alertes, extinction par veille profonde.
Flashage depuis une version poussée sur GitHub.

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| S5-1 | Allumer, ne toucher à rien pendant CST-02 (2 min). | L'écran reste figé sur `00:00` / `00:00` ; le croissant de lune remplace « RAPPEL » à gauche de la zone du rappel ; l'icône de batterie reste ; plus de message « RETIMER EN VEILLE » ; la carte entre en veille profonde. | OK (12/12/2026) : écran figé, lune et batterie visibles, pas de message de veille ; journal : veille 2 min après le démarrage, un partiel de 324 ms, puis veille profonde. |
| S5-2 | Depuis S5-1 : molette haut. | La carte se réveille, ramène à `00:00` / `00:00` (« RAPPEL » revient), **sans rien régler** ; un complet au réveil. | OK (12/12/2026) à l'œil (complet, « RAPPEL » revenu, `00:00` / `00:00`) ; ce réveil n'est pas dans le journal, repris par S5-3 et S5-4. |
| S5-3 | Refaire S4-1 (globale 10 s) et laisser passer CST-10 (10 min ; durée réduite en essai). Puis molette haut. | À CST-10 : `>10:00` figé en B/N, lune à la place de la cloche. Molette haut : retour à `00:00` sans réglage. (Reprend S4-5.) | OK (12/12/2026) : sonnerie de fin, `>10:00` figé avec la lune à 10 min pile (état 9 → 10, sans complet), réveil par la molette (10 → 0) sans réglage ; journal concordant. |
| S5-4 | Depuis une veille : bouton R (sous la molette). | Même réveil, sans réglage lié (pas de 1:00 / 2:00). | OK (12/12/2026) : réveil par R, état 10 → 0, globale à 0, pas de réglage lié. |
| S5-5 | Aussitôt après le réveil (S5-2), un cran de molette haut, puis P (bouton au-dessus de l'écran). | Le cran règle (00:05) ; P n'a pas d'effet de plus (pas encore de programme mémorisé avant l'étape 6). | OK (12/12/2026) : `00:05` réglé, P sans effet, sonnerie puis retour à `00:00` ; la carte était déjà éveillée (28 s après le réveil), sans conséquence. |
| S5-6 | Depuis une veille : molette bas, appui sur la molette, P. | La carte ne se réveille pas (limite du matériel, coreink.md section 4) ; l'écran ne change pas. | OK (12/12/2026) : molette bas, appui et P ne réveillent pas ; lune inchangée ; aucun réveil au journal. |
| S5-7 | Tenir la molette haut 3 s depuis une veille. | Un seul réveil, aucun réglage pendant que la molette est tenue ; le cran suivant règle. | OK (12/12/2026) à l'œil : un seul réveil, rien de réglé pendant que la molette est tenue, le cran suivant règle `00:05`. |

## Étape 6 du plan (itération du 6 décembre 2026) : dernier programme

À observer : DEM-07, CMD-09, ERR-09, ETA-32, INK-72 (mémorisation en NVS).
Ne sont pas rejoués : sonnerie, jauge, veille. Flashage depuis une version
poussée sur GitHub. Carte neuve ou NVS vide pour S6-1 (effacer la flash si
besoin : `idf.py erase-flash`, puis flasher).

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| S6-1 | Carte à NVS vide : appuyer sur P (bouton au-dessus de l'écran) en ZÉRO. | Aucun programme : `00:00` / `00:00`, retour à ZÉRO au relâchement ; aucun écran de jauge. | OK (12/12/2026) : `00:00` / `00:00`, pas de jauge, ni décompte ni sonnerie. |
| S6-2 | Régler 00:20 avec un rappel de 5 s (ou un programme court), laisser partir le décompte, puis arrêter par la molette bas jusqu'à ZÉRO. Appuyer sur P. | Le programme réglé revient (globale et rappel), la jauge part au relâchement, puis le décompte repart (ETA-32). Journal : une ligne « dernier programme mémorisé » au premier départ. | OK (12/12/2026) : le programme (00:20 sans rappel) revient, jauge puis départ ; une seule mémorisation au journal. |
| S6-3 | Pendant un décompte, régler la globale (suspension), laisser reprendre. | Pas de nouvelle ligne « dernier programme mémorisé » (reprise, pas premier départ). | OK (12/12/2026) : programme 02:00 / 01:00 ; globale modifiée en décompte (01:45), reprise sans nouvelle mémorisation ; après un Reset, 02:00 revient, pas 01:45. |
| S6-4 | Laisser finir un décompte (dépassement), puis P. | Le chronomètre s'arrête, le dernier programme revient, la jauge part : la gaufre suivante en un appui. | OK (12/12/2026) : le chronomètre s'arrête, le programme revient avec la jauge et le décompte repart ; journal concordant. |
| S6-5 | Appuyer sur Reset, puis P en ZÉRO. | Le programme survit au Reset (ERR-09). | OK (12/12/2026) : le programme survit au Reset (relu depuis la flash) ; journal concordant. |
| S6-6 | Laisser la carte s'éteindre ou la débrancher (batterie et USB), la rallumer, puis P. | Le programme survit à l'extinction et à la coupure (ERR-09). | OK (12/12/2026) pour la veille profonde (2 min à zéro, réveil molette haut, P recharge le programme). Coupure complète d'alimentation non essayée (USB et batterie branchés) : le Reset de S6-5 couvre la relecture depuis la flash ; l'extinction réelle viendra à l'étape 7. |
| S6-7 | En DÉMARRAGE (jauge visible, avant le départ), P ; puis P pendant le décompte (hors dépassement). | En DÉMARRAGE : le programme remplace les valeurs. En décompte : aucun effet. | OK (12/12/2026) : en DÉMARRAGE, P remplace 00:10 par 02:00 / 01:00 ; le second P pendant le décompte est sans effet (couvert aussi par les tests sur l'hôte). |

## Étape 7 du plan (itération du 6 décembre 2026) : extinction automatique

À observer : ETA-23, ETA-29, ETA-30, ETA-33, CST-12, INK-69, INK-71. Ne sont pas
rejoués : la veille profonde et ses réveils par la molette haut et le bouton R
(S5), le dernier programme (S6), l'extinction « sèche » par `power_off` (essais
M7 et N1 à N4 de l'itération précédente, qui valent pour sa séquence). Flashage
depuis une version poussée sur GitHub. Les durées sont réelles (2 min de ZÉRO,
puis 28 min de VEILLE : l'arrêt vient 30 min après la dernière action, CST-12) ; une version d'essai à durées réduites ne se flashe pas
sans l'accord de Benoît (consigne du 12 décembre 2026). Questions à poser
avant chaque essai : l'écran d'arrêt est-il lisible de loin ? le symbole
à droite, près du bouton marche, dit-il bien que ce bouton rallume ? l'écran garde-t-il l'image sans
alimentation ?

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| S7-1 | **Cycle sur batterie** (USB débranché, allumé par le bouton marche). Régler 00:10 sans rappel, laisser sonner et ne pas acquitter ; poser les pointes du multimètre sur 3V3 / GND (vérifier environ 3,3 V allumée) ; ne plus toucher à rien. | Fin du décompte : sonnerie, cloche et chronomètre ; à 10 min `>10:00` et la lune (VEILLE, S7-5) ; **30 min après la fin du décompte** : un complet, écran d'arrêt (`00:00`, symbole de veille à droite, pas de batterie), net et lisible de loin, LED éteinte ; **3V3 à 0 V** (coupure complète, ETA-23). | OK (12/12/2026, batterie, version 7e14b76) : `00:10`, sonnerie, dépassement sans acquittement, écran d'arrêt à l'heure, 3V3 mesuré à 3,3 V puis 0 V à l'arrêt puis 3,3 V au rallumage (coupure complète prouvée ; une première mesure à 0 V était aux mauvaises bornes). Écran lisible et net (la flèche d'abord prévue a été remplacée par le symbole seul, aligné à droite sur `00:00`, sur demande de Benoît). |
| S7-2 | Depuis S7-1 (carte éteinte) : bouton marche, appui bref. | Démarrage à froid : passage par le noir, `00:00` / `00:00` ; 3V3 revient à 3,3 V ; rien de réglé (ETA-30). | OK (12/12/2026) : rallumage normal, rien de réglé (carte rallumée une première fois après un arrêt non mesuré). |
| S7-3 | Dans la foulée de S7-2 (ou de S7-1) : bouton marche **tenu 3 s**, carte éteinte ; puis P (bouton au-dessus de l'écran). | La carte s'allume à `00:00` sans s'éteindre pendant le maintien, rien ne se règle (INK-71). P recharge le programme 00:10 : il a survécu à l'extinction complète (ERR-09, DEM-07). | OK pour P (12/12/2026) : le programme 00:10 revient après l'extinction complète (ERR-09, DEM-07). Maintien de 3 s : non essayé séparément (le code d'extinction manuelle a été retiré à l'étape 2, couvert par les essais S2). |
| S7-4 | Réveil de la VEILLE avant l'arrêt, ZÉRO : repoussé de 30 min (ETA-33, cas e) ; commande sans effet en ZÉRO (ETA-33, S7-9). | Couverts par des tests sur l'hôte (`test_ETA_33_*`) ; pas d'essai sur la carte (aucun mécanisme matériel nouveau). | Retiré le 12/12/2026 (Benoît : trop long, fusion des essais proches). |
| S7-6 | Sur USB (câble branché), laisser le cycle d'arrêt (30 min depuis le dernier geste), avec le journal lu par le Mac. | L'écran d'arrêt s'affiche, journal « arrêt » ; la carte ne peut pas être coupée : elle dort. Le bouton marche la rallume à ZÉRO, sans rien régler. | OK (12/12/2026, USB) : arrêt 30 min après le démarrage (journal : réveil par la minuterie à 21:33:59, complet, « arrêt », « extinction »), écran d'arrêt affiché, la carte dort. |
| S7-7 | Carte éteinte après S7-1 (sur batterie), brancher puis débrancher l'USB. (Cas limite jamais essayé, coreink.md, section 4.) | À noter : la carte reste éteinte ou redémarre à ZÉRO ; dans les deux cas, le bouton marche la rallume à ZÉRO. | OK (12/12/2026) : l'écran d'arrêt reste net au débranchement ; au rebranchement sur le Mac, la carte redémarre à froid sur `00:00` / `00:00`, puis elle réagit à la molette. Ce redémarrage vient de l'ouverture du port série par le Mac (RTS, journal), pas de l'USB : branchée sur un chargeur, la carte ne redémarre pas (constaté par Benoît le 12/12/2026), donc un décompte en cours n'est pas perdu au branchement d'un chargeur. |

### Étape 8 (itération en cours) : complet toutes les 24 h (INK-22, INK-23)

Nouveau seulement : les essais F1, F2 et G de l'alarme ne sont pas rejoués.
Version d'essai **à durées réduites** : flasher depuis une version poussée
sur GitHub, compilée avec `-DRETIMER_FAST_TIMINGS` (`idf.py
-DCMAKE_C_FLAGS=-DRETIMER_FAST_TIMINGS build`) : Veille après 15 s sans action
(CST-02), dépassement de 20 s (CST-10), arrêt 60 s après la dernière action
(CST-12), alarme du complet 3 min après l'extinction ; une version à durées
réelles n'est pas essayée : l'essai de 24 h réelles n'a pas lieu (décision de Benoît, 12/12/2026) ; le journal des rafraîchissements (INK-23) garde les heures d'armement et de réveil, relues après quelques jours d'usage en cuisine, à la fin des itérations. Batterie, USB
débranché, journal lu sur la console au démarrage suivant. Questions à poser
avant chaque essai : l'écran d'arrêt reste-t-il identique après le
rafraîchissement ? la carte se rééteint-elle bien (3V3 à 0 V) ? le journal
dit-il ce qui s'est passé ?

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| S8-0 | **Avant tout**, application `rtc_alarm` (essai H, bouton marche) : armer l'alarme quotidienne sur la minute en cours, observer 3 min ; à faire deux fois, vers la seconde 05 puis vers la seconde 55 d'une minute. | Le journal dit si AF se lève aussitôt, à la minute suivante, ou jamais en 3 min (donc 24 h plus tard). Tranche si « 24 h moins une minute » (`rtc_alarm_target`) est nécessaire. | Seconde 05 (12/12/2026, USB, `rtc_alarm`, 343ca90) : alarme armée sur la minute en cours à 23:31:06, AF levé à 23:31:07 : elle se déclenche **aussitôt**, donc la minute précédente (24 h moins une minute) est nécessaire. Second essai (carte à 23:32:43, fin de minute) : armée à 23:32:43, AF levé à 23:32:44 : même résultat. |
| S8-1 | Allumer, laisser arriver l'arrêt (60 s avec la version d'essai), USB débranché, multimètre sur 3V3 / GND. | Écran d'arrêt ; 3V3 à 0 V. Au démarrage suivant, le journal contient « alarme armée ». | OK sans multimètre (12/12/2026, d17b0d2, durées réduites) : écran d'arrêt 22:14:45, journal « alarme armée » 4 281 mV. |
| S8-2 | Attendre l'alarme (3 min après l'extinction). | La carte se rallume seule, **complet** de l'écran d'arrêt, sans son ni LED ; 3V3 revient à 0 V en moins de 5 s ; l'écran reste identique. | OK (12/12/2026, batterie, d17b0d2) : complet seul à 22:17:15 pour un arrêt à 22:14:45, alarme +3 min tombée sur la minute entière (2 min 21 s après l'armement) ; sans son ni LED, image identique ; multimètre non fait. |
| S8-3 | Relire le journal (bouton marche, ouvrir la console). | Entrées : armée, réveil par l'alarme (complet fait, batterie en mV), armée ; aucune anomalie. | OK (12/12/2026) : armée 23:36:39 (4 281 mV), réveil par l'alarme complet fait 23:39:00 (4 286 mV), réarmée 23:39:01 ; aucune anomalie. |
| S8-4 | Répéter S8-2 deux fois de suite, puis appuyer sur le bouton marche pendant la fenêtre éteinte. | Les cycles se répètent ; l'appui allume normalement à `00:00`, rien de réglé, pas de rafraîchissement silencieux. | OK (12/12/2026) : deux réveils (23:48:00, 23:51:00), complet fait, réarmés à chaque fois ; le bouton marche rallume à 00:00 sans programme, sans rafraîchissement silencieux ; batterie 4 276 à 4 306 mV. |
| S8-5 | Seuil de batterie (`CST_BATTERY_10_MV`). | Couvert par un test sur l'hôte (`test_INK_22_low_battery_skips_refresh_and_rearm`) ; pas d'essai sur la carte : relever le seuil empêcherait aussi d'armer l'alarme à l'arrêt (même décision), donc le réveil avec batterie faible ne s'observerait pas, et on ne vide pas la batterie. | Retiré le 12/12/2026 (Benoît : pas de décharge pour un essai). |
| S8-6 | Sur USB (câble branché), laisser l'arrêt, attendre plus que la période d'essai. | Rien ne se rafraîchit (la carte dort) ; le bouton marche rallume normalement ; journal : « alarme manquée ». | OK (12/12/2026, USB, d17b0d2) : écran immobile, pas de clignotement ; journal : alarme armée à 23:53:58, « alarme manquée (AF levé) » à 23:57:57 au rallumage, aucun complet entre les deux ; le bouton marche rallume à 00:00. |

### Étapes 9 et 11 (itération en cours) : contrôle après la sortie de la logique de `main`

Le second commit de la PR #28 déplace dans des composants testés la séquence
de la RTC (`refresh_sequence.c`) et le choix de la veille (`controller_wait`),
sans changer le comportement. Contrôle court, environ 10 min, version
**à durées réduites** (`-DRETIMER_FAST_TIMINGS`, commit 841e2bb, feu vert de
Benoît le 12/12/2026) : Veille après 15 s, dépassement de 20 s, arrêt 60 s
après la dernière action, alarme 3 min après l'extinction. Rien d'autre n'est
rejoué. Questions avant chaque essai : la carte passe-t-elle en Veille, puis
s'éteint-elle, à l'heure ? le journal dit-il la même chose qu'aux essais S8 ?

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| T9-1 | Sur USB, journal ouvert. Régler `00:10`, laisser sonner sans acquitter ; après la lune, molette haut. | Dépassement, puis `>10:00` et la lune au bout de 20 s (journal « veille profonde ») ; la molette haut réveille seulement, `00:00` / `00:00`. | OK le 12/12/2026 (version 018dc4b, durées réduites) : sonnerie à 23:35:30, veille profonde à 23:35:50, réveil à 23:35:52 sur `00:00` / `00:00` ; 4 306 mV. |
| T9-2 | Sur batterie, USB débranché : ne plus toucher. | Écran d'arrêt 60 s après la dernière action ; environ 3 min plus tard, un complet seul, sans son, puis la carte se rééteint. | OK le 12/12/2026 (version 018dc4b, durées réduites) : écran d'arrêt puis complet seul 3 min après, sans son ; journal : alarme armée (4 286 mV), réveil par l'alarme et complet fait, alarme réarmée. |
| T9-3 | Bouton marche, puis ouvrir la console. | Rallumage à `00:00` ; journal : « alarme armée », « réveil par l'alarme, complet fait », « alarme armée », sans anomalie. | OK le 12/12/2026 : rallumage à `00:00`, séquence attendue au journal, 4 296 mV. Une « alarme manquée » plus ancienne (carte à l'arrêt sur USB avant T9-1) est le cas connu de S8-6, pas un défaut. |

## Étape 1 du plan (itération consommation) : veille légère pendant la mise à jour de l'écran

Version normale (durées d'usage), USB branché, journal ouvert. Rien d'autre
n'est rejoué. Questions avant chaque essai : l'écran se met-il à jour aussi
vite qu'avant (~325 ms un partiel, ~650 ms un complet, lignes « dessin » du
journal) ? la molette et les boutons sont-ils lus pendant une mise à jour ?

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| C1-1 | Régler `05:00` puis lancer ; relever dans le journal la durée de plusieurs partiels et du complet d'allumage. | Partiel ~325 ms, complet ~650 ms, comme avant ; pas d'« BUSY toujours actif ». | OK le 19/12/2026 (2510a68, USB) : complet d'allumage 649 ms ; 108 partiels de 322 à 325 ms ; aucun « BUSY toujours actif », aucune ligne d'erreur. |
| C1-2 | Tourner la molette cran par cran, vite, en continu pendant 30 s au réglage, puis en décompte. | Aucun cran perdu : l'affichage suit chaque cran. | OK le 19/12/2026 : ~70 redessins au réglage, chacun avec la nouvelle valeur ; Benoît : l'écran réagit bien, rien de perdu à l'écran. |
| C1-3 | Pendant un décompte, appuyer sur P (bouton au-dessus de l'écran) et sur R (sous la molette) pendant une mise à jour. | Les deux appuis sont pris, un seul effet chacun. | OK le 19/12/2026 : P deux fois à ~1,2 s d'écart et R, chacun pris une fois, un seul effet ; le journal ne dit pas si l'appui tombait pendant une mise à jour. |
| C1-4 | Maintenir la molette (répétition) puis relâcher. | Répétition et accélération comme avant ; rien de bloqué après le relâchement. | OK le 19/12/2026 : accélération normale (~340 ms par pas), relâchement puis lancement, rien de bloqué ; le décompte tourne. |

## Étape 2 du plan (itération consommation) : contrôleur de l'écran endormi entre deux mises à jour

Une seule manipulation : version normale (durées d'usage), USB branché,
journal ouvert, carte allumée au bouton marche. Les veilles, l'extinction et
la lecture des commandes pendant une mise à jour (C1) ne sont pas rejouées :
les séquences du contrôleur, le repos au calme et l'attente de BUSY sont
testés sur l'hôte (`test_eink_controller.c`, `test_controller.c`,
`test_eink_wait.c`).

Premier passage (42b0b85, pompes éteintes après chaque mise à jour), arrêté
après C2-2 :

| N° | Manipulation | Résultat |
|---|---|---|
| C2-1 | Allumer ; relever la ligne du complet d'allumage. | 19/12/2026 : image correcte ; complet en 965 ms, dont 317 ms de rallumage depuis le sommeil profond. |
| C2-2 | Régler `12:00` à la molette, cran par cran puis en maintien, et lancer. | 19/12/2026 : **défaut** : partiels de 455 à 503 ms, dont 130 à 180 ms de rallumage des pompes (322 à 325 ms en C1) ; complets ~780 ms ; aucun « BUSY toujours actif ». Benoît : la molette réagit moins bien, et une action semble parfois comptée deux fois pour un seul appui. Corrigé par le repos au calme seulement (`docs/coreink.md`, section 6) et par le maintien éveillé pendant l'anti-rebond (correctif de l'étape 1). |

Second passage, après correction. Questions avant l'essai : à l'allumage, la
ligne « complète … (dont rallumage …) » donne-t-elle de nouveau ~317 ms ?
pendant le réglage, les partiels reviennent-ils à ~325 ms, rallumage 0 ? la
molette réagit-elle comme à l'étape 1, sans action en trop ? au calme
(10 s après le dernier geste), les partiels du décompte paient-ils le
rallumage (~130 à 180 ms) ? l'image reste-t-elle aussi nette au bout de
10 min ?

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| C2-4 | Allumer ; régler `12:00` cran par cran, en maintien, et par appuis courts sur la molette et sur R ; lancer. | Image correcte ; pendant le réglage, partiels ~325 ms, « dont rallumage 0 ms » (sauf le premier geste après un calme) ; aucune action en trop. | OK le 19/12/2026 (553777a, USB) : complet d'allumage 966 ms dont 318 ms de rallumage ; pendant le réglage, partiels de 322 à 324 ms sans rallumage, sauf le premier geste après un calme (457 ms, dont 133) ; chaque impulsion brève = un cran, maintien et accélération normaux (montée à 14:00, retour à 12:00), aucun événement en double ; rappel lancé par P. Benoît : fluide à l'usage. |
| C2-5 | Laisser tourner au moins 10 min sans rien toucher (jusqu'à la fin si possible : complet de l'alerte inversée) ; regarder l'écran de près au début et à la fin. | À partir de 10 s après le dernier geste, partiels ~455 à 500 ms (rallumage) ; ni traces ni perte de contraste ; aucun « BUSY toujours actif » ; complet de l'alerte propre. | OK le 19/12/2026 : au calme, partiels de 455 à 514 ms (rallumage) ; aucun « BUSY toujours actif », aucune erreur ; Benoît : écran resté bien lisible tout le temps. Vu au passage : deux mises à jour par seconde quand le rappel tourne (secondes décalées sur la globale), objet de l'étape 3 (INK-74). |

## Étape 3 du plan (itération consommation) : une mise à jour par seconde

Testé sur l'hôte (séance entière, `test_kitchen_timer.c`). Essais du
19/12/2026, version avec journal (globale 6:00, rappel 1 min, acquittements
brefs et longs, puis un tour sans acquitter) :

- Premier passage : écarts réguliers de 1,000 à 1,005 s, mais des doublons
  (deux mises à jour à 0,6 s l'une de l'autre) après chaque sonnerie. Cause,
  trouvée avec des traces temporaires : la sonnerie bloque la boucle plus
  d'une seconde, le dessin en retard est suivi d'un autre sur l'ancienne
  grille. Corrigé par `controller_coalesce` (dessin de rattrapage sauté
  quand le suivant tombe moins d'une seconde plus tard), testé sur l'hôte
  (`test_INK_74_coalesce_after_blocking_ring`).
- Les « trous » de 6 à 10 s sans mise à jour pendant un décompte sont les
  niveaux d'affichage (dizaine, minute), pas un défaut.
- Essai 1c (028b76b) : plus aucun doublon autour des sonneries, mais la
  seconde de la sonnerie de rappel est sautée (dessin complet de l'alerte,
  650 à 780 ms, plus 0,6 s de sonnerie : retard de 250 à 380 ms).
- Essai 1d (115b0f0, sonnerie raccourcie à deux bips) : plus de seconde
  sautée au rappel, mais Benoît préfère les trois bips (les deux sonneries
  « marquent moins »). Suite : sonnerie à trois bips, différée d'une seconde
  (`controller_defer_ring`) : l'alerte est dessinée seule au passage de
  l'échéance, puis la sonnerie part au passage suivant, avant le dessin
  partiel (retard de 100 ms au plus, toléré par `CST_COALESCE_LATE_MS`).
  La sonnerie de fin (1,44 s) saute toujours une seconde (le chronomètre
  démarre).
- Essai 1e (bb749e7, journal) : OK le 19/12/2026. Aucun écart inférieur à
  0,75 s hors geste sur 285 mises à jour ; une sonnerie par alerte ; la
  globale sonne à 00:00 (0,2 s de délai, le dessin de fin d'abord). Benoît :
  la sonnerie décalée demande de s'y habituer, mais c'est cohérent et moins
  perturbant qu'une seconde perdue ; écran de rappel correct. Les paires de
  lignes à la même milliseconde du journal sont des artefacts du script de
  capture (lecture par paquets), pas des doublons.

## Étape 4 du plan (itération consommation) : journal série désactivable

Une seule manipulation, avec la version sans journal (`sdkconfig.quiet`,
DEVELOPMENT.md, section 1.5) construite à partir du commit poussé.

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| C4-1 | Flasher la version sans journal, console série ouverte ; allumer (coupure complète). Séance : décompte avec rappel, fin, Veille, extinction. | Après les messages de la ROM, plus aucune ligne, y compris à la relecture du journal INK-23 ; aucune différence de comportement. | OK le 19/12/2026 (bb749e7, version sans journal, globale 3:00, rappel 1 min, 14 min jusqu'à la Veille) : aucun octet reçu sur la console pendant tout ce temps. Non observés : les messages de la ROM d'un démarrage à froid (capture manquée), l'extinction (même réglage, validée avec journal à l'étape 7). Reset : Benoît a vu l'écran 00:00 après un appui, comportement qu'il juge normal. |

## Étape 3 du plan (itération molette) : molette tenue au rythme de l'écran (INK-76, INK-78)

Test de régression en une manipulation, le 20/12/2026, avec le commit 6a261b5 (version sans journal) puis 6e7b0c0 pour INK-78. Ce n'est pas un test de ressenti (temps de lecture, pas, accélération : soirée de l'étape 5).

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| S3-1 | Démarrage, un appui bref, quatre appuis brefs rapides sur la molette haut. | 00:05, puis jusqu'à 00:25, sans pas perdu. | OK |
| S3-2 | Molette haut tenue de 00:00 à environ 5:00, relâchée. | Valeurs successives au rythme de l'écran ; la valeur affichée après le relâchement est celle qu'on voyait. | OK. Saut de 4:30 à 6:00 : accélération actuelle (CST-04), traité aux étapes 4 à 6. |
| S3-3 | Molette bas tenue, relâchée vers 2:00. | Idem. | OK |
| S3-4 | Appui bref pendant le dessin d'une répétition. | Aucun appui perdu. | OK sans certitude à la milliseconde (couvert par les tests hôte). |
| S3-5 | Molettes, R (rappel), appui sur la molette après tout cela. | Rien ne se bloque. | OK. L'appui sur la molette reste incertain : défaut matériel connu (la molette bouge parfois vers le haut), pas une régression. |
| S3-6 | Monter la globale de 0:50 à 1:10 (6e7b0c0), puis redescendre. | Rappel grisé sous 1:00 ; complet à 1:00 en montant, texte net ; sans complet en redescendant (INK-78). | OK : montée avec complet visible et noir lisible ; redescente grisée, sans complet. |

## Ce que les résultats changent

| Si… | Alors… |
|---|---|
| B3 : image en négatif | Changer `EINK_ONE_IS_WHITE` dans `eink_display.h` (une ligne). |
| B3 : rien ne s'affiche | Vérifier le journal (`BUSY toujours actif`) ; essayer l'autre écran (GDEY0154D67). |
| B4 : partielles trop lentes ou traces | Ajuster `CST_DISPLAY_PARTIALS_BEFORE_FULL`, et l'affichage réduit. |
| B7 : allumée à 1 | Décocher `RETIMER_LED_ACTIVE_LOW` dans `idf.py menuconfig`. |
| B8 : autre GPIO | Corriger `input_coreink.c` et `coreink.md`. |
| B10 : le bouton du rappel ne réveille pas | Revoir la stratégie de veille (coreink.md, section 4). |
| B13 : extinction en veille profonde | Revoir le maintien du GPIO 12. |
| C8 : dérive de plus de 1 s sur 10 min | Recaler l'heure sur l'horloge BM8563. |

## Soirée d'essais du réglage à la molette (22 décembre 2026)

Firmware d'essai à profils (tag `v2.3-profils`), huit profils A à H, journal
série horodaté par le Mac. Benoît règle en tenant la molette dès le début ;
les cibles sont 3 min 30, 6, 9, 11, 14, 25, 35, 45 min, 1 h 11 et 2 h 30.
Notes (échelle libre, non bornée à 5) : G 7, F 6, C 5, D 4, B 3, A 1 ; E non
noté. H, variante de G, a été jugée « la bonne solution ».

| Profil | Constat |
|---|---|
| A | Saute 6, 9, 11 et 14 min ; 3 min 30 inatteignable en tenant (il faut dépasser à 4 min et redescendre). |
| B | Même 3 min 30 ; saute 14 min après 11. |
| C | Prévisible (chaque minute jusqu'à 15 min), mais lent au-delà. |
| D | Pas ronds : saute 9 et 11 min, 35 min atteint le mieux. |
| E | Bon jusqu'à 5 min ; 11, 14, 35 min et 1 h 11 demandent de dépasser. |
| F | P ajoute 30 min : résout 35 min et 1 h 11, mais deux commandes à tenir à la fois. |
| G | L'appui sur la molette ajoute 30 min : même effet sur la même commande, préféré à F. |
| H | G, mais l'appui retire 30 min si le dernier cran descendait : retenu. |

Décisions : les jalons l'emportent sur le multiplicateur (REG-03, CST-04
retirés) ; temps de lecture d'INK-76 gardé à 200 ms. Constat de méthode : la
session locale qui rouvre le port série redémarre la carte (reset à la
mise sous tension) et les horodatages « I (ms) » du journal s'arrêtent en
veille légère ; on utilise l'horodatage du Mac. Les vérifications S4-1 à
S4-8 du firmware d'essai n'ont pas été jouées une à une : le firmware d'essai
est retiré par cette PR, l'étape 7 refera une vérification rapide du réglage
retenu.

## Étape 7 du plan (itération molette) : réglage retenu (REG-08, REG-09)

Vérification rapide du 23 décembre 2026, commit 38cbeec, version sans journal.

| N° | Manipulation | Résultat attendu | Résultat |
|---|---|---|---|
| S7-1 | Molette haut tenue de 00:00 à environ 20 min, puis molette bas tenue jusqu'à 00:00. | Arrêts toutes les 30 s jusqu'à 5 min, chaque minute jusqu'à 15 min, puis de 5 en 5 ; mêmes valeurs en descendant ; sous 30 s, pas de 5 s. | OK |
| S7-2 | Appui bref vers le haut, M pendant la jauge ; puis appui bref vers le bas, M pendant la jauge. | 30:05 et jauge relancée ; puis 30:00 et retour à 00:00. | OK. Appuyer sur la molette en la tenant en haut ou en bas est physiquement impossible : M ignoré pendant le réglage n'est vérifié que sur l'hôte. |
| S7-3 | Décompte de 10 min ; après 30 s, appuis brefs vers le haut jusqu'à la jauge, puis M pendant la jauge. | La globale gagne 30 min et le décompte reprend ; pas de 30 s de 1 à 5 min, 1 min au-delà. | OK |
