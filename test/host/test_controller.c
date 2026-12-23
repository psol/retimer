/*
 * Tests du composant controller : la commande transmet les événements de
 * saisie à la machine (INK-60, test_kitchen_timer.c), sans logique d'état
 * propre ; elle garde la sonnerie, le niveau de batterie et le prochain
 * réveil (bogues des soirées 1 et 2, docs/verifications-carte.md).
 */
#include <string.h>

#include "constants.h"
#include "adjust.h"
#include "controller.h"
#include "fixtures.h"
#include "unity.h"

#define S(x) ((int64_t)(x) * SECOND_MS)
#define M(x) ((int64_t)(x) * MINUTE_MS)
#define H(x) ((int64_t)(x) * HOUR_MS)

#define T0 ((int64_t)1000000)

static controller_t c;
static ktimer_t m;
static ktimer_view_t view;

void setUp(void)
{
    controller_init(&c);
    ktimer_init(&m);
}
void tearDown(void) {}

static void look(int64_t t) { ktimer_view(&m, t, &view); }

static controller_result_t press(input_type_t type, uint32_t repeat,
                                 int64_t now)
{
    input_event_t ev = {type, repeat};
    return controller_apply(&c, &m, &ev, now);
}

/* ---- Transmission à la machine (INK-60, INK-61) -------------------------- */

/* Chaque action abstraite de la saisie devient l'événement de la machine. */
static void test_INK_60_actions_reach_the_machine(void)
{
    controller_result_t r = press(EV_TOTAL_PLUS, 0, T0);
    TEST_ASSERT_EQUAL(STATE_ZERO, r.before);
    TEST_ASSERT_EQUAL(STATE_SETTING, r.after);
    TEST_ASSERT_EQUAL_INT64(adjust_total(0, ADJUST_UP, 0), m.total_ms);

    r = press(EV_RELEASED, 0, T0 + 100);
    TEST_ASSERT_EQUAL(STATE_STARTING, r.after);

    /* REG-07 : 5 s ne laissent aucun intervalle ; R est sans effet. */
    r = press(EV_NEXT_REMINDER, 0, T0 + 200);
    TEST_ASSERT_EQUAL(STATE_STARTING, r.after);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);

    press(EV_TOTAL_MINUS, 0, T0 + 300);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
}

/* ZÉRO : G+ règle, R entre dans le réglage lié, les autres sont ignorées. */
static void test_INK_63_R_from_zero_through_the_controller(void)
{
    controller_result_t r = press(EV_NEXT_REMINDER, 0, T0);
    TEST_ASSERT_EQUAL(STATE_LINKED_SETTING, r.after);
    ktimer_init(&m);
    TEST_ASSERT_EQUAL(STATE_ZERO, press(EV_TOTAL_MINUS, 0, T0).after);
    TEST_ASSERT_EQUAL(STATE_ZERO, press(EV_ACKNOWLEDGE, 0, T0).after);
    TEST_ASSERT_EQUAL(STATE_ZERO, press(EV_RELEASED, 0, T0).after);
}

/* CMD-03 : l'appui sur la molette acquitte l'alerte de rappel (ACQ-04). */
static void test_ACQ_04_acknowledge_reaches_the_machine(void)
{
    int64_t start = fixture_countdown(&m, T0, M(30), M(5));
    ktimer_advance(&m, start + M(5));
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
    controller_result_t r = press(EV_ACKNOWLEDGE, 0, start + M(5) + S(2));
    TEST_ASSERT_EQUAL(STATE_REMINDER, r.before);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, r.after);
}

/* La fin sonne : les signaux de la machine sont rendus à `main`. */
static void test_ECH_02_signals_are_returned(void)
{
    int64_t start = fixture_countdown(&m, T0, M(1), 0);
    controller_result_t r = press(EV_RELEASED, 0, start + M(1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING, r.signals);
    TEST_ASSERT_EQUAL(STATE_OVERRUN, r.after);
}

/*
 * INK-15, INK-73, essai E18 : molette tenue après la révélation, rien ne
 * change ; l'appui suivant règle, et suspend le décompte.
 */
static void test_INK_15_INK_73_E18_held_reveal_does_not_adjust(void)
{
    int64_t start = fixture_countdown(&m, T0, M(45), 0);
    int64_t t = start + M(1);
    ktimer_advance(&m, t);
    int64_t end = m.end_ms;
    press(EV_TOTAL_PLUS, 0, t);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    for (uint32_t i = 1; i <= 20; i++) {
        press(EV_TOTAL_PLUS, i, t + i * 100);
        TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
        TEST_ASSERT_FALSE(m.suspended);
    }
    press(EV_RELEASED, 0, t + S(3));
    press(EV_TOTAL_PLUS, 0, t + S(5));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_TRUE(m.suspended);
}

/*
 * INK-15, exemple d'EINK.md : globale « 35:-- », rappel « 05:2- ». Un cran
 * de molette montre « 35:12 » et « 05:23 » sans régler ; un cran de bouton
 * dans la foulée règle le rappel.
 */
static void test_INK_73_second_gesture_after_reveal_adjusts(void)
{
    int64_t start = fixture_countdown(&m, T0, M(36), M(6));
    int64_t t = start + S(37); /* globale 35:23, rappel 5:23 */
    ktimer_advance(&m, t);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.reminder_level);
    int64_t interval = m.interval_ms;
    press(EV_TOTAL_PLUS, 0, t);
    press(EV_RELEASED, 0, t + 100);
    look(t + 100);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    TEST_ASSERT_EQUAL_INT64(interval, m.interval_ms);
    press(EV_NEXT_REMINDER, 0, t + S(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_TRUE(m.interval_ms != interval);
}

/*
 * INK-62 : appui et relâchement entiers pendant une mise à jour de l'écran,
 * traités ensemble : la valeur est dessinée sans jauge ; la jauge revient au
 * réveil prévu une seconde après le relâchement, vide, puis monte d'un cran par
 * seconde (retard d'une seconde, départ inchangé).
 * Sans le masque, l'image montrait la nouvelle valeur avec la jauge vide.
 */
static void test_INK_62_quick_tap_draws_value_without_gauge(void)
{
    press(EV_TOTAL_PLUS, 0, T0);
    press(EV_RELEASED, 0, T0);
    look(T0);
    TEST_ASSERT_TRUE(view.gauge_shown);
    controller_mask_gauge(&c, &view);
    TEST_ASSERT_FALSE(view.gauge_shown);
    TEST_ASSERT_TRUE(view.total_ms > 0);
    controller_shown(&c, T0);
    /* Aucun dessin en plus : le prochain réveil est le cran à 1 s. */
    TEST_ASSERT_EQUAL_INT64(T0 + S(1), controller_next_wakeup(&c, &m, INT64_MAX));
    look(T0 + S(1));
    controller_mask_gauge(&c, &view);
    TEST_ASSERT_TRUE(view.gauge_shown);
    TEST_ASSERT_EQUAL_INT(0, view.gauge_filled); /* vide, un cran plus tard */
    controller_shown(&c, T0 + S(1));
    look(T0 + S(2));
    controller_mask_gauge(&c, &view);
    TEST_ASSERT_EQUAL_INT(1, view.gauge_filled);
}

/* INK-62 : sans réglage depuis la dernière image, la jauge n'est pas masquée. */
static void test_INK_62_gauge_not_masked_without_adjustment(void)
{
    press(EV_TOTAL_PLUS, 0, T0);
    look(T0);
    controller_mask_gauge(&c, &view); /* image de l'appui */
    press(EV_RELEASED, 0, T0 + 500);
    look(T0 + 500);
    controller_mask_gauge(&c, &view); /* image du relâchement */
    look(T0 + 500 + S(2));
    controller_mask_gauge(&c, &view);
    TEST_ASSERT_TRUE(view.gauge_shown);
    TEST_ASSERT_EQUAL_INT(2, view.gauge_filled);
}

/* INK-62 : réglage tenu, image dessinée en RÉGLAGE, puis relâché : jauge vide. */
static void test_INK_62_gauge_empty_after_a_drawn_press(void)
{
    press(EV_NEXT_REMINDER, 0, T0);
    look(T0);
    controller_mask_gauge(&c, &view); /* image de l'appui (sans jauge) */
    press(EV_RELEASED, 0, T0 + 500);
    look(T0 + 500);
    controller_mask_gauge(&c, &view);
    TEST_ASSERT_TRUE(view.gauge_shown);
    TEST_ASSERT_EQUAL_INT(0, view.gauge_filled);
}

/* ---- Sonnerie, batterie, réveil ----------------------------------------- */

/* ECH-01, ECH-02 : la sonnerie de fin l'emporte sur celle du rappel. */
static void test_ECH_02_end_ring_wins(void)
{
    size_t count = 99;
    TEST_ASSERT_NULL(controller_ring(SIGNAL_NONE, &count));
    TEST_ASSERT_EQUAL_size_t(0, count);
    TEST_ASSERT_EQUAL_PTR(CST_REMINDER_RING,
                          controller_ring(SIGNAL_REMINDER_RING, &count));
    TEST_ASSERT_EQUAL_size_t(CST_REMINDER_RING_NOTE_COUNT, count);
    TEST_ASSERT_EQUAL_PTR(CST_END_RING,
                          controller_ring(SIGNAL_END_RING, &count));
    TEST_ASSERT_EQUAL_size_t(CST_END_RING_NOTE_COUNT, count);
    TEST_ASSERT_EQUAL_PTR(
        CST_END_RING,
        controller_ring(SIGNAL_END_RING | SIGNAL_REMINDER_RING, &count));
}

/*
 * CMD-08, INK-53 : niveau selon la tension, depuis un niveau inconnu (premier
 * affichage) ; 0 = mesure impossible, pas d'icône. Sous CST_BATTERY_10_MV :
 * batterie faible (ERR-07, CST-09).
 */
static void test_CMD_08_ERR_07_battery_level_thresholds(void)
{
    TEST_ASSERT_EQUAL(BATTERY_UNKNOWN,
                      controller_battery_level(BATTERY_UNKNOWN, 0));
    TEST_ASSERT_EQUAL(BATTERY_UNKNOWN, controller_battery_level(BATTERY_66, 0));
    TEST_ASSERT_EQUAL(BATTERY_LOW, controller_battery_level(BATTERY_UNKNOWN, 1));
    TEST_ASSERT_EQUAL(BATTERY_LOW, controller_battery_level(
                                       BATTERY_UNKNOWN, CST_BATTERY_10_MV - 1));
    TEST_ASSERT_EQUAL(BATTERY_33, controller_battery_level(BATTERY_UNKNOWN,
                                                           CST_BATTERY_10_MV));
    TEST_ASSERT_EQUAL(BATTERY_33, controller_battery_level(
                                      BATTERY_UNKNOWN, CST_BATTERY_33_MV - 1));
    TEST_ASSERT_EQUAL(BATTERY_66, controller_battery_level(BATTERY_UNKNOWN,
                                                           CST_BATTERY_33_MV));
    TEST_ASSERT_EQUAL(BATTERY_66, controller_battery_level(
                                      BATTERY_UNKNOWN, CST_BATTERY_66_MV - 1));
    TEST_ASSERT_EQUAL(BATTERY_FULL, controller_battery_level(BATTERY_UNKNOWN,
                                                             CST_BATTERY_66_MV));
    /* Sur USB, la mesure lit 4,29 à 4,33 V (docs/coreink.md, section 3). */
    TEST_ASSERT_EQUAL(BATTERY_FULL,
                      controller_battery_level(BATTERY_UNKNOWN, 4300));
    /* Les seuils sont dans l'ordre. */
    TEST_ASSERT_TRUE(CST_BATTERY_10_MV + CST_BATTERY_HYSTERESIS_MV <
                     CST_BATTERY_33_MV);
    TEST_ASSERT_TRUE(CST_BATTERY_33_MV + CST_BATTERY_HYSTERESIS_MV <
                     CST_BATTERY_66_MV);
}

/*
 * CMD-08, INK-53 : un niveau descend dès le passage sous son seuil, mais ne
 * remonte qu'au-dessus du seuil plus l'hystérésis : une mesure qui oscille
 * autour d'un seuil ne fait pas changer l'icône à chaque minute.
 */
static void test_CMD_08_INK_53_battery_level_hysteresis(void)
{
    battery_level_t level = BATTERY_UNKNOWN;
    /* Décharge lente, avec un bruit de ±20 mV autour du seuil de 33 %. */
    static const uint32_t noisy[] = {
        CST_BATTERY_33_MV + 20, CST_BATTERY_33_MV - 1, CST_BATTERY_33_MV + 20,
        CST_BATTERY_33_MV - 20, CST_BATTERY_33_MV + 20, CST_BATTERY_33_MV,
    };
    level = controller_battery_level(level, noisy[0]);
    TEST_ASSERT_EQUAL(BATTERY_66, level);
    int changes = 0;
    for (size_t i = 1; i < sizeof noisy / sizeof noisy[0]; i++) {
        battery_level_t next = controller_battery_level(level, noisy[i]);
        changes += next != level;
        level = next;
    }
    TEST_ASSERT_EQUAL(BATTERY_33, level);
    TEST_ASSERT_EQUAL_INT(1, changes);

    /* Remontée : juste sous le seuil plus l'hystérésis, on garde 33 %. */
    TEST_ASSERT_EQUAL(BATTERY_33,
                      controller_battery_level(
                          BATTERY_33, CST_BATTERY_33_MV +
                                          CST_BATTERY_HYSTERESIS_MV - 1));
    TEST_ASSERT_EQUAL(BATTERY_66,
                      controller_battery_level(
                          BATTERY_33,
                          CST_BATTERY_33_MV + CST_BATTERY_HYSTERESIS_MV));
    /* Branchement sur USB : on remonte de plusieurs niveaux d'un coup. */
    TEST_ASSERT_EQUAL(BATTERY_FULL, controller_battery_level(BATTERY_LOW, 4300));
    /* Chute brutale : on descend de plusieurs niveaux d'un coup. */
    TEST_ASSERT_EQUAL(BATTERY_LOW, controller_battery_level(
                                       BATTERY_FULL, CST_BATTERY_10_MV - 1));
    /* Batterie faible (ERR-07) tant qu'on ne dépasse pas l'hystérésis. */
    TEST_ASSERT_EQUAL(BATTERY_LOW,
                      controller_battery_level(BATTERY_LOW, CST_BATTERY_10_MV));
}

/*
 * INK-74 : boucle de `main` rejouée (dessin partiel de 457 ms, complet de
 * 780 ms à l'entrée en alerte, sonnerie bloquante, acquittements à des
 * instants quelconques). La sonnerie de rappel part au passage qui suit
 * l'alerte, avant le dessin partiel : sans cela, le dessin complet (780 ms)
 * et la sonnerie (0,6 s) retardaient la seconde suivante de 0,38 s, que l'on
 * sautait (essai 1c du 19 décembre 2026). Hors geste, deux dessins se suivent
 * à au moins 750 ms, et la seconde qui suit l'alerte n'est pas sautée ; la
 * sonnerie de fin (1,44 s) saute une seconde (le chronomètre démarre).
 */
static void test_INK_74_deferred_reminder_ring_keeps_every_second(void)
{
    for (int offset = 0; offset < 1000; offset += 37) {
        ktimer_init(&m);
        controller_init(&c);
        int64_t start = fixture_countdown(&m, T0 + offset, M(6), M(1));
        int64_t now = start;
        int64_t previous = 0;
        int64_t ack_at = 0;
        int gestures = 0;
        int rings_deferred = 0, rings_played = 0;
        int64_t after_alert_due = KTIMER_NEVER; /* instant attendu du dessin suivant */
        int after_gesture = 2; /* le geste et le dessin qui le suit */
        while (now < start + M(6) + S(15)) {
            uint32_t signals = ktimer_advance(&m, now);
            if (ack_at != 0 && now >= ack_at) {
                press(EV_ACKNOWLEDGE, 0, now);
                press(EV_RELEASED, 0, now);
                ack_at = 0;
                after_gesture = 2;
                gestures++;
            }
            bool alert_pass = (signals & SIGNAL_REMINDER_RING) != 0;
            signals = controller_defer_ring(&c, signals, now);
            uint32_t deferred = controller_due_ring(&c, now);
            if (alert_pass) {
                rings_deferred++;
                TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE, deferred);
                after_alert_due = now + S(1);
                ack_at = now + S(3) + offset * 7; /* acquitté plus tard */
            }
            if (deferred != SIGNAL_NONE) {
                rings_played++;
            }
            /* Dessin à `now`. */
            if (previous != 0 && after_gesture == 0) {
                TEST_ASSERT_TRUE_MESSAGE(
                    now - previous >= S(1) - CST_COALESCE_LATE_MS,
                    "deux dessins à moins d'une seconde");
            }
            if (after_alert_due != KTIMER_NEVER && !alert_pass) {
                /* La seconde qui suit l'alerte porte la sonnerie, sans retard
                 * notable ni seconde sautée. */
                TEST_ASSERT_TRUE_MESSAGE(
                    now >= after_alert_due && now - after_alert_due < 100,
                    "sonnerie de rappel pas à la seconde suivante");
                after_alert_due = KTIMER_NEVER;
            }
            if (after_gesture > 0) {
                after_gesture--;
            }
            previous = now;
            int64_t pass_start = now;
            for (size_t i = 0; deferred != SIGNAL_NONE &&
                               i < CST_REMINDER_RING_NOTE_COUNT; i++) {
                now += CST_REMINDER_RING[i].duration_ms; /* sonnerie, puis dessin */
            }
            now += alert_pass ? 780 : 457;
            if (signals & SIGNAL_END_RING) {
                now += 1440; /* la sonnerie de fin bloque la boucle */
            }
            controller_shown(&c, pass_start);
            controller_coalesce(&c, &m, now);
            int64_t wakeup = controller_next_wakeup(&c, &m, INT64_MAX);
            if (ack_at != 0 && ack_at < wakeup) {
                wakeup = ack_at;
            }
            if (wakeup > now) {
                now = wakeup;
            }
        }
        TEST_ASSERT_TRUE(gestures >= 3);
        TEST_ASSERT_EQUAL_INT(rings_deferred, rings_played);
    }
}

/* INK-74 : la sonnerie de rappel est décalée d'une seconde, celle de fin non. */
static void test_INK_74_defer_ring_unit(void)
{
    uint32_t now_signals = controller_defer_ring(&c, SIGNAL_REMINDER_RING, T0);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE, now_signals);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE, controller_due_ring(&c, T0 + 999));
    /* Le réveil est avancé à l'heure de la sonnerie. */
    fixture_countdown(&m, T0, M(10), 0);
    controller_shown(&c, T0);
    TEST_ASSERT_TRUE(controller_next_wakeup(&c, &m, INT64_MAX) <= T0 + S(1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING, controller_due_ring(&c, T0 + S(1)));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE, controller_due_ring(&c, T0 + S(2)));
    /* La fin n'est pas décalée. */
    now_signals = controller_defer_ring(
        &c, SIGNAL_END_RING | SIGNAL_REMINDER_RING, T0);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING | SIGNAL_REMINDER_RING, now_signals);
    /* Un geste annule la sonnerie en attente. */
    controller_defer_ring(&c, SIGNAL_REMINDER_RING, T0);
    press(EV_ACKNOWLEDGE, 0, T0 + 100);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE, controller_due_ring(&c, T0 + S(5)));
}

/* INK-74, essai J2 : un changement isolé en retard n'est pas sauté. */
static void test_INK_74_coalesce_keeps_isolated_change(void)
{
    int64_t start = fixture_countdown(&m, T0, M(36), 0);
    int64_t t = start + S(20) + 400;
    ktimer_advance(&m, t);
    press(EV_TOTAL_PLUS, 0, t);
    press(EV_RELEASED, 0, t + 50);
    int64_t shown = t + 50 + CST_PRECISE_DISPLAY_MS - 100;
    controller_shown(&c, shown);
    TEST_ASSERT_FALSE(controller_coalesce(&c, &m, shown + 330));
    TEST_ASSERT_EQUAL_INT64(shown, c.shown_ms);
}

/* GEN-05 : le réveil le plus proche, de la minuterie ou de la saisie. */
static void test_GEN_05_next_wakeup_is_earliest(void)
{
    int64_t start = fixture_countdown(&m, T0, M(10), 0);
    int64_t t = start + 10;
    controller_shown(&c, t);
    int64_t timer_wakeup = ktimer_next_wakeup(&m, t);
    TEST_ASSERT_EQUAL_INT64(timer_wakeup,
                            controller_next_wakeup(&c, &m, INT64_MAX));
    TEST_ASSERT_EQUAL_INT64(t + 5, controller_next_wakeup(&c, &m, t + 5));
}

/*
 * GEN-05, INK-13, essai J2 du 29 novembre 2026 : la fin du temps précis
 * tombe pendant la mise à jour de l'écran (environ 330 ms). Le prochain
 * réveil est compté depuis l'image affichée : il est déjà passé, et l'écran
 * repasse tout de suite au niveau minute. Compté depuis l'heure présente, il
 * tombait au changement de minute suivant, et l'écran restait figé sur les
 * secondes (« 35:45 ») pendant près d'une minute.
 */
static void test_GEN_05_INK_13_J2_wakeup_counted_from_shown_image(void)
{
    int64_t start = fixture_countdown(&m, T0, M(36), 0);
    int64_t t = start + S(20) + 400;
    ktimer_advance(&m, t);
    press(EV_TOTAL_PLUS, 0, t);
    press(EV_RELEASED, 0, t + 50);
    int64_t end_of_precision = t + 50 + CST_PRECISE_DISPLAY_MS;
    /* Dernière image en précis, juste avant la fin du temps précis. */
    int64_t shown = end_of_precision - 100;
    look(shown);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    controller_shown(&c, shown);
    /* La mise à jour de l'écran finit 330 ms plus tard. */
    int64_t now = shown + 330;
    int64_t wakeup = controller_next_wakeup(&c, &m, INT64_MAX);
    TEST_ASSERT_EQUAL_INT64(end_of_precision, wakeup);
    TEST_ASSERT_TRUE(wakeup <= now); /* main redessine tout de suite */
    look(now);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
}

/* ---- Réveil de la veille profonde (INK-68) ------------------------------- */

static void sleep_state(void)
{
    ktimer_power_on(&m, T0);
    ktimer_advance(&m, T0 + CST_INACTIVITY_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
}

/*
 * INK-68 : l'état est copié en mémoire RTC, la carte redémarre, la copie est
 * relue ; le bouton de réveil (molette haut ou R) ramène à ZÉRO sans rien
 * régler.
 */
static void test_INK_68_wake_button_returns_to_zero_after_rtc_copy(void)
{
    uint32_t buttons[] = {INPUT_MASK(BUTTON_UP), INPUT_MASK(BUTTON_REMINDER)};
    for (size_t i = 0; i < 2; i++) {
        sleep_state();
        ktimer_t rtc;
        memcpy(&rtc, &m, sizeof rtc);
        memset(&m, 0xA5, sizeof m); /* RAM perdue */
        memcpy(&m, &rtc, sizeof m);
        controller_init(&c);

        controller_result_t r;
        TEST_ASSERT_TRUE(controller_wake(&c, &m, buttons[i], T0 + M(20), &r));
        TEST_ASSERT_EQUAL(STATE_SLEEP, r.before);
        TEST_ASSERT_EQUAL(STATE_ZERO, r.after);
        TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
        TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
    }
}

/* INK-68 : ni la molette bas, ni l'appui, ni P ne réveillent ; masque nul : rien. */
static void test_INK_68_other_buttons_do_not_wake(void)
{
    uint32_t buttons[] = {0, INPUT_MASK(BUTTON_DOWN), INPUT_MASK(BUTTON_PUSH),
                          INPUT_MASK(BUTTON_PROGRAM)};
    for (size_t i = 0; i < sizeof buttons / sizeof buttons[0]; i++) {
        sleep_state();
        ktimer_t before = m;
        controller_result_t r;
        TEST_ASSERT_FALSE(controller_wake(&c, &m, buttons[i], T0 + M(30), &r));
        TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
    }
}

/* ---- Dernier programme en flash (DEM-07, ERR-09) -------------------------- */

/* Stockage simulé : une « flash » en mémoire, qui compte les écritures. */
typedef struct {
    bool valid;
    int64_t total_ms, interval_ms;
    int writes;
} fake_flash_t;

static bool fake_load(void *ctx, int64_t *total_ms, int64_t *interval_ms)
{
    fake_flash_t *f = ctx;
    *total_ms = f->total_ms;
    *interval_ms = f->interval_ms;
    return f->valid;
}

static void fake_save(void *ctx, int64_t total_ms, int64_t interval_ms)
{
    fake_flash_t *f = ctx;
    f->valid = true;
    f->total_ms = total_ms;
    f->interval_ms = interval_ms;
    f->writes++;
}

/* Un départ avec le stockage simulé : réglage, relâchement, délai. */
static void start_with_store(const program_store_t *store, int64_t t)
{
    controller_result_t r = press(EV_TOTAL_PLUS, 0, t);
    for (uint32_t i = 1; i < 40; i++) { /* molette tenue : plusieurs minutes */
        r = press(EV_TOTAL_PLUS, i, t + (int64_t)i);
    }
    controller_save_program(&m, r.signals, store);
    r = press(EV_RELEASED, 0, t + 10);
    controller_save_program(&m, r.signals, store);
    uint32_t due = ktimer_advance(&m, t + 10 + CST_START_DELAY_MS);
    controller_save_program(&m, due, store);
}

/* DEM-07 : écrit au premier départ, pas à la reprise ni au même programme. */
static void test_DEM_07_program_written_at_first_start_only(void)
{
    fake_flash_t flash = {0};
    program_store_t store = {&flash, fake_load, fake_save};
    controller_load_program(&m, &store);
    TEST_ASSERT_FALSE(m.program_valid);
    start_with_store(&store, T0);
    TEST_ASSERT_EQUAL(1, flash.writes);
    TEST_ASSERT_EQUAL_INT64(m.program_total_ms, flash.total_ms);
    /* Suspendu par un réglage, puis repris : pas d'écriture. */
    int64_t t = T0 + 10 + CST_START_DELAY_MS + S(2);
    controller_result_t r = press(EV_TOTAL_PLUS, 0, t);
    controller_save_program(&m, r.signals, &store);
    r = press(EV_RELEASED, 0, t + 10);
    controller_save_program(&m, r.signals, &store);
    uint32_t due = ktimer_advance(&m, t + 10 + CST_START_DELAY_MS);
    controller_save_program(&m, due, &store);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_EQUAL(1, flash.writes);
}

/* ERR-09 : après une coupure, le programme relu est celui de P. */
static void test_ERR_09_program_survives_power_loss(void)
{
    fake_flash_t flash = {0};
    program_store_t store = {&flash, fake_load, fake_save};
    controller_load_program(&m, &store);
    start_with_store(&store, T0);
    int64_t total = m.program_total_ms;
    int64_t interval = m.program_interval_ms;
    TEST_ASSERT_TRUE(total > 0);

    ktimer_power_on(&m, T0 + H(5)); /* coupure : tout est perdu en RAM */
    TEST_ASSERT_FALSE(m.program_valid);
    controller_load_program(&m, &store);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    press(EV_LAST_PROGRAM, 0, T0 + H(5) + S(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(total, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(interval, m.interval_ms);
}

/* ERR-09 : flash vide, P ramène à 00:00 / 00:00. */
static void test_ERR_09_empty_flash_gives_no_program(void)
{
    fake_flash_t flash = {0};
    program_store_t store = {&flash, fake_load, fake_save};
    ktimer_power_on(&m, T0);
    controller_load_program(&m, &store);
    press(EV_LAST_PROGRAM, 0, T0 + S(1));
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
}

/*
 * INK-68, ETA-08, GEN-05 : veille profonde en VEILLE seulement, veille légère
 * ailleurs (toutes les commandes réveillent), éveillé si le réveil est proche.
 */
static void test_INK_68_GEN_05_wait_mode_by_state(void)
{
    int64_t now = 1000000;
    for (int s = 0; s < STATE_COUNT; s++) {
        ktimer_state_t st = (ktimer_state_t)s;
        controller_wait_t far = controller_wait(st, now, now + CST_MIN_SLEEP_MS);
        TEST_ASSERT_EQUAL(st == STATE_SLEEP ? WAIT_DEEP_SLEEP : WAIT_LIGHT_SLEEP,
                          far);
        TEST_ASSERT_EQUAL(WAIT_AWAKE,
                          controller_wait(st, now, now + CST_MIN_SLEEP_MS - 1));
        /* Réveil déjà passé (essai J2) : redessiner tout de suite. */
        TEST_ASSERT_EQUAL(WAIT_AWAKE, controller_wait(st, now, now - 50));
    }
    TEST_ASSERT_EQUAL(WAIT_LIGHT_SLEEP,
                      controller_wait(STATE_COUNTDOWN, now, KTIMER_NEVER));
}

/*
 * INK-77, GEN-05 : pompes de charge de l'écran. Sans action de
 * l'utilisateur (allumage, décompte au calme), elles s'éteignent dès la
 * mise à jour faite.
 */
static void test_INK_77_GEN_05_display_rests_at_once_without_input(void)
{
    int64_t wakeup = T0 + S(1);
    TEST_ASSERT_TRUE(controller_display_rest(&c, true, T0, &wakeup));
    TEST_ASSERT_EQUAL_INT64(T0 + S(1), wakeup);
}

/*
 * Pendant les manipulations, elles restent allumées (le rallumage retarde
 * chaque mise à jour de 130 à 180 ms, essai C2) ; le prochain réveil est
 * avancé à l'instant de les éteindre, CST_DISPLAY_REST_DELAY_MS après la
 * dernière action.
 */
static void test_INK_77_GEN_05_display_stays_on_while_handling(void)
{
    press(EV_TOTAL_PLUS, 0, T0);
    int64_t wakeup = KTIMER_NEVER;
    TEST_ASSERT_FALSE(controller_display_rest(&c, true, T0 + S(1), &wakeup));
    TEST_ASSERT_EQUAL_INT64(T0 + CST_DISPLAY_REST_DELAY_MS, wakeup);
    /* Un réveil plus proche n'est pas repoussé. */
    wakeup = T0 + S(2);
    TEST_ASSERT_FALSE(controller_display_rest(&c, true, T0 + S(1), &wakeup));
    TEST_ASSERT_EQUAL_INT64(T0 + S(2), wakeup);
    /* Chaque action repousse le repos ; le relâchement compte aussi. */
    press(EV_RELEASED, 0, T0 + S(5));
    wakeup = KTIMER_NEVER;
    TEST_ASSERT_FALSE(controller_display_rest(
        &c, true, T0 + CST_DISPLAY_REST_DELAY_MS, &wakeup));
    TEST_ASSERT_EQUAL_INT64(T0 + S(5) + CST_DISPLAY_REST_DELAY_MS, wakeup);
    TEST_ASSERT_TRUE(controller_display_rest(
        &c, true, T0 + S(5) + CST_DISPLAY_REST_DELAY_MS, &wakeup));
}

/* Pompes déjà éteintes : rien à faire, pas de réveil pour elles. */
static void test_INK_77_GEN_05_display_off_needs_nothing(void)
{
    press(EV_TOTAL_PLUS, 0, T0);
    int64_t wakeup = KTIMER_NEVER;
    TEST_ASSERT_FALSE(controller_display_rest(&c, false, T0 + S(1), &wakeup));
    TEST_ASSERT_EQUAL_INT64(KTIMER_NEVER, wakeup);
    TEST_ASSERT_FALSE(controller_display_rest(&c, false, T0 + H(1), &wakeup));
}

/* Le bouton qui réveille la carte de la Veille compte comme une action. */
static void test_INK_77_GEN_05_wake_button_counts_as_handling(void)
{
    m.state = STATE_SLEEP;
    controller_result_t r;
    TEST_ASSERT_TRUE(controller_wake(&c, &m, INPUT_MASK(BUTTON_UP), T0, &r));
    int64_t wakeup = KTIMER_NEVER;
    TEST_ASSERT_FALSE(controller_display_rest(&c, true, T0 + S(1), &wakeup));
}

/* ---- Firmware d'essai à profils (docs/PLAN.md, étape 4) ----------------- */

static bool trial_key(input_type_t type, uint8_t *profile, int64_t now)
{
    input_event_t ev = {type, 0};
    return controller_trial_profile(&c, &m, &ev, now, profile);
}

/* P, à ZÉRO, passe au profil suivant et ne va pas à la machine. */
static void test_REG_03_trial_P_at_zero_cycles_profiles(void)
{
    uint8_t profile = 0;
    adjust_set_profile(NULL);
    size_t count = adjust_trial_profile_count();
    for (size_t i = 1; i <= count + 1; i++) {
        TEST_ASSERT_TRUE(trial_key(EV_LAST_PROGRAM, &profile, T0));
        TEST_ASSERT_EQUAL_UINT8(i % count, profile);
        TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    }
    /* B (index 1) est en vigueur : jalon des pâtes. */
    TEST_ASSERT_EQUAL_INT64(M(6), adjust_total(M(5), ADJUST_UP, 1));
    adjust_set_profile(NULL);
}

/* Hors de ZÉRO, ou pour un autre bouton : la commande ne consomme rien. */
static void test_REG_03_trial_P_elsewhere_is_not_consumed(void)
{
    uint8_t profile = 2;
    press(EV_TOTAL_PLUS, 0, T0);
    TEST_ASSERT_NOT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_FALSE(trial_key(EV_LAST_PROGRAM, &profile, T0 + 1));
    TEST_ASSERT_EQUAL_UINT8(2, profile);
    ktimer_init(&m);
    TEST_ASSERT_FALSE(trial_key(EV_TOTAL_PLUS, &profile, T0));
    TEST_ASSERT_FALSE(trial_key(EV_NEXT_REMINDER, &profile, T0));
    TEST_ASSERT_EQUAL_UINT8(2, profile);
}

/* Appui long avec le profil A, par la commande : de jalon en jalon. */
static void test_INK_76_REG_03_trial_hold_goes_milestone_to_milestone(void)
{
    uint8_t profile = (uint8_t)(adjust_trial_profile_count() - 1); /* dernier, puis A après P */
    TEST_ASSERT_TRUE(trial_key(EV_LAST_PROGRAM, &profile, T0));
    TEST_ASSERT_EQUAL_UINT8(0, profile);
    press(EV_TOTAL_PLUS, 0, T0 + 1);
    TEST_ASSERT_EQUAL_INT64(S(5), m.total_ms);
    press(EV_TOTAL_PLUS, 1, T0 + 700);
    TEST_ASSERT_EQUAL_INT64(M(1), m.total_ms);
    press(EV_TOTAL_PLUS, 2, T0 + 1200);
    TEST_ASSERT_EQUAL_INT64(M(2), m.total_ms);
    press(EV_TOTAL_MINUS, 3, T0 + 1700);
    TEST_ASSERT_EQUAL_INT64(M(1), m.total_ms);
    adjust_set_profile(NULL);
}

/* F : P ajoute 30 min en réglage et pendant le démarrage ; ailleurs P garde son rôle. */
static void test_REG_02_trial_F_P_adds_30_min_in_setting(void)
{
    adjust_set_profile(adjust_trial_profile(5));
    press(EV_TOTAL_PLUS, 0, T0); /* RÉGLAGE, 0:05 */
    press(EV_LAST_PROGRAM, 0, T0 + 10);
    TEST_ASSERT_EQUAL_INT64(M(30) + S(5), m.total_ms);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    press(EV_RELEASED, 0, T0 + 20); /* DÉMARRAGE */
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    press(EV_LAST_PROGRAM, 0, T0 + 30);
    TEST_ASSERT_EQUAL_INT64(M(60) + S(5), m.total_ms);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    adjust_set_profile(NULL);
}

/* F : l'appui de la molette garde son rôle ; G : P garde le sien. */
static void test_REG_02_trial_F_other_button_keeps_its_role(void)
{
    adjust_set_profile(adjust_trial_profile(5));
    press(EV_TOTAL_PLUS, 0, T0);
    press(EV_ACKNOWLEDGE, 0, T0 + 10);
    TEST_ASSERT_EQUAL_INT64(S(5), m.total_ms);
    adjust_set_profile(adjust_trial_profile(6));
    press(EV_LAST_PROGRAM, 0, T0 + 20); /* P : dernier programme, rien en mémoire */
    TEST_ASSERT_EQUAL_INT64(S(5), m.total_ms);
    adjust_set_profile(NULL);
}

/* G : l'appui de la molette ajoute 30 min en réglage, pas à ZÉRO ni en décompte. */
static void test_REG_02_trial_G_push_adds_30_min_only_in_setting(void)
{
    adjust_set_profile(adjust_trial_profile(6));
    press(EV_ACKNOWLEDGE, 0, T0); /* ZÉRO : sans effet */
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    press(EV_TOTAL_PLUS, 0, T0 + 10);
    press(EV_TOTAL_PLUS, 1, T0 + 700); /* maintien : 0:30 (jalon) */
    press(EV_ACKNOWLEDGE, 0, T0 + 800);
    TEST_ASSERT_EQUAL_INT64(M(30) + S(30), m.total_ms);
    /* Décompte lancé : l'appui reprend son rôle (aucun bonus). */
    press(EV_RELEASED, 0, T0 + 900);
    ktimer_advance(&m, T0 + 900 + CST_START_DELAY_MS);
    int64_t before = m.total_ms;
    press(EV_ACKNOWLEDGE, 0, T0 + 900 + CST_START_DELAY_MS + 1000);
    TEST_ASSERT_EQUAL_INT64(before, m.total_ms);
    adjust_set_profile(NULL);
}

/* H : l'appui de la molette suit le sens du dernier geste ; G ajoute toujours. */
static void test_REG_02_trial_H_push_follows_last_direction(void)
{
    adjust_set_profile(adjust_trial_profile(7));
    press(EV_TOTAL_PLUS, 0, T0); /* 0:05 */
    press(EV_TOTAL_PLUS, 1, T0 + 700); /* 0:30 */
    press(EV_ACKNOWLEDGE, 0, T0 + 800); /* dernier geste : haut → +30 min */
    TEST_ASSERT_EQUAL_INT64(M(30) + S(30), m.total_ms);
    press(EV_TOTAL_MINUS, 0, T0 + 900); /* un pas du palier */
    int64_t after_down = m.total_ms;
    press(EV_ACKNOWLEDGE, 0, T0 + 1000); /* dernier geste : bas → −30 min */
    TEST_ASSERT_EQUAL_INT64(after_down - M(30), m.total_ms);
    adjust_set_profile(adjust_trial_profile(6));
    controller_init(&c);
    press(EV_TOTAL_MINUS, 0, T0 + 1100);
    int64_t g_before = m.total_ms;
    press(EV_ACKNOWLEDGE, 0, T0 + 1200); /* G : toujours +30 min */
    TEST_ASSERT_EQUAL_INT64(g_before + M(30), m.total_ms);
    adjust_set_profile(NULL);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_60_actions_reach_the_machine);
    RUN_TEST(test_INK_63_R_from_zero_through_the_controller);
    RUN_TEST(test_ACQ_04_acknowledge_reaches_the_machine);
    RUN_TEST(test_ECH_02_signals_are_returned);
    RUN_TEST(test_INK_15_INK_73_E18_held_reveal_does_not_adjust);
    RUN_TEST(test_INK_73_second_gesture_after_reveal_adjusts);
    RUN_TEST(test_INK_62_quick_tap_draws_value_without_gauge);
    RUN_TEST(test_INK_62_gauge_not_masked_without_adjustment);
    RUN_TEST(test_INK_62_gauge_empty_after_a_drawn_press);
    RUN_TEST(test_ECH_02_end_ring_wins);
    RUN_TEST(test_CMD_08_ERR_07_battery_level_thresholds);
    RUN_TEST(test_CMD_08_INK_53_battery_level_hysteresis);
    RUN_TEST(test_GEN_05_next_wakeup_is_earliest);
    RUN_TEST(test_INK_74_deferred_reminder_ring_keeps_every_second);
    RUN_TEST(test_INK_74_defer_ring_unit);
    RUN_TEST(test_INK_74_coalesce_keeps_isolated_change);
    RUN_TEST(test_GEN_05_INK_13_J2_wakeup_counted_from_shown_image);
    RUN_TEST(test_INK_68_wake_button_returns_to_zero_after_rtc_copy);
    RUN_TEST(test_INK_68_other_buttons_do_not_wake);
    RUN_TEST(test_DEM_07_program_written_at_first_start_only);
    RUN_TEST(test_ERR_09_program_survives_power_loss);
    RUN_TEST(test_ERR_09_empty_flash_gives_no_program);
    RUN_TEST(test_INK_68_GEN_05_wait_mode_by_state);
    RUN_TEST(test_INK_77_GEN_05_display_rests_at_once_without_input);
    RUN_TEST(test_INK_77_GEN_05_display_stays_on_while_handling);
    RUN_TEST(test_INK_77_GEN_05_display_off_needs_nothing);
    RUN_TEST(test_INK_77_GEN_05_wake_button_counts_as_handling);
    RUN_TEST(test_REG_03_trial_P_at_zero_cycles_profiles);
    RUN_TEST(test_REG_02_trial_F_P_adds_30_min_in_setting);
    RUN_TEST(test_REG_02_trial_F_other_button_keeps_its_role);
    RUN_TEST(test_REG_02_trial_G_push_adds_30_min_only_in_setting);
    RUN_TEST(test_REG_02_trial_H_push_follows_last_direction);
    RUN_TEST(test_REG_03_trial_P_elsewhere_is_not_consumed);
    RUN_TEST(test_INK_76_REG_03_trial_hold_goes_milestone_to_milestone);
    return UNITY_END();
}
