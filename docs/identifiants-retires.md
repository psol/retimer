# Identifiants retirés

Journal des identifiants d'exigences retirés de [SPEC.md](../SPEC.md) et de
[EINK.md](EINK.md). Ces documents ne gardent que les besoins vivants ; ce
journal sert à deux choses :

- **ne jamais réutiliser un numéro** : un identifiant listé ici ne peut plus
  désigner une autre exigence. `tools/coverage.py` échoue si un identifiant
  de SPEC.md ou d'EINK.md figure dans ce journal, et affiche le prochain
  numéro libre de chaque thème ;
- **retrouver ce que désignait un ancien identifiant**, cité dans un commit,
  une pull request ou un essai daté, et ce qui le remplace. Le code et les
  tests ne citent plus d'identifiant retiré : `tools/coverage.py` le
  vérifie.

Règles :

- on retire une exigence en la supprimant de son document et en ajoutant ici
  une ligne : identifiant, libellé d'origine (résumé), date, et ce qui la
  remplace ou la raison du retrait ;
- un point de la partie 2 de SPEC.md (MAT, OUV) tranché devient une exigence
  de la partie 1 ou un renvoi vers la solution, et passe ici ;
- un identifiant déplacé d'un document à l'autre (par exemple ETA-10 à
  ETA-32, de SPEC.md vers la table des transitions d'EINK.md, section 14)
  n'est pas retiré : il garde son numéro et ne figure pas ici.

## SPEC.md

| Identifiant | Libellé d'origine | Retiré le | Remplacé par, ou raison |
|---|---|---|---|
| REG-03 | Le pas d'un cran dépend aussi de la durée du maintien de la molette : plus on la maintient, plus le pas grandit (par exemple 5 s, 10 s, 30 s ; 5 min, 10 min) | 22 décembre 2026 | REG-08 : la molette maintenue passe de jalon en jalon (CST-13), l'essai du 22 décembre ayant montré que l'accélération saute les valeurs usuelles. |
| CST-04 | Accélération selon la durée du maintien de la molette | 22 décembre 2026 | CST-13 (jalons). |
| CMD-04 | Capteur « mains sales » | 12 décembre 2026 | Hors périmètre : HP-04. |
| MOD-02 | L'encodeur du rappel modifie le temps restant avant la prochaine échéance et l'intervalle suivant, comportement exact à fixer en essai (OUV-02) | 6 décembre 2026 | MOD-06. |
| MOD-03 | Le décompte continue pendant qu'on tourne | 6 décembre 2026 | MOD-05 (décompte suspendu pendant une modification). |
| ACQ-06 | Le capteur « mains sales » permet d'acquitter sans contact, sans remplacer le bouton | 12 décembre 2026 | Hors périmètre : HP-04. |
| ACQ-07 | Le capteur guide l'utilisateur à l'écran par un retour visuel progressif | 12 décembre 2026 | Hors périmètre : HP-04. |
| ACQ-08 | Un geste abandonné n'acquitte rien | 12 décembre 2026 | Hors périmètre : HP-04. |
| ACQ-09 | Le capteur n'est actif qu'en alerte | 12 décembre 2026 | Hors périmètre : HP-04. |
| CST-11 | Niveaux de l'indicateur de batterie : en charge, chargée, 66 %, 33 %, moins de 10 % | 19 décembre 2026 | CMD-08 ne demande plus qu'un indicateur ; ses niveaux sont décrits dans EINK.md, INK-53. |
| ETA-05 | État Terminé | 6 décembre 2026 | ETA-22 (Dépassement). |
| ETA-07 | En Terminé, l'affichage indique « 00:00 », l'alerte de fin est portée par les indicateurs d'alerte | 6 décembre 2026 | ETA-09. |
| ETA-17 | Décompte → Terminé à l'échéance de la globale | 6 décembre 2026 | ETA-24. |
| ETA-18 | Décompte → Veille quand la globale est ramenée à zéro | 6 décembre 2026 | ETA-25. |
| ETA-19 | Terminé → Veille à l'acquittement de la fin | 6 décembre 2026 | ETA-26. |
| ETA-20 | Terminé : une rotation acquitte-t-elle et commence-t-elle un réglage ? | 6 décembre 2026 | ETA-27 (OUV-07 tranché). |
| ETA-21 | Terminé → Veille sans acquittement | 6 décembre 2026 | ETA-28. |
| ERR-03 | Fin du décompte jamais acquittée | 6 décembre 2026 | ERR-10, lui-même retiré : voir ECH-09 et ETA-28. |
| ERR-05 | Geste incomplet ou mal reconnu | 12 décembre 2026 | Hors périmètre : HP-04. |
| ERR-08 | Coupure d'alimentation pendant un décompte : rien n'est conservé | 6 décembre 2026 | ERR-09 (le dernier programme est conservé). |
| ERR-10 | Fin du décompte jamais acquittée | 6 décembre 2026 | Ce n'est pas une erreur mais l'usage normal (on sert le plat) : ECH-09 et ETA-28. |
| MAT-01 | Microcontrôleur et langage | 12 décembre 2026 | ESP32-PICO-D4, en C11 (CLAUDE.md, « Chaîne de développement »). |
| MAT-02 | Chaîne de développement native sur Mac Apple Silicon | 12 décembre 2026 | ESP-IDF et esptool (CLAUDE.md, « Chaîne de développement ») ; le besoin reste GEN-07. |
| MAT-03 | Type d'écran, clignotement souhaité | 12 décembre 2026 | Écran e-ink : CMD-05, EINK.md. |
| MAT-04 | Affichage réduit, par niveaux | 12 décembre 2026 | EINK.md, INK-01 à INK-05 ; CST-08. |
| MAT-05 | Moyen des alertes (LED ou écran) | 12 décembre 2026 | L'écran, par inversion : CMD-07, EINK.md, INK-40 à INK-43. |
| MAT-06 | Type de capteur « mains sales » | 12 décembre 2026 | Hors périmètre : HP-04. |
| MAT-07 | Bouton d'acquittement | 12 décembre 2026 | Appui sur la molette : CMD-03. |
| MAT-08 | Encodeurs | 12 décembre 2026 | Molette et deux boutons : CMD-01, CMD-02, CMD-09. |
| MAT-09 | Émetteur sonore | 12 décembre 2026 | Buzzer : CMD-06, CST-05. |
| MAT-10 | Alimentation, piles du commerce de préférence | 12 décembre 2026 | Batterie LiPo interne de 390 mAh (limite connue, CLAUDE.md). |
| MAT-11 | Boîtier | 12 décembre 2026 | Boîtier du CoreInk, écran de 0 à 50 °C (CLAUDE.md). |
| MAT-12 | Affichage en Veille selon la technologie d'écran | 12 décembre 2026 | ETA-08, EINK.md, INK-68. |
| OUV-01 | Modifier une minuterie dont l'échéance n'est pas acquittée vaut-il acquittement ? A priori oui | 20 décembre 2026 | ACQ-03 confirmé (oui), tel que réalisé par la machine à états des écrans (EINK.md, section 14). |
| OUV-02 | Répartition de la modification du rappel entre temps restant et intervalle suivant | 6 décembre 2026 | MOD-06. |
| OUV-03 | Geste et seuils du capteur « mains sales » | 12 décembre 2026 | Hors périmètre : HP-04. |
| OUV-04 | Limiter la durée de l'alerte de fin non acquittée ? | 23 novembre 2026 | ECH-09, ETA-28, CST-10. |
| OUV-05 | Reprendre un décompte interrompu par une coupure d'alimentation ? | 23 novembre 2026 | ERR-09. |
| OUV-06 | Que montre l'affichage en Veille et en Terminé ? | 23 novembre 2026 | ETA-08, ETA-09. |
| OUV-07 | En Terminé, une rotation acquitte-t-elle et commence-t-elle un réglage ? | 6 décembre 2026 | ETA-27 : l'action arrête le chronomètre et ramène à zéro, sans régler. |
| OUV-08 | Après ACQ-02, peut-on réactiver la minuterie rappel pendant le même décompte ? A priori oui | 20 décembre 2026 | MOD-04 confirmé (oui), tel que réalisé par la machine à états des écrans (EINK.md, section 14). |
| OUV-09 | Le capteur « mains sales » est-il actif hors alerte ? | 23 novembre 2026 | Tranché par ACQ-09, puis hors périmètre : HP-04. |

## EINK.md

| Identifiant | Libellé d'origine | Retiré le | Remplacé par, ou raison |
|---|---|---|---|
| INK-17 | Prochain réveil : chaque minuterie contribue indépendamment à la date du prochain réveil | 19 décembre 2026 | INK-74 (minuteries toujours synchronisées, au plus une mise à jour par seconde). |
| INK-12 | Rémanence du réglage : 5 s de précis après chaque réglage ou révélation | 6 décembre 2026 | INK-65 (un réglage suspend le décompte, la révélation donne 15 s). |
| INK-31 | Libellé fixe « AVANT DÉPART » à la place de « TOTAL » | 29 novembre 2026 | La globale n'a plus de libellé (INK-50) ; la jauge signale le démarrage (INK-32). |
| INK-35 | Toute action vide la jauge | 6 décembre 2026 | INK-62 (jauge masquée tant qu'un bouton est tenu, partie au relâchement). |
| INK-37 | Place et disparition de la jauge, visible pendant le Réglage | 6 décembre 2026 | INK-62 ; la place et la disparition restent dans INK-34. |
| INK-51 | (libellé de la globale) | 29 novembre 2026 | Le besoin est dans INK-50. |
