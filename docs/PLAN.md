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
ajouté le retrait du code mort ; viennent ensuite les essais en cuisine et
leurs suites. Les renvois « étape 4 », « étape 9 » de
`verifications-carte.md` désignent la numérotation de plans précédents.

**Ne pas refaire ce qui est déjà validé** (demande de Benoît, 6 décembre
2026). Chaque étape ne vérifie sur la carte que ce qu'elle change ou ajoute ;
une vérification ancienne n'est reprise que si l'étape touche le code
qu'elle couvrait et qu'un test sur l'hôte ne suffit pas, et on le dit dans
la pull request.

- [ ] **1. Retirer le code mort des alertes** (`kitchen_timer`, `constants`,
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

- [ ] **2. Essais d'utilisation, tour suivant.** Quelques jours en cuisine
  (DEVELOPMENT.md, section 2), avec la nouvelle machine et les économies
  d'énergie. Livrable : rapport d'essai. À observer en particulier : la cloche et la
  lune, la jauge au relâchement, la suspension pendant un réglage, le
  réglage lié, la durée de la Veille, la réactivité de l'écran et de la
  molette.
- [ ] **3. Correctifs.** Tri du rapport, corrections, constantes, évolutions
  de SPEC.md avec l'accord de Benoît (DEVELOPMENT.md, section 3).

## 2. Étapes reportées

Aucune pour l'instant. Une étape de la section 1 qui ne peut pas être
réalisée vient ici, avec l'accord de Benoît.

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

**Critères de sortie** des essais : aucun défaut bloquant ou gênant ouvert, les
OUV et CST concernés tranchés, les points d'observation du CoreInk renseignés.
Il n'y a plus de bilan matériel : on reste sur le CoreInk (CLAUDE.md, « Choix
du matériel »).
