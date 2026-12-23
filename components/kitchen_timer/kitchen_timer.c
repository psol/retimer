/*
 * Logique de la minuterie : la machine à états des écrans de docs/EINK.md,
 * section 14 (INK-60), qui réalise les états (ETA), le démarrage (DEM), les
 * échéances (ECH), les modifications (MOD) et les acquittements (ACQ) de
 * SPEC.md. Voir kitchen_timer.h.
 *
 * Une seule table de données : état × événement → garde, effet, état suivant.
 * Un état sans ligne pour un événement l'ignore. Les événements sont les
 * actions de la saisie et les échéances que `ktimer_advance` produit.
 */
#include "kitchen_timer.h"

#include "adjust.h"
#include "constants.h"

static int64_t min64(int64_t a, int64_t b) { return a < b ? a : b; }

/* ---- Niveaux d'affichage (INK-04, INK-05) ------------------------------- */

/* Valeur précise : le temps restant arrondi à la seconde supérieure. */
static int64_t precise_seconds(int64_t remaining_ms)
{
    if (remaining_ms <= 0) {
        return 0;
    }
    return (remaining_ms + SECOND_MS - 1) / SECOND_MS;
}

ktimer_level_t ktimer_level(int64_t remaining_ms, int64_t tens_above_ms,
                            int64_t minutes_above_ms)
{
    int64_t precise_ms = precise_seconds(remaining_ms) * SECOND_MS;
    /*
     * Le seuil minute appartient au niveau minute : « 20:-- » jusqu'à 20:00
     * inclus, puis « 19:5- ». Le passage tombe sur le changement de minute,
     * sans « 20:0- » d'une seconde (essai I1 du 29 novembre 2026). Le seuil
     * précis appartient au niveau précis : « 02:00 ».
     */
    if (precise_ms >= minutes_above_ms) {
        return LEVEL_MINUTES;
    }
    if (precise_ms > tens_above_ms) {
        return LEVEL_TENS;
    }
    return LEVEL_PRECISE;
}

ktimer_level_t ktimer_overrun_level(int64_t elapsed_ms)
{
    /* Arrondi à la seconde inférieure : 59,7 s se lisent « 00:59 » (INK-67). */
    int64_t floored = elapsed_ms - elapsed_ms % SECOND_MS;
    if (floored >= CST_OVERRUN_MINUTES_FROM_MS) {
        return LEVEL_MINUTES;
    }
    if (floored >= CST_OVERRUN_TENS_FROM_MS) {
        return LEVEL_TENS;
    }
    return LEVEL_PRECISE;
}

/*
 * INK-33 : la jauge pleine compte un cran de moins que de secondes dans le
 * délai de démarrage ; le dernier cran tomberait au départ, quand la jauge
 * disparaît.
 */
#define GAUGE_STEPS ((int)(CST_START_DELAY_MS / SECOND_MS) - 1)
_Static_assert(CST_START_DELAY_MS % SECOND_MS == 0,
               "CST-01 : délai de démarrage en secondes entières (INK-33)");
_Static_assert(GAUGE_STEPS >= 3, "INK-33 : au moins 3 crans lisibles");

/*
 * INK-33, INK-62 : un cran par seconde écoulée depuis la dernière action ;
 * pleine pendant la dernière seconde du délai (INK-32).
 */
static int gauge_filled(const ktimer_t *m, int64_t now)
{
    int64_t elapsed = now - m->last_action_ms;
    if (elapsed < 0) {
        return 0;
    }
    int64_t filled = elapsed / SECOND_MS;
    return filled > GAUGE_STEPS ? GAUGE_STEPS : (int)filled;
}

/*
 * Niveaux de chaque minuterie d'après le temps restant (INK-04, INK-05). Le
 * temps précis (INK-65) les met tous deux en précis ; un rappel sans temps
 * restant à montrer reste en précis (INK-06). Le rappel n'est jamais moins
 * précis que la globale : globale précise, rappel précis (essai I2).
 */
static void levels(const ktimer_t *m, int64_t now, ktimer_level_t *total,
                   ktimer_level_t *reminder)
{
    *total = LEVEL_PRECISE;
    *reminder = LEVEL_PRECISE;
    if (m->state != STATE_COUNTDOWN && m->state != STATE_REMINDER) {
        return;
    }
    *total = ktimer_level(m->end_ms - now, CST_TOTAL_TENS_ABOVE_MS,
                          CST_TOTAL_MINUTES_ABOVE_MS);
    if (m->state == STATE_COUNTDOWN && m->interval_ms > 0 &&
        m->reminder_ms != KTIMER_NEVER && *total != LEVEL_PRECISE) {
        *reminder = ktimer_level(m->reminder_ms - now,
                                 CST_REMINDER_TENS_ABOVE_MS,
                                 CST_REMINDER_MINUTES_ABOVE_MS);
    }
}

/* ---- Effets des transitions --------------------------------------------- */

typedef struct {
    ktimer_event_t event;
    int64_t at;       /* instant de l'événement (l'échéance, pour une échéance) */
    bool long_press;        /* appui long sur la molette (REG-08) */
} fx_ctx_t;

/* ZÉRO : les deux minuteries à zéro, rien en cours. */
static void clear_all(ktimer_t *m)
{
    m->total_ms = 0;
    m->interval_ms = 0;
    m->end_ms = KTIMER_NEVER;
    m->reminder_ms = KTIMER_NEVER;
    m->suspended = false;
    m->turned_down = false;
    m->overrun_gave_up = false;
    m->limit_ms = KTIMER_NEVER;
    m->precise_until_ms = 0;
}

static bool is_countdown(ktimer_state_t s)
{
    return s == STATE_COUNTDOWN_PRECISE || s == STATE_COUNTDOWN ||
           s == STATE_REMINDER || s == STATE_REMINDER_PRECISE;
}

/*
 * MOD-05 : un réglage pendant un décompte le suspend. Le temps restant
 * devient la valeur réglée (REG-01) ; le rappel est acquitté (ACQ-03) et
 * repartira de la reprise (MOD-06, ECH-05).
 */
static void suspend(ktimer_t *m, int64_t at)
{
    int64_t remaining = m->end_ms - at;
    m->total_ms = remaining > 0 ? remaining : 0;
    m->suspended = true;
    m->end_ms = KTIMER_NEVER;
    m->reminder_ms = KTIMER_NEVER;
    m->precise_until_ms = 0;
}

/* Avant un réglage : repart de zéro, ou suspend le décompte en cours. */
static void prepare_adjust(ktimer_t *m, int64_t at)
{
    if (is_countdown(m->state)) {
        suspend(m, at);
    } else if (m->state == STATE_ZERO) {
        clear_all(m);
    }
    m->limit_ms = KTIMER_NEVER;
}

static uint32_t set_total(ktimer_t *m, const fx_ctx_t *c,
                          adjust_action_t action)
{
    prepare_adjust(m, c->at);
    adjust_values_t in = {m->total_ms, m->interval_ms, false};
    adjust_values_t out = adjust_apply(in, action, c->long_press);
    m->total_ms = out.total_ms;
    m->interval_ms = out.reminder_ms;
    return SIGNAL_NONE;
}

static uint32_t fx_adjust_total(ktimer_t *m, const fx_ctx_t *c)
{
    bool down = c->event == KEV_TOTAL_DOWN;
    uint32_t signals =
        set_total(m, c, down ? ADJUST_TOTAL_DOWN : ADJUST_TOTAL_UP);
    m->turned_down = down; /* après set_total, qui peut repartir de zéro */
    return signals;
}

/* REG-09 : M ajoute 30 min, ou les retire si le dernier cran descendait. */
static uint32_t fx_jump_total(ktimer_t *m, const fx_ctx_t *c)
{
    return set_total(m, c,
                     m->turned_down ? ADJUST_TOTAL_JUMP_DOWN
                                    : ADJUST_TOTAL_JUMP_UP);
}

/* INK-64 : règle normale ; jamais de réglage lié (INK-63). */
static uint32_t fx_adjust_reminder(ktimer_t *m, const fx_ctx_t *c)
{
    prepare_adjust(m, c->at);
    /* PLG-04 : pas de rappel sous une globale nulle. */
    if (m->total_ms > 0) {
        m->interval_ms = adjust_next_reminder(m->interval_ms, m->total_ms);
    }
    return SIGNAL_NONE;
}

/*
 * REG-07 : R sans intervalle réglable annule le rappel en cours (comme
 * ACQ-02), sans régler, suspendre ni révéler. Sans rappel, aucun effet.
 */
static uint32_t fx_cancel_reminder(ktimer_t *m, const fx_ctx_t *c)
{
    (void)c;
    m->interval_ms = 0;
    m->reminder_ms = KTIMER_NEVER;
    return SIGNAL_NONE;
}

/* INK-63 : de ZÉRO seulement ; rappel 1:00, globale 2:00. */
static uint32_t fx_link_enter(ktimer_t *m, const fx_ctx_t *c)
{
    prepare_adjust(m, c->at);
    adjust_values_t in = {0, 0, false};
    adjust_values_t out = adjust_apply(in, ADJUST_REMINDER, false);
    m->total_ms = out.total_ms;
    m->interval_ms = out.reminder_ms;
    return SIGNAL_NONE;
}

static uint32_t fx_link_next(ktimer_t *m, const fx_ctx_t *c)
{
    (void)c;
    adjust_values_t in = {m->total_ms, m->interval_ms, true};
    adjust_values_t out = adjust_apply(in, ADJUST_REMINDER, false);
    m->total_ms = out.total_ms;
    m->interval_ms = out.reminder_ms;
    m->limit_ms = KTIMER_NEVER;
    return SIGNAL_NONE;
}

/* Vers ZÉRO : ACQ-01 (décompte arrêté), rappel à l'arrêt, ETA-12. */
static uint32_t fx_to_zero(ktimer_t *m, const fx_ctx_t *c)
{
    clear_all(m);
    m->limit_ms = c->at + CST_INACTIVITY_DELAY_MS;
    return SIGNAL_NONE;
}

/* ZÉRO sans action (CST-02) : VEILLE, dernier affichage figé (INK-68). */
static uint32_t fx_to_sleep(ktimer_t *m, const fx_ctx_t *c)
{
    clear_all(m);
    /* ETA-29 : CST-12 compte depuis la dernière action, donc depuis ZÉRO. */
    m->limit_ms = c->at + CST_OFF_DELAY_MS - CST_INACTIVITY_DELAY_MS;
    return SIGNAL_NONE;
}

/*
 * VEILLE sans action jusqu'à CST-12 depuis la dernière action : arrêt (ETA-23, ETA-29, INK-69). La
 * carte s'éteint ensuite (`main`) ; rien n'est conservé que le dernier
 * programme (ERR-09).
 */
static uint32_t fx_to_off(ktimer_t *m, const fx_ctx_t *c)
{
    (void)c;
    clear_all(m);
    return SIGNAL_NONE;
}

/* DEM-01, DEM-05 : le délai de démarrage compte depuis le relâchement. */
static uint32_t fx_arm_start(ktimer_t *m, const fx_ctx_t *c)
{
    m->last_action_ms = c->at;
    m->limit_ms = c->at + CST_START_DELAY_MS;
    return SIGNAL_NONE;
}

/*
 * ECH-05, MOD-06 : le rappel repart de `at`. ECH-07 : sinon, à zéro.
 * INK-74 : l'échéance est calée sur la grille des secondes de la globale
 * (celle de sa fin), à moins d'une seconde avant `at + intervalle` : les
 * deux minuteries changent de seconde au même instant, d'où une seule mise
 * à jour par seconde.
 */
static void restart_reminder(ktimer_t *m, int64_t at)
{
    if (m->interval_ms > 0 && at + m->interval_ms >= m->end_ms) {
        m->interval_ms = 0; /* ECH-07, comme ACQ-02 */
    }
    if (m->interval_ms <= 0) {
        m->reminder_ms = KTIMER_NEVER;
        return;
    }
    int64_t target = at + m->interval_ms;
    int64_t gap = m->end_ms - target; /* > 0 d'après ECH-07 */
    m->reminder_ms = m->end_ms - ((gap + 999) / 1000) * 1000;
}

/*
 * DEM-04, ETA-14 : départ ou reprise à la fin du délai, non au réveil.
 * Le rappel repart du départ (MOD-06).
 */
static uint32_t fx_start(ktimer_t *m, const fx_ctx_t *c)
{
    uint32_t signals = SIGNAL_NONE;
    /*
     * DEM-07 : mémorisé au premier départ, pas à la reprise d'un décompte
     * suspendu ; signalé seulement si le programme a changé (usure de la
     * flash). Lu avant restart_reminder, qui peut mettre le rappel à zéro.
     */
    if (!m->suspended &&
        (!m->program_valid || m->program_total_ms != m->total_ms ||
         m->program_interval_ms != m->interval_ms)) {
        m->program_valid = true;
        m->program_total_ms = m->total_ms;
        m->program_interval_ms = m->interval_ms;
        signals |= SIGNAL_PROGRAM_CHANGED;
    }
    m->end_ms = c->at + m->total_ms;
    restart_reminder(m, c->at);
    m->suspended = false;
    m->limit_ms = KTIMER_NEVER;
    m->precise_until_ms = c->at + CST_PRECISE_DISPLAY_MS; /* INK-10, INK-65 */
    return signals;
}

/*
 * DEM-07, INK-72 : charge le dernier programme ; sans programme, les deux
 * minuteries à zéro. Arrête au passage le chronomètre du dépassement.
 */
static uint32_t fx_load_program(ktimer_t *m, const fx_ctx_t *c)
{
    (void)c;
    clear_all(m);
    if (m->program_valid) {
        m->total_ms = m->program_total_ms;
        m->interval_ms = m->program_interval_ms;
    }
    return SIGNAL_NONE;
}

/* INK-14, INK-73 : montre les secondes, sans régler ni suspendre. */
static uint32_t fx_reveal(ktimer_t *m, const fx_ctx_t *c)
{
    (void)c;
    m->precise_until_ms = KTIMER_NEVER; /* tenu : compte au relâchement */
    return SIGNAL_NONE;
}

/* INK-61, INK-65 : le temps précis compte depuis le relâchement. */
static uint32_t fx_precise_release(ktimer_t *m, const fx_ctx_t *c)
{
    m->precise_until_ms = c->at + CST_PRECISE_DISPLAY_MS;
    return SIGNAL_NONE;
}

static uint32_t fx_precise_end(ktimer_t *m, const fx_ctx_t *c)
{
    (void)c;
    m->precise_until_ms = 0;
    return SIGNAL_NONE;
}

/* ECH-01. ECH-06 : pendant l'alerte, pas d'échéance de rappel. */
static uint32_t fx_reminder_due(ktimer_t *m, const fx_ctx_t *c)
{
    m->alert_start_ms = c->at;
    m->reminder_ms = KTIMER_NEVER;
    return SIGNAL_REMINDER_RING;
}

/* ACQ-04, ECH-05 : le rappel repart de l'appui. */
static uint32_t fx_acknowledge(ktimer_t *m, const fx_ctx_t *c)
{
    restart_reminder(m, c->at);
    return SIGNAL_NONE;
}

/*
 * ECH-02, ECH-04, ECH-09 : la fin sonne, le rappel s'arrête, le chronomètre
 * part de zéro à l'échéance (et non au réveil, s'il est tardif).
 */
static uint32_t fx_finish(ktimer_t *m, const fx_ctx_t *c)
{
    m->alert_start_ms = c->at;
    m->end_ms = KTIMER_NEVER;
    m->reminder_ms = KTIMER_NEVER;
    m->precise_until_ms = 0;
    m->limit_ms = c->at + CST_END_GIVE_UP_DELAY_MS; /* CST-10 */
    return SIGNAL_END_RING;
}

/*
 * ETA-28 : CST-10 écoulé sans acquittement (l'usage normal, ECH-09) : Veille.
 * Le dernier affichage reste, avec « >10:00 » (INK-67).
 */
static uint32_t fx_overrun_expire(ktimer_t *m, const fx_ctx_t *c)
{
    m->overrun_gave_up = true;
    /* ETA-29 : CST-12 compte depuis l'échéance de la globale. */
    m->limit_ms = c->at + CST_OFF_DELAY_MS - CST_END_GIVE_UP_DELAY_MS;
    return SIGNAL_NONE;
}

/* ---- Gardes ------------------------------------------------------------- */

typedef struct {
    const ktimer_t *m;
    int64_t now;
    bool long_press;
} guard_ctx_t;

static bool g_total_positive(const guard_ctx_t *g)
{
    return g->m->total_ms > 0;
}

static bool g_total_zero(const guard_ctx_t *g)
{
    return g->m->total_ms == 0;
}

/* INK-63 : après le dernier intervalle de la liste, retour à ZÉRO. */
static bool g_linked_end(const guard_ctx_t *g)
{
    return adjust_next_reminder(g->m->interval_ms, 0) == 0;
}

static bool g_linked_continues(const guard_ctx_t *g)
{
    return !g_linked_end(g);
}

/*
 * REG-07 : la globale (réglée, ou temps restant en décompte) ne laisse
 * aucun intervalle de rappel réglable.
 */
static int64_t total_for_reminder(const ktimer_t *m, int64_t now)
{
    return is_countdown(m->state) ? m->end_ms - now : m->total_ms;
}

static bool g_no_interval(const guard_ctx_t *g)
{
    return !adjust_reminder_available(total_for_reminder(g->m, g->now));
}

/* INK-73 : la globale visée est en précis, ou en partiel. */
static bool g_total_precise(const guard_ctx_t *g)
{
    ktimer_level_t total, reminder;
    levels(g->m, g->now, &total, &reminder);
    return total == LEVEL_PRECISE;
}

static bool g_total_partial(const guard_ctx_t *g)
{
    return !g_total_precise(g);
}

static bool g_reminder_partial(const guard_ctx_t *g)
{
    ktimer_level_t total, reminder;
    levels(g->m, g->now, &total, &reminder);
    return reminder != LEVEL_PRECISE;
}

static bool g_reminder_precise(const guard_ctx_t *g)
{
    return !g_reminder_partial(g);
}

/*
 * INK-15 : l'appui d'une révélation, prolongé en appui long, ne règle pas
 * (soirée 2, E18 : 44:02 devenait 44:00).
 */
static bool g_long_press_in_reveal(const guard_ctx_t *g)
{
    return g->m->precise_until_ms == KTIMER_NEVER && g->long_press;
}

static bool g_precise_held(const guard_ctx_t *g)
{
    return g->m->precise_until_ms == KTIMER_NEVER;
}

/*
 * ETA-27 : l'appui qui a ramené à ZÉRO ne règle rien, même prolongé en
 * appui long : ses événements tombent en ZÉRO, où G+ règle.
 */
static bool g_long_press(const guard_ctx_t *g) { return g->long_press; }

/* INK-72 : P agit avant tout départ, pas sur un décompte suspendu. */
static bool g_not_suspended(const guard_ctx_t *g)
{
    return !g->m->suspended;
}

/* ---- La table ----------------------------------------------------------- */

typedef bool (*guard_fn)(const guard_ctx_t *);
typedef uint32_t (*effect_fn)(ktimer_t *, const fx_ctx_t *);

typedef struct {
    ktimer_state_t from;
    ktimer_event_t event;
    guard_fn guard;    /* NULL : toujours */
    effect_fn effect;  /* NULL : aucun effet */
    ktimer_state_t to;
} transition_t;

#define Z STATE_ZERO
#define SET STATE_SETTING
#define ST STATE_STARTING
#define LSET STATE_LINKED_SETTING
#define LST STATE_LINKED_STARTING
#define DP STATE_COUNTDOWN_PRECISE
#define D STATE_COUNTDOWN
#define R STATE_REMINDER
#define RP STATE_REMINDER_PRECISE
#define OV STATE_OVERRUN
#define SLP STATE_SLEEP
#define OFF STATE_OFF

/* La première ligne qui convient l'emporte. Table d'EINK.md, section 14. */
static const transition_t TABLE[] = {
    /* ZÉRO */
    /* ETA-33 : toute commande en ZÉRO est une interaction, même sans effet :
     * elle relance le délai d'inactivité (fx_to_zero). */
    {Z, KEV_TOTAL_UP, g_long_press, fx_to_zero, Z},
    {Z, KEV_TOTAL_DOWN, NULL, fx_to_zero, Z},
    {Z, KEV_PUSH, NULL, fx_to_zero, Z},
    {Z, KEV_TOTAL_UP, NULL, fx_adjust_total, SET},
    {Z, KEV_REMINDER, NULL, fx_link_enter, LSET},
    {Z, KEV_PROGRAM, NULL, fx_load_program, SET},
    {Z, KEV_LIMIT, NULL, fx_to_sleep, SLP},

    /* RÉGLAGE */
    {SET, KEV_TOTAL_UP, NULL, fx_adjust_total, SET},
    {SET, KEV_TOTAL_DOWN, NULL, fx_adjust_total, SET},
    {SET, KEV_REMINDER, g_no_interval, fx_cancel_reminder, SET}, /* REG-07 */
    {SET, KEV_REMINDER, NULL, fx_adjust_reminder, SET},
    {SET, KEV_RELEASED, g_total_positive, fx_arm_start, ST},
    {SET, KEV_RELEASED, g_total_zero, fx_to_zero, Z},

    /* DÉMARRAGE */
    {ST, KEV_TOTAL_UP, NULL, fx_adjust_total, SET},
    {ST, KEV_TOTAL_DOWN, NULL, fx_adjust_total, SET},
    {ST, KEV_REMINDER, g_no_interval, fx_cancel_reminder, ST}, /* REG-07 */
    {ST, KEV_REMINDER, NULL, fx_adjust_reminder, SET},
    {ST, KEV_PUSH, NULL, fx_jump_total, SET}, /* REG-09 */
    {ST, KEV_PROGRAM, g_not_suspended, fx_load_program, SET},
    {ST, KEV_LIMIT, NULL, fx_start, DP},

    /* RÉGLAGE LIÉ */
    {LSET, KEV_TOTAL_UP, NULL, fx_adjust_total, SET},
    {LSET, KEV_TOTAL_DOWN, NULL, fx_adjust_total, SET},
    {LSET, KEV_RELEASED, NULL, fx_arm_start, LST},

    /* DÉMARRAGE LIÉ */
    {LST, KEV_REMINDER, g_linked_end, fx_to_zero, Z},
    {LST, KEV_REMINDER, g_linked_continues, fx_link_next, LSET},
    {LST, KEV_TOTAL_UP, NULL, fx_adjust_total, SET},
    {LST, KEV_TOTAL_DOWN, NULL, fx_adjust_total, SET},
    {LST, KEV_PUSH, NULL, fx_jump_total, SET}, /* REG-09 */
    {LST, KEV_PROGRAM, NULL, fx_load_program, SET},
    {LST, KEV_LIMIT, NULL, fx_start, DP},

    /* DÉCOMPTE PRÉCIS */
    {DP, KEV_TOTAL_UP, g_long_press_in_reveal, NULL, DP},
    {DP, KEV_TOTAL_DOWN, g_long_press_in_reveal, NULL, DP},
    {DP, KEV_REMINDER, g_long_press_in_reveal, NULL, DP},
    {DP, KEV_TOTAL_UP, NULL, fx_adjust_total, SET},
    {DP, KEV_TOTAL_DOWN, NULL, fx_adjust_total, SET},
    {DP, KEV_REMINDER, g_no_interval, fx_cancel_reminder, DP}, /* REG-07 */
    {DP, KEV_REMINDER, NULL, fx_adjust_reminder, SET},
    {DP, KEV_RELEASED, g_precise_held, fx_precise_release, DP},
    {DP, KEV_PRECISE_END, NULL, fx_precise_end, D},
    {DP, KEV_REMINDER_DUE, NULL, fx_reminder_due, RP},
    {DP, KEV_TOTAL_DUE, NULL, fx_finish, OV},

    /* DÉCOMPTE */
    {D, KEV_TOTAL_UP, g_total_precise, fx_adjust_total, SET},
    {D, KEV_TOTAL_UP, g_total_partial, fx_reveal, DP},
    {D, KEV_TOTAL_DOWN, g_total_precise, fx_adjust_total, SET},
    {D, KEV_TOTAL_DOWN, g_total_partial, fx_reveal, DP},
    {D, KEV_REMINDER, g_no_interval, fx_cancel_reminder, D}, /* REG-07 */
    {D, KEV_REMINDER, g_reminder_precise, fx_adjust_reminder, SET},
    {D, KEV_REMINDER, g_reminder_partial, fx_reveal, DP},
    {D, KEV_REMINDER_DUE, NULL, fx_reminder_due, R},
    {D, KEV_TOTAL_DUE, NULL, fx_finish, OV},

    /* RAPPEL */
    {R, KEV_TOTAL_UP, g_total_precise, fx_adjust_total, SET},
    {R, KEV_TOTAL_UP, g_total_partial, fx_reveal, RP},
    {R, KEV_TOTAL_DOWN, g_total_precise, fx_adjust_total, SET},
    {R, KEV_TOTAL_DOWN, g_total_partial, fx_reveal, RP},
    {R, KEV_REMINDER, g_no_interval, fx_cancel_reminder, D}, /* REG-07, ACQ-03 */
    {R, KEV_REMINDER, NULL, fx_adjust_reminder, SET},
    {R, KEV_PUSH, NULL, fx_acknowledge, D},
    {R, KEV_TOTAL_DUE, NULL, fx_finish, OV},

    /* RAPPEL PRÉCIS */
    {RP, KEV_TOTAL_UP, g_long_press_in_reveal, NULL, RP},
    {RP, KEV_TOTAL_DOWN, g_long_press_in_reveal, NULL, RP},
    {RP, KEV_REMINDER, g_long_press_in_reveal, NULL, RP},
    {RP, KEV_TOTAL_UP, NULL, fx_adjust_total, SET},
    {RP, KEV_TOTAL_DOWN, NULL, fx_adjust_total, SET},
    {RP, KEV_REMINDER, g_no_interval, fx_cancel_reminder, DP}, /* REG-07, ACQ-03 */
    {RP, KEV_REMINDER, NULL, fx_adjust_reminder, SET},
    {RP, KEV_PUSH, NULL, fx_acknowledge, DP},
    {RP, KEV_RELEASED, g_precise_held, fx_precise_release, RP},
    {RP, KEV_PRECISE_END, NULL, fx_precise_end, R},
    {RP, KEV_TOTAL_DUE, NULL, fx_finish, OV},

    /* DÉPASSEMENT : M acquitte la fin (ACQ-10, ETA-26) ; G+, G−, R arrêtent
     * le chronomètre sans régler (ETA-27) ; P l'arrête et charge le dernier
     * programme (INK-72). */
    {OV, KEV_PROGRAM, NULL, fx_load_program, SET},
    {OV, KEV_TOTAL_UP, NULL, fx_to_zero, Z},
    {OV, KEV_TOTAL_DOWN, NULL, fx_to_zero, Z},
    {OV, KEV_REMINDER, NULL, fx_to_zero, Z},
    {OV, KEV_PUSH, NULL, fx_to_zero, Z},
    {OV, KEV_LIMIT, NULL, fx_overrun_expire, SLP},

    /*
     * VEILLE : la molette haut et le bouton R réveillent la carte de la
     * veille profonde ; ce premier appui réveille seulement, sans rien régler
     * (INK-68). Les autres actions n'ont pas de ligne : la molette bas,
     * l'appui sur la molette et P ne réveillent pas la carte (coreink.md,
     * section 4). Sans action pendant CST-12 : ARRÊT (ETA-29).
     */
    {SLP, KEV_TOTAL_UP, NULL, fx_to_zero, Z},
    {SLP, KEV_REMINDER, NULL, fx_to_zero, Z},
    {SLP, KEV_LIMIT, NULL, fx_to_off, OFF},

    /*
     * ARRÊT : le bouton marche, qui est le bouton R, rallume la carte
     * (ETA-30, INK-69) ; l'appui ne règle rien. Seul ce bouton réveille la
     * carte éteinte (power_off) ; les autres actions n'ont pas de ligne.
     */
    {OFF, KEV_REMINDER, NULL, fx_to_zero, Z},
};
#define TABLE_SIZE (sizeof TABLE / sizeof TABLE[0])

#undef Z
#undef SET
#undef ST
#undef LSET
#undef LST
#undef DP
#undef D
#undef R
#undef RP
#undef OV
#undef SLP
#undef OFF

static const transition_t *find_row(const ktimer_t *m, int64_t now,
                                    ktimer_event_t event, bool long_press)
{
    ktimer_state_t s = m->state;
    guard_ctx_t g = {m, now, long_press};
    for (size_t i = 0; i < TABLE_SIZE; i++) {
        const transition_t *t = &TABLE[i];
        if (t->from == s && t->event == event &&
            (t->guard == NULL || t->guard(&g))) {
            return t;
        }
    }
    return NULL;
}

static uint32_t fire(ktimer_t *m, const transition_t *t, int64_t at,
                     bool long_press)
{
    fx_ctx_t c = {t->event, at, long_press};
    uint32_t signals = t->effect != NULL ? t->effect(m, &c) : SIGNAL_NONE;
    m->state = t->to;
    return signals;
}

/* Instant de l'échéance d'un événement interne. */
static int64_t due_time(const ktimer_t *m, ktimer_event_t event)
{
    switch (event) {
    case KEV_LIMIT:
        return m->limit_ms;
    case KEV_TOTAL_DUE:
        return m->end_ms;
    case KEV_REMINDER_DUE:
        return m->reminder_ms;
    case KEV_PRECISE_END:
        return m->precise_until_ms;
    default:
        break;
    }
    return KTIMER_NEVER;
}

void ktimer_init(ktimer_t *m)
{
    clear_all(m);
    m->state = STATE_ZERO;
    m->alert_start_ms = 0;
    m->last_action_ms = 0;
    m->program_valid = false; /* DEM-07 : aucun programme mémorisé */
    m->program_total_ms = 0;
    m->program_interval_ms = 0;
}

void ktimer_set_program(ktimer_t *m, int64_t total_ms, int64_t interval_ms)
{
    m->program_valid = total_ms > 0;
    m->program_total_ms = total_ms > 0 ? total_ms : 0;
    m->program_interval_ms = total_ms > 0 ? interval_ms : 0;
}

void ktimer_power_on(ktimer_t *m, int64_t now)
{
    ktimer_init(m);
    m->limit_ms = now + CST_INACTIVITY_DELAY_MS; /* ETA-12 */
}

uint32_t ktimer_advance(ktimer_t *m, int64_t now)
{
    static const ktimer_event_t TIMED[] = {
        /* ECH-08, ECH-03 : la globale d'abord. */
        KEV_TOTAL_DUE, KEV_REMINDER_DUE, KEV_LIMIT, KEV_PRECISE_END,
    };
    uint32_t signals = SIGNAL_NONE;

    /* Une boucle, car un réveil tardif peut franchir plusieurs échéances. */
    for (bool fired = true; fired;) {
        fired = false;
        for (size_t i = 0; i < sizeof TIMED / sizeof TIMED[0]; i++) {
            int64_t at = due_time(m, TIMED[i]);
            const transition_t *t;
            if (at > now || (t = find_row(m, now, TIMED[i], false)) == NULL) {
                continue;
            }
            uint32_t s = fire(m, t, at, false);
            if (s & SIGNAL_END_RING) {
                signals &= ~(uint32_t)SIGNAL_REMINDER_RING;
            }
            signals |= s;
            fired = true;
            break;
        }
    }
    return signals;
}

uint32_t ktimer_event(ktimer_t *m, int64_t now, ktimer_event_t event,
                      bool long_press)
{
    uint32_t signals = ktimer_advance(m, now);
    if (event >= KEV_INPUT_COUNT) {
        return signals;
    }
    const transition_t *t = find_row(m, now, event, long_press);
    if (t != NULL) {
        signals |= fire(m, t, now, long_press);
    }
    return signals;
}

void ktimer_view(const ktimer_t *m, int64_t now,
                 ktimer_view_t *view)
{
    ktimer_t copy = *m;
    ktimer_advance(&copy, now);
    m = &copy;

    view->state = m->state;
    view->total_ms = 0;
    view->reminder = (m->interval_ms > 0) ? REMINDER_SET : REMINDER_OFF;
    view->reminder_ms = m->interval_ms;
    view->reminder_alert = false;
    view->end_alert = false;
    view->overrun_shown = false;
    view->overrun_expired = false;
    view->overrun_ms = 0;
    view->overrun_level = LEVEL_PRECISE;
    view->alert_inverted = false;
    view->gauge_shown = false;
    view->gauge_filled = 0;
    view->gauge_steps = 0;
    view->reminder_unavailable = false;
    /* INK-06 : précis hors décompte. */
    view->total_level = LEVEL_PRECISE;
    view->reminder_level = LEVEL_PRECISE;

    switch (m->state) {
    case STATE_ZERO:
        view->reminder = REMINDER_OFF;
        view->reminder_ms = 0;
        break;

    case STATE_SLEEP:
        view->reminder = REMINDER_OFF;
        view->reminder_ms = 0;
        if (m->overrun_gave_up) {
            /* ETA-28, INK-67 : le dernier affichage reste, « >10:00 ». */
            view->end_alert = true;
            view->alert_inverted = true;
            view->overrun_shown = true;
            view->overrun_expired = true;
        }
        break;

    case STATE_SETTING:
    case STATE_LINKED_SETTING:
        view->total_ms = m->total_ms;
        break;

    case STATE_STARTING: /* DEM-02, INK-32 */
    case STATE_LINKED_STARTING:
        view->total_ms = m->total_ms;
        view->gauge_shown = true;
        view->gauge_steps = GAUGE_STEPS;
        view->gauge_filled = gauge_filled(m, now);
        break;

    case STATE_COUNTDOWN_PRECISE:
    case STATE_COUNTDOWN:
    case STATE_REMINDER:
    case STATE_REMINDER_PRECISE:
        view->total_ms = m->end_ms - now;
        if (m->state == STATE_REMINDER || m->state == STATE_REMINDER_PRECISE) {
            view->reminder = REMINDER_ALERT;
            view->reminder_ms = 0;
            view->reminder_alert = true;
            view->alert_inverted = true; /* CST-06 : alerte fixe */
        } else if (m->interval_ms == 0) {
            view->reminder = REMINDER_OFF; /* ACQ-02, ECH-07 : « 00:00 » */
            view->reminder_ms = 0;
        } else {
            view->reminder = REMINDER_RUNNING;
            view->reminder_ms = m->reminder_ms - now;
        }
        levels(m, now, &view->total_level, &view->reminder_level);
        break;

    case STATE_OFF: /* INK-69 : « 00:00 », rien d'autre */
        view->reminder = REMINDER_OFF;
        view->reminder_ms = 0;
        break;

    case STATE_OVERRUN: /* ETA-09 : « 00:00 », chronomètre (ECH-09) */
        view->end_alert = true;
        view->reminder = REMINDER_OFF;
        view->reminder_ms = 0;
        view->alert_inverted = true; /* CST-06 : alerte fixe */
        view->overrun_shown = true;
        view->overrun_ms = now > m->alert_start_ms
                               ? (now - m->alert_start_ms) / SECOND_MS * SECOND_MS
                               : 0;
        view->overrun_level = ktimer_overrun_level(view->overrun_ms);
        break;

    case STATE_COUNT:
        break;
    }

    /*
     * INK-75 : R sans effet (REG-07) = rappel à l'arrêt, aucun intervalle
     * réglable ; en Réglage, Démarrage et Décompte seulement. Le seuil tombe
     * sur le changement de seconde affiché (précis dès moins de 2 min).
     */
    if ((m->state == STATE_SETTING || m->state == STATE_STARTING ||
         m->state == STATE_COUNTDOWN_PRECISE ||
         m->state == STATE_COUNTDOWN) &&
        view->reminder == REMINDER_OFF &&
        !adjust_reminder_available(view->total_ms)) {
        view->reminder_unavailable = true;
    }
}

/* Nombre de secondes de la valeur précise que masque un niveau (INK-03). */
static int64_t level_unit(ktimer_level_t level)
{
    switch (level) {
    case LEVEL_TENS:
        return 10;
    case LEVEL_MINUTES:
        return 60;
    case LEVEL_PRECISE:
        break;
    }
    return 1;
}

/*
 * INK-16 : prochain changement du texte affiché d'une minuterie au niveau
 * donné. La valeur précise s = ceil(restant / 1 s) change quand le restant
 * atteint (s - 1) s. Au niveau dizaine (u = 10) ou minute (u = 60), le
 * texte montre s / u ; il change quand s passe à u × (s / u) - 1, c'est-à-
 * dire quand le restant atteint ce nombre de secondes (INK-03 : les tirets
 * masquent les chiffres de la valeur précise, sans arrondi).
 */
static int64_t next_change(int64_t deadline, int64_t now,
                           ktimer_level_t level)
{
    int64_t remaining = deadline - now;
    if (remaining <= 0) {
        return KTIMER_NEVER;
    }
    int64_t unit = level_unit(level);
    int64_t seconds = precise_seconds(remaining);
    return deadline - ((seconds / unit) * unit - 1) * SECOND_MS;
}

/* Prochain instant debut + k × periode strictement après maintenant. */
static int64_t next_multiple(int64_t start, int64_t period,
                             int64_t now)
{
    if (period <= 0) {
        return KTIMER_NEVER;
    }
    int64_t elapsed = now - start;
    if (elapsed < 0) {
        return start;
    }
    return start + (elapsed / period + 1) * period;
}

/*
 * INK-16 : réveils d'affichage d'une minuterie qui décompte vers deadline :
 * prochain changement du texte à son niveau, et prochain changement de
 * niveau (INK-05). Le niveau ne fait que s'affiner au fil du décompte. De
 * minute à dizaine, le passage tombe sur un changement de minute (les seuils
 * minute sont des minutes entières, voir ktimer_level) : next_change le
 * donne déjà. De dizaine à précis, quand le restant atteint le seuil précis.
 */
static int64_t display_wakeup(int64_t deadline, int64_t now,
                              ktimer_level_t level, int64_t tens_above_ms)
{
    int64_t t = next_change(deadline, now, level);
    if (level == LEVEL_TENS && deadline - tens_above_ms > now) {
        t = min64(t, deadline - tens_above_ms);
    }
    return t;
}

/*
 * INK-67 : prochain changement du texte du chronomètre. Le texte montre le
 * temps écoulé arrondi à la seconde inférieure, à son niveau (1, 10 ou 60 s) :
 * il change à chaque multiple de l'unité. Un changement de niveau tombe
 * toujours sur un multiple de l'unité du niveau précédent (1 min = 6 × 10 s,
 * 5 min = 5 × 60 s).
 */
static int64_t overrun_next_change(const ktimer_t *m, int64_t now,
                                   ktimer_level_t level)
{
    int64_t unit = level_unit(level) * SECOND_MS;
    return next_multiple(m->alert_start_ms, unit, now);
}

int64_t ktimer_next_wakeup(const ktimer_t *m, int64_t now)
{
    ktimer_t copy = *m;
    ktimer_advance(&copy, now);
    m = &copy;

    ktimer_view_t view;
    ktimer_view(m, now, &view);

    int64_t t = KTIMER_NEVER;
    switch (m->state) {
    case STATE_OFF: /* la carte est coupée */
    case STATE_SETTING: /* un bouton est tenu : la saisie réveille */
    case STATE_LINKED_SETTING:
    case STATE_COUNT:
        break;

    case STATE_ZERO:
    case STATE_SLEEP: /* CST-12 : l'arrêt, réveil par la minuterie de l'ESP32 */
        t = m->limit_ms;
        break;

    case STATE_STARTING:
    case STATE_LINKED_STARTING:
        /* INK-36 : chaque cran est une mise à jour, puis le départ. */
        t = min64(m->limit_ms,
                  next_multiple(m->last_action_ms, SECOND_MS, now));
        break;

    case STATE_COUNTDOWN_PRECISE:
    case STATE_COUNTDOWN:
    case STATE_REMINDER:
    case STATE_REMINDER_PRECISE:
        t = m->end_ms;
        t = min64(t, display_wakeup(m->end_ms, now, view.total_level,
                                    CST_TOTAL_TENS_ABOVE_MS));
        if ((m->state == STATE_COUNTDOWN_PRECISE ||
             m->state == STATE_REMINDER_PRECISE) &&
            m->precise_until_ms > now) {
            t = min64(t, m->precise_until_ms); /* INK-13 : retour au niveau */
        }
        if (view.reminder == REMINDER_RUNNING) {
            t = min64(t, m->reminder_ms);
            t = min64(t, display_wakeup(m->reminder_ms, now,
                                        view.reminder_level,
                                        CST_REMINDER_TENS_ABOVE_MS));
        }
        break;

    case STATE_OVERRUN:
        t = m->limit_ms;
        /* INK-67 : le chronomètre change à chaque seconde, dizaine ou minute. */
        t = min64(t, overrun_next_change(m, now, view.overrun_level));
        break;
    }
    return t;
}
