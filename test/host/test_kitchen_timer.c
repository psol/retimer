/*
 * Tests du composant minuterie : la machine à états de docs/EINK.md, section
 * 14 (INK-60 à INK-73) et les besoins de SPEC.md qu'elle réalise (ETA, DEM,
 * ECH, MOD, ACQ, ERR), avec les niveaux d'affichage (INK-01 à INK-16, INK-30,
 * INK-40, INK-42).
 * Le temps est simulé : chaque test fixe lui-même « maintenant ». Les tests
 * des transitions passent par les gestes (ktimer_event) ; les mises en place
 * d'autres tests posent l'état directement (fixtures.h).
 */
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "adjust.h"
#include "constants.h"
#include "fixtures.h"
#include "kitchen_timer.h"
#include "unity.h"

#define S(x) ((int64_t)(x) * SECOND_MS)
#define M(x) ((int64_t)(x) * MINUTE_MS)
#define H(x) ((int64_t)(x) * HOUR_MS)

/* Instant arbitraire de départ, pour ne pas tester qu'à partir de 0. */
#define T0 ((int64_t)1000000)

static ktimer_t m;
static ktimer_view_t view;

void setUp(void) { ktimer_init(&m); }
void tearDown(void) {}

static int64_t make_state(ktimer_state_t s); /* plus bas : la table */

static void look(int64_t t) { ktimer_view(&m, t, &view); }

static uint32_t press_kind(ktimer_event_t e, int64_t t, bool long_press)
{
    return ktimer_event(&m, t, e, long_press);
}
static uint32_t press(ktimer_event_t e, int64_t t)
{
    return press_kind(e, t, false);
}
static void release(int64_t t) { press(KEV_RELEASED, t); }

/* Un appui bref : action à `t`, relâché à `t`. */
static void tap(ktimer_event_t e, int64_t t)
{
    press(e, t);
    release(t);
}

/* Décompte parti (DÉCOMPTE PRÉCIS) ; rend l'instant du départ. */
static int64_t start_countdown(int64_t total, int64_t reminder)
{
    int64_t start = fixture_countdown(&m, T0, total, reminder);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    return start;
}

/* ---- Mise sous tension, ZÉRO ---------------------------------------------- */

static void test_ETA_01_power_on_is_zero(void)
{
    ktimer_init(&m);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(KTIMER_NEVER, ktimer_next_wakeup(&m, T0));
    look(T0);
    TEST_ASSERT_EQUAL_INT64(0, view.total_ms);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    TEST_ASSERT_FALSE(view.gauge_shown); /* INK-38 */
}

/* ETA-12 : ZÉRO sans action pendant CST-02 → Veille. */
static void test_ETA_12_zero_sleeps_after_inactivity(void)
{
    ktimer_power_on(&m, T0);
    TEST_ASSERT_EQUAL_INT64(T0 + CST_INACTIVITY_DELAY_MS,
                            ktimer_next_wakeup(&m, T0));
    ktimer_advance(&m, T0 + CST_INACTIVITY_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    ktimer_advance(&m, T0 + CST_INACTIVITY_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
}

/* ---- Réglage, délai de démarrage, jauge --------------------------------- */

/* ETA-10, INK-61 : G+ règle à l'appui ; le relâchement lance le délai. */
static void test_ETA_10_ETA_11_INK_61_G_plus_sets_then_release_arms_delay(void)
{
    press(KEV_TOTAL_UP, T0);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    look(T0);
    TEST_ASSERT_EQUAL_INT64(adjust_total(0, ADJUST_UP, 0), view.total_ms);
    release(T0 + 200);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    TEST_ASSERT_EQUAL_INT64(T0 + 200 + CST_START_DELAY_MS, m.limit_ms);
}

/*
 * INK-62, INK-61 : la jauge est masquée tant que le bouton est tenu, vide au
 * relâchement, puis un cran par seconde. Défaut constaté à l'usage : elle
 * tournait pendant qu'on tenait le bouton.
 */
static void test_INK_62_gauge_hidden_while_held_then_empty_at_release(void)
{
    press(KEV_TOTAL_UP, T0);
    for (int64_t t = T0; t <= T0 + S(10); t += 500) {
        look(t);
        TEST_ASSERT_EQUAL(STATE_SETTING, view.state);
        TEST_ASSERT_FALSE(view.gauge_shown);
        TEST_ASSERT_EQUAL_INT64(KTIMER_NEVER, ktimer_next_wakeup(&m, t));
    }
    release(T0 + S(10));
    look(T0 + S(10));
    TEST_ASSERT_TRUE(view.gauge_shown);
    TEST_ASSERT_EQUAL_INT(0, view.gauge_filled);
    look(T0 + S(11));
    TEST_ASSERT_EQUAL_INT(1, view.gauge_filled);
}

/* DEM-05 : le délai de démarrage compte depuis la fin de l'action. */
static void test_DEM_05_delay_counts_from_release(void)
{
    press(KEV_TOTAL_UP, T0);
    ktimer_advance(&m, T0 + S(30));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    release(T0 + S(30));
    ktimer_advance(&m, T0 + S(30) + CST_START_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    ktimer_advance(&m, T0 + S(30) + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
}

/* DEM-01, DEM-04, ETA-14 : le décompte part de la fin du délai. */
static void test_DEM_01_DEM_04_ETA_14_start_after_delay(void)
{
    tap(KEV_TOTAL_UP, T0);
    int64_t total = m.total_ms;
    ktimer_advance(&m, T0 + CST_START_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    ktimer_advance(&m, T0 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_EQUAL_INT64(T0 + CST_START_DELAY_MS + total, m.end_ms);
}

/* DEM-03, ETA-13, INK-62 : toute action pendant le délai le recommence. */
static void test_DEM_03_action_restarts_delay_and_hides_gauge(void)
{
    fixture_starting(&m, T0, M(1), 0);
    press(KEV_TOTAL_UP, T0 + S(2));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    look(T0 + S(2));
    TEST_ASSERT_FALSE(view.gauge_shown);
    release(T0 + S(2) + 300);
    look(T0 + S(2) + 300);
    TEST_ASSERT_EQUAL_INT(0, view.gauge_filled);
    ktimer_advance(&m, T0 + S(2) + 300 + CST_START_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    ktimer_advance(&m, T0 + S(2) + 300 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
}

/* ---- M pendant la jauge (REG-09) ---------------------------------------- */

/* REG-09, DEM-03 : après un cran qui monte, M ajoute 30 min, puis le délai. */
static void test_REG_09_push_adds_30_min_after_turning_up(void)
{
    tap(KEV_TOTAL_UP, T0); /* 5 s */
    press(KEV_PUSH, T0 + S(2));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(M(30) + S(5), m.total_ms);
    look(T0 + S(2));
    TEST_ASSERT_FALSE(view.gauge_shown);
    release(T0 + S(2) + 300);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    TEST_ASSERT_EQUAL_INT64(T0 + S(2) + 300 + CST_START_DELAY_MS, m.limit_ms);
}

/* REG-09 : après un cran qui descend, M retire 30 min. */
static void test_REG_09_push_removes_30_min_after_turning_down(void)
{
    tap(KEV_TOTAL_UP, T0);
    tap(KEV_PUSH, T0 + 100); /* 30:05 */
    tap(KEV_PUSH, T0 + 200); /* 1:00:05 */
    tap(KEV_TOTAL_DOWN, T0 + 300); /* 1:00:00 */
    tap(KEV_PUSH, T0 + 400);
    TEST_ASSERT_EQUAL_INT64(M(30), m.total_ms);
    tap(KEV_PUSH, T0 + 500); /* jusqu'à zéro : ACQ-01 au relâchement */
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
}

/* REG-09 : sans cran précédent (dernier programme, réglage lié), M ajoute. */
static void test_REG_09_push_adds_without_previous_turn(void)
{
    ktimer_set_program(&m, M(10), 0);
    tap(KEV_TOTAL_UP, T0);
    tap(KEV_TOTAL_DOWN, T0 + 100); /* dernier cran : vers le bas, puis ZÉRO */
    tap(KEV_PROGRAM, T0 + 200);
    tap(KEV_PUSH, T0 + 300);
    TEST_ASSERT_EQUAL_INT64(M(40), m.total_ms);

    ktimer_init(&m);
    tap(KEV_REMINDER, T0); /* réglage lié : 1:00 et 2:00 */
    tap(KEV_PUSH, T0 + 100);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state); /* règle normale (INK-64) */
    TEST_ASSERT_EQUAL_INT64(M(32), m.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(1), m.interval_ms);
}

/* REG-09 : M est ignoré pendant le réglage et le réglage lié. */
static void test_REG_09_push_ignored_while_setting(void)
{
    press(KEV_TOTAL_UP, T0);
    press(KEV_PUSH, T0 + 100);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(S(5), m.total_ms);

    ktimer_init(&m);
    press(KEV_REMINDER, T0);
    press(KEV_PUSH, T0 + 100);
    TEST_ASSERT_EQUAL(STATE_LINKED_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(M(2), m.total_ms);
}

/*
 * REG-09, MOD-05 : pendant la jauge d'une modification, M agit sur le temps
 * restant du décompte suspendu, qui reprend avec 30 min de plus.
 */
static void test_REG_09_MOD_05_push_during_resume_gauge(void)
{
    int64_t start = start_countdown(M(10), 0);
    tap(KEV_TOTAL_UP, start + S(1)); /* 9:59 → 10:00, suspendu */
    int64_t push = start + S(2);
    tap(KEV_PUSH, push);
    ktimer_advance(&m, push + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    look(push + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL_INT64(M(40), view.total_ms);
}

/* ETA-13, ERR-01 : globale ramenée à zéro avant le départ : retour à ZÉRO. */
static void test_ETA_13_ERR_01_total_back_to_zero_before_start(void)
{
    fixture_starting(&m, T0, adjust_total(0, ADJUST_UP, 0), 0);
    press(KEV_TOTAL_DOWN, T0 + 500);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    release(T0 + 600);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(T0 + 600 + CST_INACTIVITY_DELAY_MS, m.limit_ms);
    look(T0 + S(5));
    TEST_ASSERT_FALSE(view.gauge_shown); /* INK-38 */
    ktimer_advance(&m, T0 + S(10));
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
}

/*
 * DEM-02, INK-32, INK-33 : la jauge de démarrage gagne un cran par seconde ;
 * pleine, elle compte un cran de moins que de secondes (3 crans pour 4 s) et
 * le reste pendant la dernière seconde du délai.
 */
static void test_DEM_02_INK_32_INK_33_gauge_one_step_per_second(void)
{
    fixture_starting(&m, T0, M(1), 0);
    TEST_ASSERT_EQUAL_INT64(4 * SECOND_MS, CST_START_DELAY_MS);
    int expected[] = {0, 0, 1, 1, 2, 2, 3, 3};
    int64_t times[] = {T0, T0 + 999, T0 + S(1), T0 + S(1) + 999,
                       T0 + S(2), T0 + S(2) + 999, T0 + S(3),
                       T0 + S(4) - 1};
    for (int i = 0; i < 8; i++) {
        look(times[i]);
        TEST_ASSERT_EQUAL(STATE_STARTING, view.state);
        TEST_ASSERT_TRUE(view.gauge_shown);
        TEST_ASSERT_EQUAL_INT(3, view.gauge_steps);
        TEST_ASSERT_EQUAL_INT(expected[i], view.gauge_filled);
        /* La globale reste affichée : rien n'est masqué. */
        TEST_ASSERT_EQUAL_INT64(M(1), view.total_ms);
    }
}

/*
 * INK-36 : chaque cran est une mise à jour de l'écran (un réveil par seconde
 * pendant le délai), puis le départ ; aucun autre réveil.
 */
static void test_INK_36_gauge_wakes_up_every_second(void)
{
    fixture_starting(&m, T0, M(1), 0);
    TEST_ASSERT_EQUAL_INT64(T0 + S(1), ktimer_next_wakeup(&m, T0));
    TEST_ASSERT_EQUAL_INT64(T0 + S(2), ktimer_next_wakeup(&m, T0 + S(1)));
    TEST_ASSERT_EQUAL_INT64(T0 + S(3), ktimer_next_wakeup(&m, T0 + 2500));
    /* Pleine : le prochain réveil est le départ. */
    TEST_ASSERT_EQUAL_INT64(T0 + CST_START_DELAY_MS,
                            ktimer_next_wakeup(&m, T0 + S(3)));
}

/*
 * INK-34, INK-38 : pas de jauge hors du Démarrage ; elle disparaît quand le
 * décompte démarre.
 */
static void test_INK_38_gauge_only_while_starting(void)
{
    look(T0);
    TEST_ASSERT_FALSE(view.gauge_shown); /* ZÉRO */
    fixture_starting(&m, T0, M(1), 0);
    look(T0 + CST_START_DELAY_MS - 1);
    TEST_ASSERT_TRUE(view.gauge_shown);
    look(T0 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, view.state);
    TEST_ASSERT_FALSE(view.gauge_shown);
    TEST_ASSERT_EQUAL_INT(0, view.gauge_filled);
}

/* Un réveil tardif ne décale pas le départ (DEM-04). */
static void test_DEM_04_late_wakeup(void)
{
    fixture_starting(&m, T0, M(1), 0);
    ktimer_advance(&m, T0 + S(10));
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    look(T0 + S(10));
    TEST_ASSERT_EQUAL_INT64(M(1) - S(10) + CST_START_DELAY_MS,
                            view.total_ms);
}

/* ---- Réglage lié (INK-63) et règle normale (INK-64) --------------------- */

/* INK-63 : R depuis ZÉRO règle le rappel et, à deux fois, la globale. */
static void test_INK_63_R_from_zero_enters_linked_setting(void)
{
    press(KEV_REMINDER, T0);
    TEST_ASSERT_EQUAL(STATE_LINKED_SETTING, m.state);
    look(T0);
    TEST_ASSERT_EQUAL_INT64(M(1), view.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(2), view.total_ms);
    TEST_ASSERT_FALSE(view.gauge_shown); /* INK-62 : tenu */
    release(T0 + 100);
    TEST_ASSERT_EQUAL(STATE_LINKED_STARTING, m.state);
    look(T0 + 100);
    TEST_ASSERT_TRUE(view.gauge_shown);
}

static void test_INK_63_linked_next_doubles_total(void)
{
    tap(KEV_REMINDER, T0);
    tap(KEV_REMINDER, T0 + S(1));
    TEST_ASSERT_EQUAL(STATE_LINKED_STARTING, m.state);
    TEST_ASSERT_EQUAL_INT64(adjust_next_reminder(M(1), 0), m.interval_ms);
    TEST_ASSERT_EQUAL_INT64(2 * m.interval_ms, m.total_ms);
}

static void test_INK_63_linked_start_launches_countdown(void)
{
    tap(KEV_REMINDER, T0);
    ktimer_advance(&m, T0 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_EQUAL_INT64(T0 + CST_START_DELAY_MS + M(2), m.end_ms);
    TEST_ASSERT_EQUAL_INT64(T0 + CST_START_DELAY_MS + M(1), m.reminder_ms);
}

/* INK-63 : après 60 min, l'appui suivant remet tout à 00:00. */
static void test_INK_63_after_last_interval_back_to_zero(void)
{
    m.state = STATE_LINKED_STARTING;
    m.interval_ms = CST_REMINDER_MAX_MS;
    m.total_ms = 2 * CST_REMINDER_MAX_MS;
    m.limit_ms = T0 + S(3);
    press(KEV_REMINDER, T0);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
}

/* INK-63, INK-64 : G+ ou G− sortent du réglage lié ; R suit la règle normale. */
static void test_INK_63_INK_64_G_leaves_linked_setting(void)
{
    tap(KEV_REMINDER, T0);
    tap(KEV_REMINDER, T0 + S(1)); /* rappel 2:00, globale 4:00 */
    int64_t reminder = m.interval_ms;
    press(KEV_TOTAL_DOWN, T0 + S(2));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    release(T0 + S(2));
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    TEST_ASSERT_TRUE(m.interval_ms < m.total_ms); /* PLG-04 */
    TEST_ASSERT_TRUE(m.interval_ms <= reminder);
    /* R : règle normale, la globale ne bouge plus (INK-64). */
    int64_t total = m.total_ms;
    int64_t interval = m.interval_ms;
    tap(KEV_REMINDER, T0 + S(3));
    TEST_ASSERT_EQUAL_INT64(total, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(adjust_next_reminder(interval, total),
                            m.interval_ms);
}

/*
 * INK-63 : une seule porte d'entrée, l'état ZÉRO. Depuis RÉGLAGE, même avec
 * les deux valeurs revenues à 00:00 (G+ puis G− sans relâcher), R ne lie rien.
 */
static void test_INK_63_no_linked_entry_from_setting_at_zero(void)
{
    press(KEV_TOTAL_UP, T0);
    press(KEV_TOTAL_DOWN, T0 + 100);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    press(KEV_REMINDER, T0 + 200);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
}

/* INK-63 : pas non plus depuis DÉMARRAGE, ni pendant un décompte. */
static void test_INK_63_no_linked_entry_elsewhere(void)
{
    fixture_starting(&m, T0, M(10), 0);
    press(KEV_REMINDER, T0 + 100);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(M(10), m.total_ms);
    TEST_ASSERT_EQUAL_INT64(adjust_next_reminder(0, M(10)), m.interval_ms);

    int64_t start = start_countdown(M(10), 0);
    press(KEV_REMINDER, start + S(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(M(10) - S(1), m.total_ms);
}

/* INK-64, PLG-04 : la liste du rappel s'arrête sous la globale. */
static void test_INK_64_reminder_list_stops_below_total(void)
{
    fixture_setting(&m, M(2), 0);
    for (int i = 0; i < 20; i++) {
        press(KEV_REMINDER, T0 + i);
        TEST_ASSERT_TRUE(m.interval_ms < M(2));
    }
    TEST_ASSERT_EQUAL_INT64(M(2), m.total_ms);
}

/* PLG-04, REG-05 : la globale qui descend entraîne le rappel. */
static void test_REG_05_total_down_lowers_reminder(void)
{
    fixture_setting(&m, M(60), M(30));
    m.state = STATE_SETTING;
    press(KEV_TOTAL_DOWN, T0);
    TEST_ASSERT_TRUE(m.interval_ms < m.total_ms);
    while (m.total_ms > 0) {
        press_kind(KEV_TOTAL_DOWN, T0, true);
        TEST_ASSERT_TRUE(m.interval_ms == 0 || m.interval_ms < m.total_ms);
    }
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
}

/* ERR-06, PLG-01, PLG-02 : valeurs bornées. */
static void test_ERR_06_bounded_values(void)
{
    fixture_setting(&m, H(24), 0);
    press(KEV_TOTAL_UP, T0);
    TEST_ASSERT_EQUAL_INT64(CST_TOTAL_MAX_MS, m.total_ms);
    for (int i = 0; i < 30; i++) {
        press(KEV_REMINDER, T0 + i);
        TEST_ASSERT_TRUE(m.interval_ms <= CST_REMINDER_MAX_MS);
    }
}

/* ---- Suspension du décompte par un réglage (MOD-05, MOD-06) ------------- */

/*
 * MOD-05, DEM-06, INK-62 : un réglage pendant le décompte le suspend ; la
 * valeur de départ est le temps restant (REG-01) ; le temps du réglage ne
 * compte pas ; le décompte reprend à la fin du délai, de la valeur réglée.
 */
static void test_ETA_31_MOD_01_MOD_05_DEM_06_adjust_suspends_then_resumes(void)
{
    int64_t start = start_countdown(M(10), 0);
    int64_t t = start + S(5); /* encore en précis (INK-65) */
    press(KEV_TOTAL_UP, t);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_TRUE(m.suspended);
    int64_t value = adjust_total(M(10) - S(5), ADJUST_UP, 0);
    TEST_ASSERT_EQUAL_INT64(value, m.total_ms);

    /* Le réglage dure : rien ne s'écoule (jauge masquée, valeur figée). */
    look(t + S(20));
    TEST_ASSERT_EQUAL_INT64(value, view.total_ms);
    TEST_ASSERT_FALSE(view.gauge_shown);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE, ktimer_advance(&m, t + M(30)));

    int64_t released = t + M(30);
    release(released);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state); /* DEM-06 */
    look(released + S(1));
    TEST_ASSERT_TRUE(view.gauge_shown);
    TEST_ASSERT_EQUAL_INT64(value, view.total_ms);
    int64_t resume = released + CST_START_DELAY_MS;
    ktimer_advance(&m, resume);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_FALSE(m.suspended);
    TEST_ASSERT_EQUAL_INT64(resume + value, m.end_ms);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, resume + value));
}

/* ETA-25, ACQ-01 : ramener la globale à zéro en décompte arrête tout. */
static void test_ETA_25_ACQ_01_total_to_zero_stops_all(void)
{
    int64_t start = start_countdown(S(5), 0);
    int64_t t = start + S(1);
    press(KEV_TOTAL_DOWN, t);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    release(t + 100);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_FALSE(m.suspended);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE, ktimer_advance(&m, t + H(1)));
}

/*
 * MOD-06, ECH-05 : le rappel modifié pendant un décompte remplace
 * l'intervalle ; sa prochaine échéance tombe un intervalle après la reprise.
 */
static void test_MOD_06_reminder_restarts_from_resume(void)
{
    int64_t start = start_countdown(M(30), M(5));
    int64_t t = start + S(5);
    press(KEV_REMINDER, t); /* rappel précis : règle tout de suite (INK-73) */
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    int64_t interval = m.interval_ms;
    TEST_ASSERT_EQUAL_INT64(adjust_next_reminder(M(5), M(30) - S(5)),
                            interval);
    release(t + S(2));
    int64_t resume = t + S(2) + CST_START_DELAY_MS;
    ktimer_advance(&m, resume);
    TEST_ASSERT_EQUAL_INT64(resume + interval, m.reminder_ms);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING,
                             ktimer_advance(&m, resume + interval));
}

/* MOD-05 : la suspension compte aussi pour un rappel non modifié. */
static void test_MOD_05_reminder_also_waits_for_resume(void)
{
    int64_t start = start_countdown(M(30), M(5));
    int64_t t = start + S(5);
    press(KEV_TOTAL_UP, t);
    TEST_ASSERT_EQUAL_INT64(M(5), m.interval_ms);
    ktimer_advance(&m, start + M(6));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state); /* rien n'a sonné */
    release(start + M(6));
    int64_t resume = start + M(6) + CST_START_DELAY_MS;
    ktimer_advance(&m, resume);
    TEST_ASSERT_EQUAL_INT64(resume + M(5), m.reminder_ms);
}

/* ECH-07 : une relance qui tomberait à la fin ou après met le rappel à zéro. */
static void test_ECH_07_reminder_restart_beyond_end_goes_to_zero(void)
{
    int64_t start = start_countdown(M(10), M(4));
    ktimer_advance(&m, start + M(4));
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
    press(KEV_PUSH, start + M(7)); /* prochain à 11 min > 10 min */
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
    TEST_ASSERT_EQUAL_INT64(KTIMER_NEVER, m.reminder_ms);
    look(start + M(8));
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start + M(10)));
}

/* ECH-07 aussi à la reprise : la globale a raccourci sous le rappel. */
static void test_ECH_07_resume_with_reminder_beyond_end(void)
{
    int64_t start = start_countdown(M(30), M(10));
    int64_t t = start + S(5);
    press(KEV_TOTAL_DOWN, t);
    m.total_ms = M(10); /* globale ramenée à 10 min, rappel inchangé */
    release(t + 100);
    ktimer_advance(&m, t + 100 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
    look(t + M(1));
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
}

/* ---- Révélation (INK-14, INK-15, INK-65, INK-73) ------------------------ */

/*
 * INK-73, INK-14 : sur une globale en niveau partiel, le premier cran montre
 * les secondes sans régler, sans suspendre le décompte.
 */
static void test_INK_14_INK_73_reveal_does_not_adjust_nor_suspend(void)
{
    int64_t start = start_countdown(H(1), 0);
    int64_t t = start + M(1);
    ktimer_advance(&m, t);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    int64_t end = m.end_ms;
    press(KEV_TOTAL_UP, t);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_FALSE(m.suspended);
    TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
    look(t + S(3)); /* tenu : en précis, sans limite */
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
}

/* INK-15 : l'appui long qui suit la révélation ne règle pas. */
static void test_INK_15_long_press_of_reveal_does_not_adjust(void)
{
    int64_t start = start_countdown(H(1), 0);
    int64_t t = start + M(1);
    ktimer_advance(&m, t);
    press(KEV_TOTAL_UP, t);
    ktimer_t before = m;
    for (uint32_t i = 1; i < 6; i++) {
        press_kind(KEV_TOTAL_UP, t + (int64_t)i * 150, i > 0);
    }
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
    /* Un nouvel appui (appui court) règle, et suspend (INK-73). */
    release(t + S(1));
    press(KEV_TOTAL_UP, t + S(2));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_TRUE(m.suspended);
}

/* INK-65, INK-61 : 15 s de précis depuis le relâchement, puis le niveau. */
static void test_INK_65_precise_15_s_after_reveal_release(void)
{
    int64_t start = start_countdown(H(1), 0);
    int64_t t = start + M(1);
    ktimer_advance(&m, t);
    press(KEV_TOTAL_UP, t);
    TEST_ASSERT_EQUAL_INT64(KTIMER_NEVER, m.precise_until_ms); /* tenu */
    int64_t released = t + S(7);
    release(released);
    TEST_ASSERT_EQUAL_INT64(released + CST_PRECISE_DISPLAY_MS,
                            m.precise_until_ms);
    TEST_ASSERT_EQUAL(15 * SECOND_MS, CST_PRECISE_DISPLAY_MS);
    ktimer_advance(&m, released + CST_PRECISE_DISPLAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    look(released + CST_PRECISE_DISPLAY_MS - 1);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL_INT64(released + CST_PRECISE_DISPLAY_MS,
                            ktimer_next_wakeup(
                                &m, released + CST_PRECISE_DISPLAY_MS - 1));
    ktimer_advance(&m, released + CST_PRECISE_DISPLAY_MS);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    look(released + CST_PRECISE_DISPLAY_MS);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
}

/* INK-73 : un rappel sans temps restant (arrêt) se règle au premier appui. */
static void test_INK_73_R_with_reminder_off_adjusts_at_once(void)
{
    int64_t start = start_countdown(H(1), 0);
    int64_t t = start + M(1);
    ktimer_advance(&m, t);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    press(KEV_REMINDER, t);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_TRUE(m.suspended);
}

/* INK-73 : R sur un rappel en niveau partiel le révèle d'abord. */
static void test_INK_73_R_with_partial_reminder_reveals(void)
{
    int64_t start = start_countdown(H(1), M(15));
    int64_t t = start + M(1);
    ktimer_advance(&m, t);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.reminder_level);
    press(KEV_REMINDER, t);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_EQUAL_INT64(M(15), m.interval_ms);
    TEST_ASSERT_FALSE(m.suspended);
}

/* INK-73 : globale précise (moins de 2 min) : le premier appui règle. */
static void test_INK_73_precise_total_adjusts_at_once(void)
{
    int64_t start = start_countdown(S(90), 0);
    int64_t t = start + S(20);
    ktimer_advance(&m, t);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    press(KEV_TOTAL_DOWN, t);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
}

/* ---- Fin, rappel, acquittement ------------------------------------------ */

/*
 * ETA-24, ECH-02, ETA-22 : l'échéance de la globale sonne la fin et mène au
 * DÉPASSEMENT, dont le chronomètre part de zéro.
 */
static void test_ETA_22_ETA_24_ECH_02_ECH_09_end_of_countdown_starts_overrun(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, start_value + M(1) - 1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + M(1)));
    TEST_ASSERT_EQUAL(STATE_OVERRUN, m.state);
    look(start_value + M(1));
    TEST_ASSERT_TRUE(view.end_alert && view.alert_inverted);
    TEST_ASSERT_TRUE(view.overrun_shown);
    TEST_ASSERT_FALSE(view.overrun_expired);
    TEST_ASSERT_EQUAL_INT64(0, view.total_ms); /* ETA-09 : « 00:00 » */
    TEST_ASSERT_EQUAL_INT64(0, view.overrun_ms);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    /* Une seule sonnerie (GEN-04). */
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, start_value + M(2)));
}

/* ECH-09 : un réveil tardif ne retarde pas le chronomètre, il part de l'échéance. */
static void test_ECH_09_chronometer_starts_at_the_deadline(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    int64_t end = start_value + M(1);
    ktimer_advance(&m, end + S(7));
    TEST_ASSERT_EQUAL(STATE_OVERRUN, m.state);
    look(end + S(7) + 300);
    TEST_ASSERT_EQUAL_INT64(S(7), view.overrun_ms);
}

/*
 * ECH-09, INK-67 : le chronomètre est arrondi à la seconde inférieure
 * (59,7 s se lisent 00:59, jamais 01:00).
 */
static void test_ECH_09_INK_67_chronometer_rounds_down(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    int64_t end = start_value + M(1);
    ktimer_advance(&m, end);
    look(end + 999);
    TEST_ASSERT_EQUAL_INT64(0, view.overrun_ms);
    look(end + S(1));
    TEST_ASSERT_EQUAL_INT64(S(1), view.overrun_ms);
    look(end + S(59) + 700);
    TEST_ASSERT_EQUAL_INT64(S(59), view.overrun_ms);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.overrun_level);
}

/*
 * INK-67 : niveaux du chronomètre : précis sous 1 min, dizaine de 1 min à
 * 5 min, minute de 5 min à 10 min ; chaque seuil appartient au niveau qui
 * commence.
 */
static void test_INK_67_chronometer_levels(void)
{
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, ktimer_overrun_level(0));
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, ktimer_overrun_level(M(1) - 1));
    TEST_ASSERT_EQUAL(LEVEL_TENS, ktimer_overrun_level(M(1)));
    TEST_ASSERT_EQUAL(LEVEL_TENS, ktimer_overrun_level(M(5) - 1));
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, ktimer_overrun_level(M(5)));
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, ktimer_overrun_level(M(10) - 1));

    int64_t start_value = start_countdown(M(1), 0);
    int64_t end = start_value + M(1);
    ktimer_advance(&m, end);
    look(end + S(59) + 900);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.overrun_level);
    look(end + M(1));
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.overrun_level);
    look(end + M(5) - 1);
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.overrun_level);
    look(end + M(5));
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.overrun_level);
}

/* GEN-05, INK-67 : un réveil à chaque changement du chronomètre, et pas plus. */
static void test_INK_67_GEN_05_chronometer_wakeups(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    int64_t end = start_value + M(1);
    ktimer_advance(&m, end);
    /* Précis : chaque seconde, depuis l'échéance. */
    TEST_ASSERT_EQUAL_INT64(end + S(1), ktimer_next_wakeup(&m, end + 10));
    TEST_ASSERT_EQUAL_INT64(end + S(31), ktimer_next_wakeup(&m, end + S(30)));
    /* Dizaine : toutes les 10 s. */
    TEST_ASSERT_EQUAL_INT64(end + M(1) + S(10),
                            ktimer_next_wakeup(&m, end + M(1) + S(3)));
    /* Minute : toutes les minutes. */
    TEST_ASSERT_EQUAL_INT64(end + M(6),
                            ktimer_next_wakeup(&m, end + M(5) + S(20)));
    /* Après le dernier changement, la fin du dépassement (CST-10). */
    TEST_ASSERT_EQUAL_INT64(end + CST_END_GIVE_UP_DELAY_MS,
                            ktimer_next_wakeup(&m, end + M(9) + S(1)));
}

/*
 * ECH-04, ETA-24 : l'échéance de la globale pendant une alerte de rappel
 * mène aussi au DÉPASSEMENT, depuis les quatre états de décompte.
 */
static void test_ETA_24_overrun_from_every_countdown_state(void)
{
    ktimer_state_t states[] = {STATE_COUNTDOWN_PRECISE, STATE_COUNTDOWN,
                               STATE_REMINDER, STATE_REMINDER_PRECISE};
    for (size_t i = 0; i < sizeof states / sizeof states[0]; i++) {
        make_state(states[i]);
        TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                                 ktimer_advance(&m, m.end_ms));
        TEST_ASSERT_EQUAL(STATE_OVERRUN, m.state);
        TEST_ASSERT_EQUAL_INT64(KTIMER_NEVER, m.reminder_ms);
    }
}

/*
 * ACQ-10, ETA-26, ETA-27 : M, G+, G− ou R arrêtent le chronomètre et ramènent
 * à ZÉRO, minuteries à zéro, sans rien régler.
 */
static void test_ACQ_10_ETA_26_ETA_27_any_action_returns_to_zero(void)
{
    ktimer_event_t actions[] = {KEV_PUSH, KEV_TOTAL_UP, KEV_TOTAL_DOWN,
                                KEV_REMINDER};
    for (size_t i = 0; i < sizeof actions / sizeof actions[0]; i++) {
        int64_t start_value = start_countdown(M(1), 0);
        int64_t end = start_value + M(1);
        ktimer_advance(&m, end);
        press(actions[i], end + S(3));
        TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
        TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
        TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
        TEST_ASSERT_FALSE(m.suspended);
        TEST_ASSERT_EQUAL_INT64(end + S(3) + CST_INACTIVITY_DELAY_MS,
                                ktimer_next_wakeup(&m, end + S(3)));
        look(end + S(3));
        TEST_ASSERT_FALSE(view.end_alert);
        TEST_ASSERT_FALSE(view.overrun_shown);
        /* Le relâchement qui suit ne règle rien non plus. */
        release(end + S(4));
        TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    }
}

/*
 * ETA-27 : l'appui long qui a ramené à ZÉRO ne règle rien :
 * le test échoue si ses événements tombent en ZÉRO, où G+ règle.
 */
static void test_ETA_27_held_wheel_does_not_adjust_after_overrun(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    int64_t end = start_value + M(1);
    ktimer_advance(&m, end);
    press_kind(KEV_TOTAL_UP, end + S(3), false);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    for (uint32_t r = 1; r <= 5; r++) {
        press_kind(KEV_TOTAL_UP, end + S(3) + r * 150, true);
        TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
        TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    }
    press_kind(KEV_TOTAL_DOWN, end + S(4), true);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    release(end + S(5));
    /* Un nouvel appui règle normalement. */
    press(KEV_TOTAL_UP, end + S(6));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
}

/*
 * ETA-28, ECH-09, CST-10 : sans acquittement pendant CST-10, la minuterie
 * passe en Veille ; le dernier affichage reste, avec « >10:00 ».
 */
static void test_ETA_28_ECH_09_CST_10_overrun_gives_up_to_sleep(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    int64_t end = start_value + M(1);
    ktimer_advance(&m, end);
    ktimer_advance(&m, end + CST_END_GIVE_UP_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_OVERRUN, m.state);
    look(end + CST_END_GIVE_UP_DELAY_MS - 1);
    TEST_ASSERT_FALSE(view.overrun_expired);
    TEST_ASSERT_EQUAL_INT64(CST_END_GIVE_UP_DELAY_MS - SECOND_MS,
                            view.overrun_ms);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, end + CST_END_GIVE_UP_DELAY_MS));
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    look(end + CST_END_GIVE_UP_DELAY_MS);
    TEST_ASSERT_TRUE(view.end_alert && view.alert_inverted);
    TEST_ASSERT_TRUE(view.overrun_shown && view.overrun_expired);
    TEST_ASSERT_EQUAL_INT64(0, view.total_ms);
    /* ETA-29 : le seul réveil est l'arrêt, CST-12 plus tard. */
    /* ETA-29 : CST-12 compte depuis l'échéance de la globale. */
    TEST_ASSERT_EQUAL_INT64(end + CST_OFF_DELAY_MS,
                            ktimer_next_wakeup(&m, end + CST_END_GIVE_UP_DELAY_MS));
    /* Plus tard, rien ne change (écran figé). */
    int64_t later = end + CST_END_GIVE_UP_DELAY_MS + M(10);
    look(later);
    TEST_ASSERT_TRUE(view.overrun_expired);
    /* INK-68 : le réveil de la Veille ramène à un ZÉRO propre, sans régler. */
    press(KEV_TOTAL_UP, later);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_FALSE(m.overrun_gave_up);
    look(later);
    TEST_ASSERT_FALSE(view.end_alert);
    TEST_ASSERT_FALSE(view.overrun_shown);
}

/*
 * ETA-28 : en Veille après un dépassement, ZÉRO atteint de la même façon
 * qu'avant (Veille sans dépassement) ne montre pas « >10:00 ».
 */
static void test_ETA_28_sleep_after_zero_has_no_overrun_picture(void)
{
    ktimer_power_on(&m, T0);
    ktimer_advance(&m, T0 + CST_INACTIVITY_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    look(T0 + CST_INACTIVITY_DELAY_MS);
    TEST_ASSERT_FALSE(view.overrun_shown);
    TEST_ASSERT_FALSE(view.end_alert);
}

/* ECH-01, ETA-15 : sonnerie de rappel une fois, puis alerte persistante. */
static void test_ECH_01_ETA_15_reminder_deadline(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, start_value + M(5) - 1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING,
                             ktimer_advance(&m, start_value + M(5)));
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
    look(start_value + M(6));
    TEST_ASSERT_TRUE(view.reminder_alert);
    TEST_ASSERT_EQUAL(REMINDER_ALERT, view.reminder);
}

/* L'échéance du rappel pendant le temps précis mène à RAPPEL PRÉCIS. */
static void test_ECH_01_reminder_deadline_during_precise_time(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    m.interval_ms = S(10); /* échéance dans les 15 s de précis du départ */
    m.reminder_ms = start_value + S(10);
    ktimer_advance(&m, start_value + S(10));
    TEST_ASSERT_EQUAL(STATE_REMINDER_PRECISE, m.state);
    /* Le temps précis continue jusqu'au même instant. */
    ktimer_advance(&m, start_value + CST_PRECISE_DISPLAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_REMINDER_PRECISE, m.state);
    ktimer_advance(&m, start_value + CST_PRECISE_DISPLAY_MS);
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
}

/* ECH-06, ERR-02 : pas de relance ni de nouvelle sonnerie sans acquittement. */
static void test_ECH_06_ERR_02_no_restart_without_ack(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_advance(&m, start_value + M(5));
    for (int i = 6; i < 30; i++) {
        TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                                 ktimer_advance(&m, start_value + M(i)));
    }
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
}

/* ECH-05, ETA-16 : le rappel repart de l'acquittement. */
static void test_ECH_05_ETA_16_reminder_restarts_from_ack(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_advance(&m, start_value + M(5));
    int64_t ack = start_value + M(5) + S(47);
    press(KEV_PUSH, ack);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, ack + M(5) - 1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING,
                             ktimer_advance(&m, ack + M(5)));
}

/* RAPPEL PRÉCIS : M ramène en DÉCOMPTE PRÉCIS, le temps précis continue. */
static void test_ACQ_04_acknowledge_in_precise_reminder(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    m.reminder_ms = start_value + S(10);
    ktimer_advance(&m, start_value + S(10));
    TEST_ASSERT_EQUAL(STATE_REMINDER_PRECISE, m.state);
    press(KEV_PUSH, start_value + S(12));
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_EQUAL_INT64(start_value + CST_PRECISE_DISPLAY_MS,
                            m.precise_until_ms);
    TEST_ASSERT_EQUAL_INT64(start_value + S(12) + M(5), m.reminder_ms);
}

/* ECH-03, ECH-04, ERR-02 : la fin sonne même avec une alerte de rappel. */
static void test_ECH_03_ECH_04_end_during_reminder_alert(void)
{
    int64_t start_value = start_countdown(M(10), M(3));
    ktimer_advance(&m, start_value + M(3));
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + M(10)));
    TEST_ASSERT_EQUAL(STATE_OVERRUN, m.state);
    look(start_value + M(10));
    TEST_ASSERT_TRUE(view.end_alert);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    TEST_ASSERT_FALSE(view.reminder_alert);
}

/* ECH-08 : échéances simultanées : seule la globale sonne. */
static void test_ECH_08_simultaneous_deadlines(void)
{
    int64_t start_value = start_countdown(M(10), M(5));
    ktimer_advance(&m, start_value + M(5));
    m.state = STATE_COUNTDOWN;
    m.reminder_ms = start_value + M(10);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + M(10)));
}

/* Un réveil tardif au-delà des deux échéances ne sonne que la fin. */
static void test_ECH_08_late_wakeup_after_both_deadlines(void)
{
    int64_t start_value = start_countdown(M(10), M(4));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + M(12)));
}

/*
 * ACQ-03, INK-73 : régler la globale pendant l'alerte du rappel (globale en
 * précis) l'acquitte, suspend le décompte, et le rappel repart de la reprise.
 */
static void test_ACQ_03_INK_73_adjust_during_reminder_alert(void)
{
    int64_t start_value = start_countdown(M(3), M(1));
    ktimer_advance(&m, start_value + M(1));
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
    int64_t t = start_value + M(1) + S(2);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    press(KEV_TOTAL_UP, t);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_TRUE(m.suspended);
    look(t);
    TEST_ASSERT_FALSE(view.reminder_alert);
    release(t + S(1));
    int64_t resume = t + S(1) + CST_START_DELAY_MS;
    ktimer_advance(&m, resume);
    TEST_ASSERT_EQUAL_INT64(resume + M(1), m.reminder_ms);
}

/* INK-73 : en RAPPEL, G± sur une globale en partiel ne fait que révéler. */
static void test_INK_73_reveal_during_reminder_alert(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_advance(&m, start_value + M(5));
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
    press(KEV_TOTAL_UP, start_value + M(5) + S(2));
    TEST_ASSERT_EQUAL(STATE_REMINDER_PRECISE, m.state);
    TEST_ASSERT_FALSE(m.suspended);
    look(start_value + M(5) + S(3));
    TEST_ASSERT_TRUE(view.reminder_alert); /* pas acquittée */
    release(start_value + M(5) + S(4));
    ktimer_advance(&m, start_value + M(5) + S(4) + CST_PRECISE_DISPLAY_MS);
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
}

/* ACQ-02, MOD-04 : le rappel ramené à zéro en décompte, puis réactivé. */
static void test_ACQ_02_MOD_04_reminder_to_zero_then_reactivated(void)
{
    int64_t start = start_countdown(M(30), M(5));
    int64_t t = start + S(2);
    int guard = 0;
    while (m.state != STATE_SETTING || m.interval_ms != 0) {
        press(KEV_REMINDER, t);
        TEST_ASSERT_TRUE(++guard < 40);
    }
    release(t + 100);
    int64_t resume = t + 100 + CST_START_DELAY_MS;
    ktimer_advance(&m, resume);
    look(resume);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    for (int i = 1; i < 30; i++) {
        TEST_ASSERT_EQUAL_UINT32(
            SIGNAL_NONE, ktimer_advance(&m, resume + M(i)) &
                             SIGNAL_REMINDER_RING);
    }
}

/* ACQ-05, ERR-04 : M sans échéance en attente n'a aucun effet. */
static void test_ACQ_05_ERR_04_push_without_deadline(void)
{
    ktimer_t before = m;
    press(KEV_PUSH, T0);
    /* ETA-33 : seul le délai d'inactivité est relancé, rien de visible. */
    TEST_ASSERT_EQUAL_INT64(T0 + CST_INACTIVITY_DELAY_MS, m.limit_ms);
    before.limit_ms = m.limit_ms;
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);

    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_advance(&m, start_value + M(1));
    before = m;
    press(KEV_PUSH, start_value + M(1));
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
}

/* PLG-01 : 24 h décomptées à la milliseconde près. */
static void test_PLG_01_24_h_countdown(void)
{
    int64_t start_value = start_countdown(H(24), 0);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, start_value + H(24) - 1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + H(24)));
}

/* PLG-03 : 45 s sans rappel. */
static void test_PLG_03_short_countdown(void)
{
    int64_t start_value = start_countdown(S(45), 0);
    look(start_value);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + S(45)));
}

/* ---- Niveaux d'affichage et réveils (GEN-05, INK-01 à INK-05) ---- */

/* Instant où il reste `remaining` à une minuterie d'échéance `deadline`. */
static int64_t at_remaining(int64_t deadline, int64_t remaining)
{
    return deadline - remaining;
}

/*
 * INK-01, INK-05, CST-08 : niveaux de la globale, sur la valeur précise
 * (arrondie à la seconde supérieure). Le seuil de 20 min appartient au
 * niveau minute (« 20:-- », puis « 19:5- », essai I1 du 29 novembre 2026) ;
 * celui de 2 min au niveau précis (« 02:00 »).
 */
static void test_INK_01_INK_05_CST_08_total_levels(void)
{
    start_countdown(H(1), 0);
    int64_t end = m.end_ms;
    look(at_remaining(end, M(30)));
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    look(at_remaining(end, M(20)));
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    look(at_remaining(end, M(19) + S(59) + 1)); /* valeur précise 20:00 */
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    look(at_remaining(end, M(19) + S(59)));
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.total_level);
    look(at_remaining(end, M(2) + 1)); /* valeur précise 2:01 */
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.total_level);
    look(at_remaining(end, M(2)));
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    look(at_remaining(end, S(1)));
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
}

/* INK-05, CST-08 : niveaux du rappel, avec ses propres seuils. */
static void test_INK_05_CST_08_reminder_levels(void)
{
    start_countdown(H(2), M(15));
    int64_t deadline = m.reminder_ms;
    look(at_remaining(deadline, M(12)));
    TEST_ASSERT_EQUAL(REMINDER_RUNNING, view.reminder);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.reminder_level);
    look(at_remaining(deadline, M(10)));
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.reminder_level);
    look(at_remaining(deadline, M(9) + S(59)));
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.reminder_level);
    look(at_remaining(deadline, S(20) + 1));
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.reminder_level);
    look(at_remaining(deadline, S(20)));
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
}

/* La fonction de niveau seule, sur les bornes (INK-05). */
static void test_INK_05_level_function(void)
{
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, ktimer_level(0, S(20), M(10)));
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, ktimer_level(S(20), S(20), M(10)));
    TEST_ASSERT_EQUAL(LEVEL_TENS, ktimer_level(S(20) + 1, S(20), M(10)));
    TEST_ASSERT_EQUAL(LEVEL_TENS, ktimer_level(M(9) + S(59), S(20), M(10)));
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, ktimer_level(M(9) + S(59) + 1, S(20),
                                                  M(10)));
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, ktimer_level(M(10), S(20), M(10)));
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, ktimer_level(H(24), S(20), M(10)));
}

/*
 * INK-04 : chaque minuterie suit sa règle, sauf que le rappel n'est jamais
 * moins précis que la globale. Globale en dizaine, rappel en précis : chacun
 * le sien. Globale en précis : le rappel aussi, même loin de son échéance
 * (« 01:59 » et « 00:54 », pas « 00:5- » : l'écran se met déjà à jour
 * chaque seconde ; essai I2 du 29 novembre 2026, décision de Benoît).
 */
static void test_INK_04_reminder_never_coarser_than_total(void)
{
    int64_t start_value = start_countdown(M(6), S(30));
    look(start_value + S(18)); /* globale 5:42, rappel 0:12 */
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);

    ktimer_init(&m);
    start_value = start_countdown(M(2) + S(30), S(85));
    look(start_value + S(30)); /* globale 2:00, rappel 0:55 */
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    look(start_value + S(29)); /* globale 2:01, rappel 0:56 */
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.reminder_level);

    /* Rappel au niveau minute, globale précise : précis aussi. */
    ktimer_init(&m);
    start_value = start_countdown(M(2), M(15));
    look(start_value + S(30));
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
}

/*
 * INK-04, INK-74 : globale précise, rappel acquitté 500 ms après une seconde
 * pleine de la globale : les deux minuteries changent de seconde ensemble,
 * un seul réveil par seconde.
 */
static void test_INK_04_INK_74_precise_reminder_shares_the_seconds_of_total(void)
{
    int64_t start_value = start_countdown(M(3), M(1));
    ktimer_advance(&m, start_value + M(1));
    /* Acquitté 500 ms après une seconde pleine de la globale (ECH-05). */
    press(KEV_PUSH, start_value + M(1) + 500);
    int64_t t = start_value + M(1) + S(1); /* globale 1:59 */
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    /* Un seul réveil par seconde, sur les secondes des deux minuteries. */
    TEST_ASSERT_EQUAL_INT64(t + S(1), ktimer_next_wakeup(&m, t));
    TEST_ASSERT_EQUAL_INT64(t + S(1), ktimer_next_wakeup(&m, t + 500));
    /* Écart du rappel avec l'acquittement : moins d'une seconde (ECH-05). */
    int64_t gap = m.reminder_ms - (start_value + M(1) + 500 + M(1));
    TEST_ASSERT_TRUE(gap <= 0 && gap > -S(1));
    TEST_ASSERT_EQUAL_INT64(0, (m.end_ms - m.reminder_ms) % S(1));
}

/*
 * INK-74 : séance entière (60 min, rappel de 5 min) avec acquittements et
 * réglages à des instants quelconques, à la milliseconde : après un geste
 * (affiché aussitôt), aucun réveil ne suit le précédent de moins d'une
 * seconde.
 */
static void test_INK_74_session_has_at_most_one_update_per_second(void)
{
    uint32_t rnd = 12345;
    for (int session = 0; session < 20; session++) {
        ktimer_init(&m);
        int64_t t0 = T0 + session * 137;
        int64_t start_value = fixture_countdown(&m, t0, H(1), M(5));
        int64_t now = start_value;
        int64_t last_update = start_value;
        int64_t next_gesture = 0;
        bool after_gesture = false;
        int wakeups = 0;
        while ((m.state == STATE_COUNTDOWN || m.state == STATE_COUNTDOWN_PRECISE ||
                m.state == STATE_REMINDER || m.state == STATE_REMINDER_PRECISE) &&
               wakeups < 100000) {
            int64_t wake = ktimer_next_wakeup(&m, now);
            if (wake == KTIMER_NEVER) {
                break;
            }
            if (next_gesture != 0 && next_gesture < wake) {
                /* Geste (acquittement) à un instant quelconque. */
                ktimer_advance(&m, next_gesture);
                press(KEV_PUSH, next_gesture);
                release(next_gesture);
                now = next_gesture;
                last_update = now; /* affiché aussitôt */
                after_gesture = true;
                next_gesture = 0;
                continue;
            }
            ktimer_advance(&m, wake);
            /* Le réveil qui suit un geste est exempté : le geste a été
             * affiché à un instant quelconque, la grille ne s'y plie pas. */
            if (!after_gesture) {
                TEST_ASSERT_TRUE_MESSAGE(
                    wake - last_update >= S(1),
                    "deux mises à jour à moins d'une seconde");
            }
            after_gesture = false;
            last_update = wake;
            now = wake;
            wakeups++;
            if (m.alert_start_ms == wake && m.reminder_ms == KTIMER_NEVER) {
                /* Sonnerie du rappel : acquitté entre 1 et 9 s plus tard. */
                rnd = rnd * 1103515245u + 12345u;
                next_gesture = wake + S(1) + (int64_t)((rnd >> 8) % 8000);
            }
        }
        TEST_ASSERT_TRUE(wakeups > 100);
    }
}

/*
 * INK-06 : niveaux partiels seulement en décompte. Réglage, Démarrage et
 * Dépassement sont en précis ; un rappel à l'arrêt ou en alerte n'a pas de
 * niveau partiel.
 */
static void test_INK_06_levels_only_in_countdown(void)
{
    fixture_setting(&m, H(1), M(30));
    look(T0);
    TEST_ASSERT_EQUAL(STATE_SETTING, view.state);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    fixture_starting(&m, T0, H(1), M(30));
    look(T0 + S(1));
    TEST_ASSERT_EQUAL(STATE_STARTING, view.state);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);

    /* Rappel en alerte, globale en minute. */
    int64_t start_value = T0 + CST_START_DELAY_MS;
    ktimer_advance(&m, start_value + M(30));
    look(start_value + M(30) + S(1));
    TEST_ASSERT_EQUAL(REMINDER_ALERT, view.reminder);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);

    /* Rappel à l'arrêt, globale en minute. */
    m.state = STATE_COUNTDOWN;
    m.interval_ms = 0;
    look(start_value + M(31));
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);

    /* Fin : le chronomètre a ses propres niveaux (INK-06, INK-67). */
    ktimer_advance(&m, start_value + H(1));
    look(start_value + H(1) + S(1));
    TEST_ASSERT_EQUAL(STATE_OVERRUN, view.state);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
}

/*
 * INK-10, INK-13, INK-65 : précis sur les deux minuteries pendant les 15
 * premières secondes du décompte, puis chaque minuterie reprend son niveau.
 */
static void test_INK_10_INK_13_precise_at_start_then_level(void)
{
    int64_t start_value = start_countdown(H(1), M(15));
    look(start_value);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    look(start_value + CST_PRECISE_DISPLAY_MS - 1);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    look(start_value + CST_PRECISE_DISPLAY_MS);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, view.state);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.reminder_level);
    /* Réveil pour reprendre le niveau. */
    TEST_ASSERT_EQUAL_INT64(
        start_value + CST_PRECISE_DISPLAY_MS,
        ktimer_next_wakeup(&m, start_value + CST_PRECISE_DISPLAY_MS - 1));
}

/* INK-65 : 15 s de précis aussi après une reprise (réglage en décompte). */
static void test_INK_65_precise_15_s_after_resume(void)
{
    int64_t start = start_countdown(H(1), 0);
    int64_t t = start + M(1);
    ktimer_advance(&m, t);
    press(KEV_REMINDER, t); /* rappel sans temps restant : règle (INK-73) */
    release(t + S(1));
    int64_t resume = t + S(1) + CST_START_DELAY_MS;
    ktimer_advance(&m, resume);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    look(resume + CST_PRECISE_DISPLAY_MS - 1);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    look(resume + CST_PRECISE_DISPLAY_MS);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
}

/* INK-16, GEN-05 : au niveau minute, un réveil par minute au plus. */
static void test_INK_16_GEN_05_wakeup_each_minute_at_minute_level(void)
{
    /* 59:40 s'affiche « 59:-- » ; « 58:-- » à 58:59. */
    int64_t start_value = start_countdown(H(1), 0);
    int64_t t = start_value + S(20);
    TEST_ASSERT_EQUAL_INT64(start_value + M(1) + S(1),
                            ktimer_next_wakeup(&m, t));
    TEST_ASSERT_EQUAL_INT64(start_value + M(2) + S(1),
                            ktimer_next_wakeup(&m, start_value + M(1) + S(1)));
}

/* INK-16 : au niveau dizaine, un réveil toutes les 10 s. */
static void test_INK_16_wakeup_every_ten_seconds_at_tens_level(void)
{
    /* 9:40 s'affiche « 09:4- » ; « 09:3- » à 9:39, « 09:2- » à 9:29. */
    int64_t start_value = start_countdown(M(10), 0);
    TEST_ASSERT_EQUAL_INT64(start_value + S(21),
                            ktimer_next_wakeup(&m, start_value + S(20)));
    TEST_ASSERT_EQUAL_INT64(start_value + S(31),
                            ktimer_next_wakeup(&m, start_value + S(21)));
}

/* GEN-05 : au niveau précis, un réveil par seconde, sur le changement. */
static void test_GEN_05_wakeup_each_second_at_precise_level(void)
{
    int64_t start_value = start_countdown(S(45), 0);
    TEST_ASSERT_EQUAL_INT64(start_value + S(1),
                            ktimer_next_wakeup(&m, start_value + 250));
    TEST_ASSERT_EQUAL_INT64(start_value + S(45),
                            ktimer_next_wakeup(&m, start_value + S(44) + 1));
}

/*
 * INK-05, GEN-05 : réveil au changement de niveau, de minute à dizaine (globale à
 * 20:00) et de dizaine à précis (globale à 2:00, rappel à 0:20).
 */
static void test_INK_05_GEN_05_wakeup_on_level_change(void)
{
    /*
     * Reste 20:10 : « 20:-- » jusqu'à 20:00 inclus, puis « 19:5- » à 19:59,
     * sans « 20:0- » d'une seconde (essai I1).
     */
    int64_t start_value = start_countdown(M(20) + S(30), 0);
    TEST_ASSERT_EQUAL_INT64(start_value + S(31),
                            ktimer_next_wakeup(&m, start_value + S(20)));

    /* Reste 2:09 : « 02:0- » ; « 02:00 » à 2:00, avant « 01:5- ». */
    ktimer_init(&m);
    start_value = start_countdown(M(2) + S(25), 0);
    TEST_ASSERT_EQUAL_INT64(start_value + S(25),
                            ktimer_next_wakeup(&m, start_value + S(16)));

    /* Rappel : reste 0:29, « 00:2- » ; « 00:20 » à 0:20. */
    ktimer_init(&m);
    start_value = start_countdown(H(1), S(45));
    TEST_ASSERT_EQUAL_INT64(start_value + S(25),
                            ktimer_next_wakeup(&m, start_value + S(16)));
}

/*
 * GEN-05 : chaque minuterie contribue à son rythme. Globale en minute
 * (prochain changement dans 41 s), rappel en dizaine (dans 1 s).
 */
static void test_GEN_05_each_timer_contributes(void)
{
    int64_t start_value = start_countdown(H(1), M(5));
    /* Rappel 4:40 « 04:4- » ; « 04:3- » à 4:39. */
    TEST_ASSERT_EQUAL_INT64(start_value + S(21),
                            ktimer_next_wakeup(&m, start_value + S(20)));
    /* Sans rappel (ACQ-02), seule la globale : « 58:-- » à 58:59. */
    ktimer_advance(&m, start_value + S(20));
    m.interval_ms = 0;
    m.reminder_ms = KTIMER_NEVER;
    TEST_ASSERT_EQUAL_INT64(start_value + M(1) + S(1),
                            ktimer_next_wakeup(&m, start_value + S(20)));
}

/* ---- R dans la dernière minute (REG-07, INK-75) -------------------------- */

/*
 * REG-07 : décompte de 45 s sans rappel, R ne fait rien : ni suspension, ni
 * révélation, ni réglage ; l'état et l'échéance restent. Vaut en précis
 * comme en partiel (aucune révélation possible, INK-73).
 */
static void test_REG_07_R_without_interval_does_nothing_in_countdown(void)
{
    int64_t start_value = start_countdown(S(45), 0);
    int64_t end = start_value + S(45);
    press(KEV_REMINDER, start_value + S(5));
    release(start_value + S(5));
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_FALSE(m.suspended);
    TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);

    /* Après les 15 s du temps précis : DÉCOMPTE ; R ne révèle pas non plus. */
    ktimer_advance(&m, start_value + S(20));
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    press(KEV_REMINDER, start_value + S(21));
    release(start_value + S(21));
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    TEST_ASSERT_FALSE(m.suspended);
    TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
}

/* REG-07 : un rappel en cours est annulé, sans suspendre ni révéler. */
static void test_REG_07_R_cancels_running_reminder_without_suspending(void)
{
    int64_t start_value = start_countdown(M(3), 0);
    int64_t end = start_value + M(3);
    int64_t t = end - S(20);
    ktimer_advance(&m, t - 1);
    /* Rappel en cours dans la dernière minute (ex. repart d'un acquittement). */
    m.interval_ms = M(1);
    m.reminder_ms = end - S(10);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    look(t);
    TEST_ASSERT_EQUAL(REMINDER_RUNNING, view.reminder);
    TEST_ASSERT_FALSE(view.reminder_unavailable); /* INK-75 : en noir */

    press(KEV_REMINDER, t);
    release(t);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    TEST_ASSERT_FALSE(m.suspended);
    TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
    TEST_ASSERT_EQUAL_INT64(KTIMER_NEVER, m.reminder_ms);
    look(t);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    TEST_ASSERT_TRUE(view.reminder_unavailable);
    /* La fin sonne à l'heure, sans rappel entre-temps. */
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE, ktimer_advance(&m, end - 1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING, ktimer_advance(&m, end));
}

/* REG-07, ACQ-03 : R pendant l'alerte du rappel l'acquitte et l'annule. */
static void test_REG_07_R_acknowledges_and_cancels_reminder_alert(void)
{
    int64_t start_value = start_countdown(M(2), M(1));
    int64_t end = start_value + M(2);
    /* Le rappel sonne à 1:00 de la fin : la globale ne laisse aucun intervalle. */
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING,
                             ktimer_advance(&m, start_value + M(1)));
    TEST_ASSERT_EQUAL(STATE_REMINDER, m.state);
    press(KEV_REMINDER, start_value + M(1) + S(2));
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, m.state);
    TEST_ASSERT_FALSE(m.suspended);
    TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
    look(start_value + M(1) + S(2));
    TEST_ASSERT_FALSE(view.reminder_alert);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    TEST_ASSERT_TRUE(view.reminder_unavailable);

    /* Même chose avec le temps précis (RAPPEL PRÉCIS → DÉCOMPTE PRÉCIS). */
    int64_t t = fixture_countdown(&m, T0, M(2), M(1));
    ktimer_advance(&m, t + M(1));
    m.state = STATE_REMINDER_PRECISE;
    m.precise_until_ms = t + M(1) + S(15);
    press(KEV_REMINDER, t + M(1) + S(2));
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_FALSE(m.suspended);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
}

/*
 * REG-07 : en réglage de 45 s (micro-ondes), R ne règle rien et, en
 * Démarrage, ne relance pas le délai : la jauge continue.
 */
static void test_REG_07_R_without_interval_in_setting_and_starting(void)
{
    press(KEV_TOTAL_UP, T0); /* 5 s */
    for (int i = 0; i < 8; i++) {
        press(KEV_TOTAL_UP, T0 + 100 * (i + 1));
    }
    int64_t total = m.total_ms;
    TEST_ASSERT_EQUAL_INT64(S(45), total);
    press(KEV_REMINDER, T0 + 1000);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(total, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);

    release(T0 + 2000);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    int64_t limit = m.limit_ms;
    int64_t last = m.last_action_ms;
    press(KEV_REMINDER, T0 + 3000);
    release(T0 + 3000);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    TEST_ASSERT_EQUAL_INT64(limit, m.limit_ms);
    TEST_ASSERT_EQUAL_INT64(last, m.last_action_ms);
    TEST_ASSERT_EQUAL_INT64(total, m.total_ms);
    look(T0 + 3000);
    TEST_ASSERT_TRUE(view.gauge_shown);
    TEST_ASSERT_EQUAL_INT(1, view.gauge_filled);
}

/* REG-07 : le seuil est « le plus petit intervalle ou moins » (1 min). */
static void test_REG_07_threshold_is_smallest_interval(void)
{
    TEST_ASSERT_FALSE(adjust_reminder_available(0));
    TEST_ASSERT_FALSE(adjust_reminder_available(M(1)));
    TEST_ASSERT_TRUE(adjust_reminder_available(M(1) + 1));

    /* 1:05 réglé : R règle le rappel à 1 min (comme avant). */
    fixture_setting(&m, M(1) + S(5), 0);
    press(KEV_REMINDER, T0);
    TEST_ASSERT_EQUAL_INT64(M(1), m.interval_ms);
    /* 1:00 réglé : R ne règle rien. */
    fixture_setting(&m, M(1), 0);
    press(KEV_REMINDER, T0);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
}

/*
 * INK-75 : le grisé suit la condition à la seconde affichée, sans mise à
 * jour de plus : à 01:01 R règle encore (noir), à 01:00 il est sans effet
 * (grisé), et ce changement tombe sur un changement de seconde de la globale.
 */
static void test_INK_75_gray_starts_with_the_second_that_shows_01_00(void)
{
    int64_t start_value = start_countdown(M(5), 0);
    int64_t end = start_value + M(5);
    ktimer_advance(&m, start_value + S(20));
    look(end - S(60) - 1);
    TEST_ASSERT_FALSE(view.reminder_unavailable);
    look(end - S(60));
    TEST_ASSERT_TRUE(view.reminder_unavailable);
    int64_t w = ktimer_next_wakeup(&m, end - S(60) - 500);
    TEST_ASSERT_EQUAL_INT64(end - S(60), w);
    /* Avant : R règle encore (suspend, MOD-05). */
    int64_t t = end - S(90);
    press(KEV_REMINDER, t);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(M(1), m.interval_ms);
}

/* INK-75 : grisé partout où R est sans effet et le rappel à l'arrêt. */
static void test_INK_75_unavailable_only_where_R_has_no_effect(void)
{
    /* Réglage de 45 s, démarrage : grisé. */
    fixture_setting(&m, S(45), 0);
    look(T0);
    TEST_ASSERT_TRUE(view.reminder_unavailable);
    fixture_starting(&m, T0, S(45), 0);
    look(T0);
    TEST_ASSERT_TRUE(view.reminder_unavailable);
    /* Globale qui permet un rappel : noir. */
    fixture_setting(&m, M(5), 0);
    look(T0);
    TEST_ASSERT_FALSE(view.reminder_unavailable);
    /* ZÉRO : R règle (réglage lié), noir. */
    ktimer_init(&m);
    look(T0);
    TEST_ASSERT_FALSE(view.reminder_unavailable);
    /* Réglage lié : noir. */
    press(KEV_REMINDER, T0);
    TEST_ASSERT_EQUAL(STATE_LINKED_SETTING, m.state);
    look(T0);
    TEST_ASSERT_FALSE(view.reminder_unavailable);
    /* Rappel réglé ou en cours : noir. */
    int64_t start_value = start_countdown(M(2), M(1));
    look(start_value + S(10));
    TEST_ASSERT_FALSE(view.reminder_unavailable);
    ktimer_advance(&m, start_value + M(1));
    look(start_value + M(1));
    TEST_ASSERT_TRUE(view.reminder_alert);
    TEST_ASSERT_FALSE(view.reminder_unavailable);
    /* Dépassement, Veille : noir. */
    start_value = start_countdown(S(30), 0);
    ktimer_advance(&m, start_value + S(31));
    TEST_ASSERT_EQUAL(STATE_OVERRUN, m.state);
    look(start_value + S(31));
    TEST_ASSERT_FALSE(view.reminder_unavailable);
    ktimer_init(&m);
    m.state = STATE_SLEEP;
    look(T0);
    TEST_ASSERT_FALSE(view.reminder_unavailable);
}

/* ---- La table (INK-60) ---------------------------------------------------- */

/* Met la minuterie dans l'état demandé, par les gestes ou la fixture. */
static int64_t make_state_at(ktimer_state_t s)
{
    ktimer_init(&m);
    switch (s) {
    case STATE_ZERO:
        ktimer_power_on(&m, T0);
        return T0;
    case STATE_SETTING:
        press(KEV_TOTAL_UP, T0);
        return T0 + 1;
    case STATE_STARTING:
        tap(KEV_TOTAL_UP, T0);
        return T0 + 1;
    case STATE_LINKED_SETTING:
        press(KEV_REMINDER, T0);
        return T0 + 1;
    case STATE_LINKED_STARTING:
        tap(KEV_REMINDER, T0);
        return T0 + 1;
    case STATE_COUNTDOWN_PRECISE:
        return start_countdown(M(10), M(1)) + S(1);
    case STATE_COUNTDOWN:
        return start_countdown(M(10), M(5)) + S(20);
    case STATE_REMINDER: {
        int64_t start = start_countdown(M(10), M(1));
        ktimer_advance(&m, start + M(1));
        return start + M(1) + S(1);
    }
    case STATE_REMINDER_PRECISE: {
        int64_t start = start_countdown(M(10), M(1));
        m.reminder_ms = start + S(5);
        ktimer_advance(&m, start + S(5));
        return start + S(6);
    }
    case STATE_OVERRUN: {
        int64_t start = start_countdown(M(1), 0);
        ktimer_advance(&m, start + M(1));
        return start + M(1) + S(2);
    }
    case STATE_SLEEP:
        ktimer_power_on(&m, T0);
        return T0 + CST_INACTIVITY_DELAY_MS + S(1);
    case STATE_OFF:
        ktimer_power_on(&m, T0);
        return T0 + CST_OFF_DELAY_MS + S(1);
    default:
        break;
    }
    TEST_FAIL_MESSAGE("état non prévu");
    return T0;
}

static int64_t make_state(ktimer_state_t s)
{
    int64_t t = make_state_at(s);
    ktimer_advance(&m, t); /* les échéances passées sont déjà traitées */
    return t;
}

/*
 * INK-60 : un état sans case pour un événement l'ignore. Les paires qui ont
 * une case, d'après la table d'EINK.md, section 14 (les autres tests vérifient
 * leur effet) ; pour les autres, la minuterie ne change pas d'un octet.
 */
static const unsigned HAS_ROW[STATE_COUNT][KEV_INPUT_COUNT] = {
    /*                      G+ G− R  M  P  rel */
    [STATE_ZERO]            = {1, 1, 1, 1, 1, 0}, /* G−, M : relancent le délai (ETA-33) */
    [STATE_SETTING]         = {1, 1, 1, 0, 0, 1},
    [STATE_STARTING]        = {1, 1, 1, 1, 1, 0},
    [STATE_LINKED_SETTING]  = {1, 1, 0, 0, 0, 1},
    [STATE_LINKED_STARTING] = {1, 1, 1, 1, 1, 0},
    [STATE_COUNTDOWN_PRECISE] = {1, 1, 1, 0, 0, 1},
    [STATE_COUNTDOWN]       = {1, 1, 1, 0, 0, 0},
    [STATE_REMINDER]        = {1, 1, 1, 1, 0, 0},
    [STATE_REMINDER_PRECISE] = {1, 1, 1, 1, 0, 1},
    [STATE_OVERRUN]         = {1, 1, 1, 1, 1, 0},
    /* INK-68 : seuls G+ (molette haut) et R réveillent */
    [STATE_SLEEP]           = {1, 0, 1, 0, 0, 0},
    /* ETA-30 : seul le bouton marche (R) rallume */
    [STATE_OFF]             = {0, 0, 1, 0, 0, 0},
};

static void test_INK_60_pairs_without_row_have_no_effect(void)
{
    for (int s = 0; s <= STATE_OFF; s++) {
        for (int e = 0; e < KEV_INPUT_COUNT; e++) {
            if (HAS_ROW[s][e]) {
                continue;
            }
            int64_t t = make_state((ktimer_state_t)s);
            TEST_ASSERT_EQUAL_INT(s, m.state);
            ktimer_t before = m;
            uint32_t signals = press((ktimer_event_t)e, t);
            char msg[64];
            snprintf(msg, sizeof msg, "état %d, événement %d", s, e);
            TEST_ASSERT_EQUAL_UINT32_MESSAGE(SIGNAL_NONE, signals, msg);
            TEST_ASSERT_EQUAL_MEMORY_MESSAGE(&before, &m, sizeof m, msg);
        }
    }
}

/* INK-60 : l'événement interne, passé à ktimer_event, est ignoré. */
static void test_INK_60_internal_events_are_not_inputs(void)
{
    int64_t t = make_state(STATE_COUNTDOWN);
    ktimer_t before = m;
    ktimer_event(&m, t, KEV_TOTAL_DUE, false);
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
}

/* INK-61 : le relâchement hors réglage n'a pas d'effet sur le décompte. */
static void test_INK_61_release_in_countdown_has_no_effect(void)
{
    int64_t t = make_state(STATE_COUNTDOWN);
    ktimer_t before = m;
    release(t);
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
}

/* ---- Dernier programme (DEM-07, CMD-09, INK-72, ETA-32) ------------------ */

/*
 * Un premier départ de 30 min avec rappel de 5 min, puis retour à ZÉRO (la
 * molette ramène la globale à zéro). Rend un instant en ZÉRO.
 */
static int64_t run_waffle_then_stop(void)
{
    int64_t start = start_countdown(M(30), M(5));
    press(KEV_TOTAL_DOWN, start + S(1)); /* suspend et règle */
    for (int i = 0; i < 1000 && m.total_ms > 0; i++) {
        press_kind(KEV_TOTAL_DOWN, start + S(1) + i, true);
    }
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    release(start + S(2));
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    return start + S(3);
}

/* DEM-07, INK-72 : en ZÉRO, P recharge le dernier programme (RÉGLAGE). */
static void test_DEM_07_CMD_09_INK_72_program_loaded_from_zero(void)
{
    int64_t t = run_waffle_then_stop();
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(30), m.program_total_ms);
    press(KEV_PROGRAM, t);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(M(30), m.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(5), m.interval_ms);
    /* INK-72 : au relâchement, la jauge part, puis le décompte (ETA-32). */
    release(t + 10);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    ktimer_advance(&m, t + 10 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_EQUAL_INT64(t + 10 + CST_START_DELAY_MS + M(30), m.end_ms);
}

/* INK-72 : en DÉMARRAGE (avant tout départ), P recharge le programme. */
static void test_INK_72_program_in_starting_replaces_values(void)
{
    ktimer_set_program(&m, M(30), M(5));
    tap(KEV_TOTAL_UP, T0);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    int64_t before = m.total_ms;
    TEST_ASSERT_TRUE(before != M(30));
    press(KEV_PROGRAM, T0 + S(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(M(30), m.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(5), m.interval_ms);
}

/* INK-72 : en DÉMARRAGE LIÉ aussi. */
static void test_INK_72_program_in_linked_starting(void)
{
    ktimer_set_program(&m, M(30), M(5));
    tap(KEV_REMINDER, T0);
    TEST_ASSERT_EQUAL(STATE_LINKED_STARTING, m.state);
    press(KEV_PROGRAM, T0 + S(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(M(30), m.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(5), m.interval_ms);
}

/* INK-72 : en DÉMARRAGE d'un décompte suspendu, P n'a pas d'effet. */
static void test_INK_72_program_ignored_when_countdown_suspended(void)
{
    ktimer_set_program(&m, M(30), M(5));
    int64_t start = start_countdown(M(10), M(1));
    press(KEV_TOTAL_UP, start + S(2)); /* suspend le décompte */
    release(start + S(2) + 10);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    TEST_ASSERT_TRUE(m.suspended);
    ktimer_t before = m;
    press(KEV_PROGRAM, start + S(3));
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
}

/* INK-72, ETA-32 : en DÉPASSEMENT, P arrête le chronomètre et recharge. */
static void test_INK_72_ETA_32_program_from_overrun(void)
{
    int64_t start = start_countdown(M(1), 0);
    ktimer_advance(&m, start + M(1) + S(3));
    TEST_ASSERT_EQUAL(STATE_OVERRUN, m.state);
    ktimer_set_program(&m, M(25), M(5));
    press(KEV_PROGRAM, start + M(1) + S(3));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_EQUAL_INT64(M(25), m.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(5), m.interval_ms);
    look(start + M(1) + S(4));
    TEST_ASSERT_FALSE(view.overrun_shown);
    TEST_ASSERT_FALSE(view.end_alert);
}

/* DEM-07 : sans programme mémorisé, P ramène à 00:00 / 00:00. */
static void test_DEM_07_program_without_stored_program(void)
{
    ktimer_state_t states[] = {STATE_ZERO, STATE_STARTING,
                               STATE_LINKED_STARTING, STATE_OVERRUN};
    for (size_t i = 0; i < sizeof states / sizeof states[0]; i++) {
        int64_t t = make_state(states[i]);
        ktimer_set_program(&m, 0, 0); /* aucun programme mémorisé */
        TEST_ASSERT_FALSE(m.program_valid);
        press(KEV_PROGRAM, t);
        TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
        TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
        TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
        /* Globale nulle : le relâchement ramène à ZÉRO (INK-72). */
        release(t + 10);
        TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    }
}

/* P n'a d'effet que dans ces quatre états ; ailleurs, la machine est inchangée. */
static void test_INK_72_program_elsewhere_has_no_effect(void)
{
    ktimer_state_t states[] = {STATE_SETTING, STATE_LINKED_SETTING,
                               STATE_COUNTDOWN_PRECISE, STATE_COUNTDOWN,
                               STATE_REMINDER, STATE_REMINDER_PRECISE,
                               STATE_SLEEP};
    for (size_t i = 0; i < sizeof states / sizeof states[0]; i++) {
        int64_t t = make_state(states[i]);
        ktimer_set_program(&m, M(30), M(5));
        ktimer_t before = m;
        uint32_t signals = press(KEV_PROGRAM, t);
        TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE, signals);
        TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
    }
}

/* DEM-07 : mémorisé au premier départ, signalé pour l'écriture en flash. */
static void test_DEM_07_program_stored_at_first_start(void)
{
    TEST_ASSERT_FALSE(m.program_valid);
    fixture_starting(&m, T0, M(30), M(5));
    uint32_t signals = ktimer_advance(&m, T0 + CST_START_DELAY_MS);
    TEST_ASSERT_TRUE(signals & SIGNAL_PROGRAM_CHANGED);
    TEST_ASSERT_TRUE(m.program_valid);
    TEST_ASSERT_EQUAL_INT64(M(30), m.program_total_ms);
    TEST_ASSERT_EQUAL_INT64(M(5), m.program_interval_ms);
}

/*
 * DEM-07 : pas à la reprise. Un réglage en décompte (MOD-05) suspend ; le
 * départ qui suit reprend le décompte et ne change pas le programme.
 */
static void test_DEM_07_program_not_stored_at_resume(void)
{
    int64_t start = start_countdown(M(30), M(5));
    TEST_ASSERT_EQUAL_INT64(M(30), m.program_total_ms);
    press(KEV_TOTAL_DOWN, start + S(2)); /* suspend et règle */
    release(start + S(2) + 10);
    TEST_ASSERT_TRUE(m.suspended);
    int64_t resumed = start + S(2) + 10 + CST_START_DELAY_MS;
    uint32_t signals = ktimer_advance(&m, resumed);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    TEST_ASSERT_FALSE(signals & SIGNAL_PROGRAM_CHANGED);
    TEST_ASSERT_EQUAL_INT64(M(30), m.program_total_ms);
    TEST_ASSERT_EQUAL_INT64(M(5), m.program_interval_ms);
}

/* DEM-07 : le programme est celui du réglage, rappel compris (PLG-04). */
static void test_DEM_07_program_keeps_reminder_set_at_start(void)
{
    fixture_starting(&m, T0, M(6), M(5));
    ktimer_advance(&m, T0 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL_INT64(M(5), m.program_interval_ms);
}

/* Même programme : pas de nouvelle écriture en flash (usure). */
static void test_DEM_07_unchanged_program_is_not_rewritten(void)
{
    fixture_starting(&m, T0, M(30), M(5));
    ktimer_advance(&m, T0 + CST_START_DELAY_MS);
    ktimer_t keep = m;
    fixture_starting(&m, T0 + H(2), M(30), M(5));
    m.program_valid = keep.program_valid;
    m.program_total_ms = keep.program_total_ms;
    m.program_interval_ms = keep.program_interval_ms;
    uint32_t signals = ktimer_advance(&m, T0 + H(2) + CST_START_DELAY_MS);
    TEST_ASSERT_FALSE(signals & SIGNAL_PROGRAM_CHANGED);
}

/* ERR-09 : le programme relu en flash au démarrage est celui de P. */
static void test_ERR_09_program_set_after_power_on(void)
{
    ktimer_power_on(&m, T0);
    TEST_ASSERT_FALSE(m.program_valid);
    ktimer_set_program(&m, M(45), M(10));
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    press(KEV_PROGRAM, T0 + S(1));
    TEST_ASSERT_EQUAL_INT64(M(45), m.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(10), m.interval_ms);
}

/*
 * INK-60, ERR-09 : l'état tient dans une structure copiable en mémoire RTC.
 * Copié à mi-décompte, il reprend à l'identique (dont suspendu, et temps
 * précis tenu).
 */
static void test_INK_60_state_survives_a_memory_copy(void)
{
    ktimer_state_t states[] = {STATE_COUNTDOWN, STATE_REMINDER,
                               STATE_STARTING, STATE_LINKED_STARTING,
                               STATE_OVERRUN, STATE_SLEEP};
    for (size_t i = 0; i < sizeof states / sizeof states[0]; i++) {
        int64_t t = make_state(states[i]);
        /* Un décompte suspendu, en cours de réglage, par-dessus. */
        if (states[i] == STATE_REMINDER) {
            press(KEV_REMINDER, t);
            release(t + 100);
            TEST_ASSERT_TRUE(m.suspended);
        }
        ktimer_t copy;
        memcpy(&copy, &m, sizeof copy);
        for (int64_t dt = 1; dt < M(12); dt += S(7) + 13) {
            ktimer_view_t a, b;
            memset(&a, 0, sizeof a); /* octets de remplissage */
            memset(&b, 0, sizeof b);
            ktimer_view(&m, t + dt, &a);
            ktimer_view(&copy, t + dt, &b);
            TEST_ASSERT_EQUAL_MEMORY(&a, &b, sizeof a);
            TEST_ASSERT_EQUAL_INT64(ktimer_next_wakeup(&m, t + dt),
                                    ktimer_next_wakeup(&copy, t + dt));
        }
        TEST_ASSERT_EQUAL_UINT32(ktimer_advance(&m, t + M(12)),
                                 ktimer_advance(&copy, t + M(12)));
        TEST_ASSERT_EQUAL_MEMORY(&m, &copy, sizeof m);
    }
}

/* ERR-09 : après une coupure, ZÉRO. */
static void test_ERR_09_state_after_power_loss(void)
{
    start_countdown(M(30), M(5));
    ktimer_power_on(&m, T0);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
}

/* ---- VEILLE (INK-68) ----------------------------------------------------- */

/* Un instant de la VEILLE atteinte depuis ZÉRO, avant l'arrêt (CST-12). */
#define IN_SLEEP (T0 + CST_INACTIVITY_DELAY_MS + M(10))

static void sleep_from_zero(void)
{
    ktimer_power_on(&m, T0);
    ktimer_advance(&m, T0 + CST_INACTIVITY_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
}

/* INK-68 : la molette haut réveille seulement : ZÉRO, rien n'est réglé. */
static void test_INK_68_wheel_up_wakes_without_setting(void)
{
    sleep_from_zero();
    TEST_ASSERT_EQUAL_INT64(T0 + CST_OFF_DELAY_MS,
                            ktimer_next_wakeup(&m, IN_SLEEP));
    press(KEV_TOTAL_UP, IN_SLEEP);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
    /* ZÉRO repart avec son délai d'inactivité (CST-02). */
    TEST_ASSERT_EQUAL_INT64(IN_SLEEP + CST_INACTIVITY_DELAY_MS,
                            ktimer_next_wakeup(&m, IN_SLEEP));
}

/* INK-68 : le bouton R réveille seulement, sans entrer dans le réglage lié. */
static void test_INK_68_reminder_button_wakes_without_linked_setting(void)
{
    sleep_from_zero();
    press(KEV_REMINDER, IN_SLEEP);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
}

/* INK-68 : après le réveil, le geste suivant agit normalement. */
static void test_INK_68_next_gesture_acts_after_wake(void)
{
    sleep_from_zero();
    press(KEV_TOTAL_UP, IN_SLEEP);
    release(IN_SLEEP + 50); /* inutile : l'appui de réveil est ignoré */
    press(KEV_TOTAL_UP, IN_SLEEP + S(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_TRUE(m.total_ms > 0);
}

/* INK-68 : G−, M, P et le relâchement ne réveillent pas (sans ligne). */
static void test_INK_68_other_actions_do_not_wake(void)
{
    sleep_from_zero();
    ktimer_event_t others[] = {KEV_TOTAL_DOWN, KEV_PUSH, KEV_PROGRAM,
                               KEV_RELEASED};
    for (size_t i = 0; i < sizeof others / sizeof others[0]; i++) {
        ktimer_t before = m;
        press(others[i], IN_SLEEP);
        TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
        TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
    }
}

/* INK-68 : la VEILLE atteinte depuis un dépassement se réveille de même. */
static void test_INK_68_wakes_from_sleep_after_overrun(void)
{
    int64_t start = start_countdown(M(1), 0);
    ktimer_advance(&m, start + M(1) + CST_END_GIVE_UP_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    TEST_ASSERT_TRUE(m.overrun_gave_up);
    press(KEV_REMINDER, start + M(1) + CST_END_GIVE_UP_DELAY_MS + M(10));
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_FALSE(m.overrun_gave_up);
}


/* ---- Arrêt (ETA-23, ETA-29, ETA-30, INK-69, INK-71) ---------------------- */

/*
 * ETA-29, CST-12 : l'arrêt vient CST-12 après la dernière action, délai de
 * ZÉRO compris (CST-02) : la VEILLE dure CST-12 - CST-02.
 */
static void test_ETA_29_CST_12_sleep_goes_off_30_min_after_last_action(void)
{
    sleep_from_zero();
    TEST_ASSERT_EQUAL_INT64(T0 + CST_OFF_DELAY_MS, m.limit_ms);
    ktimer_advance(&m, T0 + CST_OFF_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, T0 + CST_OFF_DELAY_MS));
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
    TEST_ASSERT_EQUAL_INT64(28 * MINUTE_MS,
                            CST_OFF_DELAY_MS - CST_INACTIVITY_DELAY_MS);
}

/*
 * ETA-29 : la relation entre les délais : changer CST-02 ne change pas
 * l'instant de l'arrêt, seulement la durée de la Veille. Ici : la minuterie
 * est réglée à la main avec un autre délai d'inactivité (limit_ms) ; l'arrêt
 * reste CST-12 après la dernière action.
 */
static void test_ETA_29_off_instant_is_independent_of_zero_delay(void)
{
    ktimer_power_on(&m, T0);
    m.limit_ms = T0 + 4 * MINUTE_MS; /* CST-02 portée à 4 min */
    ktimer_advance(&m, T0 + 4 * MINUTE_MS);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    /* fx_to_sleep calcule d'après CST_INACTIVITY_DELAY_MS : la Veille part de
     * l'échéance de ZÉRO, la constante donne la durée de la Veille. */
    TEST_ASSERT_EQUAL_INT64(T0 + 4 * MINUTE_MS + CST_OFF_DELAY_MS -
                                CST_INACTIVITY_DELAY_MS,
                            m.limit_ms);
}

/* ETA-29 : après un dépassement, CST-12 compte depuis l'échéance de la globale. */
static void test_ETA_29_off_delay_counts_from_end_after_overrun(void)
{
    int64_t start = start_countdown(M(1), 0);
    int64_t end = start + M(1);
    ktimer_advance(&m, end + CST_END_GIVE_UP_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    ktimer_advance(&m, end + CST_OFF_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    ktimer_advance(&m, end + CST_OFF_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
}

/* ETA-29 : un réveil tardif (minuterie de l'ESP32) atteint l'arrêt d'un coup. */
static void test_ETA_29_late_wakeup_reaches_off(void)
{
    sleep_from_zero();
    ktimer_advance(&m, T0 + H(5));
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
}

/* ETA-29 : le réveil de la VEILLE avant CST-12 annule l'arrêt. */
static void test_ETA_29_wake_before_delay_cancels_off(void)
{
    sleep_from_zero();
    press(KEV_REMINDER, IN_SLEEP);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    /* À l'ancienne échéance, la minuterie est repartie : pas d'arrêt. */
    ktimer_advance(&m, T0 + CST_OFF_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    TEST_ASSERT_EQUAL_INT64(IN_SLEEP + CST_OFF_DELAY_MS,
                            m.limit_ms);
}

/* ETA-23, INK-69 : à l'arrêt, « 00:00 », ni jauge ni rappel ; aucun réveil. */
static void test_ETA_23_INK_69_off_view_and_no_wakeup(void)
{
    int64_t t = make_state(STATE_OFF);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
    look(t);
    TEST_ASSERT_EQUAL(STATE_OFF, view.state);
    TEST_ASSERT_EQUAL_INT64(0, view.total_ms);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    TEST_ASSERT_FALSE(view.gauge_shown);
    TEST_ASSERT_FALSE(view.end_alert);
    TEST_ASSERT_FALSE(view.overrun_shown);
    TEST_ASSERT_EQUAL_INT64(KTIMER_NEVER, ktimer_next_wakeup(&m, t));
    /* Rien ne bouge avec le temps. */
    ktimer_t before = m;
    ktimer_advance(&m, t + H(48));
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
}

/* ETA-30 : le bouton marche (R) rallume : ZÉRO, rien n'est réglé. */
static void test_ETA_30_power_button_turns_on_to_zero(void)
{
    int64_t t = make_state(STATE_OFF);
    press(KEV_REMINDER, t + H(3));
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms); /* pas de réglage lié */
    TEST_ASSERT_EQUAL_INT64(t + H(3) + CST_INACTIVITY_DELAY_MS, m.limit_ms);
}

/* ETA-30, ERR-09 : l'arrêt ne garde que le dernier programme. */
static void test_ETA_30_ERR_09_off_keeps_only_last_program(void)
{
    int64_t start = start_countdown(M(1), M(1));
    TEST_ASSERT_TRUE(m.program_valid);
    ktimer_advance(&m, start + M(1) + CST_OFF_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
    TEST_ASSERT_TRUE(m.program_valid);
    TEST_ASSERT_EQUAL_INT64(M(1), m.program_total_ms);
    TEST_ASSERT_FALSE(m.overrun_gave_up);
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
}

/*
 * INK-71 : pas d'extinction manuelle ; seul l'arrêt automatique éteint. Un
 * bouton ne mène jamais à ARRÊT hors du délai de la VEILLE.
 */
static void test_INK_71_only_the_delay_leads_to_off(void)
{
    ktimer_event_t inputs[] = {KEV_TOTAL_UP, KEV_TOTAL_DOWN, KEV_REMINDER,
                               KEV_PUSH, KEV_PROGRAM, KEV_RELEASED};
    for (int s = 0; s < STATE_OFF; s++) {
        for (size_t e = 0; e < sizeof inputs / sizeof inputs[0]; e++) {
            int64_t t = make_state((ktimer_state_t)s);
            press(inputs[e], t);
            TEST_ASSERT_NOT_EQUAL(STATE_OFF, m.state);
        }
    }
}


/* ---- Arrêt par inactivité : CST-12 depuis la dernière interaction (ETA-33) -- */

/* ETA-33, cas a : allumé, rien touché : arrêt CST-12 après l'allumage. */
static void test_ETA_33_case_a_power_on_untouched(void)
{
    ktimer_power_on(&m, T0);
    ktimer_advance(&m, T0 + CST_OFF_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state); /* la Veille d'abord (CST-02) */
    ktimer_advance(&m, T0 + CST_OFF_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
}

/* ETA-33, cas a : la dernière commande relance le délai (ZÉRO atteint par ACQ-01). */
static void test_ETA_33_case_a_last_command_restarts_delay(void)
{
    int64_t start = start_countdown(M(10), 0);
    int64_t t = start + S(5); /* encore en précis : le réglage agit */
    press(KEV_TOTAL_DOWN, t); /* suspend le décompte et règle */
    for (uint32_t i = 1; i < 2000 && m.total_ms > 0; i++) {
        press_kind(KEV_TOTAL_DOWN, t, i > 0); /* ramène à zéro : ACQ-01 */
    }
    TEST_ASSERT_EQUAL_INT64(0, m.total_ms);
    release(t + 100);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    ktimer_advance(&m, t + 100 + CST_OFF_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    ktimer_advance(&m, t + 100 + CST_OFF_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
}

/* ETA-33, cas b : réglage abandonné à zéro : depuis le relâchement. */
static void test_ETA_33_case_b_setting_released_at_zero(void)
{
    press(KEV_TOTAL_UP, T0);
    press_kind(KEV_TOTAL_DOWN, T0 + 1000, true);
    int64_t t = T0 + 20000;
    release(t);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    ktimer_advance(&m, t + CST_OFF_DELAY_MS - 1);
    TEST_ASSERT_NOT_EQUAL(STATE_OFF, m.state);
    ktimer_advance(&m, t + CST_OFF_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
}

/* ETA-33, cas c : dépassement acquitté : depuis l'acquittement. */
static void test_ETA_33_case_c_overrun_acknowledged(void)
{
    int64_t start = start_countdown(M(1), 0);
    int64_t end = start + M(1);
    ktimer_advance(&m, end);
    int64_t t = end + M(5);
    press(KEV_PUSH, t);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    ktimer_advance(&m, t + CST_OFF_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    ktimer_advance(&m, t + CST_OFF_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
}

/* ETA-33, cas d : dépassement jamais acquitté : depuis l'échéance de la globale. */
static void test_ETA_33_case_d_overrun_never_acknowledged(void)
{
    int64_t start = start_countdown(M(1), 0);
    int64_t end = start + M(1);
    ktimer_advance(&m, end + CST_OFF_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    ktimer_advance(&m, end + CST_OFF_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
}

/* ETA-33, cas e : réveil de la Veille : l'arrêt prévu est annulé et repart. */
static void test_ETA_33_case_e_wake_cancels_planned_off(void)
{
    sleep_from_zero();
    int64_t wake = T0 + M(20);
    press(KEV_REMINDER, wake);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    ktimer_advance(&m, T0 + CST_OFF_DELAY_MS); /* l'ancien arrêt */
    TEST_ASSERT_NOT_EQUAL(STATE_OFF, m.state);
    ktimer_advance(&m, wake + CST_OFF_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_OFF, m.state);
}

/* ETA-33, cas f : jamais d'arrêt pendant un décompte, suspendu ou non. */
static void test_ETA_33_case_f_never_off_during_countdown(void)
{
    int64_t start = start_countdown(H(5), M(30));
    ktimer_advance(&m, start + H(4));
    TEST_ASSERT_NOT_EQUAL(STATE_OFF, m.state);
    TEST_ASSERT_NOT_EQUAL(STATE_SLEEP, m.state);
    /* Jusqu'à l'échéance : le dépassement (sonnerie), pas l'arrêt. */
    ktimer_advance(&m, start + H(5));
    TEST_ASSERT_EQUAL(STATE_OVERRUN, m.state);
}

/*
 * ETA-33 : en ZÉRO, toute commande est une interaction, même sans effet (G−,
 * M, appui long sur la molette) : elle relance le délai d'inactivité, et
 * l'arrêt reste CST-12 après elle.
 */
static void test_ETA_33_zero_commands_without_effect_restart_delay(void)
{
    ktimer_event_t inputs[] = {KEV_TOTAL_DOWN, KEV_PUSH};
    for (size_t i = 0; i < 2; i++) {
        ktimer_power_on(&m, T0);
        int64_t t = T0 + M(1);
        press(inputs[i], t);
        TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
        TEST_ASSERT_EQUAL_INT64(t + CST_INACTIVITY_DELAY_MS, m.limit_ms);
        ktimer_advance(&m, t + CST_OFF_DELAY_MS);
        TEST_ASSERT_EQUAL(STATE_OFF, m.state);
    }
    /* Répétition de la molette tenue après un retour à ZÉRO (ETA-27). */
    ktimer_power_on(&m, T0);
    press_kind(KEV_TOTAL_UP, T0 + M(1), true);
    TEST_ASSERT_EQUAL(STATE_ZERO, m.state);
    TEST_ASSERT_EQUAL_INT64(T0 + M(1) + CST_INACTIVITY_DELAY_MS, m.limit_ms);
}

/* ETA-33 : en Veille, une commande qui ne réveille pas ne relance pas le délai. */
static void test_ETA_33_non_waking_command_does_not_restart_delay(void)
{
    sleep_from_zero();
    int64_t limit = m.limit_ms;
    press(KEV_TOTAL_DOWN, IN_SLEEP);
    press(KEV_PROGRAM, IN_SLEEP);
    TEST_ASSERT_EQUAL(STATE_SLEEP, m.state);
    TEST_ASSERT_EQUAL_INT64(limit, m.limit_ms);
}

/* ---- Écran e-ink (docs/EINK.md) ----------------------------------------- */

/*
 * INK-30 : pas de clignotement pendant le délai de démarrage. Les valeurs
 * restent affichées, et les seuls réveils sont les crans de la jauge
 * (chaque seconde pleine depuis l'action) et la fin du délai.
 */
static void test_INK_30_no_blink_during_start_delay(void)
{
    fixture_starting(&m, T0, M(1), M(5));
    for (int64_t t = T0; t < T0 + CST_START_DELAY_MS; t += 100) {
        look(t);
        TEST_ASSERT_EQUAL(STATE_STARTING, view.state);
        TEST_ASSERT_EQUAL_INT64(M(1), view.total_ms);
        TEST_ASSERT_EQUAL(REMINDER_SET, view.reminder);
        TEST_ASSERT_EQUAL_INT64(M(5), view.reminder_ms);
        int64_t w = ktimer_next_wakeup(&m, t);
        TEST_ASSERT_EQUAL_INT64(0, (w - T0) % SECOND_MS);
    }
}

/* INK-40 : aucune LED : la vue n'en porte plus, l'alerte ne passe que par l'écran. */
static void test_INK_40_no_led_during_alerts(void)
{
    int64_t start_value = start_countdown(M(10), M(2));
    ktimer_advance(&m, start_value + M(2));
    for (int64_t t = start_value + M(2); t < start_value + M(3); t += 50) {
        look(t);
        TEST_ASSERT_TRUE(view.reminder_alert);
    }
    ktimer_advance(&m, start_value + M(10));
    for (int64_t t = start_value + M(10); t < start_value + M(11); t += 50) {
        look(t);
        TEST_ASSERT_TRUE(view.end_alert);
    }
}

/*
 * INK-42 : l'alerte inversée est fixe. Elle reste inversée sans réveil pour
 * changer de phase : l'e-ink la garde sans consommer.
 */
static void test_INK_42_inverted_alert_is_steady(void)
{
    int64_t start_value = start_countdown(M(10), M(2));
    int64_t alert = start_value + M(2);
    ktimer_advance(&m, alert);
    for (int64_t t = alert; t < alert + M(1); t += 50) {
        look(t);
        TEST_ASSERT_TRUE(view.reminder_alert && view.alert_inverted);
    }
    /* Prochain réveil : l'affichage de la globale, pas l'alerte. */
    look(alert + 1);
    int64_t wakeup = ktimer_next_wakeup(&m, alert + 1);
    TEST_ASSERT_TRUE(wakeup > alert + 1);
    look(wakeup);
    TEST_ASSERT_TRUE(view.reminder_alert && view.alert_inverted);

    int64_t end = start_value + M(10);
    ktimer_advance(&m, end);
    for (int64_t t = end; t < end + M(1); t += 50) {
        look(t);
        TEST_ASSERT_TRUE(view.end_alert && view.alert_inverted);
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ETA_01_power_on_is_zero);
    RUN_TEST(test_ETA_12_zero_sleeps_after_inactivity);
    RUN_TEST(test_ETA_10_ETA_11_INK_61_G_plus_sets_then_release_arms_delay);
    RUN_TEST(test_INK_62_gauge_hidden_while_held_then_empty_at_release);
    RUN_TEST(test_DEM_05_delay_counts_from_release);
    RUN_TEST(test_DEM_01_DEM_04_ETA_14_start_after_delay);
    RUN_TEST(test_DEM_03_action_restarts_delay_and_hides_gauge);
    RUN_TEST(test_REG_09_push_adds_30_min_after_turning_up);
    RUN_TEST(test_REG_09_push_removes_30_min_after_turning_down);
    RUN_TEST(test_REG_09_push_adds_without_previous_turn);
    RUN_TEST(test_REG_09_push_ignored_while_setting);
    RUN_TEST(test_REG_09_MOD_05_push_during_resume_gauge);
    RUN_TEST(test_ETA_13_ERR_01_total_back_to_zero_before_start);
    RUN_TEST(test_DEM_02_INK_32_INK_33_gauge_one_step_per_second);
    RUN_TEST(test_INK_36_gauge_wakes_up_every_second);
    RUN_TEST(test_INK_38_gauge_only_while_starting);
    RUN_TEST(test_DEM_04_late_wakeup);
    RUN_TEST(test_INK_63_R_from_zero_enters_linked_setting);
    RUN_TEST(test_INK_63_linked_next_doubles_total);
    RUN_TEST(test_INK_63_linked_start_launches_countdown);
    RUN_TEST(test_INK_63_after_last_interval_back_to_zero);
    RUN_TEST(test_INK_63_INK_64_G_leaves_linked_setting);
    RUN_TEST(test_INK_63_no_linked_entry_from_setting_at_zero);
    RUN_TEST(test_INK_63_no_linked_entry_elsewhere);
    RUN_TEST(test_INK_64_reminder_list_stops_below_total);
    RUN_TEST(test_REG_05_total_down_lowers_reminder);
    RUN_TEST(test_ERR_06_bounded_values);
    RUN_TEST(test_ETA_31_MOD_01_MOD_05_DEM_06_adjust_suspends_then_resumes);
    RUN_TEST(test_ETA_25_ACQ_01_total_to_zero_stops_all);
    RUN_TEST(test_MOD_06_reminder_restarts_from_resume);
    RUN_TEST(test_MOD_05_reminder_also_waits_for_resume);
    RUN_TEST(test_ECH_07_reminder_restart_beyond_end_goes_to_zero);
    RUN_TEST(test_ECH_07_resume_with_reminder_beyond_end);
    RUN_TEST(test_INK_14_INK_73_reveal_does_not_adjust_nor_suspend);
    RUN_TEST(test_INK_15_long_press_of_reveal_does_not_adjust);
    RUN_TEST(test_INK_65_precise_15_s_after_reveal_release);
    RUN_TEST(test_INK_73_R_with_reminder_off_adjusts_at_once);
    RUN_TEST(test_INK_73_R_with_partial_reminder_reveals);
    RUN_TEST(test_INK_73_precise_total_adjusts_at_once);
    RUN_TEST(test_ETA_22_ETA_24_ECH_02_ECH_09_end_of_countdown_starts_overrun);
    RUN_TEST(test_ECH_09_chronometer_starts_at_the_deadline);
    RUN_TEST(test_ECH_09_INK_67_chronometer_rounds_down);
    RUN_TEST(test_INK_67_chronometer_levels);
    RUN_TEST(test_INK_67_GEN_05_chronometer_wakeups);
    RUN_TEST(test_ETA_24_overrun_from_every_countdown_state);
    RUN_TEST(test_ACQ_10_ETA_26_ETA_27_any_action_returns_to_zero);
    RUN_TEST(test_ETA_27_held_wheel_does_not_adjust_after_overrun);
    RUN_TEST(test_ETA_28_ECH_09_CST_10_overrun_gives_up_to_sleep);
    RUN_TEST(test_ETA_28_sleep_after_zero_has_no_overrun_picture);
    RUN_TEST(test_ECH_01_ETA_15_reminder_deadline);
    RUN_TEST(test_ECH_01_reminder_deadline_during_precise_time);
    RUN_TEST(test_ECH_06_ERR_02_no_restart_without_ack);
    RUN_TEST(test_ECH_05_ETA_16_reminder_restarts_from_ack);
    RUN_TEST(test_ACQ_04_acknowledge_in_precise_reminder);
    RUN_TEST(test_ECH_03_ECH_04_end_during_reminder_alert);
    RUN_TEST(test_ECH_08_simultaneous_deadlines);
    RUN_TEST(test_ECH_08_late_wakeup_after_both_deadlines);
    RUN_TEST(test_ACQ_03_INK_73_adjust_during_reminder_alert);
    RUN_TEST(test_INK_73_reveal_during_reminder_alert);
    RUN_TEST(test_ACQ_02_MOD_04_reminder_to_zero_then_reactivated);
    RUN_TEST(test_ACQ_05_ERR_04_push_without_deadline);
    RUN_TEST(test_PLG_01_24_h_countdown);
    RUN_TEST(test_PLG_03_short_countdown);
    RUN_TEST(test_INK_01_INK_05_CST_08_total_levels);
    RUN_TEST(test_INK_05_CST_08_reminder_levels);
    RUN_TEST(test_INK_05_level_function);
    RUN_TEST(test_INK_04_reminder_never_coarser_than_total);
    RUN_TEST(test_INK_04_INK_74_precise_reminder_shares_the_seconds_of_total);
    RUN_TEST(test_INK_74_session_has_at_most_one_update_per_second);
    RUN_TEST(test_INK_06_levels_only_in_countdown);
    RUN_TEST(test_INK_10_INK_13_precise_at_start_then_level);
    RUN_TEST(test_INK_65_precise_15_s_after_resume);
    RUN_TEST(test_INK_16_GEN_05_wakeup_each_minute_at_minute_level);
    RUN_TEST(test_INK_16_wakeup_every_ten_seconds_at_tens_level);
    RUN_TEST(test_GEN_05_wakeup_each_second_at_precise_level);
    RUN_TEST(test_INK_05_GEN_05_wakeup_on_level_change);
    RUN_TEST(test_GEN_05_each_timer_contributes);
    RUN_TEST(test_INK_60_pairs_without_row_have_no_effect);
    RUN_TEST(test_INK_60_internal_events_are_not_inputs);
    RUN_TEST(test_INK_61_release_in_countdown_has_no_effect);
    RUN_TEST(test_DEM_07_CMD_09_INK_72_program_loaded_from_zero);
    RUN_TEST(test_INK_72_program_in_starting_replaces_values);
    RUN_TEST(test_INK_72_program_in_linked_starting);
    RUN_TEST(test_INK_72_program_ignored_when_countdown_suspended);
    RUN_TEST(test_INK_72_ETA_32_program_from_overrun);
    RUN_TEST(test_DEM_07_program_without_stored_program);
    RUN_TEST(test_INK_72_program_elsewhere_has_no_effect);
    RUN_TEST(test_DEM_07_program_stored_at_first_start);
    RUN_TEST(test_DEM_07_program_not_stored_at_resume);
    RUN_TEST(test_DEM_07_program_keeps_reminder_set_at_start);
    RUN_TEST(test_DEM_07_unchanged_program_is_not_rewritten);
    RUN_TEST(test_ERR_09_program_set_after_power_on);
    RUN_TEST(test_INK_60_state_survives_a_memory_copy);
    RUN_TEST(test_ERR_09_state_after_power_loss);
    RUN_TEST(test_INK_68_wheel_up_wakes_without_setting);
    RUN_TEST(test_INK_68_reminder_button_wakes_without_linked_setting);
    RUN_TEST(test_INK_68_next_gesture_acts_after_wake);
    RUN_TEST(test_INK_68_other_actions_do_not_wake);
    RUN_TEST(test_INK_68_wakes_from_sleep_after_overrun);
    RUN_TEST(test_ETA_29_CST_12_sleep_goes_off_30_min_after_last_action);
    RUN_TEST(test_ETA_29_off_instant_is_independent_of_zero_delay);
    RUN_TEST(test_ETA_29_off_delay_counts_from_end_after_overrun);
    RUN_TEST(test_ETA_29_late_wakeup_reaches_off);
    RUN_TEST(test_ETA_29_wake_before_delay_cancels_off);
    RUN_TEST(test_ETA_23_INK_69_off_view_and_no_wakeup);
    RUN_TEST(test_ETA_30_power_button_turns_on_to_zero);
    RUN_TEST(test_ETA_30_ERR_09_off_keeps_only_last_program);
    RUN_TEST(test_INK_71_only_the_delay_leads_to_off);
    RUN_TEST(test_ETA_33_case_a_power_on_untouched);
    RUN_TEST(test_ETA_33_case_a_last_command_restarts_delay);
    RUN_TEST(test_ETA_33_case_b_setting_released_at_zero);
    RUN_TEST(test_ETA_33_case_c_overrun_acknowledged);
    RUN_TEST(test_ETA_33_case_d_overrun_never_acknowledged);
    RUN_TEST(test_ETA_33_case_e_wake_cancels_planned_off);
    RUN_TEST(test_ETA_33_case_f_never_off_during_countdown);
    RUN_TEST(test_ETA_33_zero_commands_without_effect_restart_delay);
    RUN_TEST(test_ETA_33_non_waking_command_does_not_restart_delay);
    RUN_TEST(test_INK_30_no_blink_during_start_delay);
    RUN_TEST(test_INK_40_no_led_during_alerts);
    RUN_TEST(test_INK_42_inverted_alert_is_steady);
    RUN_TEST(test_REG_07_R_without_interval_does_nothing_in_countdown);
    RUN_TEST(test_REG_07_R_cancels_running_reminder_without_suspending);
    RUN_TEST(test_REG_07_R_acknowledges_and_cancels_reminder_alert);
    RUN_TEST(test_REG_07_R_without_interval_in_setting_and_starting);
    RUN_TEST(test_REG_07_threshold_is_smallest_interval);
    RUN_TEST(test_INK_75_gray_starts_with_the_second_that_shows_01_00);
    RUN_TEST(test_INK_75_unavailable_only_where_R_has_no_effect);
    return UNITY_END();
}
