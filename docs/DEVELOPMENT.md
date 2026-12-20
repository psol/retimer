# DEVELOPMENT.md

Méthode de développement, d'essai et de versions du dépôt Retimer. Elle vaut
au-delà d'un plan donné ; [docs/PLAN.md](PLAN.md) ne garde que ce qui reste à
faire. À lire avec [CLAUDE.md](../CLAUDE.md), [SPEC.md](../SPEC.md) et
[EINK.md](EINK.md).

Sommaire :

1. Tests techniques
2. Tests d'usage (essais d'utilisation)
3. Rapport d'essai et phase de correctifs
4. Versions et branches

---

## 1. Tests techniques

Les tests techniques vérifient que le logiciel **fait ce que dit SPEC.md**. Ils
sont automatisés autant que possible et ne demandent pas de cuisiner.

### 1.1 Pourquoi pas seulement un firmware de test suivi sur la console

La pratique Arduino (flasher un programme de test et lire la console) marche,
mais elle est lente : flasher prend du temps, il faut la carte, et on ne peut pas
attendre 24 h pour tester une échéance. La pratique courante en embarqué est de
**séparer la logique du matériel** et de tester la logique **sur l'ordinateur**
(tests sur l'hôte), en quelques secondes. L'architecture de CLAUDE.md est
conçue pour cela. Le test sur la carte reste utile, mais seulement pour ce qui
touche au matériel.

| Niveau | Quoi | Où | Quand |
|---|---|---|---|
| Tests unitaires sur l'hôte | `constants`, `adjust`, `kitchen_timer`, `controller`, `render`, `boot_cause`, et la part sans matériel de `input`, `eink_display` (`eink_refresh`, `eink_wait`, `eink_controller` avec contrôleur simulé), `rtc_alarm` (BM8563 simulée) et `refresh_log` | Mac et CI | À chaque modification ; avant chaque commit. |
| Tests de scénario sur l'hôte | Séquences d'événements complètes (régler, démarrer, rappels, fin) avec une horloge simulée | Mac et CI | Idem. |
| Compilation du firmware | Projet ESP-IDF complet | CI | À chaque pull request. |
| Tests sur la carte | Pilotes `eink_display` (`coreink/`), `input` (`coreink/`), `signals`, `power`, `rtc_alarm` (`coreink/`), stockage en NVS | CoreInk, console série | À chaque modification d'un pilote. |
| Recette technique | Version complète, liste de contrôle | CoreInk | Avant chaque version d'essai. |

### 1.2 Tests sur l'hôte

- **Outil** : [Unity](https://github.com/ThrowTheSwitch/Unity), framework de
  test en C très répandu en embarqué, celui qu'utilise ESP-IDF. Le même code de
  test pourra tourner sur la carte si besoin.
- **Projet** : `test/host/`, un projet CMake indépendant d'ESP-IDF, compilé
  avec le compilateur du Mac (clang natif arm64) et lancé avec `ctest`. Il ne
  compile que les composants sans dépendance matérielle : c'est aussi la
  preuve qu'ils restent portables.
- **Temps simulé** : `kitchen_timer` reçoit l'heure de l'extérieur (CLAUDE.md). Un
  test peut donc faire avancer le temps de 24 h en une microseconde et vérifier
  chaque échéance au milliseconde près (PLG-01, ECH-05, ECH-07, ETA-28).
- **Traçabilité** : chaque test porte dans son nom l'exigence qu'il vérifie,
  par exemple `test_ECH_05_ETA_16_reminder_restarts_from_ack`. Le script
  `tools/coverage.py` liste les identifiants de la partie 1 de SPEC.md (et
  les transitions ETA de la section 14 d'EINK.md) et les besoins `INK-xx` de
  [EINK.md](EINK.md) sans test (CI) ; un besoin INK sans test doit figurer
  dans l'une de ses listes d'exceptions (description, carte ou essai, pas
  encore implémenté avec l'étape de PLAN.md). Il échoue aussi si un
  identifiant du [journal des identifiants retirés](identifiants-retires.md)
  est réutilisé ou encore cité dans le code ou les tests.
- **Rendu** : `render` produit un tampon 200×200. Les tests l'écrivent en image
  PBM et le comparent à une image de référence enregistrée dans le dépôt (tests
  d'instantané). On relit ainsi les écrans sans flasher, et on voit toute
  modification involontaire de l'affichage.
- **Écrans de référence à relire** : après tout changement de rendu, on
  régénère les images de référence (`RETIMER_UPDATE_REFERENCES=1`, avant
  `ctest`), puis les PNG de `docs/ecrans/` avec `python3 tools/screens.py`
  (Pillow requis). Les deux jeux d'images vont dans la même pull request,
  pour que Benoît relise les écrans sans carte.
- **Couverture** : mesurée à la demande, pas en CI, avec gcovr (`pip install
  gcovr`) : `cmake -S test/host -B /tmp/cov -DRETIMER_SANITIZERS=OFF
  -DCMAKE_C_FLAGS=--coverage -DCMAKE_EXE_LINKER_FLAGS=--coverage`, puis
  `cmake --build /tmp/cov`, `ctest --test-dir /tmp/cov` et `gcovr -r .
  /tmp/cov --filter components/`. Les lignes non couvertes sont des gardes
  défensives. Ce que
  `main` et les pilotes font encore se vérifie sur la carte.
- **Qualité** : avertissements traités comme des erreurs (`-Wall -Wextra
  -Werror`), et AddressSanitizer et UndefinedBehaviorSanitizer activés sur
  l'hôte pour détecter les débordements et calculs indéfinis.
- **Intégration continue** : GitHub Actions lance les tests sur un runner
  macOS arm64 (ce qui vérifie aussi GEN-07 pour cette partie) et compile le
  firmware dans l'image Docker officielle d'ESP-IDF (application principale,
  puis les trois applications d'essai de `test/board/` en parallèle). Elle ne
  se déclenche que sur les pull requests (`pull_request`), pas sur chaque
  poussée ni après la fusion sur master : avec un seul contributeur, le run
  d'une PR teste déjà le résultat de la fusion, et les doublons ne font que
  ralentir. Un nouveau commit annule le run obsolète de la même PR.

### 1.3 Tests sur la carte

Pour les pilotes, on garde la pratique connue, en la structurant : des
**applications d'essai** sous `test/board/`, dont le résultat se lit dans
`idf.py monitor` ou à l'œil et à l'oreille, et les vérifications datées de
[verifications-carte.md](verifications-carte.md). Il y en a trois :
`diagnostic` (une étape par pilote), `discharge` (décharge de la batterie pour
calibrer l'indicateur, [mesures.md](mesures.md)) et `rtc_alarm` (alarme de la
BM8563, essais F1, F2, G et H). Le firmware lui-même sert aux vérifications de
chaque étape, au besoin avec des durées réduites (`RETIMER_FAST_TIMINGS`,
`components/constants`). Ce qu'on vérifie par pilote :

- `eink_display` : mise à jour partielle chaque seconde pendant une heure, puis
  observation des traces ; rafraîchissement complet ; inversion d'une zone ;
- `input` : anti-rebond, répétition accélérée au maintien de la molette ;
- `signals` : motifs de sonnerie (CST-05) ;
- `power` : réveil par minuterie et par chacune des commandes, conservation
  de l'état en mémoire RTC, extinction complète sur batterie (3V3 à 0 V), et
  **mesure de la consommation** en veille et éveillé (multimètre ou wattmètre
  USB), pour estimer l'autonomie ;
- `rtc_alarm` : armement, réveil de la carte éteinte, drapeau effacé avant
  l'extinction.

Les tests Unity sur la carte n'ont pas été nécessaires jusqu'ici. Plus tard,
l'outil `pytest-embedded` d'Espressif peut lire la console automatiquement ;
il ne vaut l'investissement que si les tests sur la carte se multiplient.

### 1.4 Recette technique

Liste de contrôle passée sur le CoreInk avant de remettre une version à
l'essai : chaque transition du tableau ETA (ETA-10 à ETA-33), les cas d'erreur
(ERR-01 à ERR-09), un décompte court (PLG-03), un décompte long avec rappels,
et une nuit en veille. Le résultat est noté dans la pull request de la version.

### 1.5 Journal série : version de développement et version sans journal

Tout ce que le firmware écrit sur la console passe par le journal d'ESP-IDF
(`ESP_LOGx`, y compris la relecture du journal INK-23) : le niveau se règle
donc en un seul endroit, sans toucher au code. Un journal qui n'écrit rien
évite de réveiller l'UART et économise un peu d'énergie.

- **Développement** (par défaut, journal actif, `sdkconfig.defaults`) :
  `idf.py build`.
- **Sans journal** (`sdkconfig.quiet`, niveau « aucun » pour le programme et
  le chargeur de démarrage), construite à partir du même commit poussé :

  ```
  idf.py -B build-quiet -D SDKCONFIG=build-quiet/sdkconfig \
         -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.quiet" build
  ```

- **Firmware d'essai à profils** (`RETIMER_TRIAL_PROFILES`, étapes 4 et 5 du
  plan de l'itération molette), journal actif, à ne flasher que pour la soirée
  d'essais comparatifs : il embarque huit profils de réglage à la molette (A, B,
  C, E à jalons, D à pas ronds, F, G et H à jalons avec un saut de 30 min par P (F) ou par l'appui de la molette (G, et H qui retire 30 min si le dernier geste descendait) pendant un réglage, `components/adjust/adjust_trial.c`). P, à ZÉRO,
  passe au profil suivant au lieu de recharger le dernier programme ; une
  lettre entre la jauge et la batterie dit le profil (il survit à la veille
  profonde, un allumage repart de A) ; le journal note chaque geste (appui,
  répétition, relâchement avec la valeur réglée) et chaque valeur affichée :

  ```
  idf.py -B build-trial -D SDKCONFIG=build-trial/sdkconfig \
         -D CMAKE_C_FLAGS=-DRETIMER_TRIAL_PROFILES build
  ```

  La version normale ne change pas. L'option disparaît ou reste à l'étape 6.

- Piège : `sdkconfig` est généré au premier `idf.py build` et ne relit plus
  les fichiers `sdkconfig.defaults*` ensuite. Pour changer de version dans un
  même dossier de construction, supprimer son `sdkconfig` (d'où le fichier
  et le dossier séparés ci-dessus).
- Les messages de la ROM de l'ESP32 au démarrage à froid ne dépendent pas de
  ce réglage : ils restent, à chaque allumage seulement.
- Tout nouveau message passe par `ESP_LOGx`, jamais par `printf`.

## 2. Tests d'usage (essais d'utilisation)

Les tests d'usage vérifient que **ce que dit SPEC.md convient en cuisine**. Ils
ne cherchent pas des bogues (c'est le rôle des tests techniques), mais des
réponses : les valeurs CST, les comportements OUV, et les points à observer sur
le CoreInk listés en section 2.1.

### 2.1 Points à observer sur le CoreInk

Pendant les essais, on observe en particulier (voir aussi [EINK.md](EINK.md)) :

1. lisibilité et traces après des heures de rafraîchissement partiel ;
2. rendu de la jauge de démarrage imminent (EINK.md, INK-36) ;
3. intérêt des niveaux d'affichage dizaine et minute (EINK.md, INK-01 à INK-05) ;
4. réveil par la molette et le bouton depuis la veille (non documenté par
   M5Stack) et réveil par l'alarme du BM8563 depuis l'extinction complète
   (essais F1, F2 et G de `verifications-carte.md`) ;
5. audibilité du buzzer en cuisine ;
6. autonomie réelle de la batterie : courant total sur batterie dans chaque
   mode (veille profonde, veille légère, extinction). Le pont de mesure de la
   batterie consomme à lui seul environ 170 µA tant que la carte est allumée
   (il est coupé avec Q4 à l'extinction), plus que l'ESP32 en veille
   profonde (calcul d'après le schéma, `coreink.md`, section 6).

### 2.2 Tests techniques et tests d'usage

Les deux sortes de tests sont séparées :

| | Tests techniques | Tests d'usage |
|---|---|---|
| Question | Le logiciel est-il conforme à la spécification ? | La spécification est-elle la bonne ? |
| Qui | Automatique, et Claude ou Benoît sur la carte | Benoît, en cuisinant |
| Quand | En continu | Sur une version d'essai, après la recette technique |
| Référence | Partie 1 de SPEC.md | Partie 2 de SPEC.md et points d'observation de la section 2.1 |
| Résultat | Vert ou rouge | Rapport d'essai |
| Où c'est rangé | `test/` | `docs/essais/` |

Déroulement d'un tour d'essai :

1. une version taguée (`v2.0`, `v2.1`…), avec ses constantes ;
2. quelques jours d'utilisation normale, sans forcer les situations ;
3. un journal court rempli après chaque utilisation (5 minutes) ;
4. le rapport d'essai rédigé à la fin du tour, à partir du journal.

Un modèle de journal et un modèle de rapport sont dans `docs/essais/`.

## 3. Rapport d'essai et phase de correctifs

### 3.1 Ce qu'on attend du rapport d'essai

Un fichier par tour, `docs/essais/essai-N.md` :

1. **Contexte** : dates, version et commit essayés, valeurs des constantes.
2. **Journal résumé** : une ligne par utilisation (date, plat, programme
   réglé, durée, nombre de rappels, incident éventuel).
3. **Réponses aux questions ouvertes** : pour chaque OUV et CST concerné,
   ce qui a été observé, la valeur ou le comportement proposé, et le degré de
   certitude (net, à confirmer, pas d'avis).
4. **Points d'observation du CoreInk** (section 2.1) : lisibilité et traces,
   démarrage imminent, niveaux d'affichage, réveil, audibilité du buzzer, autonomie
   mesurée.
5. **Observations** : tout le reste, chacune classée :
   - **défaut** : la minuterie ne fait pas ce que dit SPEC.md ;
   - **ajustement** : une constante à changer ;
   - **évolution** : SPEC.md devrait dire autre chose ;
   - **matériel** : limite du CoreInk, notée dans docs/coreink.md.

   Avec une gravité : **bloquant** (empêche d'utiliser la minuterie),
   **gênant**, **mineur**.
6. **Avis global** : la minuterie a-t-elle servi ? qu'est-ce qui a manqué ?

Claude peut préparer le rapport à partir du journal ; Benoît le valide.

### 3.2 Phase de correctifs

Le rapport est trié en lots, chaque lot dans sa propre pull request :

| Catégorie | Traitement |
|---|---|
| Défaut | D'abord un test qui reproduit le défaut et échoue, puis la correction. Le test reste. |
| Ajustement | Changement de la table de constantes, avec l'observation qui le justifie dans le commit. |
| Évolution | Mise à jour de SPEC.md avec `/spec`, **avec l'accord de Benoît** : un OUV tranché devient une exigence de la partie 1 avec un nouvel identifiant, ou confirme une exigence existante ; une CST retenue passe en partie 1 avec son identifiant (SPEC.md, « Identifiants »). Puis développement et tests. |
| Matériel | Noté dans docs/coreink.md ; contournement logiciel si c'est simple. |

Ordre : les défauts bloquants, puis les évolutions de SPEC.md (elles changent ce
qu'on teste), puis le reste.

Après les correctifs, recette technique (section 1.4), version suivante
(`v2.1`, `v2.2`…), et nouveau tour d'essai si des questions restent ouvertes.

## 4. Versions et branches

- `master` : la version stable. On y arrive par pull request, après relecture.
- Branches de travail : une par étape ou par lot de correctifs.
- Tags, dans la continuité de `v1.0` et `v1.1` (le prototype) :
  - `v2.0` : la première version préliminaire, remise en essai ;
  - `v2.1`, `v2.2`… : une version par tour de correctifs, chacune remise en
    essai ;
  - `v2.0.1`, `v2.1.1`… : une correction urgente pendant un tour d'essai (un
    défaut bloquant), sans attendre la fin du tour.
- Le rapport d'essai cite la version essayée. La fin des essais n'a pas de
  numéro à part : c'est la dernière version `v2.x` qui remplit les critères de
  sortie, notée comme telle dans sa release.
- Les tags sont annotés et ne sont jamais déplacés une fois poussés.
