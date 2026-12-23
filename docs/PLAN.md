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
dernière minute et le réglage à la molette (étapes 2 à 7, planifiés le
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

- [x] **4. Firmware d'essai à profils** (PR #40, tag `v2.3-profils`). Huit
  profils de pas et de jalons (A à H) embarqués derrière l'option
  `RETIMER_TRIAL_PROFILES`. Le code d'avant, sans profils, est au tag
  `v2.3-avant-profils` ; la version de départ de l'étape 7 en est issue.

- [x] **5. Soirée d'essais comparatifs** (22 décembre 2026, compte rendu
  dans `verifications-carte.md`). Les jalons l'emportent sur le
  multiplicateur. Le profil H est retenu : jalons de 30 s jusqu'à 5 min,
  chaque minute de 6 à 15 min, puis les valeurs de CST-13 ; pendant la
  jauge de démarrage, l'appui sur la molette ajoute 30 min si le dernier
  cran montait et les retire s'il descendait. Temps de lecture d'INK-76
  gardé à 200 ms.

- [x] **6. Besoins du réglage retenu** (cette PR : SPEC.md et EINK.md avec
  l'accord de Benoît, journal des identifiants retirés, `coverage.py`).
  REG-03 et CST-04 retirés ; REG-02, REG-04, CMD-01, CMD-03 mis à jour ;
  REG-08 (jalons), REG-09 (action M) et CST-13 ajoutés ; CST-03 en
  section 13 ; M ignoré pendant le réglage ; transitions d'EINK.md,
  section 14. Le code revient à `v2.3-avant-profils`.

- [x] **7. Implémenter le réglage retenu** (`adjust`, `constants`,
  `input`, `controller`, `kitchen_timer`, `render`, `main`, tests ; le code
  des profils se consulte par `git diff v2.3-avant-profils v2.3-profils`).
  - Profil H par défaut : pas de REG-02 (CST-03), jalons de CST-13 dans
    les deux sens, appui sur la molette en jauge de démarrage et en
    démarrage lié (REG-09), M ignoré en réglage et en réglage lié.
  - Renommer l'action A en M dans le code (`KEV_ACKNOWLEDGE` devient
    `KEV_PUSH`, `EV_ACKNOWLEDGE` devient `EV_PUSH`) et dans les tests.
  - Retirer le champ `repeat` d'`input_event_t` et sa numérotation par la
    file, le paramètre `repeat` de `adjust_total` et la table CST-04 ;
    vider `RETIRED_STILL_CITED` de `tools/coverage.py`.
  - Tests sur l'hôte (parcours de jalons, ±30 min selon le dernier cran,
    bornes 0 et 24 h, M ignoré), retirer REG-08 et REG-09 de
    `SPEC_NOT_YET`, images de référence si l'écran change.
  - Carte : vérification rapide du réglage à la molette.

- [ ] **8. Essais d'utilisation, tour suivant.** Quelques jours en cuisine
  (DEVELOPMENT.md, section 2), avec la nouvelle machine et les économies
  d'énergie, le rappel grisé et le réglage à la molette retenus aux
  étapes 2 à 7. Livrable : rapport d'essai. À observer en particulier : la cloche et la
  lune, la jauge au relâchement, la suspension pendant un réglage, le
  réglage lié, la durée de la Veille, la réactivité de l'écran et de la
  molette.
- [ ] **9. Correctifs.** Tri du rapport, corrections, constantes, évolutions
  de SPEC.md avec l'accord de Benoît (DEVELOPMENT.md, section 3).

## 2. Étapes reportées

Aucune pour l'instant. Une étape de la section 1 qui ne peut pas être
réalisée vient ici, avec l'accord de Benoît.

## 3. Évolutions et ajustements déjà notés

Aucun pour l'instant. Les points notés jusqu'ici (accélération de la
molette, campagne d'essais du réglage, R quand il reste moins d'une minute)
sont repris par les étapes 2 à 7.

**Critères de sortie** des essais : aucun défaut bloquant ou gênant ouvert, les
OUV et CST concernés tranchés, les points d'observation du CoreInk renseignés.
Il n'y a plus de bilan matériel : on reste sur le CoreInk (CLAUDE.md, « Choix
du matériel »).
