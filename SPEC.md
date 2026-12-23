# Retimer : spécification des besoins

Ce document décrit le comportement attendu de la minuterie telle qu'elle
est réalisée sur le M5Stack CoreInk (CLAUDE.md, « Choix du matériel ») :
une molette à trois positions, deux boutons, un buzzer et un écran e-ink.
L'affichage sur cet écran et l'enchaînement des écrans sont détaillés dans
[docs/EINK.md](docs/EINK.md) (besoins `INK-xx`). La minuterie décompte le
temps ; elle n'est pas responsable de la cuisson. La cuisson n'apparaît ici que comme cas d'usage.
Le document est en deux parties :

- la **partie 1** rassemble ce qui est établi, y compris le matériel et les
  constantes déjà retenues ;
- la **partie 2** rassemble ce qui reste à définir : les valeurs et
  comportements à fixer lors des essais d'utilisation.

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
- une exigence abandonnée est retirée du document et inscrite, avec la raison
  et ce qui la remplace, au [journal des identifiants retirés](docs/identifiants-retires.md),
  qui empêche de réutiliser son numéro (`tools/coverage.py` le vérifie) ;
- quand une question de la partie 2 (OUV) est tranchée, elle devient une
  exigence de la partie 1 avec un nouvel identifiant, ou confirme une
  exigence existante, qui garde le sien ; la question passe au journal avec
  un renvoi ;
- quand une constante de la partie 2 (CST) est retenue, elle passe en
  partie 1 avec son identifiant : seule sa valeur était à fixer, et le
  besoin qu'elle règle ne change pas.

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
| MAT | Matériel à choisir (tranché : CoreInk ; identifiants tous retirés) |
| CST | Constantes : retenues (partie 1) ou à fixer lors des essais d'utilisation (partie 2) |
| OUV | Comportements à valider lors des essais d'utilisation (partie 2, aucun ouvert aujourd'hui) |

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
| CMD-01 | Molette haut / bas | Augmenter / diminuer la minuterie globale, en la réglant ou en la modifiant ; maintenue, elle répète en passant de jalon en jalon (REG-08). |
| CMD-02 | Bouton du rappel (bouton marche, sous la molette) | Régler et modifier la minuterie rappel : chaque appui passe à l'intervalle suivant d'une liste prédéfinie (REG-06). Il allume aussi l'appareil à l'Arrêt (ETA-30). |
| CMD-03 | Appui sur la molette (action M) | Acquitter l'échéance en cours ; pendant la jauge de démarrage, ajouter ou retirer 30 min à la globale (REG-09). |
| CMD-05 | Écran e-ink | Montrer le temps restant de la minuterie globale, en haut, et de la minuterie rappel, en dessous, à côté des commandes qui les règlent ; signaler l'imminence du démarrage ; porter les alertes (CMD-07) et l'indicateur de batterie (CMD-08, ERR-07). Un décompte lointain s'affiche avec moins de précision. Détail : docs/EINK.md. |
| CMD-06 | Buzzer | Émettre la sonnerie : plusieurs bips brefs sur 1 à 2 s, et non une tonalité continue. |
| CMD-07 | Alertes à l'écran | Signaux visuels persistants jusqu'à l'acquittement, portés par l'écran ; l'alerte de rappel et l'alerte de fin sont distinguables (docs/EINK.md, INK-40 à INK-43). |
| CMD-08 | Indicateur de batterie | Montrer l'état de la batterie par un indicateur, dont le niveau le plus bas vaut indicateur de batterie faible (ERR-07). Mis à jour seulement hors de la Veille (ETA-01) ; figé en Veille, absent à l'Arrêt. Niveaux et dessin : docs/EINK.md, INK-53 et INK-70. |
| CMD-09 | Bouton au-dessus de l'écran | Recharger le dernier programme d'un seul geste (DEM-07). |

## 3. Plages de réglage

| Id | Minuterie | Minimum | Maximum |
|---|---|---|---|
| PLG-01 | Globale | 5 s (la valeur 0 reste atteignable : elle arrête le décompte, voir ACQ-01) | 24 h |
| PLG-02 | Rappel | 0 (désactivée) | 1 h |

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
- **REG-02.** Le pas d'un cran dépend de **la valeur de départ** : il est
  fin pour les durées courtes (quelques secondes) et plus grossier pour les
  durées longues (la minute, puis davantage). Les paliers sont dans CST-03.
- **REG-04.** Les pas et les jalons sont définis dans des tables de
  constantes (voir CST-03 et CST-13).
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
- **REG-07.** **Quand la minuterie globale ne laisse plus aucun intervalle
  de rappel réglable** (elle vaut le plus petit intervalle de la liste ou
  moins, PLG-04), le bouton du rappel annule le rappel en cours s'il y en a
  un (il passe à l'arrêt, comme ACQ-02), et n'a sinon aucun effet : il ne
  règle rien, ne suspend pas le décompte et ne relance pas le délai de
  démarrage (DEM-01). Cela vaut en réglage comme en décompte. Affichage :
  docs/EINK.md, INK-75.
- **REG-08.** **La molette règle la globale par jalons.** Un appui bref
  avance d'un pas (REG-02). Maintenue, la molette répète : à chaque
  répétition, la globale passe au jalon (CST-13) strictement au-delà de la
  valeur affichée, vers le haut comme vers le bas, entre 0 et 24 h. Au-dessous
  du premier jalon, en descendant, les pas de REG-02 reprennent.
- **REG-09.** **Pendant le délai de démarrage** (DEM-01, y compris le
  démarrage lié), **l'appui sur la molette (action M) ajoute 30 min à la
  globale si le dernier cran de molette montait, et les retire s'il
  descendait** ; sans cran précédent, il ajoute. La globale reste entre 0 et
  24 h. Comme les autres actions de réglage (DEM-03), il ramène au réglage.
  Pendant le réglage, M est ignoré : on ne tient pas deux commandes à la
  fois. Hors réglage et délai de démarrage, M garde son rôle (CMD-03).

## 5. Démarrage

- **DEM-01.** Quand l'utilisateur relâche les commandes et que la
  minuterie globale n'est pas nulle, la minuterie attend un **délai de
  démarrage** (voir CST-01).
- **DEM-02.** Pendant ce délai, l'affichage signale par un moyen bien visible
  que le décompte va démarrer : une jauge qui se remplit (docs/EINK.md, INK-30
  à INK-34, INK-36).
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
- **MOD-04.** Après ACQ-02, on peut réactiver la minuterie rappel en la
  remontant pendant le même décompte ; c'est un nouveau réglage.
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
  acquittée vaut acquittement (par exemple, passer la minuterie rappel de 5 à
  10 min).

Par l'appui sur la molette :

- **ACQ-04.** **Un appui sur la molette** acquitte l'échéance en attente (rappel ou fin) et éteint l'alerte
  correspondante. Les deux alertes ne sont jamais actives en même temps
  (ECH-04).
- **ACQ-05.** Un appui sans échéance en attente n'a aucun effet.
- **ACQ-10.** Acquitter la fin du décompte (pendant le dépassement) arrête le
  chronomètre et ramène la minuterie globale et la minuterie rappel à zéro.


## 9. États

Six états décrivent la minuterie du point de vue de l'utilisateur. Sur le
CoreInk, chacun est réalisé par un ou plusieurs états de la machine à états
des écrans (docs/EINK.md, section 14), qui détaille geste par geste ce que
font les commandes et ce que montre l'écran. La correspondance entre les deux
est donnée au début de cette section 14, avec les mêmes noms (Veille et
VEILLE, Arrêt et ARRÊT…), et ses transitions sont les seules de la
minuterie (voir « Transitions » ci-dessous).

| Id | État | Description | Microcontrôleur |
|---|---|---|---|
| ETA-01 | Veille | Aucun décompte en cours, aucune alerte. | Éteint ; réveillé par la molette vers le haut ou le bouton du rappel (docs/EINK.md, INK-68). |
| ETA-02 | Réglage | Aucun décompte en cours, ou décompte suspendu (MOD-05) : l'utilisateur agit sur les commandes, ou les minuteries sont à zéro et attendent un réglage. | Éveillé pendant l'action ; éteint à zéro, réveillé par une commande ou par le délai d'inactivité. |
| ETA-03 | Démarrage imminent | Délai de démarrage en cours, l'affichage signale le démarrage imminent (DEM-02). | Éteint entre deux mises à jour de l'affichage ; réveillé aussi par une action de l'utilisateur. |
| ETA-04 | Décompte | Les minuteries décomptent. L'alerte de rappel peut être active. | Éteint entre deux réveils programmés (échéance, prochain changement de la valeur affichée de l'une des deux minuteries, motif d'alerte) ; réveillé aussi par une action de l'utilisateur (molette, boutons). |
| ETA-22 | Dépassement | La minuterie globale est arrivée à zéro ; le chronomètre de dépassement tourne (ECH-09). Seule l'alerte de fin est active (ECH-04). | Réveillé selon le besoin de l'affichage du chronomètre, et par une action de l'utilisateur (molette, boutons). |
| ETA-23 | Arrêt | Appareil éteint après une longue inactivité (ETA-29). | Hors tension ; rallumé par le bouton marche (bouton du rappel), et brièvement, sans son, par l'horloge pour entretenir l'écran (docs/EINK.md, INK-22). |

- **ETA-06.** L'alerte de rappel n'est pas un état à part : c'est un indicateur
  qui ne peut être actif qu'en Décompte.
- **ETA-09.** En Dépassement, la minuterie globale indique « 00:00 » et le
  chronomètre de dépassement s'affiche à la place de la minuterie rappel.
  L'alerte de fin est portée par les indicateurs d'alerte (CMD-07).
- **ETA-08.** En Veille, l'écran garde le dernier affichage, marqué d'un
  symbole de sommeil (docs/EINK.md, INK-68).

Transitions : elles sont décrites une seule fois, dans la table des
transitions de la machine à états des écrans (docs/EINK.md, section 14).
Chaque ligne de cette table qui réalise une transition entre deux des six
états ci-dessus porte l'identifiant `ETA` correspondant : ETA-10 à ETA-16 et
ETA-24 à ETA-32 (déplacés de SPEC.md, mêmes identifiants).

- **ETA-33. Arrêt par inactivité.** Hors Décompte, sans aucune interaction
  pendant CST-12 (30 min), la minuterie passe à l'Arrêt, en passant par la
  Veille (ETA-12, ETA-28, ETA-29). Cas ci-dessous.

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
| ERR-04 | Appui sur la molette sans échéance en attente | Aucun effet. |
| ERR-06 | Réglage au-delà des plages | La valeur reste bloquée au minimum ou au maximum. |
| ERR-07 | Batterie faible | Un indicateur s'affiche (le niveau le plus bas de l'indicateur de CMD-08) ; la minuterie n'interrompt jamais un décompte en cours tant que la batterie le permet (seuil : voir CST-09). |
| ERR-09 | Coupure d'alimentation pendant un décompte, ou Arrêt | Seul le dernier programme (DEM-07) est conservé : au retour du courant, la minuterie redémarre comme à l'allumage de l'appareil, minuteries à zéro. |

## 11. Hors périmètre de cette version

- **HP-01.** Application mobile ou connexion à un téléphone.
- **HP-02.** Plusieurs décomptes en parallèle.
- **HP-03.** Thermomètre ou autre capteur de cuisson connecté.
- **HP-04.** Capteur « mains sales » pour acquitter sans contact (geste de la
  main, avec un retour visuel progressif à l'écran, actif seulement en
  alerte). Le CoreInk n'en a pas ; un capteur pourra être branché plus tard
  sur son port Grove.

## 12. Matériel

Tranché : M5Stack CoreInk (CLAUDE.md, « Choix du matériel » ; capacités de la
carte dans [docs/coreink.md](docs/coreink.md)). Les points MAT-01 à MAT-12
sont au [journal des identifiants retirés](docs/identifiants-retires.md).

## 13. Constantes retenues

Valeurs placées dans les tables de constantes (GEN-06), qui ne sont plus à
fixer en essai. Elles restent ajustables, comme toutes les constantes.

| Id | Constante | Valeur retenue |
|---|---|---|
| CST-03 | Pas de réglage de la globale selon la valeur de départ | 5 s jusqu'à 1 min ; 30 s de 1 à 5 min ; 1 min au-delà (REG-02) |
| CST-13 | Jalons de la molette maintenue (REG-08) et saut de M (REG-09) | 30 s jusqu'à 5 min ; chaque minute de 6 à 15 min ; toutes les 5 min de 20 à 60 min ; toutes les 15 min de 75 min à 3 h ; puis toutes les 30 min jusqu'à 24 h ; saut de M : 30 min |
| CST-01 | Délai de démarrage | 4 s (la jauge de démarrage d'EINK.md, INK-33, compte un cran de moins que de secondes : 3 s ne donneraient que 2 crans) |
| CST-02 | Délai d'inactivité en réglage avant la veille | 2 min |
| CST-05 | Motif de la sonnerie | rappel : trois bips de 120 ms séparés de 120 ms (0,6 s) ; fin : deux groupes de trois bips de 120 ms séparés de 80 ms, 400 ms entre les groupes (1,44 s) ; une seule fois, sans répétition ; 2,7 kHz sur le CoreInk |
| CST-06 | Motifs des alertes | rappel : zone du rappel inversée ; fin : écran entier inversé ; sans clignotement (docs/EINK.md, INK-41, INK-67) |
| CST-07 | Rafraîchissement de l'affichage en décompte | à chaque changement de la valeur affichée, selon son niveau de précision, au plus une mise à jour par seconde hors geste (docs/EINK.md, INK-16, INK-18, INK-19, INK-74) |
| CST-08 | Seuils de passage entre les niveaux d'affichage | docs/EINK.md, INK-05 et section 11 : globale précis jusqu'à 2 min, dizaine jusqu'à 20 min, minute au-delà ; rappel précis jusqu'à 20 s, dizaine jusqu'à 10 min, minute au-delà |
| CST-09 | Seuil de batterie faible | moins de 10 % (niveau le plus bas de l'indicateur, docs/EINK.md, INK-53) ; tension : docs/EINK.md, section 11 |
| CST-10 | Durée du dépassement : chronomètre et alerte de fin avant le passage en Veille (ECH-09, ETA-28) | 10 min |
| CST-12 | Délai d'inactivité avant l'Arrêt (ETA-29), compté depuis la dernière action (depuis l'échéance de la globale après un dépassement). Il englobe le délai qui précède la Veille (CST-02, CST-10) : la Veille dure CST-12 moins ce délai | 30 min, soit une Veille de 28 min après ZÉRO (20 min après un dépassement) |

---

# Partie 2 : ce qui reste à définir

## 14. À fixer lors des essais d'utilisation

Valeurs à placer dans les tables de constantes (GEN-06), à confirmer ou à
changer à l'issue des essais d'utilisation (docs/PLAN.md). Une valeur retenue
passe en section 13.

| Id | Constante | Valeur de départ |
|---|---|---|

Comportements à valider pendant les essais (OUV) : aucun pour l'instant.
OUV-01 et OUV-08 sont tranchés par la machine à états des écrans
(docs/EINK.md, section 14) et confirment ACQ-03 et MOD-04 ; les questions de
conception ne viennent pas ici, elles se tranchent directement (CLAUDE.md).
