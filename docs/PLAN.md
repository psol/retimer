# Retimer : plan de réalisation

Ce plan est temporaire : il est effacé quand toutes ses étapes sont réalisées
(CLAUDE.md, « Où va chaque information »). Le prototype de 2020 est archivé, le
README écrit, la chaîne, la logique métier, les pilotes CoreInk et l'assemblage
faits. La méthode de test, d'essai et de versions est dans
[DEVELOPMENT.md](DEVELOPMENT.md). Les besoins sont dans [SPEC.md](../SPEC.md),
le matériel provisoire et l'architecture dans [CLAUDE.md](../CLAUDE.md),
l'affichage e-ink et les commandes dans [EINK.md](EINK.md).

Chaque étape a sa case : on la coche quand l'étape est réalisée, c'est-à-dire
fusionnée dans `master` avec ses tests sur l'hôte et, si elle touche le
matériel, sa vérification sur la carte (`verifications-carte.md`). Une étape =
une pull request. Les commits, les tests et le code citent les identifiants
`INK-xx`, `CMD-xx`… concernés.

**Tests automatiques, pour chaque étape** : tout changement qui peut se tester
sur l'hôte met à jour les tests de `test/host` dans la même pull request (tests
nouveaux ou modifiés, images de référence du rendu relues par Benoît, noms de
tests portant l'identifiant du besoin). Le test doit échouer sans le
changement. Seule exception prévue : le rafraîchissement toutes les 24 h
(étape 9), qui ne se teste pas tel quel. Ce qui ne se teste que sur la carte a sa
vérification dans `verifications-carte.md`. Chaque étape retire aussi de
`tools/coverage.py` les besoins `INK-xx` qu'elle implémente.

## 1. Étapes d'implémentation

Les étapes 1 à 8 sont réalisées et effacées (historique : `git log`).

- [x] **10. Vérification d'ensemble et mise à jour des documents.**
  - Tous les tests de `test/host` à jour et au vert. Recette technique
    (DEVELOPMENT.md, section 1.4) : faite au fil des étapes (décision de
    Benoît, 2 décembre 2026), pas de passage complet supplémentaire.
  - `verifications-carte.md` et `docs/coreink.md` à jour ; renvois vers
    EINK.md corrects.
  - Première version d'essai taguée `v2.0` (DEVELOPMENT.md, section 4) sur le
    commit de fusion de cette étape, par Benoît (une session cloud ne pousse
    pas de tag).

## 2. Étapes suivantes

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
- **Consommation** (demande de Benoît, 24 novembre 2026) : veille légère de
  l'ESP32 pendant les mises à jour de l'écran, contrôleur de l'écran éteint
  entre deux mises à jour, journaux série coupés en version d'essai, CPU à
  80 MHz, aligner le rappel sur la seconde de la globale (remarque du 29
  novembre 2026, jusqu'à deux mises à jour par seconde). Détail, estimations et
  décision d'implémentation (`power_wait_until`) : `docs/coreink.md`, section 6,
  « Pistes d'optimisation de la consommation ». Mesurer l'autonomie sur batterie
  d'abord.
- **Extinction automatique en Veille** (idée de Benoît) : veille de 30 à 60 min
  hors décompte, puis extinction. Prérequis de l'étape 9. Description :
  `docs/coreink.md`, section 4. Ne rien inscrire dans SPEC.md sans l'accord de
  Benoît.
- **Délai de démarrage** (ajustement, CST) : porté à 4 s avec la jauge
  (étape 6) ; à réévaluer en essai, car il reste court pour régler plusieurs
  minutes.
- **Premier appui perdu au réveil** (défaut) : depuis la Veille, il faut
  appuyer, attendre, puis appuyer de nouveau.

**Critères de sortie** des essais : aucun défaut bloquant ou gênant ouvert, les
OUV et CST concernés tranchés, les points d'observation du CoreInk renseignés.
On passe alors au bilan matériel (étape 13).
