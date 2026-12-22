/*
 * Tables de constantes de la minuterie (GEN-06).
 *
 * Toutes les valeurs de réglage sont regroupées ici pour être ajustées
 * rapidement pendant les essais d'utilisation. Chaque constante cite
 * l'exigence ou le point de la partie 2 de SPEC.md qu'elle concerne.
 * Les durées sont en millisecondes.
 *
 * Ce composant ne dépend d'aucun matériel.
 */
#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SECOND_MS ((int64_t)1000)
#define MINUTE_MS (60 * SECOND_MS)
#define HOUR_MS (60 * MINUTE_MS)

/* ---- Plages de réglage (PLG) -------------------------------------------- */

/* PLG-01 : la globale va de 5 s à 24 h ; 0 reste atteignable (ACQ-01). */
#define CST_TOTAL_MIN_MS (5 * SECOND_MS)
#define CST_TOTAL_MAX_MS (24 * HOUR_MS)

/* PLG-02 : le rappel va de 0 (désactivé) à 1 h. */
#define CST_REMINDER_MAX_MS (1 * HOUR_MS)

/* ---- Délais (DEM, ETA, ERR) --------------------------------------------- */

/*
 * CST-01 : délai de démarrage (DEM-01). Un nombre entier de secondes : la
 * jauge de démarrage gagne un cran par seconde et compte, pleine, un cran de
 * moins que de secondes (docs/EINK.md, INK-33) : 4 s donnent 3 crans.
 */
#define CST_START_DELAY_MS (4 * SECOND_MS)

/* CST-02 : délai d'inactivité en réglage avant la veille (ETA-12, ERR-01). */
#ifndef CST_INACTIVITY_DELAY_MS
#ifdef RETIMER_FAST_TIMINGS
#define CST_INACTIVITY_DELAY_MS (15 * SECOND_MS)
#else
#define CST_INACTIVITY_DELAY_MS (2 * MINUTE_MS)
#endif
#endif

/*
 * CST-10 : durée du dépassement, chronomètre et alerte de fin, avant le
 * passage en Veille (ECH-09, ETA-28).
 */
#ifndef CST_END_GIVE_UP_DELAY_MS
#ifdef RETIMER_FAST_TIMINGS
#define CST_END_GIVE_UP_DELAY_MS (20 * SECOND_MS)
#else
#define CST_END_GIVE_UP_DELAY_MS (10 * MINUTE_MS)
#endif
#endif

/*
 * CST-12 : délai d'inactivité avant l'Arrêt (ETA-29, INK-71), compté depuis
 * la dernière action, ou depuis l'échéance de la globale après un
 * dépassement. Il englobe le délai qui précède la Veille : la Veille dure
 * CST-12 moins CST-02 (28 min) depuis ZÉRO, CST-12 moins CST-10 (20 min)
 * depuis un dépassement ; changer CST-02 ou CST-10 change la Veille, pas
 * l'instant de l'arrêt. À revoir pour l'autonomie.
 */
#ifndef CST_OFF_DELAY_MS
#ifdef RETIMER_FAST_TIMINGS
#define CST_OFF_DELAY_MS (60 * SECOND_MS)
#else
#define CST_OFF_DELAY_MS (30 * MINUTE_MS)
#endif
#endif
_Static_assert(CST_OFF_DELAY_MS > CST_INACTIVITY_DELAY_MS &&
                   CST_OFF_DELAY_MS > CST_END_GIVE_UP_DELAY_MS,
               "CST-12 doit dépasser CST-02 et CST-10 (ETA-29)");

/*
 * INK-67 : niveaux du chronomètre de dépassement, sur le temps écoulé arrondi
 * à la seconde inférieure : précis sous le premier seuil, dizaine
 * (« 01:0- ») du premier seuil au second, minute (« 05:-- ») ensuite ; chaque
 * seuil appartient au niveau qui commence. Seuils à essayer.
 */
#define CST_OVERRUN_TENS_FROM_MS (1 * MINUTE_MS)
#define CST_OVERRUN_MINUTES_FROM_MS (5 * MINUTE_MS)

/* ---- Pas de réglage (REG-02, REG-04, CST-03) ---------------------------- */

/*
 * Pas d'un cran selon la valeur de départ. La table est triée par seuil
 * croissant : le pas retenu est celui de la dernière ligne dont le seuil est
 * inférieur ou égal à la valeur de départ.
 */
typedef struct {
    int64_t threshold_ms;
    int64_t step_ms;
} cst_tier_t;

extern const cst_tier_t CST_TOTAL_TIERS[];
extern const size_t CST_TOTAL_TIER_COUNT;

/* ---- Profils du firmware d'essai (docs/PLAN.md, étapes 4 à 6) ------------ */

/*
 * Valeurs provisoires, pour comparer quatre façons de régler à la molette
 * (option -DRETIMER_TRIAL_PROFILES) ; le profil retenu remplace ensuite
 * CST-03 et CST-04 (étape 6). Les tables sont toujours compilées, pour
 * être testées sur l'hôte ; seule `main` les branche, sous l'option.
 *
 * Pas à trois paliers, communs aux quatre profils : 5 s sous 1 min, 30 s de
 * 1 à 5 min, 1 min au-delà (toute minute entière reste atteignable).
 */
extern const cst_tier_t CST_TRIAL_TIERS[];
extern const size_t CST_TRIAL_TIER_COUNT;

/*
 * Jalons des profils A, B et C (molette tenue) : durées croissantes jusqu'à
 * 3 h, puis un jalon tous les CST_MILESTONE_TAIL_MS jusqu'à CST_TOTAL_MAX_MS.
 */
extern const int64_t CST_MILESTONES_A_MS[];
extern const size_t CST_MILESTONES_A_COUNT;
extern const int64_t CST_MILESTONES_B_MS[];
extern const size_t CST_MILESTONES_B_COUNT;
extern const int64_t CST_MILESTONES_C_MS[];
extern const size_t CST_MILESTONES_C_COUNT;
extern const int64_t CST_MILESTONES_E_MS[];
extern const size_t CST_MILESTONES_E_COUNT;
/* F et G : 30 s jusqu'à 5 min, chaque minute jusqu'à 15 min, puis les listes de C. */
extern const int64_t CST_MILESTONES_FG_MS[];
extern const size_t CST_MILESTONES_FG_COUNT;
/* F et G : saut de la molette (G) ou de P (F) pendant un réglage. */
#define CST_TRIAL_BONUS_MS (30 * MINUTE_MS)
#define CST_MILESTONE_TAIL_MS (30 * MINUTE_MS)

/*
 * Profil D : pas minimal d'un cran selon la durée du maintien. À partir de
 * `from_repeat` répétitions, le pas vaut au moins `step_ms` (pas rond
 * suivant : 1 min, 5 min, 15 min) ; il ne descend jamais sous celui du palier.
 */
typedef struct {
    uint32_t from_repeat;
    int64_t step_ms;
} cst_hold_floor_t;

extern const cst_hold_floor_t CST_TRIAL_D_FLOORS[];
extern const size_t CST_TRIAL_D_FLOOR_COUNT;

/* ---- Accélération au maintien (REG-03, CST-04) -------------------------- */

/*
 * Sur le CoreInk, l'accélération dépend de la durée du maintien de la
 * molette (docs/EINK.md, section 10). Chaque ligne donne, à partir
 * d'un nombre de répétitions, le multiplicateur du pas.
 * Exemple avec un pas de 5 s : 5 s, puis 10 s, puis 30 s.
 */
typedef struct {
    uint32_t from_repeat;
    uint32_t multiplier;
} cst_acceleration_t;

extern const cst_acceleration_t CST_ACCELERATION[];
extern const size_t CST_ACCELERATION_COUNT;

/* Pas de multiplicateur (×1) : les profils d'essai n'ont pas l'accélération CST-04. */
extern const cst_acceleration_t CST_TRIAL_NO_ACCELERATION[];
extern const size_t CST_TRIAL_NO_ACCELERATION_COUNT;

/*
 * Répétition au maintien de la molette (INK-76, docs/coreink.md, section 2) :
 * - CST_REPEAT_DELAY_MS : délai de la première répétition (distingue l'appui
 *   bref de l'appui long) ;
 * - CST_HOLD_READ_MS : temps de lecture d'une valeur, laissé après la fin de
 *   la mise à jour de l'écran avant la valeur suivante (200 ms pour
 *   commencer, à régler en essai, EINK.md section 11).
 * Il n'y a plus de période de répétition fixe : `input` signale la
 * répétition à chaque lecture, la file d'événements (event_queue.h) n'en garde
 * qu'une en attente, et le rythme est celui de l'écran.
 */
#define CST_REPEAT_DELAY_MS 500
#define CST_HOLD_READ_MS 200

/* Anti-rebond des boutons. */
#define CST_DEBOUNCE_MS 20

/*
 * Boucle du firmware (`main`) : périodes techniques, sans effet visible
 * attendu sur l'usage.
 * - CST_INPUT_PERIOD_MS : la tâche de saisie lit les boutons à ce pas, même
 *   pendant une mise à jour de l'écran (~330 ms) : un cran donné pendant la
 *   mise à jour n'est pas perdu (DEM-03, essai du 23 novembre 2026) ;
 * - CST_HELD_POLL_PERIOD_MS : pas de la boucle principale tant qu'un bouton
 *   est tenu (anti-rebond, répétition) : on reste éveillé ;
 * - CST_MIN_SLEEP_MS : sous ce délai avant le prochain réveil, on attend
 *   éveillé plutôt que de mettre l'ESP32 en veille.
 */
#define CST_INPUT_PERIOD_MS 5
#define CST_HELD_POLL_PERIOD_MS 10
#define CST_MIN_SLEEP_MS 20

/*
 * Pompes de charge du contrôleur de l'écran (INK-77 ; docs/coreink.md, section 6,
 * piste 2) : les rallumer retarde une mise à jour de 130 à 180 ms (essai
 * C2 du 19 décembre 2026). Elles restent allumées tant que l'utilisateur
 * manipule et s'éteignent ce délai après sa dernière action.
 */
#define CST_DISPLAY_REST_DELAY_MS 10000

/*
 * INK-74 : retard toléré d'un dessin après une échéance, au-delà duquel on
 * le saute s'il serait suivi d'un autre moins d'une seconde plus tard
 * (controller_coalesce). En dessous, on dessine : une seconde affichée de
 * plus vaut mieux qu'une seconde sautée (rappel : 60 ms de retard).
 */
#define CST_COALESCE_LATE_MS 250

/* ---- Intervalles de rappel (docs/EINK.md, section 10) --------------- */

/* Liste parcourue par le bouton sous la molette ; 0 = arrêt (ACQ-02). */
extern const int64_t CST_REMINDER_INTERVALS_MS[];
extern const size_t CST_REMINDER_INTERVAL_COUNT;

/* ---- Affichage (CMD-05, INK-01 à INK-05, CST-07, CST-08) ------------------------- */

/*
 * CST-08, docs/EINK.md, INK-05 : seuils des niveaux d'affichage, sur la
 * valeur précise : précis jusqu'au premier seuil inclus, minute (« 32:-- »)
 * à partir du second inclus, dizaine (« 05:2- ») entre les deux. Le second
 * seuil est un nombre entier de minutes : le passage à la dizaine tombe sur
 * un changement de minute (« 20:-- », puis « 19:5- », essai I1). Le seuil de 2 min de la globale est validé en essai
 * (soirée 2 : sous 2 min, on a besoin des secondes) ; les autres sont à
 * valider.
 */
#define CST_TOTAL_TENS_ABOVE_MS (2 * MINUTE_MS)
#define CST_TOTAL_MINUTES_ABOVE_MS (20 * MINUTE_MS)
#define CST_REMINDER_TENS_ABOVE_MS (20 * SECOND_MS)
#define CST_REMINDER_MINUTES_ABOVE_MS (10 * MINUTE_MS)

/*
 * INK-65 : temps précis, après un départ, une reprise (INK-10) ou une
 * révélation (INK-14) : les deux minuteries restent en précis ce temps-là
 * (5:00, 4:59, 4:58…), puis chaque minuterie prend son niveau (INK-13).
 * Une seule durée pour les trois gestes.
 */
#define CST_PRECISE_DISPLAY_MS (15 * SECOND_MS)

/*
 * Rafraîchissement complet de l'écran e-ink contre les traces : au plus tard
 * après ce nombre de mises à jour partielles.
 */
#define CST_DISPLAY_PARTIALS_BEFORE_FULL 300

/* ---- Sonnerie et alertes (CMD-06, CST-05, CST-06) ----------------------- */

typedef struct {
    uint16_t frequency_hz; /* 0 = silence */
    uint16_t duration_ms;
} cst_note_t;

/* CST-05 : plusieurs bips brefs sur 1 à 2 s. */
extern const cst_note_t CST_REMINDER_RING[];
extern const size_t CST_REMINDER_RING_NOTE_COUNT;
extern const cst_note_t CST_END_RING[];
extern const size_t CST_END_RING_NOTE_COUNT;

/* ---- Batterie (CMD-08, CST-09, INK-53, ERR-07) -------------------------- */

/*
 * INK-53 : seuils entre les niveaux de l'indicateur, en millivolts mesurés
 * (power_battery_mv). Le CoreInk ne lit que la tension (docs/coreink.md,
 * section 3) : pas d'état « en charge » ni « chargée ».
 *
 * Calibrés sur une décharge complète de la batterie de la carte (30/11/2026,
 * docs/mesures.md) : tension au repos au tiers, aux deux tiers et à 90 %
 * de la durée de décharge.
 */
#define CST_BATTERY_66_MV 4000
#define CST_BATTERY_33_MV 3830
/* CST-09 : sous ce seuil, batterie faible (ERR-07). */
#ifndef CST_BATTERY_10_MV /* réglable pour l'essai S8-5 (-DCST_BATTERY_10_MV=4500) */
#define CST_BATTERY_10_MV 3750
#endif
/*
 * Hystérésis : un niveau ne remonte qu'au-dessus de son seuil plus cet
 * écart, pour que le bruit de mesure ne fasse pas changer l'icône (et
 * rafraîchir l'écran) d'une minute à l'autre (INK-53).
 */
#define CST_BATTERY_HYSTERESIS_MV 40

/*
 * La batterie se mesure au plus une fois par période, hors Veille (CMD-08) :
 * sa charge ne change pas de façon visible en une minute.
 */
#define CST_BATTERY_PERIOD_MS (1 * MINUTE_MS)

/*
 * Version d'essai sur la carte : -DRETIMER_FAST_TIMINGS (par exemple
 * `idf.py -DCMAKE_C_FLAGS=-DRETIMER_FAST_TIMINGS build`) réduit les délais
 * d'endormissement et la période du complet de 24 h : inactivité CST-02 à 15 s,
 * dépassement CST-10 à 20 s, arrêt CST-12 à 60 s, complet à 3 min. Jamais
 * dans une version d'usage ; chaque constante reste réglable à part
 * (-DCST_OFF_DELAY_MS=...).
 */

/* ---- Complet toutes les 24 h (INK-22, INK-23) ---------------------------- */

/*
 * Période du réveil par l'alarme de la BM8563, carte éteinte (INK-22). Une
 * version d'essai la réduit à quelques minutes à la compilation
 * (-DCST_REFRESH_PERIOD_MIN=3, ou -DRETIMER_FAST_TIMINGS) ; la valeur par défaut est celle du besoin.
 */
#ifndef CST_REFRESH_PERIOD_MIN
#ifdef RETIMER_FAST_TIMINGS
#define CST_REFRESH_PERIOD_MIN 3
#else
#define CST_REFRESH_PERIOD_MIN (24 * 60)
#endif
#endif
/* INK-23 : nombre d'entrées gardées du journal des rafraîchissements. */
#define CST_REFRESH_LOG_ENTRIES 50

#endif /* CONSTANTS_H */
