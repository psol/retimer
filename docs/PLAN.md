# Retimer : plan de réalisation

Ce plan est temporaire : il est effacé quand toutes ses étapes sont réalisées
(CLAUDE.md, « Où va chaque information »). Le prototype de 2020 est archivé, le
README écrit, la chaîne, la logique métier, les pilotes CoreInk et l'assemblage
faits. La méthode de test, d'essai et de versions est dans
[DEVELOPMENT.md](DEVELOPMENT.md). Les besoins sont dans [SPEC.md](../SPEC.md),
le choix du matériel et l'architecture dans [CLAUDE.md](../CLAUDE.md),
l'affichage e-ink et les commandes dans [EINK.md](EINK.md).

Chaque étape a sa case : on la coche quand l'étape est réalisée, c'est-à-dire
fusionnée dans `master`, après validation par Benoît, avec ses tests sur
l'hôte et, si elle touche le matériel, sa vérification sur la carte
(`verifications-carte.md`). Une étape = une pull request. Les commits,
les tests et le code citent les identifiants `INK-xx`, `CMD-xx`… concernés.

Le plan de l'itération en cours est en section 1, ses étapes numérotées dans
l'ordre à partir de 1. Une étape qui ne peut pas être réalisée passe en
section 2 (étapes reportées), avec l'accord de Benoît. Quand toutes les
étapes de la section 1 sont cochées, on les efface. L'itération suivante
ouvre une nouvelle section 1, de nouveau numérotée à partir de 1, et y
reprend au besoin les étapes reportées.

**Tests automatiques, pour chaque étape** : tout changement qui peut se tester
sur l'hôte met à jour les tests de `test/host` dans la même pull request (tests
nouveaux ou modifiés, images de référence du rendu relues par Benoît, noms de
tests portant l'identifiant du besoin). Le test doit échouer sans le
changement. Seule exception prévue : le rafraîchissement toutes les 24 h
(étape 8), qui ne se teste pas tel quel. Ce qui ne se teste que sur la carte a sa
vérification dans `verifications-carte.md`. Chaque étape retire aussi de
`tools/coverage.py` (listes `SPEC_NOT_YET` et `INK_NOT_YET`) les besoins
qu'elle implémente.

## 1. Étapes d'implémentation : machine à états des écrans

Itération ouverte le 6 décembre 2026. Elle réalise l'enchaînement des écrans
décrit dans [EINK.md](EINK.md), section 14 (INK-60 à INK-73), et les besoins
ajoutés à SPEC.md le même jour (PLG-02, PLG-04, REG-05, DEM-05 à DEM-07,
CMD-09, ECH-09, MOD-05, ACQ-10, ETA-22 à ETA-32, ERR-09, ERR-10, CST-10,
CST-12). La précédente itération est réalisée et effacée (historique : `git log`) ;
ses étapes portaient les mêmes numéros, d'où les renvois « étape 4 », « étape 9 »
de `verifications-carte.md`, qui désignent l'ancienne numérotation.

**Ne pas refaire ce qui est déjà validé** (demande de Benoît, 6 décembre
2026). Chaque étape ne vérifie sur la carte que ce qu'elle change ou ajoute.
Les vérifications réussies des campagnes précédentes (`verifications-carte.md`,
soirées 1 et 2, étapes de l'itération précédente) ne sont pas rejouées : par exemple la sonnerie
de fin, les niveaux de précision, la jauge (dessin et partiels), l'inversion
des alertes, l'indicateur de batterie et l'extinction par veille profonde.
Une vérification ancienne n'est reprise que si l'étape touche le code qu'elle
couvrait et qu'un test sur l'hôte ne suffit pas ; on le dit alors dans la
pull request.

**Règles communes à ces étapes** :

- la table des transitions d'EINK.md, section 14, fait foi ; une transition
  qui change pendant l'implémentation change dans la table **et** dans le
  diagramme Mermaid, dans la même pull request, avec l'accord de Benoît ;
- chaque transition a au moins un test sur l'hôte, dont le nom porte les
  identifiants (`test_INK_63_linked_setting_doubles_total`, par exemple) ;
- les tests des exigences remplacées (MOD-03, ETA-05, ETA-07, ETA-17 à
  ETA-21, ERR-03, ERR-08, INK-12, INK-35, INK-37) sont réécrits pour les
  exigences qui les remplacent, pas supprimés sans remplaçant.

Ordre : du sans-matériel vers le matériel. Les étapes 1 à 4 se testent
presque entièrement sur l'hôte ; 5 à 8 demandent la carte ; 9 et 10 sont
les essais en cuisine et leurs suites.

- [ ] **1. Filtre de cohérence entre le rappel et la globale** (`adjust`).
  PLG-02 (liste du rappel limitée à 60 min), PLG-04, REG-05, INK-63, INK-64.
  - Une fonction pure : à partir de l'état (réglage lié ou non, décompte jamais
    parti ou suspendu), de l'action et des deux valeurs, elle rend les deux
    valeurs corrigées. Aucune autre partie du code ne lie les deux valeurs.
  - Tests sur l'hôte : liste limitée sous la globale ; exemple de REG-05 (60 et
    30 min, puis 25, 15, 2 et 1 min) ; réglage lié (1:00 et 2:00, puis 2:00 et
    4:00… ; remise à 00:00 après 60 min) ; sortie du réglage lié.
  - Carte : rien.

- [ ] **2. Saisie : actions abstraites et relâchement** (`input`). INK-61,
  INK-71, INK-72 (lecture du bouton P).
  - Événement « relâché » quand plus aucun bouton n'est enfoncé ; action toujours
    à l'appui.
  - Bouton au-dessus de l'écran (GPIO 5) lu comme action P.
  - Retrait de l'extinction par maintien (`EV_POWER_OFF`, `POWER_OFF_HOLD_MS`).
  - Tests sur l'hôte : relâché après un cran, après une répétition, après le
    bouton R tenu ; P ; maintien de 3 s sans effet.
  - Carte (nouveau seulement) : P lu en veille légère ; bouton marche tenu
    3 s sans extinction.

- [ ] **3. Machine à états : réglage et décompte** (`kitchen_timer`,
  `controller`). INK-60, INK-62, INK-65, INK-73, DEM-05, DEM-06, MOD-05,
  ETA-31 ; états ZÉRO, RÉGLAGE, DÉMARRAGE, RÉGLAGE LIÉ, DÉMARRAGE LIÉ, DÉCOMPTE
  PRÉCIS, DÉCOMPTE et RAPPEL.
  - Une seule machine, dans `kitchen_timer` (décision de Benoît, 6 décembre
    2026 ; CLAUDE.md, « Architecture logicielle ») : la table des transitions
    d'EINK.md, section 14, codée comme une table de données (état × événement
    → effet, état suivant), pas comme des `switch` dispersés. La minuterie
    reçoit les actions abstraites, le relâchement et le temps, et rend un état
    abstrait ; son état tient toujours dans la structure copiée en mémoire RTC.
  - `controller` ne garde plus de drapeau de révélation (l'état DÉCOMPTE
    PRÉCIS le remplace) : il transmet les événements et garde la sonnerie, le
    niveau de batterie et le prochain réveil. Pas de fusion avec
    `kitchen_timer` : ces décisions ne font pas partie de la machine.
  - Jauge masquée tant qu'un bouton est tenu, partie au relâchement ; décompte
    suspendu pendant un réglage, repris après la jauge ; 15 s de précis après un
    départ, une reprise ou une révélation ; révélation sans suspension.
  - Tests sur l'hôte : un par transition de ces états (table d'EINK.md,
    section 14), dont le défaut constaté à l'usage (jauge qui tourne pendant
    qu'on tient le bouton R) : le test échoue sur le code actuel. Plus un test
    qui parcourt tous les couples état × événement (INK-60 : sans case dans la
    table, aucun effet).
  - Carte (nouveau seulement) : jauge au relâchement (molette tenue, bouton R
    tenu) ; suspension visible pendant un réglage en décompte ; réglage lié.

- [ ] **4. Dépassement et chronomètre**. ECH-09, ETA-09, ETA-22, ETA-24 à
  ETA-28, ACQ-10, ERR-10, CST-10, INK-66, INK-67, INK-70.
  - Remplace l'état Terminé : sonnerie de fin, écran entier en B/N, `00:00`,
    cloche et chronomètre dans la zone du rappel, niveaux du chronomètre ;
    A, G+, G− ou R ramènent à ZÉRO ; `>10:00` et VEILLE au bout de 10 min.
  - Corriger au passage les commentaires des sonneries (`constants.c` :
    1,44 s et 0,6 s, et non 1,8 s et 0,75 s ; CST-05).
  - Tests sur l'hôte : transitions du dépassement ; niveaux du chronomètre ;
    images de référence (cloche, chronomètre aux trois niveaux, `>10:00`),
    relues par Benoît.
  - Carte (nouveau seulement) : lisibilité de la cloche et du chronomètre en
    B/N ; passage en VEILLE au bout de 10 min (durée réduite en essai).

- [ ] **5. Veille assumée**. INK-66, INK-68, INK-70.
  - En VEILLE, dernier affichage figé, la cloche remplacée par le croissant de
    lune ; le premier appui réveille seulement et ramène à ZÉRO ; retrait du
    rejeu de l'appui de réveil (`input_wake_press`) et de l'écran « RETIMER EN
    VEILLE ».
  - Tests sur l'hôte : transitions de la VEILLE ; images de référence (lune après
    un dépassement, lune après ZÉRO).
  - Carte (nouveau seulement) : réveil par la molette haut et par le bouton R
    depuis la veille profonde, sans réglage ; P aussitôt après.

- [ ] **6. Dernier programme**. DEM-07, CMD-09, ERR-09, ETA-32, INK-72.
  - Mémorisation au premier départ de chaque décompte, en flash (NVS,
    `docs/coreink.md`, section 4), derrière une interface courte ; P en ZÉRO,
    en DÉMARRAGE et DÉMARRAGE LIÉ avant tout départ, et en DÉPASSEMENT.
  - Tests sur l'hôte : quand P agit et quand il n'a pas d'effet ; mémorisation au
    premier départ, pas à la reprise (stockage simulé).
  - Carte (nouveau seulement) : le programme survit à un Reset et à
    l'extinction ; la gaufre suivante en un appui depuis le dépassement.

- [ ] **7. Extinction automatique et écran d'arrêt**. ETA-23, ETA-29, ETA-30,
  CST-12, INK-69, INK-71.
  - VEILLE de 30 min (minuterie de l'ESP32 en veille profonde), puis écran
    d'arrêt (`00:00`, flèche vers le bouton marche, symbole IEC 60417-5009),
    puis extinction ; l'allumage ramène à ZÉRO.
  - Tests sur l'hôte : transitions VEILLE → ÉTEINT → ZÉRO ; image de référence de
    l'écran d'arrêt, relue par Benoît.
  - Carte (nouveau seulement) : extinction sur batterie après la Veille (durée
    réduite en essai) ; débranchement de l'USB pendant l'extinction (cas limite
    jamais essayé, `docs/coreink.md`, section 4).

- [ ] **8. Rafraîchissement complet toutes les 24 h** (INK-22, INK-23).
  Reportée le 2 décembre 2026 jusqu'à la logique d'extinction (étape 7) ; la
  mise en œuvre est décrite dans `docs/coreink.md`, section 4 (« Mise en
  œuvre future du complet de 24 h »), avec l'effacement du drapeau à chaque
  démarrage et le cas de l'alarme sur USB.
  - Test : un délai de 24 h ne se teste pas tel quel. Décision « 24 h écoulées »
    avec un temps simulé sur l'hôte, et durée réduite sur la carte.
  - Carte (nouveau seulement) : réveil par l'alarme puis réextinction, seuil de
    batterie (3 750 mV) ; les essais F1, F2 et G ne sont pas rejoués.

- [ ] **9. Essais d'utilisation, tour suivant.** Quelques jours en cuisine
  (DEVELOPMENT.md, section 2), avec la nouvelle machine. Livrable : rapport
  d'essai. À observer en particulier : la cloche et la lune, la jauge au
  relâchement, la suspension pendant un réglage, le réglage lié, la durée de
  la Veille.
- [ ] **10. Correctifs.** Tri du rapport, corrections, constantes, évolutions
  de SPEC.md avec l'accord de Benoît (DEVELOPMENT.md, section 3).

## 2. Étapes reportées

Aucune pour l'instant. Une étape de la section 1 qui ne peut pas être
réalisée vient ici, avec l'accord de Benoît.

## 3. Évolutions et ajustements déjà notés

Notés pendant les vérifications sur la carte (soirée 1, 23 novembre 2026), à
traiter dans une étape suivante, après les essais. Le dernier programme,
l'extinction automatique et le premier appui au réveil sont désormais dans la
section 1 (étapes 5 à 7).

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
- **Consommation** (demande de Benoît, 24 novembre 2026) : veille légère de
  l'ESP32 pendant les mises à jour de l'écran, contrôleur de l'écran éteint
  entre deux mises à jour, journaux série coupés en version d'essai, CPU à
  80 MHz, aligner le rappel sur la seconde de la globale (remarque du 29
  novembre 2026, jusqu'à deux mises à jour par seconde ; au plus une par
  seconde). Détail, estimations et
  décision d'implémentation (`power_wait_until`) : `docs/coreink.md`, section 6,
  « Pistes d'optimisation de la consommation ». Mesurer l'autonomie sur batterie
  d'abord.
- **Délai de démarrage** (ajustement, CST) : porté à 4 s avec la jauge
  (itération précédente) ; à réévaluer en essai, car il reste court pour régler plusieurs
  minutes.

**Critères de sortie** des essais : aucun défaut bloquant ou gênant ouvert, les
OUV et CST concernés tranchés, les points d'observation du CoreInk renseignés.
Il n'y a plus de bilan matériel : on reste sur le CoreInk (CLAUDE.md, « Choix
du matériel »).
