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
changement. Les étapes de cette itération touchent surtout les pilotes, qui ne
se testent que sur la carte. Ce qui ne se teste que sur la carte a sa
vérification dans `verifications-carte.md`. Chaque étape retire aussi de
`tools/coverage.py` (listes `SPEC_NOT_YET` et `INK_NOT_YET`) les besoins
qu'elle implémente.

## 1. Étapes d'implémentation : consommation

Itération ouverte le 19 décembre 2026, à la suite de l'étude du 14 décembre
2026 (`docs/coreink.md`, section 6, « Pistes d'optimisation de la
consommation ») : elle réalise les pistes retenues par Benoît, puis
reprend les essais en cuisine et leurs suites, qui n'étaient pas réalisés.
La précédente itération (machine à états des écrans) est réalisée et
effacée (historique : `git log`) ; ses étapes portaient d'autres numéros,
d'où les renvois « étape 4 », « étape 9 » de `verifications-carte.md`,
qui désignent l'ancienne numérotation.

**Ne pas refaire ce qui est déjà validé** (demande de Benoît, 6 décembre
2026). Chaque étape ne vérifie sur la carte que ce qu'elle change ou ajoute ;
une vérification ancienne n'est reprise que si l'étape touche le code
qu'elle couvrait et qu'un test sur l'hôte ne suffit pas, et on le dit dans
la pull request.

**Pas de campagne de mesure** (décision de Benoît, 19 décembre 2026) : les
pistes se justifient par l'étude ; chaque étape vérifie sur la carte
qu'elle ne dégrade ni l'affichage ni la réactivité. Une mesure du courant
(wattmètre USB, par exemple) reste bienvenue si elle est facile, mais
n'est pas une condition pour cocher une étape. Le passage à 80 MHz n'est
pas entrepris (`docs/coreink.md`, section 7).

Ordre : les étapes 1 et 2 touchent le pilote de l'écran et `power` ; la 3
la machine (sans matériel) ; la 4 le journal ; 5 et 6 sont les essais en
cuisine et leurs suites.

- [x] **1. Veille légère pendant la mise à jour de l'écran** (`power`,
  `eink_display`, `main`).
  - Mise en œuvre décidée le 24 novembre 2026 (`docs/coreink.md`, section 6) :
    `power` offre `power_wait_until(broche, niveau, délai max)`, veille
    légère jusqu'au changement de la broche ou au délai ; le pilote de
    l'écran ne connaît pas `power` et reçoit la fonction d'attente à
    l'initialisation (`eink_config_t`), avec une attente simple par défaut ;
    `main` fait le branchement. `wait_ready()` l'appelle à la place de sa
    boucle `vTaskDelay(2 ms)`.
  - Les boutons réveillent aussi cette veille légère : la tâche de saisie doit
    continuer à prendre un cran donné pendant une mise à jour (DEM-03,
    défaut du 23 novembre 2026, essai L5).
  - Tests sur l'hôte : ce qui peut sortir du pilote (choix de l'attente,
    délai de garde) ; le reste est sur la carte.
  - Carte (nouveau seulement) : durée des partiels et des complets
    inchangée (journal : ~325 ms et ~650 ms) ; aucun cran perdu en tournant
    la molette pendant une mise à jour ; P et le bouton R pris pendant une
    mise à jour.

- [x] **2. Contrôleur de l'écran endormi entre deux mises à jour**
  (`eink_display`).
  - Aujourd'hui, le contrôleur reste allumé (pompes de charge comprises)
    pendant tout le décompte : il n'est éteint que par `eink_sleep()`, avant
    la veille profonde ou l'extinction. Après chaque mise à jour, l'éteindre ;
    avant la suivante, le rallumer.
  - Deux niveaux possibles (`docs/coreink.md`, section 6) : extinction des
    pompes de charge (`CMD_POWER_OFF`, registres conservés, rallumage par
    `CMD_POWER_ON`), ou sommeil profond (`CMD_DEEP_SLEEP`, qui demande une
    réinitialisation et la séquence d'initialisation complète, dont une
    attente de 160 ms). On retient le plus profond dont le délai ajouté reste
    imperceptible ; à défaut, l'extinction des pompes de charge.
  - Les attentes de BUSY ajoutées passent par l'attente de l'étape 1.
  - Carte (nouveau seulement) : délai ajouté à chaque mise à jour (journal),
    pas de traces ni de perte de contraste sur un décompte d'au moins
    10 min ; réglage à la molette aussi réactif qu'avant.

- [x] **3. Au plus une mise à jour de l'écran par seconde** (`kitchen_timer`).
  INK-74, qui remplace INK-17 le 19 décembre 2026 (décision de Benoît) : les
  deux minuteries toujours synchronisées, au plus une mise à jour par seconde
  hors geste de l'utilisateur. INK-74 est dans `INK_NOT_YET` de
  `tools/coverage.py` jusqu'à cette étape.
  - Constat (19 décembre 2026) : aucun test ne le garantissait, et l'ancien
    `test_INK_04_INK_17_precise_reminder_wakes_on_its_own_seconds` (devenu
    `test_INK_04_precise_reminder_wakes_on_its_own_seconds` au retrait
    d'INK-17) vérifie le contraire : un rappel acquitté 500 ms après une
    seconde pleine de la globale réveille à ses propres secondes, soit deux
    réveils et deux mises à jour par seconde quand les deux minuteries sont
    précises. Simulation d'une séance (60 min, rappel de 5 min, acquittement
    5,5 s après chaque sonnerie) : 42 mises à jour à moins d'une seconde de
    la précédente, et ~10 % de partiels en plus qu'avec des acquittements
    tombant sur la grille de la globale.
  - Caler les échéances du rappel sur la grille des secondes de la globale
    quand il repart (acquittement, reprise, modification) : écart de moins
    d'une seconde, compatible avec ECH-05 et MOD-06.
  - Tests sur l'hôte, qui échouent sur le code actuel : le test ci-dessus
    réécrit pour INK-74 (secondes simultanées, un seul réveil par seconde) ;
    un test qui rejoue une séance entière avec des acquittements et des
    réglages à des instants quelconques (à la milliseconde) et vérifie
    qu'aucun réveil qui change l'image ne suit le précédent de moins d'une
    seconde, hors geste de l'utilisateur. Les tests renommés au retrait
    d'INK-17 (`test_INK_05_GEN_05_wakeup_on_level_change`,
    `test_GEN_05_each_timer_contributes`,
    `test_INK_16_GEN_05_wakeups_match_text_changes`) citent INK-74 s'ils le
    vérifient. Retirer INK-74 de `INK_NOT_YET`.
  - Carte : rien de nouveau (journal : plus de deux « mise à jour » dans la
    même seconde pendant les 20 dernières secondes d'un rappel).

- [ ] **4. Journal série désactivable** (`main`, composants, `sdkconfig`).
  - Un seul réglage coupe tout le journal : les écritures passent déjà
    presque toutes par `ESP_LOGx` (journal d'ESP-IDF) ; les quatre `printf`
    de `refresh_store_nvs_print` (journal INK-23) y passent aussi. Le niveau
    se choisit par la configuration d'ESP-IDF, sans modifier le code : par
    défaut, journal actif (développement) ; un fragment `sdkconfig.quiet`
    (`CONFIG_LOG_DEFAULT_LEVEL_NONE`, `CONFIG_BOOTLOADER_LOG_LEVEL_NONE`)
    donne la version sans journal, construite à partir du même commit
    poussé (règle de flashage).
  - Documenter dans `DEVELOPMENT.md` la commande de construction des deux
    versions et le piège du fichier `sdkconfig` déjà généré (à supprimer
    pour changer de version) ; ajouter la version sans journal à la CI.
  - Les messages de la ROM au démarrage à froid ne dépendent pas de ce
    réglage (ESP32 d'origine) : ils restent, à chaque allumage seulement.
  - Carte (nouveau seulement) : version sans journal flashée, une séance
    complète (décompte, rappel, fin, Veille, extinction) sans différence de
    comportement ; console muette après la ROM.

- [ ] **5. Essais d'utilisation, tour suivant.** Quelques jours en cuisine
  (DEVELOPMENT.md, section 2), avec la nouvelle machine et les étapes 1 à 4.
  Livrable : rapport d'essai. À observer en particulier : la cloche et la
  lune, la jauge au relâchement, la suspension pendant un réglage, le
  réglage lié, la durée de la Veille, la réactivité de l'écran et de la
  molette.
- [ ] **6. Correctifs.** Tri du rapport, corrections, constantes, évolutions
  de SPEC.md avec l'accord de Benoît (DEVELOPMENT.md, section 3).

## 2. Étapes reportées

Aucune pour l'instant. Une étape de la section 1 qui ne peut pas être
réalisée vient ici, avec l'accord de Benoît.

- [ ] **Nettoyer les journaux de diagnostic**, après la fin de toutes les
  itérations : retirer de `main/main.c` la ligne « dessin état… » (une ligne
  par dessin, ajoutée pour les essais de la machine à états) et les autres traces de
  diagnostic devenues inutiles. Un journal n'ajoute aucun dessin ; il reste
  jusque-là pour les essais. La version sans journal (section 1, étape 3)
  ne dispense pas de ce tri : il allège la version de développement.

## 3. Évolutions et ajustements déjà notés

Notés pendant les vérifications sur la carte (soirée 1, 23 novembre 2026), à
traiter dans une étape suivante, après les essais. Le dernier programme,
l'extinction automatique et le premier appui au réveil ont été réalisés par
l'itération précédente.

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
- **R quand il reste moins d'une minute de globale** (Benoît, 19 décembre
  2026, à réfléchir) : aujourd'hui, appuyer sur R dans ce cas arrête la
  globale et relance un décompte, sans lancer aucun rappel. Piste de
  Benoît : un état de la machine où le bouton du rappel est ignoré dans
  cette configuration.
- **Délai de démarrage** (ajustement, CST) : porté à 4 s avec la jauge
  (itération précédente) ; à réévaluer en essai, car il reste court pour régler plusieurs
  minutes.

**Critères de sortie** des essais : aucun défaut bloquant ou gênant ouvert, les
OUV et CST concernés tranchés, les points d'observation du CoreInk renseignés.
Il n'y a plus de bilan matériel : on reste sur le CoreInk (CLAUDE.md, « Choix
du matériel »).
