# Retimer : spécification des besoins

Version de travail du 22 novembre 2026, alignée sur le M5Stack CoreInk le
12 décembre 2026. Ce document décrit le comportement attendu de la minuterie
telle qu'elle est réalisée sur le CoreInk (CLAUDE.md, « Choix du matériel ») :
une molette à trois positions, deux boutons, un buzzer et un écran e-ink.
L'affichage sur cet écran et l'enchaînement des écrans sont détaillés dans
[docs/EINK.md](docs/EINK.md) (besoins `INK-xx`). La minuterie décompte le
temps ; elle n'est pas responsable de la cuisson. La cuisson n'apparaît ici que comme cas d'usage.
Le document est en deux parties :

- la **partie 1** rassemble ce qui est établi ;
- la **partie 2** rassemble ce qui reste à définir : le matériel, et les valeurs
  et comportements à fixer lors des essais d'utilisation.

Les **essais d'utilisation** se font sur une version préliminaire de la
minuterie : on développe une première version, on l'utilise quelques jours en
cuisine, puis on garde ce qui fonctionne et on améliore le reste. Les valeurs
(CST) et les comportements (OUV) de la partie 2 seront fixés à l'issue de ces
essais.

## Identifiants

Chaque exigence porte un identifiant stable, formé d'un préfixe de thème et d'un
numéro : `DEM-01`, `ACQ-03`, etc. Ces identifiants servent à relier la
spécification aux développements : on les cite dans les commits, les pull
requests, les tests et les commentaires du code (par exemple « Implémente
DEM-01 »).

Règles :

- un identifiant n'est **jamais réutilisé ni renuméroté**, même si l'on déplace ou
  réorganise les sections ;
- une exigence reformulée sans changer de comportement (par exemple pour
  nommer la commande réelle du CoreInk) garde son identifiant ;
- une nouvelle exigence prend le numéro suivant disponible dans son thème ;
- une exigence abandonnée reste dans le document, barrée, avec la raison ;
- quand un point de la partie 2 est tranché, il devient une exigence de la
  partie 1 avec un nouvel identifiant, et le point d'origine est barré avec un
  renvoi (par exemple « tranché, voir ACQ-09 »).

| Préfixe | Thème |
|---|---|
| GEN | Principes généraux |
| CMD | Commandes et signaux |
| PLG | Plages de réglage |
| REG | Réglage |
| DEM | Démarrage |
| ECH | Échéances, sonnerie et alertes |
| MOD | Modification en cours de décompte |
| ACQ | Arrêt et acquittement |
| ETA | États et transitions |
| ERR | Comportement en cas d'erreur |
| HP | Hors périmètre |
| MAT | Matériel à choisir (partie 2, tranché : CoreInk) |
| CST | Constantes à fixer lors des essais d'utilisation (partie 2) |
| OUV | Comportements à valider lors des essais d'utilisation (partie 2) |

## Contexte

Le prototype de 2020 (CircuitPython sur Adafruit PyBadge) a montré l'utilité d'une
minuterie qui rappelle régulièrement de vérifier la cuisson. Il a aussi montré ses
limites :

- pas de mise en veille, donc une autonomie faible ;
- trois compteurs fixes au lieu d'une minuterie globale et d'une minuterie rappel ;
- commande sans les mains par le capteur de luminosité de la carte, peu fiable
  quand la lumière est faible ;
- aucune électronique sur mesure, et un code qui ne tourne plus sur les versions
  actuelles de CircuitPython.

## Vocabulaire

| Terme | Définition |
|---|---|
| **Minuterie** | L'ensemble formé par la minuterie globale et la minuterie rappel. C'est aussi le nom de l'appareil. |
| **Minuterie globale** | Décompte le temps total. |
| **Décompte** | Période pendant laquelle la minuterie globale, et éventuellement la minuterie rappel, comptent le temps. |
| **Minuterie rappel** | Se déclenche à intervalle régulier pendant le décompte pour signaler qu'il faut agir : retourner les légumes, arroser la viande, rabattre la pâte. Facultative. (Le « retimer » du prototype.) |
| **Échéance** | Moment où la minuterie globale ou la minuterie rappel arrive à zéro. |
| **Sonnerie** | Signal sonore émis une seule fois à chaque échéance. |
| **Alerte** | Signal visuel, non intrusif, qui persiste après la sonnerie tant que l'échéance n'a pas été acquittée. Elle permet de voir qu'on a manqué une sonnerie. Il y a deux alertes distinctes : l'**alerte de rappel** et l'**alerte de fin**. |
| **Acquitter** | Indiquer à la minuterie qu'on a pris connaissance d'une échéance. L'acquittement éteint l'alerte. |
| **Dépassement** | Période qui suit l'échéance de la minuterie globale : la cuisson continue au-delà du temps prévu si personne n'est là. |
| **Chronomètre de dépassement** | Compte le temps écoulé depuis l'échéance de la minuterie globale (ECH-09), pour savoir de combien la cuisson a dépassé si la sonnerie a été manquée. |
| **Dernier programme** | La minuterie globale et la minuterie rappel telles qu'elles étaient au départ du dernier décompte (DEM-07). |
| **Arrêt** | Appareil éteint ; on le rallume par le bouton marche (ETA-29, ETA-30). |
| **Cran** | Un pas de réglage : un appui sur la molette vers le haut ou le bas, ou une répétition quand on la maintient. |
| **Minuterie matérielle** | Périphérique du microcontrôleur qui le réveille pendant qu'il est éteint (GEN-05). À ne pas confondre avec la minuterie globale ou la minuterie rappel. |

---

# Partie 1 : ce qui est établi

## 1. Principes

- **GEN-01. Tout se fait sur l'appareil.** Pas d'application, pas de téléphone,
  pas de connexion nécessaire.
- **GEN-02. Un seul décompte à la fois.**
- **GEN-03. Pas de modes.** Chaque commande a une seule fonction, toujours la
  même. Pas de bouton de démarrage : la minuterie démarre d'elle-même quand on
  cesse de la régler. L'appui sur la molette sert uniquement à acquitter.
  Seule exception, assumée : depuis zéro, le bouton du rappel règle aussi la
  globale (réglage lié, REG-06).
- **GEN-04. Non intrusif.** À une échéance, on est déjà en train d'agir : la
  minuterie ne continue pas à sonner. Elle montre en revanche clairement qu'une
  échéance n'a pas été acquittée.
- **GEN-05. Autonomie la plus longue possible.** Le microcontrôleur est éteint
  entre deux événements. Il n'est réveillé que par une minuterie matérielle, dont
  la période dépend de l'état, ou par une action de l'utilisateur.
- **GEN-06. Réglages ajustables.** Toutes les valeurs de réglage (délais, pas,
  seuils, motifs de sonnerie et d'alerte) sont regroupées dans des tables de
  constantes, pour pouvoir les faire évoluer rapidement lors des essais.
- **GEN-07. Développement sur Mac Apple Silicon sans Rosetta.** Toute la chaîne
  de développement du matériel retenu (compilateur, outil de flashage, débogueur)
  doit fonctionner nativement sur un Mac à processeur Apple. C'est un critère
  éliminatoire dans le choix du matériel.

## 2. Commandes et signaux

| Id | Élément | Rôle |
|---|---|---|
| CMD-01 | Molette haut / bas | Augmenter / diminuer la minuterie globale, en la réglant ou en la modifiant ; maintenue, elle répète en accélérant (REG-03). |
| CMD-02 | Bouton du rappel (bouton marche, sous la molette) | Régler et modifier la minuterie rappel : chaque appui passe à l'intervalle suivant d'une liste prédéfinie (REG-06). Il allume aussi l'appareil à l'Arrêt (ETA-30). |
| CMD-03 | Appui sur la molette | Acquitter l'échéance en cours. |
| ~~CMD-04~~ | ~~Capteur « mains sales »~~ | Hors périmètre, voir HP-04 (12 décembre 2026). |
| CMD-05 | Écran e-ink | Montrer le temps restant de la minuterie globale, en haut, et de la minuterie rappel, en dessous, à côté des commandes qui les règlent ; signaler l'imminence du démarrage ; porter les alertes (CMD-07) et l'indicateur de batterie (CMD-08, ERR-07). Un décompte lointain s'affiche avec moins de précision. Détail : docs/EINK.md. |
| CMD-06 | Buzzer | Émettre la sonnerie : plusieurs bips brefs sur 1 à 2 s, et non une tonalité continue. |
| CMD-07 | Alertes à l'écran | Signaux visuels persistants jusqu'à l'acquittement, portés par l'écran ; l'alerte de rappel et l'alerte de fin sont distinguables (docs/EINK.md, INK-40 à INK-43). |
| CMD-08 | Indicateur de batterie | Montrer l'état de la batterie sous la forme d'une icône classique de batterie qui se vide, sans aucun chiffre, seul le remplissage de l'icône variant. États : en charge, chargée, 66 %, 33 %, moins de 10 % (voir CST-11). Mis à jour seulement hors de la Veille (ETA-01) ; figé en Veille, absent à l'Arrêt (docs/EINK.md, INK-70). Le niveau « moins de 10 % » vaut indicateur de batterie faible (ERR-07). |
| CMD-09 | Bouton au-dessus de l'écran | Recharger le dernier programme d'un seul geste (DEM-07). |

## 3. Plages de réglage

| Id | Minuterie | Minimum | Maximum |
|---|---|---|---|
| PLG-01 | Globale | 5 s (la valeur 0 reste atteignable : elle arrête le décompte, voir ACQ-01) | 24 h |
| PLG-02 | Rappel | 0 (désactivée) | 1 h (2 h jusqu'au 6 décembre 2026) |

- **PLG-03.** Un décompte court, par exemple 45 s pour le micro-ondes, doit être
  possible, sans minuterie rappel.
- **PLG-04.** **Au réglage, la minuterie rappel est toujours nulle ou
  strictement inférieure à la minuterie globale** : un rappel qui tomberait
  après la fin ne sonnerait jamais. Régler le rappel ne peut pas le faire
  dépasser la globale. Pendant le décompte, une relance du rappel qui
  tomberait après la fin est traitée par ECH-07.

## 4. Réglage

- **REG-01.** On règle toujours la minuterie globale **à partir de la valeur
  affichée**, c'est-à-dire du temps restant. Exemple : pour un décompte de
  30 min dont 10 min sont passées, l'affichage indique 20 min, et la molette
  part de 20 min, pas de 30. La minuterie rappel, elle, part de l'intervalle
  réglé (REG-06).
- **REG-02.** Le pas d'un cran dépend de **la valeur de départ** : partant de 0,
  on avance de 5 s ; partant de 2 h, on avance directement de 5 min.
- **REG-03.** Le pas d'un cran dépend aussi de **la durée du maintien** de la
  molette : plus on la maintient longtemps, plus le pas grandit. Par exemple 5 s, puis 10 s, puis 30 s ;
  ou 5 min, puis 10 min.
- **REG-04.** Les seuils et les pas sont définis dans des tables de constantes
  (voir CST-03 et CST-04).
- **REG-05.** **Quand on règle la minuterie globale au niveau du rappel, le
  rappel descend avec elle** : il prend la plus grande valeur réglable encore
  inférieure à la globale (PLG-04), et passe à zéro s'il n'y en a plus.
  Exemple, avec des rappels de 1, 2, 3, 5, 10, 15, 20, 30, 45 et 60 min : globale
  à 60 min et rappel à 30 min ; la globale ramenée à 25 min donne un rappel de
  20 min, à 15 min un rappel de 10 min, à 2 min un rappel de 1 min, à 1 min ou
  moins un rappel à zéro.
- **REG-06.** **La minuterie rappel se règle par une liste d'intervalles
  prédéfinis** (table de constantes, GEN-06) : chaque appui sur le bouton du
  rappel passe à l'intervalle qui suit l'intervalle réglé, et revient à
  l'arrêt après le dernier ; la liste s'arrête aux intervalles inférieurs à
  la globale (PLG-04). Depuis zéro, le même bouton règle aussi la globale
  (réglage lié) : la globale doit toujours être supérieure au rappel (PLG-04),
  et à 00:00 aucun rappel ne serait réglable ; le bouton monte donc la
  globale avec lui, à deux fois le rappel. En cuisine, le rappel se règle presque toujours sur quelques
  valeurs rondes. Règles de détail : docs/EINK.md, INK-63 et INK-64.

## 5. Démarrage

- **DEM-01.** Quand l'utilisateur relâche les commandes et que la
  minuterie globale n'est pas nulle, la minuterie attend un **délai de
  démarrage** (voir CST-01).
- **DEM-02.** Pendant ce délai, l'affichage signale par un moyen bien visible
  que le décompte va démarrer : une jauge qui se remplit (docs/EINK.md, INK-30
  à INK-37).
- **DEM-03.** Toute action de réglage pendant ce délai le recommence.
- **DEM-04.** À la fin du délai, le décompte démarre.
- **DEM-05.** Le délai de démarrage compte **depuis la fin de l'action de
  réglage**, pas depuis son début : tant que l'utilisateur agit sur une
  commande, le délai ne court pas et rien ne signale encore le démarrage.
- **DEM-06.** **Un réglage se termine toujours par le délai de démarrage**,
  y compris pendant un décompte (MOD-05) : l'utilisateur sait toujours à quoi
  s'attendre.
- **DEM-07.** **Dernier programme.** Quand aucun décompte n'est en cours ni
  suspendu (réglage avant le départ, minuteries à zéro, ou dépassement), la
  commande « dernier programme » (CMD-09) recharge la minuterie globale et la minuterie rappel
  du dernier décompte, puis le délai de démarrage s'applique comme après un
  réglage. Si aucun programme n'est mémorisé, elle ramène les deux minuteries
  à zéro. Le dernier programme est mémorisé au départ de chaque décompte et
  survit à l'Arrêt et aux coupures d'alimentation (ERR-09). Usage type : la
  gaufre suivante, en un seul geste.

## 6. Échéances, sonnerie et alertes

- **ECH-01.** À l'échéance de la minuterie rappel, une sonnerie est émise une
  fois, puis l'alerte de rappel reste active jusqu'à l'acquittement.
- **ECH-02.** À l'échéance de la minuterie globale, même règle non intrusive :
  une sonnerie, puis l'alerte de fin jusqu'à l'acquittement.
- **ECH-03.** La fin du décompte est un **événement distinct** : elle déclenche
  sa sonnerie et l'alerte de fin même si une alerte de rappel attend d'être
  acquittée.
- **ECH-04.** À l'échéance de la minuterie globale, la minuterie rappel s'arrête
  et une éventuelle alerte de rappel s'éteint : quand la cuisson est finie, il
  n'est plus nécessaire de retourner les légumes. Seule l'alerte de fin reste
  active.
- **ECH-05.** La minuterie rappel **repart de l'acquittement** : la prochaine
  échéance tombe un intervalle après l'acquittement, pas à une heure fixe depuis
  le démarrage.
- **ECH-06.** Tant qu'une échéance de la minuterie rappel n'est pas acquittée, la
  minuterie rappel ne redémarre pas ; aucune nouvelle sonnerie n'est émise.
- **ECH-07.** Quand la minuterie rappel repart (après un acquittement, ou à
  la reprise d'un décompte suspendu) et que sa prochaine échéance tomberait à
  la fin du décompte ou après, elle passe à zéro, comme après ACQ-02 : il n'y
  a plus de rappel pour ce décompte, et la minuterie globale sonnera la fin.
  On arrose toutes les 20 min, mais s'il ne reste que 5 min de cuisson, on
  n'arrose plus. Un nouveau réglage peut la réactiver (MOD-04).
- **ECH-08.** Si les deux échéances coïncident, seule l'échéance de la minuterie
  globale sonne.
- **ECH-09.** **Chronomètre de dépassement.** À l'échéance de la minuterie
  globale, en même temps que la sonnerie, un chronomètre part de zéro et
  compte le temps écoulé depuis l'échéance ; la minuterie globale reste
  affichée à zéro. L'alerte de fin et le chronomètre durent jusqu'à
  l'acquittement, qui les arrête, ou au plus CST-10 : le chronomètre s'arrête
  alors en indiquant qu'au moins CST-10 s'est écoulé, et la minuterie passe en
  Veille (ETA-28), pour préserver la batterie. C'est l'usage normal : à la fin
  d'une cuisson, on n'acquitte pas, on sert le plat ; la fois suivante, on
  retrouve la minuterie en Veille. Inutile de faire tourner le chronomètre des
  heures : il sert à savoir si l'on a été distrait, et depuis combien de temps.

## 7. Modification en cours de décompte

Les minuteries restent modifiables pendant le décompte : en fin de cuisson, on
doit souvent allonger ou raccourcir les temps.

- **MOD-01.** La molette modifie le temps restant de la minuterie globale.
- ~~**MOD-02.** L'encodeur « minuterie rappel » modifie le temps restant avant la
  prochaine échéance de rappel, et l'intervalle utilisé ensuite. Le comportement
  exact est à fixer lors des essais (voir OUV-02).~~ Remplacé par MOD-06
  (6 décembre 2026).
- ~~**MOD-03.** Le décompte continue pendant qu'on tourne.~~ Remplacé par
  MOD-05 (6 décembre 2026).
- **MOD-04.** Après ACQ-02, on peut réactiver la minuterie rappel en la
  remontant pendant le même décompte ; c'est un nouveau réglage. A priori, à
  confirmer lors des essais (OUV-08).
- **MOD-05.** **Le décompte est suspendu pendant une modification.** Dès
  qu'on modifie une minuterie, les deux minuteries s'arrêtent ; le décompte
  reprend à la fin du délai de démarrage (DEM-06), à partir des valeurs
  affichées, et le temps de la modification ne compte pas. Une modification
  traduit une évolution de la cuisson : quelques secondes de jauge ne
  changent rien à une cuisson qu'on allonge de 5 min, et le comportement
  reste toujours le même.
- **MOD-06.** **Modifier la minuterie rappel pendant un décompte** remplace
  à la fois le temps restant avant la prochaine échéance de rappel et
  l'intervalle des échéances suivantes. Le décompte étant suspendu (MOD-05),
  la prochaine échéance tombe un intervalle après la reprise.

## 8. Arrêt et acquittement

Par les commandes de réglage :

- **ACQ-01.** **Ramener la minuterie globale à zéro** arrête le décompte et
  acquitte tout.
- **ACQ-02.** **Ramener la minuterie rappel à l'arrêt** acquitte l'échéance de rappel
  en cours et désactive la minuterie rappel pour la suite du décompte.
- **ACQ-03.** Toute autre modification d'une minuterie dont l'échéance n'est pas
  acquittée vaut probablement acquittement (par exemple, passer la minuterie
  rappel de 5 à 10 min). À confirmer lors des essais (voir OUV-01).

Par l'appui sur la molette :

- **ACQ-04.** **Un appui sur la molette** acquitte l'échéance en attente (rappel ou fin) et éteint l'alerte
  correspondante. Les deux alertes ne sont jamais actives en même temps
  (ECH-04).
- **ACQ-05.** Un appui sans échéance en attente n'a aucun effet.
- **ACQ-10.** Acquitter la fin du décompte (pendant le dépassement) arrête le
  chronomètre et ramène la minuterie globale et la minuterie rappel à zéro.

- ~~**ACQ-06.** Capteur « mains sales ».~~ ~~**ACQ-07.** Retour visuel du
  geste.~~ ~~**ACQ-08.** Geste abandonné.~~ ~~**ACQ-09.** Capteur actif
  seulement en alerte.~~ Hors périmètre, voir HP-04 (12 décembre 2026).

## 9. États

| Id | État | Description | Microcontrôleur |
|---|---|---|---|
| ETA-01 | Veille | Aucun décompte en cours, aucune alerte. | Éteint ; réveillé par la molette vers le haut ou le bouton du rappel (docs/EINK.md, INK-68). |
| ETA-02 | Réglage | Aucun décompte en cours, ou décompte suspendu (MOD-05) ; l'utilisateur agit sur les commandes. | Éveillé. |
| ETA-03 | Démarrage imminent | Délai de démarrage en cours, l'affichage signale le démarrage imminent (DEM-02). | Éveillé. |
| ETA-04 | Décompte | Les minuteries décomptent. L'alerte de rappel peut être active. | Éteint entre deux réveils programmés (échéance, prochain changement de la valeur affichée de l'une des deux minuteries, motif d'alerte) ; réveillé aussi par une action de l'utilisateur (molette, boutons). |
| ~~ETA-05~~ | ~~Terminé~~ | Remplacé par ETA-22 (6 décembre 2026). | |
| ETA-22 | Dépassement | La minuterie globale est arrivée à zéro ; le chronomètre de dépassement tourne (ECH-09). Seule l'alerte de fin est active (ECH-04). | Réveillé selon le besoin de l'affichage du chronomètre, et par une action de l'utilisateur (molette, boutons). |
| ETA-23 | Arrêt | Appareil éteint après une longue inactivité (ETA-29). | Hors tension ; rallumé par le bouton marche (bouton du rappel). |

- **ETA-06.** L'alerte de rappel n'est pas un état à part : c'est un indicateur
  qui ne peut être actif qu'en Décompte.
- ~~**ETA-07.** En Terminé, l'affichage indique « 00:00 ». L'alerte de fin est
  portée par les indicateurs d'alerte (CMD-07).~~ Remplacé par ETA-09.
- **ETA-09.** En Dépassement, la minuterie globale indique « 00:00 » et le
  chronomètre de dépassement s'affiche à la place de la minuterie rappel.
  L'alerte de fin est portée par les indicateurs d'alerte (CMD-07).
- **ETA-08.** En Veille, l'écran garde le dernier affichage, marqué d'un
  symbole de sommeil (docs/EINK.md, INK-68).

Transitions :

| Id | Depuis | Événement | Vers |
|---|---|---|---|
| ETA-10 | Veille | Molette vers le haut ou bouton du rappel | Réglage |
| ETA-11 | Réglage | Commandes relâchées, minuterie globale non nulle | Démarrage imminent |
| ETA-12 | Réglage | Aucune action pendant le délai d'inactivité, minuterie globale nulle | Veille |
| ETA-13 | Démarrage imminent | Action de réglage | Réglage |
| ETA-14 | Démarrage imminent | Fin du délai de démarrage | Décompte |
| ETA-15 | Décompte | Échéance de la minuterie rappel | Décompte (sonnerie, alerte de rappel active) |
| ETA-16 | Décompte | Acquittement de l'alerte de rappel | Décompte (minuterie rappel relancée, sauf après ACQ-02 ; à zéro dans le cas d'ECH-07) |
| ~~ETA-17~~ | ~~Décompte~~ | Remplacé par ETA-24. | |
| ~~ETA-18~~ | ~~Décompte~~ | Remplacé par ETA-25. | |
| ~~ETA-19~~ | ~~Terminé~~ | Remplacé par ETA-26. | |
| ~~ETA-20~~ | ~~Terminé~~ | Remplacé par ETA-27 (OUV-07 tranché). | |
| ~~ETA-21~~ | ~~Terminé~~ | Remplacé par ETA-28. | |
| ETA-24 | Décompte | Échéance de la minuterie globale | Dépassement (sonnerie, alerte de fin active, chronomètre parti de zéro) |
| ETA-25 | Décompte | Minuterie globale ramenée à zéro (ACQ-01) | Réglage, minuteries à zéro ; puis Veille après le délai d'inactivité (ERR-01) |
| ETA-26 | Dépassement | Acquittement de l'alerte de fin | Réglage, minuteries à zéro (ACQ-10) |
| ETA-27 | Dépassement | Molette ou bouton du rappel | Réglage, minuteries à zéro : l'action arrête le chronomètre et ne règle rien |
| ETA-28 | Dépassement | Aucun acquittement pendant CST-10 (l'usage normal, ECH-09) | Veille (le chronomètre s'arrête en indiquant qu'au moins CST-10 s'est écoulé) |
| ETA-29 | Veille | Aucune action jusqu'à CST-12 après la dernière action (CST-12 englobe CST-02 ou CST-10) | Arrêt |
| ETA-30 | Arrêt | Bouton marche (bouton du rappel) | Réglage, minuteries à zéro |
| ETA-31 | Décompte | Action de réglage | Réglage, décompte suspendu (MOD-05) ; il reprend après le délai de démarrage (ETA-11, ETA-14) |
| ETA-32 | Dépassement, ou Réglage et Démarrage imminent sans décompte suspendu | Commande « dernier programme » (DEM-07) | Réglage, dernier programme chargé (minuteries à zéro s'il n'y en a pas) ; puis, à la fin de l'action, Démarrage imminent (ETA-11), ou Veille après le délai d'inactivité si la globale est nulle (ETA-12) |
| ETA-33 | Tout état hors Décompte | Aucune interaction pendant CST-12 (30 min) | Arrêt, en passant par la Veille (ETA-12, ETA-28, ETA-29). Cas ci-dessous. |

**Cas de l'arrêt par inactivité (ETA-33).** Une interaction est une commande actionnée par l'utilisateur ; l'échéance de la globale en est une, car elle sonne et affiche. Le délai CST-12 se compte depuis la dernière interaction, et la Veille n'en est que le reste du délai (CST-12 moins CST-02 ou CST-10) :

| Cas | Dernière interaction | Arrêt | Veille |
|---|---|---|---|
| a. Appareil allumé, rien touché (ou toutes les minuteries ramenées à zéro, ACQ-01) | Allumage, ou dernière commande | CST-12 plus tard | Après CST-02 |
| b. Réglage abandonné à zéro (ERR-01) | Relâchement de la commande | CST-12 plus tard | Après CST-02 |
| c. Dépassement acquitté (ACQ-10) | Acquittement | CST-12 plus tard | Après CST-02 |
| d. Dépassement jamais acquitté (ECH-09, usage normal) | Échéance de la globale | CST-12 plus tard | Après CST-10 |
| e. Réveil de la Veille avant l'arrêt (ETA-12) | La commande qui réveille | CST-12 plus tard : l'arrêt prévu est annulé | Après CST-02 |
| f. Décompte en cours, suspendu ou non (MOD-05) | Sans objet | Jamais : l'appareil sert | Jamais |

Seules les commandes qui réveillent l'appareil comptent en Veille (ETA-29) : une commande qui ne le réveille pas ne relance pas le délai.

## 10. Comportement en cas d'erreur

| Id | Situation | Comportement attendu |
|---|---|---|
| ERR-01 | Minuterie globale nulle à la fin du réglage | Le décompte ne démarre pas ; retour en veille après le délai d'inactivité. |
| ERR-02 | Échéance de rappel jamais acquittée | Pas de nouvelle sonnerie de rappel ; l'alerte de rappel continue jusqu'à son acquittement ou jusqu'à la fin du décompte (ECH-04). |
| ~~ERR-03~~ | ~~Fin du décompte jamais acquittée~~ | Remplacé par ERR-10 (6 décembre 2026), lui-même retiré : voir ECH-09 et ETA-28. |
| ERR-04 | Appui sur la molette sans échéance en attente | Aucun effet. |
| ~~ERR-05~~ | ~~Geste incomplet ou mal reconnu~~ | Hors périmètre, voir HP-04 (12 décembre 2026). |
| ERR-06 | Réglage au-delà des plages | La valeur reste bloquée au minimum ou au maximum. |
| ERR-07 | Batterie faible | Un indicateur s'affiche (le niveau « moins de 10 % » de CMD-08) ; la minuterie n'interrompt jamais un décompte en cours tant que la batterie le permet (seuil : voir CST-09). |
| ~~ERR-08~~ | ~~Coupure d'alimentation pendant un décompte~~ | Remplacé par ERR-09 (6 décembre 2026, dernier programme). |
| ERR-09 | Coupure d'alimentation pendant un décompte, ou Arrêt | Seul le dernier programme (DEM-07) est conservé : au retour du courant, la minuterie redémarre comme à l'allumage de l'appareil, minuteries à zéro. |
| ~~ERR-10~~ | ~~Fin du décompte jamais acquittée~~ | Retiré (6 décembre 2026) : ne pas acquitter la fin n'est pas une erreur mais l'usage normal (on sert le plat), décrit par ECH-09 et ETA-28. |

## 11. Hors périmètre de cette version

- **HP-01.** Application mobile ou connexion à un téléphone.
- **HP-02.** Plusieurs décomptes en parallèle.
- **HP-03.** Thermomètre ou autre capteur de cuisson connecté.
- **HP-04.** Capteur « mains sales » pour acquitter sans contact (geste de la
  main, avec un retour visuel progressif à l'écran, actif seulement en
  alerte). Le CoreInk n'en a pas ; un capteur pourra être branché plus tard
  sur son port Grove. Remplace CMD-04, ACQ-06 à ACQ-09, ERR-05, MAT-06 et
  OUV-03 (12 décembre 2026).

---

# Partie 2 : ce qui reste à définir

## 12. Matériel

Tranché : M5Stack CoreInk (CLAUDE.md, « Choix du matériel » ; capacités de la
carte dans [docs/coreink.md](docs/coreink.md)). Les points ci-dessous sont
gardés, barrés, pour la traçabilité.

| Id | Sujet | Tranché (12 décembre 2026) |
|---|---|---|
| ~~MAT-01~~ | ~~Microcontrôleur et langage~~ | ESP32-PICO-D4, en C11 (CLAUDE.md, « Chaîne de développement »). |
| ~~MAT-02~~ | ~~Chaîne de développement~~ | ESP-IDF et esptool, natifs sur Mac Apple Silicon (CLAUDE.md, « Chaîne de développement »). |
| ~~MAT-03~~ | ~~Affichage~~ | Écran e-ink 200 × 200 (CMD-05, docs/EINK.md). |
| ~~MAT-04~~ | ~~Affichage réduit~~ | Retenu : trois niveaux, précis, dizaine et minute (docs/EINK.md, INK-01 à INK-05 ; CST-08). |
| ~~MAT-05~~ | ~~Moyen des alertes~~ | L'écran, par inversion (CMD-07, docs/EINK.md, INK-40 à INK-43). |
| ~~MAT-06~~ | ~~Capteur « mains sales »~~ | Hors périmètre, voir HP-04. |
| ~~MAT-07~~ | ~~Bouton d'acquittement~~ | Appui sur la molette (CMD-03). |
| ~~MAT-08~~ | ~~Encodeurs~~ | Molette à trois positions et deux boutons (CMD-01, CMD-02, CMD-09). |
| ~~MAT-09~~ | ~~Émetteur sonore~~ | Buzzer du CoreInk (CMD-06, CST-05). |
| ~~MAT-10~~ | ~~Alimentation~~ | Batterie LiPo interne de 390 mAh, pas de piles du commerce (limite connue, CLAUDE.md). |
| ~~MAT-11~~ | ~~Boîtier~~ | Boîtier du CoreInk ; écran de 0 à 50 °C (CLAUDE.md). |
| ~~MAT-12~~ | ~~Affichage en Veille~~ | Dernier affichage gardé (ETA-08, docs/EINK.md, INK-68). |

## 13. À fixer lors des essais d'utilisation

Valeurs à placer dans les tables de constantes (GEN-06) :

| Id | Constante | Valeur de départ |
|---|---|---|
| CST-01 | Délai de démarrage | 4 s (la jauge de démarrage d'EINK.md, INK-33, compte un cran de moins que de secondes : 3 s ne donneraient que 2 crans) |
| CST-02 | Délai d'inactivité en réglage avant la veille | 2 min |
| CST-03 | Pas initial selon la valeur de départ | 5 s à partir de 0 ; 5 min à partir de 2 h ; paliers intermédiaires à définir |
| CST-04 | Accélération selon la durée du maintien de la molette | par exemple 5 s, 10 s, 30 s ; 5 min, 10 min |
| CST-05 | Motif de la sonnerie | rappel : trois bips de 120 ms séparés de 120 ms (0,6 s) ; fin : deux groupes de trois bips de 120 ms séparés de 80 ms, 400 ms entre les groupes (1,44 s) ; une seule fois, sans répétition ; 2,7 kHz sur le CoreInk. Retenu tel quel après les essais (6 décembre 2026). |
| CST-06 | Motifs des alertes | rappel : zone du rappel inversée ; fin : écran entier inversé ; sans clignotement (docs/EINK.md, INK-41, INK-67) |
| CST-07 | Rafraîchissement de l'affichage en décompte | à chaque changement de la valeur affichée, selon son niveau de précision (docs/EINK.md, INK-16 à INK-19) |
| CST-08 | Seuils de passage entre les niveaux d'affichage (si affichage réduit) | valeurs retenues (docs/EINK.md, INK-05) : globale précis jusqu'à 2 min, dizaine jusqu'à 20 min, minute au-delà ; rappel précis jusqu'à 20 s, dizaine jusqu'à 10 min, minute au-delà |
| CST-09 | Seuil de batterie faible | moins de 10 % (niveau le plus bas de CST-11) ; tension retenue : docs/EINK.md, section 11 |
| CST-10 | Durée du dépassement : chronomètre et alerte de fin avant le passage en Veille (ECH-09, ETA-28) | 10 min (1 h jusqu'au 6 décembre 2026) |
| CST-11 | Niveaux de l'indicateur de batterie (CMD-08) | en charge, chargée, 66 %, 33 %, moins de 10 % ; seuils en tension : docs/EINK.md, section 11 (INK-53) |
| CST-12 | Délai d'inactivité avant l'Arrêt (ETA-29), compté depuis la dernière action (depuis l'échéance de la globale après un dépassement). Il englobe le délai qui précède la Veille (CST-02, CST-10) : la Veille dure CST-12 moins ce délai | 30 min, soit une Veille de 28 min après ZÉRO (20 min après un dépassement) ; à revoir pour l'autonomie |

Comportements à trancher. Seules les questions à valider pendant les essais
restent ici. Les questions de conception sont tranchées et passent en partie 1.

| Id | Question |
|---|---|
| OUV-01 | Modifier une minuterie dont l'échéance n'est pas acquittée vaut-il acquittement ? A priori oui (ACQ-03). |
| ~~OUV-02~~ | ~~Comment la modification de la minuterie rappel en cours de décompte se répartit-elle entre le temps restant avant la prochaine échéance et l'intervalle des échéances suivantes (MOD-02) ?~~ Tranché, voir MOD-06. |
| ~~OUV-03~~ | ~~Quel geste retient-on pour le capteur « mains sales » ?~~ Hors périmètre, voir HP-04. |
| ~~OUV-04~~ | ~~Faut-il limiter la durée de l'alerte de fin non acquittée ?~~ Tranché, voir ECH-09, ETA-28 et CST-10. |
| ~~OUV-05~~ | ~~Faut-il reprendre un décompte interrompu par une coupure d'alimentation ?~~ Tranché, voir ERR-09. |
| ~~OUV-06~~ | ~~Que montre l'affichage en Veille et en Terminé ?~~ Tranché, voir ETA-08, ETA-09 et MAT-12. |
| ~~OUV-07~~ | ~~En Terminé, tourner un encodeur acquitte-t-il et commence-t-il un nouveau réglage (ETA-20) ?~~ Tranché, voir ETA-27 : la rotation arrête le chronomètre et ramène à zéro, sans régler. |
| OUV-08 | Après ACQ-02, peut-on réactiver la minuterie rappel pendant le même décompte (MOD-04) ? A priori oui. |
| ~~OUV-09~~ | ~~Le capteur « mains sales » est-il actif hors alerte ?~~ Tranché, voir ACQ-09, puis hors périmètre (HP-04). |
