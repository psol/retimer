/*
 * Tests du composant controller : ce que `main` faisait seul, et qui se teste
 * sans la carte (bogues des soirées 1 et 2, docs/verifications-carte.md).
 */
#include <string.h>

#include "constants.h"
#include "adjust.h"
#include "controller.h"
#include "unity.h"

#define S(x) ((int64_t)(x) * SECOND_MS)
#define M(x) ((int64_t)(x) * MINUTE_MS)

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

/* Règle la globale, laisse démarrer le décompte, rend l'instant du départ. */
static int64_t start_countdown(int64_t total)
{
    press(EV_TOTAL_PLUS, 0, T0);
    ktimer_set_total(&m, T0, total);
    int64_t start = T0 + CST_START_DELAY_MS;
    ktimer_advance(&m, start);
    TEST_ASSERT_EQUAL(STATE_RUNNING, m.state);
    return start;
}

/* ---- Réglage ------------------------------------------------------------ */

/* REG-01 : la molette part de la valeur affichée (le temps restant). */
static void test_REG_01_adjust_from_displayed_value(void)
{
    int64_t start = start_countdown(M(10));
    int64_t t = start + S(10); /* précis au départ (INK-10) */
    controller_result_t r = press(EV_TOTAL_PLUS, 0, t);
    TEST_ASSERT_EQUAL(CONTROLLER_ADJUSTED, r.action);
    TEST_ASSERT_EQUAL_INT64(M(9) + S(50), r.before_ms);
    TEST_ASSERT_EQUAL_INT64(adjust_total(M(9) + S(50), ADJUST_UP, 0),
                            r.after_ms);
    look(t);
    TEST_ASSERT_EQUAL_INT64(r.after_ms, view.total_ms);
}

/* ETA-07 : en Terminé, la molette repart de zéro, pas de la valeur finie. */
static void test_ETA_07_adjust_after_end_starts_from_zero(void)
{
    int64_t start = start_countdown(S(30));
    int64_t t = start + S(31);
    ktimer_advance(&m, t);
    TEST_ASSERT_EQUAL(STATE_FINISHED, m.state);
    controller_result_t r = press(EV_TOTAL_PLUS, 0, t);
    TEST_ASSERT_EQUAL_INT64(0, r.before_ms);
    TEST_ASSERT_EQUAL_INT64(CST_TOTAL_MIN_MS, r.after_ms);
}

/* PLG-02 : le bouton du rappel passe à l'intervalle suivant de la liste. */
static void test_PLG_02_next_reminder(void)
{
    press(EV_TOTAL_PLUS, 0, T0);
    ktimer_set_total(&m, T0, M(10));
    controller_result_t r = press(EV_NEXT_REMINDER, 0, T0 + 1);
    TEST_ASSERT_EQUAL(CONTROLLER_ADJUSTED, r.action);
    TEST_ASSERT_EQUAL_INT64(0, r.before_ms);
    TEST_ASSERT_EQUAL_INT64(adjust_next_reminder(0, M(10)), r.after_ms);
    TEST_ASSERT_EQUAL_INT64(r.after_ms, m.interval_ms);
}

/* PLG-02, soirée 2 : avec 2:00, le rappel ne dépasse pas la globale. */
static void test_PLG_02_reminder_capped_by_displayed_total(void)
{
    press(EV_TOTAL_PLUS, 0, T0);
    ktimer_set_total(&m, T0, M(2));
    for (int i = 0; i < 20; i++) {
        controller_result_t r = press(EV_NEXT_REMINDER, 0, T0 + 1 + i);
        TEST_ASSERT_TRUE(r.after_ms < M(2));
    }
}

/* CMD-03 : l'appui sur la molette acquitte ; en Terminé, retour en Veille. */
static void test_ETA_19_acknowledge_end(void)
{
    int64_t start = start_countdown(S(30));
    int64_t t = start + S(31);
    ktimer_advance(&m, t);
    controller_result_t r = press(EV_ACKNOWLEDGE, 0, t + 1);
    TEST_ASSERT_EQUAL(CONTROLLER_ACKNOWLEDGED, r.action);
    TEST_ASSERT_EQUAL(STATE_IDLE, m.state);
}

/*
 * Étape 2 : P et le relâchement sont transmis ; la machine qui les utilise
 * vient à l'étape 3 (INK-60) et au dernier programme (étape 6). En attendant,
 * ils n'ont aucun effet (et le maintien du bouton marche non plus, INK-71).
 */
static void test_INK_61_release_and_program_have_no_effect_yet(void)
{
    int64_t start = start_countdown(M(10));
    ktimer_t before = m;
    TEST_ASSERT_EQUAL(CONTROLLER_NONE, press(EV_RELEASED, 0, start + 1).action);
    TEST_ASSERT_EQUAL(CONTROLLER_NONE,
                      press(EV_LAST_PROGRAM, 0, start + 2).action);
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
}

/* ---- Précision temporaire et première pression (docs/EINK.md, 2 et 3) ---- */

/* Décompte avec globale et rappel, rend l'instant du départ. */
static int64_t start_with_reminder(int64_t total, int64_t reminder)
{
    ktimer_set_total(&m, T0, total);
    ktimer_set_reminder(&m, T0, reminder);
    int64_t start = T0 + CST_START_DELAY_MS;
    ktimer_advance(&m, start);
    TEST_ASSERT_EQUAL(STATE_RUNNING, m.state);
    return start;
}

/*
 * INK-14, INK-12 : sur une globale en niveau partiel, le premier cran de
 * molette montre les secondes sans régler ; les deux minuteries passent en
 * précis pour la rémanence du réglage. Le cran suivant règle.
 */
static void test_INK_14_INK_12_first_wheel_press_reveals(void)
{
    int64_t start = start_countdown(M(45));
    int64_t t = start + M(1);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    int64_t end = m.end_ms;
    controller_result_t r = press(EV_TOTAL_MINUS, 0, t);
    TEST_ASSERT_EQUAL(CONTROLLER_REVEALED, r.action);
    TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    look(t + CST_FULL_DISPLAY_AFTER_ADJUST_MS - 1);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    /* Le cran suivant règle. */
    r = press(EV_TOTAL_MINUS, 0, t + S(1));
    TEST_ASSERT_EQUAL(CONTROLLER_ADJUSTED, r.action);
    TEST_ASSERT_TRUE(m.end_ms < end);
}

/* INK-15, essai E18 : molette tenue après la révélation, rien ne change. */
static void test_INK_15_E18_held_reveal_press_does_not_adjust(void)
{
    int64_t start = start_countdown(M(45));
    int64_t t = start + M(1);
    int64_t end = m.end_ms;
    TEST_ASSERT_EQUAL(CONTROLLER_REVEALED, press(EV_TOTAL_PLUS, 0, t).action);
    for (uint32_t i = 1; i <= 20; i++) {
        controller_result_t r = press(EV_TOTAL_PLUS, i, t + i * 100);
        TEST_ASSERT_EQUAL(CONTROLLER_NONE, r.action);
        TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
    }
    /* Un nouvel appui règle de nouveau. */
    TEST_ASSERT_EQUAL(CONTROLLER_ADJUSTED,
                      press(EV_TOTAL_PLUS, 0, t + S(3)).action);
    TEST_ASSERT_TRUE(m.end_ms > end);
}

/*
 * INK-15, exemple d'EINK.md : globale « 35:-- », rappel « 05:2- ». Un cran
 * de molette montre « 35:12 » et « 05:23 » sans régler ; un cran de bouton
 * dans la foulée règle le rappel.
 */
static void test_INK_15_during_reveal_everything_adjusts(void)
{
    int64_t start = start_with_reminder(M(36), M(6));
    int64_t t = start + S(37); /* globale 35:23, rappel 5:23 */
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.reminder_level);
    int64_t interval = m.interval_ms;
    int64_t end = m.end_ms;
    TEST_ASSERT_EQUAL(CONTROLLER_REVEALED,
                      press(EV_TOTAL_PLUS, 0, t).action);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
    TEST_ASSERT_EQUAL_INT64(interval, m.interval_ms);
    controller_result_t r = press(EV_NEXT_REMINDER, 0, t + S(1));
    TEST_ASSERT_EQUAL(CONTROLLER_ADJUSTED, r.action);
    TEST_ASSERT_TRUE(m.interval_ms != interval);
    TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
}

/*
 * INK-14 : c'est le niveau de la minuterie réglée qui décide. Même écran
 * (« 35:-- », « 05:2- ») : un cran de bouton révèle, puisque le rappel est
 * partiel, et ne change pas le rappel.
 */
static void test_INK_14_reminder_button_reveals_partial_reminder(void)
{
    int64_t start = start_with_reminder(M(36), M(6));
    int64_t t = start + S(37);
    int64_t interval = m.interval_ms;
    TEST_ASSERT_EQUAL(CONTROLLER_REVEALED,
                      press(EV_NEXT_REMINDER, 0, t).action);
    TEST_ASSERT_EQUAL_INT64(interval, m.interval_ms);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
}

/*
 * INK-14 : globale partielle, rappel précis (« 00:12 ») : le bouton règle
 * tout de suite le rappel, la molette révèle.
 */
static void test_INK_14_precise_reminder_adjusts_at_once(void)
{
    int64_t start = start_with_reminder(M(36), S(30));
    int64_t t = start + S(18); /* globale 35:42, rappel 0:12 */
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    TEST_ASSERT_EQUAL(CONTROLLER_ADJUSTED,
                      press(EV_NEXT_REMINDER, 0, t).action);
}

/*
 * INK-14, INK-04 : globale précise (« 01:30 ») : le rappel l'est aussi, même
 * à 1:20 de son échéance. La molette et le bouton règlent tout de suite.
 */
static void test_INK_14_INK_04_precise_total_adjusts_at_once(void)
{
    int64_t start = start_with_reminder(M(2), M(1) + S(50));
    int64_t t = start + S(30); /* globale 1:30, rappel 1:20 */
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    TEST_ASSERT_EQUAL(CONTROLLER_ADJUSTED,
                      press(EV_NEXT_REMINDER, 0, t).action);
    controller_init(&c);
    ktimer_init(&m);
    start = start_with_reminder(M(2), M(1) + S(50));
    TEST_ASSERT_EQUAL(CONTROLLER_ADJUSTED,
                      press(EV_TOTAL_PLUS, 0, start + S(30)).action);
}

/*
 * INK-15 : le premier cran de bouton sur un rappel à l'arrêt règle tout de
 * suite, même si la globale est en niveau partiel.
 */
static void test_INK_15_reminder_off_adjusts_at_once(void)
{
    int64_t start = start_countdown(M(45));
    int64_t t = start + M(1);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    controller_result_t r = press(EV_NEXT_REMINDER, 0, t);
    TEST_ASSERT_EQUAL(CONTROLLER_ADJUSTED, r.action);
    TEST_ASSERT_TRUE(m.interval_ms > 0);
}

/*
 * INK-12 : chaque nouvel appui relance les 5 s de rémanence, et les deux
 * minuteries restent en précis jusqu'au dernier appui + 5 s.
 */
static void test_INK_12_each_press_restarts_precision(void)
{
    int64_t start = start_with_reminder(M(36), M(6));
    int64_t t = start + S(37);
    press(EV_TOTAL_PLUS, 0, t);                /* révélation */
    press(EV_TOTAL_PLUS, 0, t + S(4));         /* réglage */
    press(EV_NEXT_REMINDER, 0, t + S(8));      /* réglage */
    int64_t last = t + S(8);
    look(last + CST_FULL_DISPLAY_AFTER_ADJUST_MS - 1);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    look(last + CST_FULL_DISPLAY_AFTER_ADJUST_MS);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_TRUE(view.reminder_level != LEVEL_PRECISE);
}

/* L'acquittement agit toujours, même sur un affichage partiel (GEN-03). */
static void test_GEN_03_acknowledge_not_swallowed(void)
{
    int64_t start = start_countdown(M(45));
    int64_t t = start + M(1);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(CONTROLLER_ACKNOWLEDGED,
                      press(EV_ACKNOWLEDGE, 0, t).action);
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
 * CMD-08, CST-11 : niveau selon la tension, depuis un niveau inconnu (premier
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

/* GEN-05 : le réveil le plus proche, de la minuterie ou de la saisie. */
static void test_GEN_05_next_wakeup_is_earliest(void)
{
    int64_t start = start_countdown(M(10));
    int64_t t = start + 10;
    controller_shown(&c, t);
    int64_t timer_wakeup = ktimer_next_wakeup(&m, t);
    TEST_ASSERT_EQUAL_INT64(timer_wakeup,
                            controller_next_wakeup(&c, &m, INT64_MAX));
    TEST_ASSERT_EQUAL_INT64(t + 5, controller_next_wakeup(&c, &m, t + 5));
}

/*
 * GEN-05, INK-13, essai J2 du 29 novembre 2026 : la fin de la rémanence du
 * réglage tombe pendant la mise à jour de l'écran (environ 330 ms). Le
 * prochain réveil est compté depuis l'image affichée : il est déjà passé,
 * et l'écran repasse tout de suite au niveau minute. Compté depuis l'heure
 * présente, il tombait au changement de minute suivant, et l'écran restait
 * figé sur les secondes (« 35:45 ») pendant près d'une minute.
 */
static void test_GEN_05_INK_13_J2_wakeup_counted_from_shown_image(void)
{
    int64_t start = start_countdown(M(36));
    int64_t t = start + S(20) + 400;
    TEST_ASSERT_EQUAL(CONTROLLER_REVEALED, press(EV_TOTAL_PLUS, 0, t).action);
    int64_t end_of_precision = t + CST_FULL_DISPLAY_AFTER_ADJUST_MS;
    /* Dernière image en précis, juste avant la fin de la rémanence. */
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

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_REG_01_adjust_from_displayed_value);
    RUN_TEST(test_ETA_07_adjust_after_end_starts_from_zero);
    RUN_TEST(test_PLG_02_next_reminder);
    RUN_TEST(test_PLG_02_reminder_capped_by_displayed_total);
    RUN_TEST(test_ETA_19_acknowledge_end);
    RUN_TEST(test_INK_61_release_and_program_have_no_effect_yet);
    RUN_TEST(test_INK_14_INK_12_first_wheel_press_reveals);
    RUN_TEST(test_INK_15_E18_held_reveal_press_does_not_adjust);
    RUN_TEST(test_INK_15_during_reveal_everything_adjusts);
    RUN_TEST(test_INK_14_reminder_button_reveals_partial_reminder);
    RUN_TEST(test_INK_14_precise_reminder_adjusts_at_once);
    RUN_TEST(test_INK_14_INK_04_precise_total_adjusts_at_once);
    RUN_TEST(test_INK_15_reminder_off_adjusts_at_once);
    RUN_TEST(test_INK_12_each_press_restarts_precision);
    RUN_TEST(test_GEN_03_acknowledge_not_swallowed);
    RUN_TEST(test_ECH_02_end_ring_wins);
    RUN_TEST(test_CMD_08_ERR_07_battery_level_thresholds);
    RUN_TEST(test_CMD_08_INK_53_battery_level_hysteresis);
    RUN_TEST(test_GEN_05_next_wakeup_is_earliest);
    RUN_TEST(test_GEN_05_INK_13_J2_wakeup_counted_from_shown_image);
    return UNITY_END();
}
