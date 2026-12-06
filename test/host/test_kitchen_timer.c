/*
 * Tests du composant minuterie : ETA, DEM, ECH, MOD, ACQ, ERR de SPEC.md, et
 * les besoins de docs/EINK.md qui en dépendent (niveaux d'affichage INK-01 à
 * INK-17, INK-30, INK-40, INK-42).
 * Le temps est simulé : chaque test fixe lui-même « maintenant ».
 */
#include "constants.h"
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

static void look(int64_t t) { ktimer_view(&m, t, &view); }

/* Règle la globale (et le rappel) à T0, puis laisse démarrer. */
static int64_t start_countdown(int64_t total, int64_t reminder)
{
    ktimer_set_total(&m, T0, total);
    if (reminder > 0) {
        ktimer_set_reminder(&m, T0, reminder);
    }
    int64_t start_value = T0 + CST_START_DELAY_MS;
    ktimer_advance(&m, start_value);
    TEST_ASSERT_EQUAL(STATE_RUNNING, m.state);
    return start_value;
}

/* ---- États et transitions ----------------------------------------------- */

static void test_ETA_01_initial_state_idle(void)
{
    TEST_ASSERT_EQUAL(STATE_IDLE, m.state);
    TEST_ASSERT_EQUAL_INT64(KTIMER_NEVER, ktimer_next_wakeup(&m, T0));
}

static void test_ETA_10_ETA_11_setting_then_imminent_start(void)
{
    ktimer_set_total(&m, T0, M(10));
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    look(T0);
    TEST_ASSERT_EQUAL_INT64(M(10), view.total_ms);
}

static void test_ETA_10_reminder_alone_opens_setting(void)
{
    ktimer_set_reminder(&m, T0, M(5));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    look(T0);
    TEST_ASSERT_EQUAL(REMINDER_SET, view.reminder);
    TEST_ASSERT_EQUAL_INT64(M(5), view.reminder_ms);
}

/* ETA-12, ERR-01 : globale nulle, pas de démarrage, veille après CST-02. */
static void test_ETA_12_ERR_01_zero_total_back_to_idle(void)
{
    ktimer_set_reminder(&m, T0, M(5));
    int64_t limit = T0 + CST_INACTIVITY_DELAY_MS;
    TEST_ASSERT_EQUAL_INT64(limit, ktimer_next_wakeup(&m, T0));
    ktimer_advance(&m, limit - 1);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    ktimer_advance(&m, limit);
    TEST_ASSERT_EQUAL(STATE_IDLE, m.state);
}

/* Ramener la globale à 0 pendant le démarrage imminent : plus de démarrage. */
static void test_ETA_13_total_back_to_zero_before_start(void)
{
    ktimer_set_total(&m, T0, S(5));
    ktimer_set_total(&m, T0 + 500, 0);
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    ktimer_advance(&m, T0 + S(10));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
}

/* DEM-01, DEM-04, ETA-14 : démarrage CST-01 après la dernière action. */
static void test_DEM_01_DEM_04_ETA_14_start_after_delay(void)
{
    ktimer_set_total(&m, T0, M(1));
    ktimer_advance(&m, T0 + CST_START_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    ktimer_advance(&m, T0 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_RUNNING, m.state);
    TEST_ASSERT_EQUAL_INT64(T0 + CST_START_DELAY_MS + M(1), m.end_ms);
}

/* DEM-03, ETA-13 : toute action pendant le délai le recommence. */
static void test_DEM_03_action_restarts_delay(void)
{
    ktimer_set_total(&m, T0, M(1));
    ktimer_set_total(&m, T0 + S(2), M(2));
    ktimer_advance(&m, T0 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    ktimer_set_reminder(&m, T0 + S(4), M(1));
    ktimer_advance(&m, T0 + S(4) + CST_START_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    ktimer_advance(&m, T0 + S(4) + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_RUNNING, m.state);
}

/*
 * DEM-02, INK-32, INK-33 : la jauge de démarrage gagne un cran par seconde ;
 * pleine, elle compte un cran de moins que de secondes (3 crans pour 4 s) et
 * le reste pendant la dernière seconde du délai.
 */
static void test_DEM_02_INK_32_INK_33_gauge_one_step_per_second(void)
{
    ktimer_set_total(&m, T0, M(1));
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
    ktimer_set_total(&m, T0, M(1));
    TEST_ASSERT_EQUAL_INT64(T0 + S(1), ktimer_next_wakeup(&m, T0));
    TEST_ASSERT_EQUAL_INT64(T0 + S(2), ktimer_next_wakeup(&m, T0 + S(1)));
    TEST_ASSERT_EQUAL_INT64(T0 + S(3), ktimer_next_wakeup(&m, T0 + 2500));
    /* Pleine : le prochain réveil est le départ. */
    TEST_ASSERT_EQUAL_INT64(T0 + CST_START_DELAY_MS,
                            ktimer_next_wakeup(&m, T0 + S(3)));
}

/*
 * INK-35, DEM-03 : toute action vide la jauge, qui se remplit de nouveau
 * depuis la dernière action (globale ou rappel).
 */
static void test_INK_35_DEM_03_action_empties_gauge(void)
{
    ktimer_set_total(&m, T0, M(1));
    look(T0 + S(2) + 500);
    TEST_ASSERT_EQUAL_INT(2, view.gauge_filled);
    ktimer_set_total(&m, T0 + S(2) + 500, M(2));
    look(T0 + S(2) + 500);
    TEST_ASSERT_EQUAL_INT(0, view.gauge_filled);
    TEST_ASSERT_EQUAL_INT64(T0 + S(3) + 500,
                            ktimer_next_wakeup(&m, T0 + S(2) + 500));
    look(T0 + S(5) + 500);
    TEST_ASSERT_EQUAL_INT(3, view.gauge_filled);
    ktimer_set_reminder(&m, T0 + S(5) + 600, M(5));
    look(T0 + S(5) + 600);
    TEST_ASSERT_EQUAL(STATE_STARTING, view.state);
    TEST_ASSERT_EQUAL_INT(0, view.gauge_filled);
}

/*
 * INK-37 : pas de jauge hors du Démarrage imminent ; elle disparaît quand
 * le décompte démarre. INK-38, ERR-01 : globale à zéro, pas de démarrage,
 * donc pas de jauge.
 */
static void test_INK_37_INK_38_gauge_only_while_starting(void)
{
    look(T0);
    TEST_ASSERT_FALSE(view.gauge_shown); /* Veille */
    ktimer_set_total(&m, T0, M(1));
    look(T0 + CST_START_DELAY_MS - 1);
    TEST_ASSERT_TRUE(view.gauge_shown);
    look(T0 + CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_RUNNING, view.state);
    TEST_ASSERT_FALSE(view.gauge_shown);
    TEST_ASSERT_EQUAL_INT(0, view.gauge_filled);

    ktimer_init(&m);
    ktimer_set_total(&m, T0, 0);
    look(T0 + S(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, view.state);
    TEST_ASSERT_FALSE(view.gauge_shown);
}

/* Un réveil tardif ne décale pas le départ (DEM-04). */
static void test_DEM_04_late_wakeup(void)
{
    ktimer_set_total(&m, T0, M(1));
    ktimer_advance(&m, T0 + S(10));
    TEST_ASSERT_EQUAL(STATE_RUNNING, m.state);
    look(T0 + S(10));
    TEST_ASSERT_EQUAL_INT64(M(1) - S(10) + CST_START_DELAY_MS,
                            view.total_ms);
}

/* ETA-17, ECH-02 : sonnerie de fin, alerte de fin, Terminé, « 00:00 ». */
static void test_ETA_17_ECH_02_ETA_07_end_of_countdown(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, start_value + M(1) - 1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + M(1)));
    TEST_ASSERT_EQUAL(STATE_FINISHED, m.state);
    look(start_value + M(1));
    TEST_ASSERT_TRUE(view.end_alert);
    TEST_ASSERT_EQUAL_INT64(0, view.total_ms);
    /* Une seule sonnerie (GEN-04). */
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, start_value + M(2)));
}

/* ETA-18, ACQ-01 : globale ramenée à zéro en décompte, tout est acquitté. */
static void test_ETA_18_ACQ_01_total_to_zero_stops_all(void)
{
    int64_t start_value = start_countdown(M(10), M(1));
    ktimer_advance(&m, start_value + M(1));
    TEST_ASSERT_TRUE(m.reminder_alert);
    ktimer_set_total(&m, start_value + M(1) + S(5), 0);
    TEST_ASSERT_EQUAL(STATE_IDLE, m.state);
    TEST_ASSERT_FALSE(m.reminder_alert);
    TEST_ASSERT_FALSE(m.end_alert);
}

/* ETA-19, ACQ-04 : le bouton acquitte la fin et renvoie en Veille. */
static void test_ETA_19_ACQ_04_acknowledge_end(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    ktimer_advance(&m, start_value + M(1));
    ktimer_acknowledge(&m, start_value + M(1) + S(3));
    TEST_ASSERT_EQUAL(STATE_IDLE, m.state);
    TEST_ASSERT_FALSE(m.end_alert);
}

/* ETA-20, OUV-07 : en Terminé, régler acquitte la fin et commence un réglage. */
static void test_ETA_20_OUV_07_adjust_when_finished(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    ktimer_advance(&m, start_value + M(1));
    ktimer_set_total(&m, start_value + M(1) + S(2), S(5));
    TEST_ASSERT_EQUAL(STATE_STARTING, m.state);
    TEST_ASSERT_FALSE(m.end_alert);
    TEST_ASSERT_EQUAL_INT64(S(5), m.total_ms);
}

static void test_ETA_20_OUV_07_reminder_when_finished(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    ktimer_advance(&m, start_value + M(1));
    ktimer_set_reminder(&m, start_value + M(1) + S(2), M(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, m.state);
    TEST_ASSERT_FALSE(m.end_alert);
}

/* ETA-21, ERR-03 : alerte de fin abandonnée après CST-10. */
static void test_ETA_21_ERR_03_end_alert_gives_up(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    int64_t end = start_value + M(1);
    ktimer_advance(&m, end);
    TEST_ASSERT_TRUE(ktimer_next_wakeup(&m, end + 1) <=
                     end + CST_END_GIVE_UP_DELAY_MS);
    ktimer_advance(&m, end + CST_END_GIVE_UP_DELAY_MS - 1);
    TEST_ASSERT_EQUAL(STATE_FINISHED, m.state);
    ktimer_advance(&m, end + CST_END_GIVE_UP_DELAY_MS);
    TEST_ASSERT_EQUAL(STATE_IDLE, m.state);
    TEST_ASSERT_FALSE(m.end_alert);
}

/* ---- Échéances ---------------------------------------------------------- */

/* ECH-01, ETA-15 : sonnerie de rappel une fois, puis alerte persistante. */
static void test_ECH_01_ETA_15_reminder_deadline(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, start_value + M(5) - 1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING,
                             ktimer_advance(&m, start_value + M(5)));
    TEST_ASSERT_EQUAL(STATE_RUNNING, m.state);
    look(start_value + M(6));
    TEST_ASSERT_TRUE(view.reminder_alert);
    TEST_ASSERT_EQUAL(REMINDER_ALERT, view.reminder);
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
    TEST_ASSERT_TRUE(m.reminder_alert);
}

/* ECH-05, ETA-16 : le rappel repart de l'acquittement. */
static void test_ECH_05_ETA_16_reminder_restarts_from_ack(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_advance(&m, start_value + M(5));
    int64_t ack = start_value + M(5) + S(47);
    ktimer_acknowledge(&m, ack);
    TEST_ASSERT_FALSE(m.reminder_alert);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                             ktimer_advance(&m, ack + M(5) - 1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING,
                             ktimer_advance(&m, ack + M(5)));
}

/* ECH-03, ECH-04, ERR-02 : la fin sonne même avec une alerte de rappel ;
 * elle éteint l'alerte de rappel et arrête le rappel. */
static void test_ECH_03_ECH_04_end_during_reminder_alert(void)
{
    int64_t start_value = start_countdown(M(10), M(3));
    ktimer_advance(&m, start_value + M(3));
    TEST_ASSERT_TRUE(m.reminder_alert);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + M(10)));
    TEST_ASSERT_EQUAL(STATE_FINISHED, m.state);
    TEST_ASSERT_FALSE(m.reminder_alert);
    TEST_ASSERT_TRUE(m.end_alert);
    look(start_value + M(10));
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
}

/* ECH-07 : rappel suivant après la fin : plus d'échéance de rappel. */
static void test_ECH_07_reminder_after_end(void)
{
    int64_t start_value = start_countdown(M(10), M(4));
    ktimer_advance(&m, start_value + M(4));
    ktimer_acknowledge(&m, start_value + M(7)); /* prochain à 11 min > 10 min */
    look(start_value + M(8));
    TEST_ASSERT_EQUAL(REMINDER_SPENT, view.reminder);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + M(11)));
}

/* ECH-08 : échéances simultanées : seule la globale sonne. */
static void test_ECH_08_simultaneous_deadlines(void)
{
    int64_t start_value = start_countdown(M(10), M(5));
    ktimer_advance(&m, start_value + M(5));
    ktimer_acknowledge(&m, start_value + M(5)); /* prochain rappel à 10 min */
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

/* ---- Modifications en cours de décompte --------------------------------- */

/* MOD-01, MOD-03 : la globale modifie le temps restant ; pas de redémarrage. */
static void test_MOD_01_MOD_03_change_total(void)
{
    int64_t start_value = start_countdown(M(30), 0);
    ktimer_set_total(&m, start_value + M(10), M(25));
    TEST_ASSERT_EQUAL(STATE_RUNNING, m.state);
    look(start_value + M(10));
    TEST_ASSERT_EQUAL_INT64(M(25), view.total_ms);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_END_RING,
                             ktimer_advance(&m, start_value + M(35)));
}

/* Raccourcir la globale sous le prochain rappel : ECH-07 s'applique. */
static void test_MOD_01_ECH_07_shorten_below_reminder(void)
{
    int64_t start_value = start_countdown(M(30), M(10));
    ktimer_set_total(&m, start_value + M(2), M(5));
    look(start_value + M(3));
    TEST_ASSERT_EQUAL(REMINDER_SPENT, view.reminder);
    /* Rallonger rend le rappel à nouveau possible. */
    ktimer_set_total(&m, start_value + M(3), M(20));
    look(start_value + M(4));
    TEST_ASSERT_EQUAL(REMINDER_RUNNING, view.reminder);
    TEST_ASSERT_EQUAL_INT64(M(6), view.reminder_ms);
}

/* MOD-02 (lecture retenue pour OUV-02) : nouvel intervalle depuis maintenant. */
static void test_MOD_02_OUV_02_change_reminder(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_set_reminder(&m, start_value + M(2), M(10));
    look(start_value + M(2));
    TEST_ASSERT_EQUAL_INT64(M(10), view.reminder_ms);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING,
                             ktimer_advance(&m, start_value + M(12)));
}

/* ACQ-02 : rappel ramené à zéro : acquitte et désactive. */
static void test_ACQ_02_reminder_to_zero(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_advance(&m, start_value + M(5));
    ktimer_set_reminder(&m, start_value + M(6), 0);
    TEST_ASSERT_FALSE(m.reminder_alert);
    look(start_value + M(6));
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    for (int i = 7; i < 30; i++) {
        TEST_ASSERT_EQUAL_UINT32(SIGNAL_NONE,
                                 ktimer_advance(&m, start_value + M(i)));
    }
}

/* ACQ-03, OUV-01 : modifier le rappel pendant son alerte vaut acquittement. */
static void test_ACQ_03_OUV_01_change_acknowledges(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_advance(&m, start_value + M(5));
    ktimer_set_reminder(&m, start_value + M(6), M(2));
    TEST_ASSERT_FALSE(m.reminder_alert);
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING,
                             ktimer_advance(&m, start_value + M(8)));
}

/* Modifier la globale n'acquitte pas l'alerte de rappel (autre minuterie). */
static void test_ACQ_03_total_does_not_acknowledge_reminder(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_advance(&m, start_value + M(5));
    ktimer_set_total(&m, start_value + M(6), M(20));
    TEST_ASSERT_TRUE(m.reminder_alert);
}

/* MOD-04, OUV-08 : après ACQ-02, on peut réactiver le rappel. */
static void test_MOD_04_OUV_08_reactivate_reminder(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_set_reminder(&m, start_value + M(1), 0);
    ktimer_set_reminder(&m, start_value + M(2), M(1));
    TEST_ASSERT_EQUAL_UINT32(SIGNAL_REMINDER_RING,
                             ktimer_advance(&m, start_value + M(3)));
}

/* ---- Acquittement par le bouton ----------------------------------------- */

/* ACQ-05, ERR-04 : appui sans échéance en attente : aucun effet. */
static void test_ACQ_05_ERR_04_push_without_deadline(void)
{
    ktimer_acknowledge(&m, T0);
    TEST_ASSERT_EQUAL(STATE_IDLE, m.state);

    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_t before = m;
    ktimer_acknowledge(&m, start_value + M(1));
    TEST_ASSERT_EQUAL_MEMORY(&before, &m, sizeof m);
}

/* ERR-06 : au-delà des plages, la valeur reste bornée. */
static void test_ERR_06_bounded_values(void)
{
    ktimer_set_total(&m, T0, H(30));
    TEST_ASSERT_EQUAL_INT64(CST_TOTAL_MAX_MS, m.total_ms);
    ktimer_set_reminder(&m, T0, H(3));
    TEST_ASSERT_EQUAL_INT64(H(1), m.interval_ms);
    TEST_ASSERT_EQUAL_INT64(CST_REMINDER_MAX_MS, m.interval_ms);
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

/* ---- Niveaux d'affichage et réveils (GEN-05, MAT-04, docs/EINK.md) ---- */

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
 * INK-04, INK-17 : globale précise, rappel décalé d'une demi-seconde sur la
 * grille de la globale (acquitté 500 ms après l'échéance) : le rappel, en
 * précis, réveille à ses propres changements de seconde.
 */
static void test_INK_04_INK_17_precise_reminder_wakes_on_its_own_seconds(void)
{
    int64_t start_value = start_countdown(M(3), M(1));
    ktimer_advance(&m, start_value + M(1));
    ktimer_acknowledge(&m, start_value + M(1) + 500);
    int64_t t = start_value + M(1) + S(1); /* globale 1:59 */
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    TEST_ASSERT_EQUAL_INT64(t + 500, ktimer_next_wakeup(&m, t));
    TEST_ASSERT_EQUAL_INT64(t + S(1), ktimer_next_wakeup(&m, t + 500));
}

/*
 * INK-06 : niveaux partiels seulement en Décompte. Réglage, Démarrage
 * imminent et Terminé sont en précis ; un rappel à l'arrêt, consommé
 * (ECH-07) ou en alerte n'a pas de niveau partiel.
 */
static void test_INK_06_levels_only_in_countdown(void)
{
    ktimer_set_reminder(&m, T0, M(30));
    look(T0);
    TEST_ASSERT_EQUAL(STATE_SETTING, view.state);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    ktimer_set_total(&m, T0, H(1));
    look(T0 + S(1));
    TEST_ASSERT_EQUAL(STATE_STARTING, view.state);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);

    /* Rappel en alerte, puis rappel à l'arrêt, globale en minute. */
    int64_t start_value = T0 + CST_START_DELAY_MS;
    ktimer_advance(&m, start_value + M(30));
    look(start_value + M(30) + S(1));
    TEST_ASSERT_EQUAL(REMINDER_ALERT, view.reminder);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    ktimer_set_reminder(&m, start_value + M(31), 0);
    look(start_value + M(31) + CST_FULL_DISPLAY_AFTER_ADJUST_MS);
    TEST_ASSERT_EQUAL(REMINDER_OFF, view.reminder);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);

    /* Rappel consommé : prochaine échéance après la fin. */
    ktimer_init(&m);
    start_value = start_countdown(M(30), M(20));
    ktimer_advance(&m, start_value + M(20));
    ktimer_acknowledge(&m, start_value + M(20));
    look(start_value + M(21));
    TEST_ASSERT_EQUAL(REMINDER_SPENT, view.reminder);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);

    /* Terminé. */
    ktimer_advance(&m, start_value + M(30));
    look(start_value + M(30) + S(1));
    TEST_ASSERT_EQUAL(STATE_FINISHED, view.state);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
}

/*
 * INK-10, INK-13 : précis sur les deux minuteries pendant les 15 premières
 * secondes du décompte, puis chaque minuterie reprend son niveau.
 */
static void test_INK_10_INK_13_precise_at_start_then_level(void)
{
    int64_t start_value = start_countdown(H(1), M(15));
    look(start_value);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    look(start_value + CST_FULL_DISPLAY_AT_START_MS - 1);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    look(start_value + CST_FULL_DISPLAY_AT_START_MS);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.reminder_level);
    /* Réveil pour reprendre le niveau. */
    TEST_ASSERT_EQUAL_INT64(start_value + CST_FULL_DISPLAY_AT_START_MS,
                            ktimer_next_wakeup(
                                &m, start_value + CST_FULL_DISPLAY_AT_START_MS -
                                        1));
}

/* INK-13 : montrer les secondes sans régler, puis retour au niveau. */
static void test_INK_13_reveal_without_adjusting(void)
{
    int64_t start_value = start_countdown(H(1), 0);
    int64_t t = start_value + M(1);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    int64_t end = m.end_ms;
    ktimer_reveal(&m, t);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL_INT64(end, m.end_ms);
    look(t + CST_FULL_DISPLAY_AFTER_ADJUST_MS);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
}

/*
 * INK-13 : après un réglage pendant le décompte, les secondes, puis retour
 * au niveau à la fin du délai, avec un réveil pour cela.
 */
static void test_INK_13_back_to_level_after_adjust(void)
{
    int64_t start_value = start_countdown(H(1), 0);
    int64_t t = start_value + M(1);
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    ktimer_set_total(&m, t, M(62));
    look(t);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    /* Réveil chaque seconde, puis retour au niveau. */
    TEST_ASSERT_EQUAL_INT64(t + S(1), ktimer_next_wakeup(&m, t + 1));
    TEST_ASSERT_EQUAL_INT64(t + CST_FULL_DISPLAY_AFTER_ADJUST_MS,
                            ktimer_next_wakeup(
                                &m, t + CST_FULL_DISPLAY_AFTER_ADJUST_MS - 1));
    look(t + CST_FULL_DISPLAY_AFTER_ADJUST_MS);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    /* Pareil pour un réglage du rappel. */
    ktimer_set_reminder(&m, t + S(20), M(15));
    look(t + S(20));
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    look(t + S(20) + CST_FULL_DISPLAY_AFTER_ADJUST_MS);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.reminder_level);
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
 * INK-17 : réveil au changement de niveau, de minute à dizaine (globale à
 * 20:00) et de dizaine à précis (globale à 2:00, rappel à 0:20).
 */
static void test_INK_17_wakeup_on_level_change(void)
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
 * INK-17 : chaque minuterie contribue à son rythme. Globale en minute
 * (prochain changement dans 41 s), rappel en dizaine (dans 1 s).
 */
static void test_INK_17_each_timer_contributes(void)
{
    int64_t start_value = start_countdown(H(1), M(5));
    /* Rappel 4:40 « 04:4- » ; « 04:3- » à 4:39. */
    TEST_ASSERT_EQUAL_INT64(start_value + S(21),
                            ktimer_next_wakeup(&m, start_value + S(20)));
    /* Sans rappel, seule la globale : « 58:-- » à 58:59. */
    ktimer_set_reminder(&m, start_value + S(20), 0);
    TEST_ASSERT_EQUAL_INT64(start_value + M(1) + S(1),
                            ktimer_next_wakeup(
                                &m, start_value + S(20) +
                                        CST_FULL_DISPLAY_AFTER_ADJUST_MS));
}

/* GEN-05 : pendant une alerte, réveil pour l'éclat de la LED (CST-06). */
static void test_GEN_05_CST_06_wakeup_for_led_flashes(void)
{
    if (!CST_ALERT_LED) {
        TEST_IGNORE_MESSAGE("LED désactivée dans les constantes");
    }
    int64_t start_value = start_countdown(M(1), 0);
    ktimer_advance(&m, start_value + M(1));
    TEST_ASSERT_EQUAL_INT64(start_value + M(1) + CST_ALERT_LED_PERIOD_MS,
                            ktimer_next_wakeup(&m, start_value + M(1) + 1));
    look(start_value + M(1) + CST_ALERT_LED_PERIOD_MS);
    TEST_ASSERT_TRUE(view.led_flash);
    look(start_value + M(1) + CST_ALERT_LED_PERIOD_MS + CST_ALERT_LED_FLASH_MS);
    TEST_ASSERT_FALSE(view.led_flash);
}

/* ERR-08 : l'état initial est la Veille, rien n'est conservé. */
static void test_ERR_08_state_after_power_loss(void)
{
    start_countdown(M(30), M(5));
    ktimer_init(&m);
    TEST_ASSERT_EQUAL(STATE_IDLE, m.state);
    TEST_ASSERT_EQUAL_INT64(0, m.interval_ms);
}

/* ---- Écran e-ink (docs/EINK.md) ----------------------------------------- */

/*
 * INK-30 : pas de clignotement pendant le délai de démarrage. Les valeurs
 * restent affichées, et les seuls réveils sont les crans de la jauge
 * (chaque seconde pleine depuis l'action) et la fin du délai.
 */
static void test_INK_30_no_blink_during_start_delay(void)
{
    ktimer_set_reminder(&m, T0, M(5));
    ktimer_set_total(&m, T0, M(1));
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

/* INK-40 : la LED n'est pas utilisée, ni aux rappels ni à la fin. */
static void test_INK_40_no_led_during_alerts(void)
{
    TEST_ASSERT_FALSE(CST_ALERT_LED);
    int64_t start_value = start_countdown(M(10), M(2));
    ktimer_advance(&m, start_value + M(2));
    for (int64_t t = start_value + M(2); t < start_value + M(3); t += 50) {
        look(t);
        TEST_ASSERT_TRUE(view.reminder_alert);
        TEST_ASSERT_FALSE(view.led_flash);
    }
    ktimer_advance(&m, start_value + M(10));
    for (int64_t t = start_value + M(10); t < start_value + M(11); t += 50) {
        look(t);
        TEST_ASSERT_TRUE(view.end_alert);
        TEST_ASSERT_FALSE(view.led_flash);
    }
}

/*
 * INK-42 : l'alerte inversée est fixe. Elle reste inversée sans réveil pour
 * changer de phase : l'e-ink la garde sans consommer.
 */
static void test_INK_42_inverted_alert_is_steady(void)
{
    TEST_ASSERT_EQUAL_INT64(0, CST_REMINDER_ALERT_PERIOD_MS);
    TEST_ASSERT_EQUAL_INT64(0, CST_END_ALERT_PERIOD_MS);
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
    RUN_TEST(test_INK_30_no_blink_during_start_delay);
    RUN_TEST(test_INK_40_no_led_during_alerts);
    RUN_TEST(test_INK_42_inverted_alert_is_steady);
    RUN_TEST(test_ETA_01_initial_state_idle);
    RUN_TEST(test_ETA_10_ETA_11_setting_then_imminent_start);
    RUN_TEST(test_ETA_10_reminder_alone_opens_setting);
    RUN_TEST(test_ETA_12_ERR_01_zero_total_back_to_idle);
    RUN_TEST(test_ETA_13_total_back_to_zero_before_start);
    RUN_TEST(test_DEM_01_DEM_04_ETA_14_start_after_delay);
    RUN_TEST(test_DEM_03_action_restarts_delay);
    RUN_TEST(test_DEM_02_INK_32_INK_33_gauge_one_step_per_second);
    RUN_TEST(test_INK_36_gauge_wakes_up_every_second);
    RUN_TEST(test_INK_35_DEM_03_action_empties_gauge);
    RUN_TEST(test_INK_37_INK_38_gauge_only_while_starting);
    RUN_TEST(test_DEM_04_late_wakeup);
    RUN_TEST(test_ETA_17_ECH_02_ETA_07_end_of_countdown);
    RUN_TEST(test_ETA_18_ACQ_01_total_to_zero_stops_all);
    RUN_TEST(test_ETA_19_ACQ_04_acknowledge_end);
    RUN_TEST(test_ETA_20_OUV_07_adjust_when_finished);
    RUN_TEST(test_ETA_20_OUV_07_reminder_when_finished);
    RUN_TEST(test_ETA_21_ERR_03_end_alert_gives_up);
    RUN_TEST(test_ECH_01_ETA_15_reminder_deadline);
    RUN_TEST(test_ECH_06_ERR_02_no_restart_without_ack);
    RUN_TEST(test_ECH_05_ETA_16_reminder_restarts_from_ack);
    RUN_TEST(test_ECH_03_ECH_04_end_during_reminder_alert);
    RUN_TEST(test_ECH_07_reminder_after_end);
    RUN_TEST(test_ECH_08_simultaneous_deadlines);
    RUN_TEST(test_ECH_08_late_wakeup_after_both_deadlines);
    RUN_TEST(test_MOD_01_MOD_03_change_total);
    RUN_TEST(test_MOD_01_ECH_07_shorten_below_reminder);
    RUN_TEST(test_MOD_02_OUV_02_change_reminder);
    RUN_TEST(test_ACQ_02_reminder_to_zero);
    RUN_TEST(test_ACQ_03_OUV_01_change_acknowledges);
    RUN_TEST(test_ACQ_03_total_does_not_acknowledge_reminder);
    RUN_TEST(test_MOD_04_OUV_08_reactivate_reminder);
    RUN_TEST(test_ACQ_05_ERR_04_push_without_deadline);
    RUN_TEST(test_ERR_06_bounded_values);
    RUN_TEST(test_PLG_01_24_h_countdown);
    RUN_TEST(test_PLG_03_short_countdown);
    RUN_TEST(test_INK_01_INK_05_CST_08_total_levels);
    RUN_TEST(test_INK_05_CST_08_reminder_levels);
    RUN_TEST(test_INK_05_level_function);
    RUN_TEST(test_INK_04_reminder_never_coarser_than_total);
    RUN_TEST(test_INK_04_INK_17_precise_reminder_wakes_on_its_own_seconds);
    RUN_TEST(test_INK_06_levels_only_in_countdown);
    RUN_TEST(test_INK_10_INK_13_precise_at_start_then_level);
    RUN_TEST(test_INK_13_reveal_without_adjusting);
    RUN_TEST(test_INK_13_back_to_level_after_adjust);
    RUN_TEST(test_INK_16_GEN_05_wakeup_each_minute_at_minute_level);
    RUN_TEST(test_INK_16_wakeup_every_ten_seconds_at_tens_level);
    RUN_TEST(test_GEN_05_wakeup_each_second_at_precise_level);
    RUN_TEST(test_INK_17_wakeup_on_level_change);
    RUN_TEST(test_INK_17_each_timer_contributes);
    RUN_TEST(test_GEN_05_CST_06_wakeup_for_led_flashes);
    RUN_TEST(test_ERR_08_state_after_power_loss);
    return UNITY_END();
}
