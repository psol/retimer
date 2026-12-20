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
consommation »). Ses quatre premières étapes (veille légère pendant la mise
à jour de l'écran, contrôleur de l'écran endormi, au plus une mise à jour
par seconde, journal série désactivable) sont réalisées et effacées
(historique : `git log`). L'audit de qualité du 19 décembre 2026 y a
ajouté le retrait du code mort. Viennent ensuite le bouton du rappel dans la
dernière minute et le réglage à la molette (étapes 2 à 6, planifiés le
20 décembre 2026 avec Benoît, à partir de l'étude des durées de cuisson de
`docs/recherche/recettes/synthese.md`), puis les essais en cuisine et leurs
suites. Les renvois « étape 4 », « étape 9 » de
`verifications-carte.md` désignent la numérotation de plans précédents.

**Ne pas refaire ce qui est déjà validé** (demande de Benoît, 6 décembre
2026). Chaque étape ne vérifie sur la carte que ce qu'elle change ou ajoute ;
une vérification ancienne n'est reprise que si l'étape touche le code
qu'elle couvrait et qu'un test sur l'hôte ne suffit pas, et on le dit dans
la pull request.

- [x] **1. Retirer le code mort des alertes** (`kitchen_timer`, `constants`,
  `signals`, `main`, tests). Les alertes sont fixes (CST-06, sans
  clignotement) et la LED est désactivée (INK-40), mais le code qui les
  ferait clignoter ou briller reste, désactivé par les constantes :
  `off_phase` et `CST_REMINDER_ALERT_PERIOD_MS`, `CST_END_ALERT_PERIOD_MS` ;
  `is_led_flash`, `led_flash` de `ktimer_view_t`, `CST_ALERT_LED*`,
  `signals_led` et l'éclat de la LED dans `main.c` ; les réveils qui en
  dépendent dans `ktimer_next_wakeup`. Les besoins ne changent pas :
  INK-30, INK-40 et INK-42 gardent leurs tests (sans clignotement, sans
  LED, alerte fixe) ; le test ignoré
  `test_GEN_05_CST_06_wakeup_for_led_flashes` disparaît. `signals_init`
  continue d'éteindre la LED au démarrage.
  - Carte : une séance courte (rappel, fin) sans différence visible.

- [x] **2. R sans effet dans la dernière minute** (`adjust`,
  `kitchen_timer`, `render`, `tools/coverage.py`). Implémenter REG-07 et
  INK-75, déjà écrits (SPEC.md, EINK.md sections 9 et 14) : quand aucun
  intervalle de rappel n'est inférieur à la globale (1 min ou moins), R
  annule un rappel en cours, sans suspendre ni révéler, et n'a sinon aucun
  effet (ni réglage, ni suspension, ni jauge relancée) ; rappel à
  l'arrêt, la zone du rappel est grisée (trame d'un point noir sur deux,
  libellé et `00:00`) ; partout ailleurs elle reste en noir plein. Gardes
  de la table de `kitchen_timer` (lignes REG-07 de la table des
  transitions), tests de la machine, nouvelle image de référence (rappel
  grisé dans la dernière minute) relue par Benoît, planche de
  `docs/ecrans/` régénérée. REG-07 sort de `SPEC_NOT_YET`, INK-75 de
  `INK_NOT_YET`.
  - Carte : groupée avec la soirée de l'étape 5 (la trame se lit-elle ?).

- [x] **3. Molette tenue : chaque valeur est vue** (`input`, `adjust`,
  `constants`, `main`, `tools/coverage.py`). Implémenter INK-76 selon
  l'algorithme de `docs/coreink.md`, section 2, « Molette tenue et mises
  à jour de l'écran » : la molette tenue n'est pas interprétée pendant une
  mise à jour de l'écran ni pendant le temps de lecture qui la suit
  (`CST_HOLD_READ_MS`, 200 ms pour commencer) ; plus de période de
  répétition fixe ; un appui distinct n'est jamais perdu (quatre appuis
  brefs, quatre pas). Les constantes du réglage (paliers de pas,
  accélération, délai de répétition, temps de lecture) passent dans un
  profil (`adjust_profile_t`) donné à `adjust` et `input`, la table
  actuelle restant le profil par défaut : pas d'autre changement de
  comportement. Tests sur l'hôte avec un écran simulé occupé. INK-76 sort
  de `INK_NOT_YET`.
  - Réalisation (20 décembre 2026, avec Benoît) : `input` signale une
    répétition à chaque lecture ; la file `event_queue` (composant `input`)
    n'en garde qu'une en attente, les numérote et ne les livre que
    `CST_HOLD_READ_MS` après la fin du dernier dessin (`docs/coreink.md`,
    section 2). L'événement garde son champ `repeat` : l'accélération par défaut
    (CST-04) et le profil D de l'étape 4 en ont besoin. Voir l'étape 6.
  - Carte : groupée avec la soirée de l'étape 5 (rythme de la molette tenue
    sur la carte, valeur au relâchement égale à la valeur affichée, temps de
    lecture).

- [ ] **4. Firmware d'essai à profils** (`adjust`, `constants`, `main`,
  `controller`, `render`, CI). Option de compilation
  `RETIMER_TRIAL_PROFILES` (comme `RETIMER_FAST_TIMINGS`) qui embarque
  quatre profils, tous avec les pas à trois paliers retenus par Benoît :
  5 s sous 1 min, 30 s de 1 à 5 min, 1 min au-delà (toute minute entière
  doit rester atteignable : 11 min, 1 h 11). Un appui bref avance d'un
  pas ; molette tenue :
  - **A, B, C : jalons.** La globale passe de jalon en jalon, une valeur
    par image (INK-76), dans les deux sens, chaque fois au jalon
    strictement au-delà de la valeur affichée : de 4 h 34, l'appui long
    mène à 5 h 00 (vers le bas, à 4 h 30), après le pas immédiat de
    l'appui (INK-61). Listes jusqu'à 3 h, puis toutes les 30 min jusqu'à
    24 h :
    A = 1, 2, 3, 4, 5, 8, 10, 15, 20, 25, 30, 40, 45 min, 1 h, 1 h 15,
    1 h 30, 2 h, 2 h 30, 3 h (89 % des cuissons de l'étude tombent dessus) ;
    B = A avec 6, 7, 9, 11 et 14 min (temps des paquets de pâtes) ;
    C = chaque minute jusqu'à 15 min, chaque 5 min jusqu'à 1 h, chaque
    quart d'heure jusqu'à 3 h.
  - **D : multiplicateur aux valeurs rondes.** Le pas grandit avec la
    durée du maintien, mais passe au pas rond suivant (1 min, puis 5 min,
    puis 15 min) au lieu d'un multiple ×6.

  Le bouton P, à ZÉRO, passe au profil suivant au lieu de recharger le
  dernier programme ; une lettre dans un coin de l'écran dit le profil.
  Le journal série reste actif dans cette version et note chaque geste
  (appui, relâchement, valeur affichée, valeur au relâchement). La CI la
  compile ; la version normale ne change pas. Tests sur l'hôte des
  parcours de jalons (dans les deux sens, depuis une valeur hors jalon)
  et des pas.
  - Carte : vérification rapide du changement de profil et du journal, au
    début de la soirée de l'étape 5.

- [ ] **5. Soirée d'essais comparatifs** (une seule manipulation,
  protocole dans `verifications-carte.md`, Mac branché pour le journal).
  Pour chaque profil, dans un ordre alterné : une dizaine de cibles tirées
  des durées fréquentes, dans et hors des jalons (3 min 30, 6 min, 9 min,
  11 min, 14 min, 25 min, 35 min, 45 min, 1 h 11, 2 h 30, et une
  modification en décompte de 18:-- à 25 min), puis une note de 1 à 5. On
  y règle aussi le temps de lecture d'INK-76 et on vérifie le rappel grisé
  de l'étape 2, ainsi que le mécanisme de l'étape 3 : la molette tenue
  suit le rythme de l'écran sans sauter de valeur, relâcher sur une valeur lue
  la garde, un appui bref pendant un dessin n'est pas perdu. Livrable : rapport d'essai (corrections comptées dans le
  journal), profil choisi.
  - Critère de sortie : un profil et un temps de lecture choisis par
    Benoît, rappel grisé lisible.

- [ ] **6. Pas et jalons retenus** (SPEC.md et EINK.md avec l'accord de
  Benoît, `constants`, `adjust`, tests). Le profil choisi devient le
  profil par défaut. Besoins : CST-03 devient « 5 s à partir de 0 ; 30 s à
  partir de 1 min ; 1 min à partir de 5 min » ; REG-02 perd l'exemple
  « partant de 2 h, 5 min » (même principe, même identifiant) ; PLG-01 et
  PLG-03 ne changent pas. Si les jalons l'emportent, REG-03 et CST-04 sont
  retirés (journal des identifiants retirés) et remplacés par REG-08
  (appui bref = un pas ; molette tenue = jalon suivant strictement
  au-delà de la valeur affichée, dans les deux sens) et CST-13 (la liste
  des jalons) ; si le multiplicateur l'emporte, REG-03 reste et CST-04
  prend les nouvelles valeurs. EINK.md, section 11 : valeurs retenues
  (pas, jalons ou multiplicateur, temps de lecture). L'option d'essai
  reste ou part (décision de Benoît).
  - Simplification possible du mécanisme de l'étape 3 : si les **jalons**
    l'emportent, la durée du maintien ne sert plus à rien (le pas ne dépend
    que de la valeur et du sens). L'événement abstrait de la saisie peut alors
    se réduire à « appui court » et « appui long » : on supprime le champ
    `repeat` d'`input_event_t` et sa numérotation par la file, le
    paramètre `repeat` de `adjust_total` (et la table CST-04, avec REG-03,
    déjà retirés ci-dessus), et le ×1/×2/×6. Si le **multiplicateur** l'emporte,
    `repeat` reste, tel que la file le numérote (valeurs appliquées).
    Décidé en principe avec Benoît le 20 décembre 2026, pour ne pas rouvrir
    la discussion.
  - Carte : rien de nouveau si le profil est celui de la soirée.

- [ ] **7. Essais d'utilisation, tour suivant.** Quelques jours en cuisine
  (DEVELOPMENT.md, section 2), avec la nouvelle machine et les économies
  d'énergie, le rappel grisé et le réglage à la molette retenus aux
  étapes 2 à 6. Livrable : rapport d'essai. À observer en particulier : la cloche et la
  lune, la jauge au relâchement, la suspension pendant un réglage, le
  réglage lié, la durée de la Veille, la réactivité de l'écran et de la
  molette.
- [ ] **8. Correctifs.** Tri du rapport, corrections, constantes, évolutions
  de SPEC.md avec l'accord de Benoît (DEVELOPMENT.md, section 3).

## 2. Étapes reportées

Aucune pour l'instant. Une étape de la section 1 qui ne peut pas être
réalisée vient ici, avec l'accord de Benoît.

## 3. Évolutions et ajustements déjà notés

Aucun pour l'instant. Les points notés jusqu'ici (accélération de la
molette, campagne d'essais du réglage, R quand il reste moins d'une minute)
sont repris par les étapes 2 à 6.

**Critères de sortie** des essais : aucun défaut bloquant ou gênant ouvert, les
OUV et CST concernés tranchés, les points d'observation du CoreInk renseignés.
Il n'y a plus de bilan matériel : on reste sur le CoreInk (CLAUDE.md, « Choix
du matériel »).
