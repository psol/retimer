/*
 * Tests de la cause du démarrage : ETA-30, ERR-08, ERR-09, INK-68, INK-69,
 * ETA-29 (composant boot_cause).
 */
#include <string.h>

#include "boot_cause.h"
#include "controller.h"
#include "constants.h"
#include "input.h"
#include "kitchen_timer.h"
#include "unity.h"

#define T0 ((int64_t)1000000)
#define H(x) ((int64_t)(x) * HOUR_MS)

void setUp(void) {}
void tearDown(void) {}

static boot_info_t woke(ktimer_state_t state, uint32_t button, bool timer)
{
    boot_info_t b = {
        .woke_from_deep_sleep = true,
        .state_valid = true,
        .saved_state = state,
        .wake_button = button,
        .wake_timer = timer,
    };
    return b;
}

/* ERR-08, ERR-09 : Reset, coupure, USB, flashage : pas de veille profonde. */
static void test_ERR_09_power_on_is_zero(void)
{
    boot_info_t b = woke(STATE_SLEEP, 0, false);
    b.woke_from_deep_sleep = false;
    TEST_ASSERT_EQUAL(BOOT_POWER_ON, boot_decide(&b));
}

/* ERR-08 : signature de la mémoire RTC absente : on ne la reprend pas. */
static void test_ERR_08_invalid_rtc_memory_is_power_on(void)
{
    boot_info_t b = woke(STATE_OFF, INPUT_MASK(BUTTON_REMINDER), false);
    b.state_valid = false;
    TEST_ASSERT_EQUAL(BOOT_POWER_ON, boot_decide(&b));
}

/* INK-68, ETA-30 : un bouton réveille la VEILLE ou l'ARRÊT. */
static void test_ETA_30_INK_68_button_wakes_sleep_and_off(void)
{
    ktimer_state_t states[] = {STATE_SLEEP, STATE_OFF};
    for (size_t i = 0; i < 2; i++) {
        boot_info_t b = woke(states[i], INPUT_MASK(BUTTON_REMINDER), false);
        TEST_ASSERT_EQUAL(BOOT_BUTTON, boot_decide(&b));
    }
    boot_info_t up = woke(STATE_SLEEP, INPUT_MASK(BUTTON_UP), false);
    TEST_ASSERT_EQUAL(BOOT_BUTTON, boot_decide(&up));
}

/* ETA-29, CST-12 : la minuterie de l'ESP32 réveille la VEILLE. */
static void test_ETA_29_timer_wakes_sleep(void)
{
    boot_info_t b = woke(STATE_SLEEP, 0, true);
    TEST_ASSERT_EQUAL(BOOT_TIMER, boot_decide(&b));
}

/* ETA-29 : un état qui n'est pas celui d'une veille profonde n'est pas repris. */
static void test_ETA_29_other_saved_states_are_power_on(void)
{
    for (int s = 0; s < STATE_COUNT; s++) {
        if (s == STATE_SLEEP || s == STATE_OFF) {
            continue;
        }
        boot_info_t b = woke((ktimer_state_t)s, INPUT_MASK(BUTTON_REMINDER),
                             true);
        TEST_ASSERT_EQUAL(BOOT_POWER_ON, boot_decide(&b));
    }
}

/* Cause inconnue (ni bouton ni minuterie) : ZÉRO. */
static void test_ERR_09_unknown_wake_cause_is_power_on(void)
{
    boot_info_t b = woke(STATE_SLEEP, 0, false);
    TEST_ASSERT_EQUAL(BOOT_POWER_ON, boot_decide(&b));
}

/*
 * ETA-23, ETA-29, ETA-30 : de bout en bout. VEILLE, la minuterie réveille la
 * carte après CST-12 : la machine reprend son état copié en mémoire RTC, passe
 * à l'ARRÊT ; plus tard, le bouton marche rallume en ZÉRO sans rien régler.
 */
static void test_ETA_23_ETA_29_ETA_30_sleep_off_on_cycle(void)
{
    ktimer_t m;
    ktimer_power_on(&m, T0);
    ktimer_advance(&m, T0 + CST_INACTIVITY_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);

    /* Veille profonde : seule la copie RTC survit. */
    ktimer_t rtc = m;
    memset(&m, 0xA5, sizeof m);
    boot_info_t b = woke(rtc.state, 0, true);
    TEST_ASSERT_EQUAL(BOOT_TIMER, boot_decide(&b));
    m = rtc;
    int64_t at = T0 + CST_OFF_DELAY_MS;
    ktimer_advance(&m, at);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);

    /* Sur USB, la carte dort et garde la mémoire RTC : le bouton la rallume. */
    rtc = m;
    memset(&m, 0xA5, sizeof m);
    b = woke(rtc.state, INPUT_MASK(BUTTON_REMINDER), false);
    TEST_ASSERT_EQUAL(BOOT_BUTTON, boot_decide(&b));
    m = rtc;
    controller_t c;
    controller_init(&c);
    controller_result_t r;
    TEST_ASSERT_TRUE(controller_wake(&c, &m, b.wake_button, at + H(1), &r));
    TEST_ASSERT_EQUAL(STATE_OFF, r.before);
    TEST_ASSERT_EQUAL(STATE_ZERO, r.after);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
}

/* ETA-30 : de l'ARRÊT, seul le bouton marche rallume (ni molette haut, ni autre). */
static void test_ETA_30_only_power_button_turns_on(void)
{
    ktimer_t m;
    ktimer_power_on(&m, T0);
    ktimer_advance(&m, T0 + H(2));
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
    controller_t c;
    controller_init(&c);
    controller_result_t r;
    ktimer_t before = m;
    controller_wake(&c, &m, INPUT_MASK(BUTTON_UP), T0 + H(3), &r);
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
    TEST_ASSERT_FALSE(controller_wake(&c, &m, INPUT_MASK(BUTTON_PROGRAM),
                                      T0 + H(3), &r));
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
}

/* Démarrage à froid après coupure de la carte, sans veille profonde. */
static boot_info_t cold(bool alarm_flag, bool motive, bool button_held)
{
    boot_info_t b = {0};
    b.alarm_flag = alarm_flag;
    b.off_for_refresh = motive;
    b.power_button_held = button_held;
    return b;
}

/*
 * INK-22 : l'alarme de la BM8563 rallume la carte éteinte (démarrage à
 * froid) : AF levé et motif d'extinction présent, bouton marche relâché.
 */
static void test_INK_22_alarm_wakes_off_board(void)
{
    boot_info_t b = cold(true, true, false);
    TEST_ASSERT_EQUAL(BOOT_RTC_REFRESH, boot_decide(&b));
}

/* INK-22 : le bouton marche tenu a la priorité : démarrage normal (ZÉRO). */
static void test_INK_22_power_button_has_priority_over_alarm(void)
{
    boot_info_t b = cold(true, true, true);
    TEST_ASSERT_EQUAL(BOOT_POWER_ON, boot_decide(&b));
}

/* INK-22 : sans AF ou sans motif, ce n'est pas un réveil de l'alarme. */
static void test_INK_22_needs_flag_and_motive(void)
{
    boot_info_t no_flag = cold(false, true, false);
    boot_info_t no_motive = cold(true, false, false);
    TEST_ASSERT_EQUAL(BOOT_POWER_ON, boot_decide(&no_flag));
    TEST_ASSERT_EQUAL(BOOT_POWER_ON, boot_decide(&no_motive));
}

/*
 * INK-22 : sur USB, la carte dort avec sa mémoire RTC : AF levé et motif
 * présents, mais l'appui sur le bouton marche est un réveil de veille
 * profonde, jamais un rafraîchissement silencieux.
 */
static void test_INK_22_deep_sleep_wake_is_never_refresh(void)
{
    boot_info_t b = woke(STATE_OFF, INPUT_MASK(BUTTON_REMINDER), false);
    b.alarm_flag = true;
    b.off_for_refresh = true;
    TEST_ASSERT_EQUAL(BOOT_BUTTON, boot_decide(&b));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ERR_09_power_on_is_zero);
    RUN_TEST(test_ERR_08_invalid_rtc_memory_is_power_on);
    RUN_TEST(test_ETA_30_INK_68_button_wakes_sleep_and_off);
    RUN_TEST(test_ETA_29_timer_wakes_sleep);
    RUN_TEST(test_ETA_29_other_saved_states_are_power_on);
    RUN_TEST(test_ERR_09_unknown_wake_cause_is_power_on);
    RUN_TEST(test_ETA_23_ETA_29_ETA_30_sleep_off_on_cycle);
    RUN_TEST(test_ETA_30_only_power_button_turns_on);
    RUN_TEST(test_INK_22_alarm_wakes_off_board);
    RUN_TEST(test_INK_22_power_button_has_priority_over_alarm);
    RUN_TEST(test_INK_22_needs_flag_and_motive);
    RUN_TEST(test_INK_22_deep_sleep_wake_is_never_refresh);
    return UNITY_END();
}
