# Retimer : spécification des besoins

Version de travail du 22 novembre 2026. Ce document décrit le comportement
attendu de la nouvelle minuterie. La minuterie décompte le temps ; elle n'est pas
responsable de la cuisson. La cuisson n'apparaît ici que comme cas d'usage.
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
| REG | Réglage par les encodeurs |
| DEM | Démarrage |
| ECH | Échéances, sonnerie et alertes |
| MOD | Modification en cours de décompte |
| ACQ | Arrêt et acquittement |
| ETA | États et transitions |
| ERR | Comportement en cas d'erreur |
| HP | Hors périmètre |
| MAT | Matériel à choisir (partie 2) |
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
| **Arrêt** | Appareil éteint ; on le rallume par sa commande de mise en marche (ETA-29, ETA-30). |
| **Minuterie matérielle** | Périphérique du microcontrôleur qui le réveille pendant qu'il est éteint (GEN-05). À ne pas confondre avec la minuterie globale ou la minuterie rappel. |

---

# Partie 1 : ce qui est établi

## 1. Principes

- **GEN-01. Tout se fait sur l'appareil.** Pas d'application, pas de téléphone,
  pas de connexion nécessaire.
- **GEN-02. Un seul décompte à la fois.**
- **GEN-03. Pas de modes.** Chaque commande a une seule fonction, toujours la
  même. Pas de bouton de démarrage : la minuterie démarre d'elle-même quand on
  cesse de la régler. Un bouton sert uniquement à acquitter.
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
| CMD-01 | Encodeur rotatif « minuterie globale » | Régler et modifier la minuterie globale. |
| CMD-02 | Encodeur rotatif « minuterie rappel » | Régler et modifier la minuterie rappel. |
| CMD-03 | Bouton d'acquittement | Acquitter l'échéance en cours. Obligatoire. |
| CMD-04 | Capteur « mains sales » | Acquitter sans contact. Souhaitable, selon le matériel (voir ACQ-06 à ACQ-08 et MAT-06). |
| CMD-05 | Affichage | Montrer le temps restant de la minuterie globale et de la minuterie rappel, et signaler l'imminence du démarrage. Il porte aussi le retour visuel du capteur « mains sales » (ACQ-07) et l'indicateur de batterie (CMD-08, ERR-07). Un affichage moins précis est permis pour les décomptes lointains (voir MAT-04). |
| CMD-06 | Émetteur sonore | Émettre la sonnerie : plusieurs bips brefs sur 1 à 2 s, et non une tonalité continue. |
| CMD-07 | Indicateurs d'alerte | Signaux visuels persistants jusqu'à l'acquittement ; l'alerte de rappel et l'alerte de fin doivent être distinguables (moyen à définir, voir MAT-05). |
| CMD-08 | Indicateur de batterie | Souhaitable, à condition que le matériel fournisse l'information et que l'écran permette de l'afficher : montrer l'état de la batterie sous la forme d'une icône classique de batterie qui se vide, sans aucun chiffre, seul le remplissage de l'icône variant. États : en charge, chargée, 66 %, 33 %, moins de 10 % (voir CST-11). Mis à jour seulement hors de la Veille (ETA-01) ; ce qu'on en voit en Veille et à l'Arrêt dépend de l'écran (MAT-12). Le niveau « moins de 10 % » vaut indicateur de batterie faible (ERR-07). |
| CMD-09 | Commande « dernier programme » | Recharger le dernier programme d'un seul geste (DEM-07). Souhaitable, selon le matériel. |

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

## 4. Réglage par les encodeurs

- **REG-01.** On tourne toujours **à partir de la valeur affichée**, c'est-à-dire
  du temps restant. Exemple : pour un décompte de 30 min dont 10 min sont passées,
  l'affichage indique 20 min, et tourner l'encodeur part de 20 min, pas de 30.
  Même principe pour la minuterie rappel.
- **REG-02.** Le pas d'un cran dépend de **la valeur de départ** : partant de 0,
  on avance de 5 s ; partant de 2 h, on avance directement de 5 min.
- **REG-03.** Le pas d'un cran dépend aussi de **la rotation continue** : plus on
  tourne longtemps, plus le pas grandit. Par exemple 5 s, puis 10 s, puis 30 s ;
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

## 5. Démarrage

- **DEM-01.** Quand l'utilisateur cesse de tourner les encodeurs et que la
  minuterie globale n'est pas nulle, la minuterie attend un **délai de
  démarrage** (voir CST-01).
- **DEM-02.** Pendant ce délai, l'affichage signale par un moyen bien visible
  que le décompte va démarrer (par exemple un clignotement, selon l'écran
  retenu ; voir MAT-03).
- **DEM-03.** Toute rotation pendant ce délai le recommence.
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
  Veille (ETA-28), pour préserver les piles. C'est l'usage normal : à la fin
  d'une cuisson, on n'acquitte pas, on sert le plat ; la fois suivante, on
  retrouve la minuterie en Veille. Inutile de faire tourner le chronomètre des
  heures : il sert à savoir si l'on a été distrait, et depuis combien de temps.

## 7. Modification en cours de décompte

Les minuteries restent modifiables pendant le décompte : en fin de cuisson, on
doit souvent allonger ou raccourcir les temps.

- **MOD-01.** L'encodeur « minuterie globale » modifie le temps restant.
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

Par les encodeurs :

- **ACQ-01.** **Ramener la minuterie globale à zéro** arrête le décompte et
  acquitte tout.
- **ACQ-02.** **Ramener la minuterie rappel à zéro** acquitte l'échéance de rappel
  en cours et désactive la minuterie rappel pour la suite du décompte.
- **ACQ-03.** Toute autre modification d'une minuterie dont l'échéance n'est pas
  acquittée vaut probablement acquittement (par exemple, ramener la minuterie
  rappel de 5 à 2 min). À confirmer lors des essais (voir OUV-01).

Par le bouton d'acquittement :

- **ACQ-04.** L'appareil a **au moins un bouton d'acquittement**. Un appui
  acquitte l'échéance en attente (rappel ou fin) et éteint l'alerte
  correspondante. Les deux alertes ne sont jamais actives en même temps
  (ECH-04).
- **ACQ-05.** Un appui sans échéance en attente n'a aucun effet.
- **ACQ-10.** Acquitter la fin du décompte (pendant le dépassement) arrête le
  chronomètre et ramène la minuterie globale et la minuterie rappel à zéro.

Par le capteur « mains sales », s'il est présent :

- **ACQ-06.** Selon le matériel, un capteur « mains sales » permet aussi
  d'acquitter sans contact. Il ne remplace pas le bouton.
- **ACQ-07.** Le capteur **guide l'utilisateur à l'écran**, comme un curseur sur
  un écran tactile : dès que le début d'un geste reconnu est détecté, l'écran
  l'indique, puis le retour visuel progresse avec le geste jusqu'à
  l'acquittement. Exemple, si le geste retenu est un mouvement de la main de haut
  en bas : quand la main est repérée, l'écran affiche une petite main avec une
  flèche, et la flèche grandit à mesure que la main avance.
- **ACQ-08.** Un geste commencé puis abandonné n'acquitte rien ; le retour visuel
  disparaît.
- **ACQ-09.** Le capteur « mains sales » n'est actif que lorsqu'une alerte est en
  attente. Le reste du temps, il est éteint : cela économise les piles et évite
  les faux gestes.

## 9. États

| Id | État | Description | Microcontrôleur |
|---|---|---|---|
| ETA-01 | Veille | Aucun décompte en cours, aucune alerte. | Éteint ; réveillé par une rotation d'encodeur. |
| ETA-02 | Réglage | Aucun décompte en cours, ou décompte suspendu (MOD-05) ; l'utilisateur tourne les encodeurs. | Éveillé. |
| ETA-03 | Démarrage imminent | Délai de démarrage en cours, l'affichage signale le démarrage imminent (DEM-02). | Éveillé. |
| ETA-04 | Décompte | Les minuteries décomptent. L'alerte de rappel peut être active. | Éteint entre deux réveils programmés (échéance, prochain changement de la valeur affichée de l'une des deux minuteries, motif d'alerte) ; réveillé aussi par une action de l'utilisateur (encodeur, bouton, capteur). |
| ~~ETA-05~~ | ~~Terminé~~ | Remplacé par ETA-22 (6 décembre 2026). | |
| ETA-22 | Dépassement | La minuterie globale est arrivée à zéro ; le chronomètre de dépassement tourne (ECH-09). Seule l'alerte de fin est active (ECH-04). | Réveillé selon le besoin de l'affichage du chronomètre, et par une action de l'utilisateur (encodeur, bouton, capteur). |
| ETA-23 | Arrêt | Appareil éteint après une longue inactivité (ETA-29). | Hors tension ; rallumé par la commande de mise en marche. |

- **ETA-06.** L'alerte de rappel n'est pas un état à part : c'est un indicateur
  qui ne peut être actif qu'en Décompte.
- ~~**ETA-07.** En Terminé, l'affichage indique « 00:00 ». L'alerte de fin est
  portée par les indicateurs d'alerte (CMD-07).~~ Remplacé par ETA-09.
- **ETA-09.** En Dépassement, la minuterie globale indique « 00:00 » et le
  chronomètre de dépassement s'affiche à la place de la minuterie rappel.
  L'alerte de fin est portée par les indicateurs d'alerte (CMD-07).
- **ETA-08.** En Veille, ce que montre l'affichage dépend de la technologie
  d'écran retenue (voir MAT-12).

Transitions :

| Id | Depuis | Événement | Vers |
|---|---|---|---|
| ETA-10 | Veille | Rotation d'un encodeur | Réglage |
| ETA-11 | Réglage | Aucune rotation, minuterie globale non nulle | Démarrage imminent |
| ETA-12 | Réglage | Aucune rotation pendant le délai d'inactivité, minuterie globale nulle | Veille |
| ETA-13 | Démarrage imminent | Rotation d'un encodeur | Réglage |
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
| ETA-27 | Dépassement | Rotation d'un encodeur | Réglage, minuteries à zéro : la rotation arrête le chronomètre et ne règle rien |
| ETA-28 | Dépassement | Aucun acquittement pendant CST-10 (l'usage normal, ECH-09) | Veille (le chronomètre s'arrête en indiquant qu'au moins CST-10 s'est écoulé) |
| ETA-29 | Veille | Aucune action jusqu'à CST-12 après la dernière action (CST-12 englobe CST-02 ou CST-10) | Arrêt |
| ETA-30 | Arrêt | Commande de mise en marche | Réglage, minuteries à zéro |
| ETA-31 | Décompte | Rotation d'un encodeur | Réglage, décompte suspendu (MOD-05) ; il reprend après le délai de démarrage (ETA-11, ETA-14) |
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
| ERR-04 | Appui sur le bouton d'acquittement sans échéance en attente | Aucun effet. |
| ERR-05 | Geste incomplet ou mal reconnu | Aucun acquittement ; le retour visuel disparaît. |
| ERR-06 | Rotation au-delà des plages | La valeur reste bloquée au minimum ou au maximum. |
| ERR-07 | Batterie faible | Un indicateur s'affiche (le niveau « moins de 10 % » de CMD-08) ; la minuterie n'interrompt jamais un décompte en cours tant que la batterie le permet (seuil : voir CST-09). |
| ~~ERR-08~~ | ~~Coupure d'alimentation pendant un décompte~~ | Remplacé par ERR-09 (6 décembre 2026, dernier programme). |
| ERR-09 | Coupure d'alimentation pendant un décompte, ou Arrêt | Seul le dernier programme (DEM-07) est conservé : au retour du courant, la minuterie redémarre comme à l'allumage de l'appareil, minuteries à zéro. |
| ~~ERR-10~~ | ~~Fin du décompte jamais acquittée~~ | Retiré (6 décembre 2026) : ne pas acquitter la fin n'est pas une erreur mais l'usage normal (on sert le plat), décrit par ECH-09 et ETA-28. |

## 11. Hors périmètre de cette version

- **HP-01.** Application mobile ou connexion à un téléphone.
- **HP-02.** Plusieurs décomptes en parallèle.
- **HP-03.** Thermomètre ou autre capteur de cuisson connecté.

---

# Partie 2 : ce qui reste à définir

## 12. Matériel

| Id | Sujet | Options et contraintes |
|---|---|---|
| MAT-01 | Microcontrôleur et langage | Doit pouvoir s'éteindre en ne laissant qu'une minuterie matérielle active, qui le réveille (GEN-05). Python n'est pas le meilleur choix pour cela. |
| MAT-02 | Chaîne de développement | Compilateur, outil de flashage et débogueur natifs sur Mac Apple Silicon, sans Rosetta (GEN-07). Certains outils de flashage en avaient encore besoin lors des derniers essais : à vérifier pour chaque option. |
| MAT-03 | Affichage | Type d'écran à choisir. À capacités équivalentes, la possibilité de clignoter (démarrage imminent, éventuellement alertes) est un plus, pas une obligation. |
| MAT-04 | Affichage réduit | Flexibilité ouverte, pas un besoin : si l'analyse montre que cela économise l'énergie sur le matériel retenu, une minuterie dont le terme est lointain peut s'afficher avec moins de précision, par niveaux : précis (« 01:43 »), dizaine (« 05:2- »), minute (« 32:-- »). Un tiret remplace un chiffre, sans arrondi (« 32:-- » : entre 32:00 et 32:59). Chaque minuterie suit sa règle selon son propre temps restant (par exemple « 05:4- » pour la globale et « 00:12 » pour le rappel), le rappel n'étant jamais moins précis que la globale, et le matériel se réveille à la prochaine date de changement parmi les deux. Seuils et règles de détail : voir CST-08, et docs/EINK.md pour le matériel retenu. |
| MAT-05 | Moyen des alertes | LED ou écran, selon le matériel retenu, avec un signal distinct pour l'alerte de rappel et l'alerte de fin. En dernier recours seulement, la sonnerie rejouée à intervalle espacé, puisqu'elle est intrusive. |
| MAT-06 | Capteur « mains sales » | Type à choisir en regardant les capteurs disponibles : un capteur de gestes semble le plus plausible ; l'audio est risqué mais pas exclu ; d'autres idées sont bienvenues. Il doit fonctionner quelle que soit la lumière, contrairement au capteur de luminosité du prototype, et permettre le retour visuel progressif à l'écran (ACQ-07). Souhaitable, non essentiel. |
| MAT-07 | Bouton d'acquittement | Modèle, emplacement, facilité d'appui avec les mains sales. |
| MAT-08 | Encodeurs | Modèle, nombre de crans par tour, disposition physique. |
| MAT-09 | Émetteur sonore | Haut-parleur ou buzzer, volume. |
| MAT-10 | Alimentation | De préférence des piles du commerce plutôt qu'une batterie rechargeable (souhaitable, non obligatoire). Type et nombre de piles, mesure du niveau de charge. |
| MAT-11 | Boîtier | Emplacement dans la cuisine, résistance à la chaleur et aux éclaboussures. |
| MAT-12 | Affichage en Veille | Dépend de la consommation de l'écran : un écran e-ink peut garder un message « pause » sans consommer ; une autre technologie devra sans doute s'éteindre après un temps sans activité. |

## 13. À fixer lors des essais d'utilisation

Valeurs à placer dans les tables de constantes (GEN-06) :

| Id | Constante | Valeur de départ |
|---|---|---|
| CST-01 | Délai de démarrage | 4 s (la jauge de démarrage d'EINK.md, INK-33, compte un cran de moins que de secondes : 3 s ne donneraient que 2 crans) |
| CST-02 | Délai d'inactivité en réglage avant la veille | 2 min |
| CST-03 | Pas initial selon la valeur de départ | 5 s à partir de 0 ; 5 min à partir de 2 h ; paliers intermédiaires à définir |
| CST-04 | Accélération selon la rotation continue | par exemple 5 s, 10 s, 30 s ; 5 min, 10 min |
| CST-05 | Motif de la sonnerie | rappel : trois bips de 120 ms séparés de 120 ms (0,6 s) ; fin : deux groupes de trois bips de 120 ms séparés de 80 ms, 400 ms entre les groupes (1,44 s) ; une seule fois, sans répétition ; 2,7 kHz sur le CoreInk. Retenu tel quel après les essais (6 décembre 2026). |
| CST-06 | Motifs des alertes | un motif pour le rappel, un autre pour la fin ; période à définir |
| CST-07 | Rafraîchissement de l'affichage en décompte | à définir selon l'écran et la consommation |
| CST-08 | Seuils de passage entre les niveaux d'affichage (si affichage réduit) | dépend du matériel ; valeurs retenues sur le CoreInk (docs/EINK.md, INK-05) : globale précis jusqu'à 2 min, dizaine jusqu'à 20 min, minute au-delà ; rappel précis jusqu'à 20 s, dizaine jusqu'à 10 min, minute au-delà |
| CST-09 | Seuil de batterie faible | moins de 10 % (niveau le plus bas de CST-11) ; à ajuster selon l'alimentation retenue |
| CST-10 | Durée du dépassement : chronomètre et alerte de fin avant le passage en Veille (ECH-09, ETA-28) | 10 min (1 h jusqu'au 6 décembre 2026) |
| CST-11 | Niveaux de l'indicateur de batterie (CMD-08) | en charge, chargée, 66 %, 33 %, moins de 10 % ; seuils exacts entre les niveaux à définir selon la mesure de charge disponible (MAT-10) |
| CST-12 | Délai d'inactivité avant l'Arrêt (ETA-29), compté depuis la dernière action (depuis l'échéance de la globale après un dépassement). Il englobe le délai qui précède la Veille (CST-02, CST-10) : la Veille dure CST-12 moins ce délai | 30 min, soit une Veille de 28 min après ZÉRO (20 min après un dépassement) ; à revoir pour l'autonomie |

Comportements à trancher. Seules les questions à valider pendant les essais
restent ici. Les questions de conception sont tranchées et passent en partie 1.

| Id | Question |
|---|---|
| OUV-01 | Modifier une minuterie dont l'échéance n'est pas acquittée vaut-il acquittement ? A priori oui (ACQ-03). |
| ~~OUV-02~~ | ~~Comment la modification de la minuterie rappel en cours de décompte se répartit-elle entre le temps restant avant la prochaine échéance et l'intervalle des échéances suivantes (MOD-02) ?~~ Tranché, voir MOD-06. |
| OUV-03 | Quel geste retient-on pour le capteur « mains sales », et avec quels seuils de reconnaissance (distance, vitesse, durée) ? |
| ~~OUV-04~~ | ~~Faut-il limiter la durée de l'alerte de fin non acquittée ?~~ Tranché, voir ECH-09, ETA-28 et CST-10. |
| ~~OUV-05~~ | ~~Faut-il reprendre un décompte interrompu par une coupure d'alimentation ?~~ Tranché, voir ERR-09. |
| ~~OUV-06~~ | ~~Que montre l'affichage en Veille et en Terminé ?~~ Tranché, voir ETA-08, ETA-09 et MAT-12. |
| ~~OUV-07~~ | ~~En Terminé, tourner un encodeur acquitte-t-il et commence-t-il un nouveau réglage (ETA-20) ?~~ Tranché, voir ETA-27 : la rotation arrête le chronomètre et ramène à zéro, sans régler. |
| OUV-08 | Après ACQ-02, peut-on réactiver la minuterie rappel pendant le même décompte (MOD-04) ? A priori oui. |
| ~~OUV-09~~ | ~~Le capteur « mains sales » est-il actif hors alerte ?~~ Tranché, voir ACQ-09. |
