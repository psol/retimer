/*
 * Cohérence des tables de constantes (GEN-06) : une erreur de saisie dans
 * une table pendant les essais doit être vue avant de flasher.
 */
#include "constants.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

/* PLG-01, PLG-02 : bornes des plages. */
static void test_PLG_01_PLG_02_bounds(void)
{
    TEST_ASSERT_EQUAL_INT64(5 * SECOND_MS, CST_TOTAL_MIN_MS);
    TEST_ASSERT_EQUAL_INT64(24 * HOUR_MS, CST_TOTAL_MAX_MS);
    TEST_ASSERT_EQUAL_INT64(1 * HOUR_MS, CST_REMINDER_MAX_MS);
}

/* CST-01, CST-02, CST-10 : valeurs de départ de SPEC.md. */
static void test_CST_01_02_10_delays(void)
{
    TEST_ASSERT_EQUAL_INT64(4 * SECOND_MS, CST_START_DELAY_MS);
    TEST_ASSERT_EQUAL_INT64(2 * MINUTE_MS, CST_INACTIVITY_DELAY_MS);
    TEST_ASSERT_EQUAL_INT64(10 * MINUTE_MS, CST_END_GIVE_UP_DELAY_MS);
}

/* REG-02, CST-03 : paliers triés, 5 s à partir de 0, 5 min à partir de 2 h. */
static void test_REG_02_CST_03_tiers(void)
{
    TEST_ASSERT_TRUE(CST_TOTAL_TIER_COUNT > 0);
    TEST_ASSERT_EQUAL_INT64(0, CST_TOTAL_TIERS[0].threshold_ms);
    TEST_ASSERT_EQUAL_INT64(5 * SECOND_MS, CST_TOTAL_TIERS[0].step_ms);
    for (size_t i = 1; i < CST_TOTAL_TIER_COUNT; i++) {
        TEST_ASSERT_TRUE(CST_TOTAL_TIERS[i].threshold_ms >
                         CST_TOTAL_TIERS[i - 1].threshold_ms);
        TEST_ASSERT_TRUE(CST_TOTAL_TIERS[i].step_ms >=
                         CST_TOTAL_TIERS[i - 1].step_ms);
    }
    const cst_tier_t *last =
        &CST_TOTAL_TIERS[CST_TOTAL_TIER_COUNT - 1];
    TEST_ASSERT_EQUAL_INT64(5 * MINUTE_MS, last->threshold_ms);
    TEST_ASSERT_EQUAL_INT64(1 * MINUTE_MS, last->step_ms);
    /* Chaque seuil tombe sur un multiple de son pas : l'alignement marche. */
    for (size_t i = 0; i < CST_TOTAL_TIER_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT64(0, CST_TOTAL_TIERS[i].threshold_ms %
                                       CST_TOTAL_TIERS[i].step_ms);
    }
}

/*
 * REG-08, CST-13 : jalons de plus en plus espacés ; chaque seuil est un
 * multiple des deux pas qui l'entourent, pour que la molette tenue s'y arrête
 * dans les deux sens.
 */
static void test_REG_08_CST_13_milestone_table(void)
{
    TEST_ASSERT_EQUAL_INT64(0, CST_TOTAL_MILESTONES[0].threshold_ms);
    TEST_ASSERT_EQUAL_INT64(30 * SECOND_MS, CST_TOTAL_MILESTONES[0].step_ms);
    for (size_t i = 1; i < CST_TOTAL_MILESTONE_COUNT; i++) {
        int64_t threshold = CST_TOTAL_MILESTONES[i].threshold_ms;
        TEST_ASSERT_TRUE(threshold > CST_TOTAL_MILESTONES[i - 1].threshold_ms);
        TEST_ASSERT_TRUE(CST_TOTAL_MILESTONES[i].step_ms >
                         CST_TOTAL_MILESTONES[i - 1].step_ms);
        TEST_ASSERT_EQUAL_INT64(0, threshold % CST_TOTAL_MILESTONES[i].step_ms);
        TEST_ASSERT_EQUAL_INT64(
            0, threshold % CST_TOTAL_MILESTONES[i - 1].step_ms);
    }
    TEST_ASSERT_EQUAL_INT64(
        0, CST_TOTAL_MAX_MS %
               CST_TOTAL_MILESTONES[CST_TOTAL_MILESTONE_COUNT - 1].step_ms);
}

/* Interface réduite : arrêt d'abord, liste croissante, dans PLG-02. */
static void test_PLG_02_reminder_intervals(void)
{
    TEST_ASSERT_EQUAL_INT64(0, CST_REMINDER_INTERVALS_MS[0]);
    for (size_t i = 1; i < CST_REMINDER_INTERVAL_COUNT; i++) {
        TEST_ASSERT_TRUE(CST_REMINDER_INTERVALS_MS[i] >
                         CST_REMINDER_INTERVALS_MS[i - 1]);
        TEST_ASSERT_TRUE(CST_REMINDER_INTERVALS_MS[i] <= CST_REMINDER_MAX_MS);
    }
    /* PLG-02 : la liste s'arrête à 60 min (90 et 120 min retirés). */
    TEST_ASSERT_EQUAL_INT64(CST_REMINDER_MAX_MS,
                            CST_REMINDER_INTERVALS_MS[CST_REMINDER_INTERVAL_COUNT - 1]);
}

/* CMD-06, CST-05 : plusieurs bips brefs sur 1 à 2 s, pas de tonalité continue. */
static void check_ring(const cst_note_t *notes, size_t count)
{
    int64_t total = 0;
    int beeps = 0;
    for (size_t i = 0; i < count; i++) {
        total += notes[i].duration_ms;
        if (notes[i].frequency_hz > 0) {
            beeps++;
            TEST_ASSERT_TRUE(notes[i].duration_ms <= 300);
        }
    }
    TEST_ASSERT_TRUE(beeps >= 2);
    TEST_ASSERT_TRUE(total <= 2 * SECOND_MS);
}

static void test_CMD_06_CST_05_rings(void)
{
    check_ring(CST_REMINDER_RING, CST_REMINDER_RING_NOTE_COUNT);
    check_ring(CST_END_RING, CST_END_RING_NOTE_COUNT);
}

/*
 * INK-74 : la sonnerie de rappel part au passage qui suit le dessin complet
 * de l'alerte, avant un dessin partiel (513 ms au plus après une sonnerie) ;
 * le retard sur la seconde suivante reste dans la tolérance de
 * controller_coalesce, sinon elle est sautée.
 */
static void test_INK_74_reminder_ring_fits_in_a_second(void)
{
    int total = 0;
    for (size_t i = 0; i < CST_REMINDER_RING_NOTE_COUNT; i++) {
        total += CST_REMINDER_RING[i].duration_ms;
    }
    TEST_ASSERT_TRUE(total + 513 - SECOND_MS <= CST_COALESCE_LATE_MS);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_PLG_01_PLG_02_bounds);
    RUN_TEST(test_CST_01_02_10_delays);
    RUN_TEST(test_REG_02_CST_03_tiers);
    RUN_TEST(test_REG_08_CST_13_milestone_table);
    RUN_TEST(test_PLG_02_reminder_intervals);
    RUN_TEST(test_CMD_06_CST_05_rings);
    RUN_TEST(test_INK_74_reminder_ring_fits_in_a_second);
    return UNITY_END();
}
