/* Tests du composant reglage : REG-01, REG-02, REG-04, REG-05, REG-08, CST-13, PLG-01, PLG-02, PLG-04, ERR-06, INK-63, INK-64. */
#include "constants.h"
#include "adjust.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

#define S(x) ((int64_t)(x) * SECOND_MS)
#define M(x) ((int64_t)(x) * MINUTE_MS)
#define H(x) ((int64_t)(x) * HOUR_MS)

/* REG-02 : partant de 0, on avance de 5 s. */
static void test_REG_02_from_zero_step_of_5_s(void)
{
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total_step(0, ADJUST_UP));
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total(0, ADJUST_UP, false));
    TEST_ASSERT_EQUAL_INT64(S(10), adjust_total(S(5), ADJUST_UP, false));
}

/* REG-02, CST-03 : au-delà de 5 min, le pas est d'une minute, même à 2 h. */
static void test_REG_02_above_5_min_step_of_1_min(void)
{
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_total_step(H(2), ADJUST_UP));
    TEST_ASSERT_EQUAL_INT64(H(2) + M(1), adjust_total(H(2), ADJUST_UP, false));
}

/* REG-02, REG-04 : le pas suit la table CST-03, palier par palier. */
static void test_REG_04_step_from_table(void)
{
    for (size_t i = 0; i < CST_TOTAL_TIER_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT64(
            CST_TOTAL_TIERS[i].step_ms,
            adjust_total_step(CST_TOTAL_TIERS[i].threshold_ms, ADJUST_UP));
    }
}

/* En descendant, on prend le pas du palier inférieur : 1:00 → 0:55. */
static void test_REG_02_going_down_uses_lower_tier(void)
{
    TEST_ASSERT_EQUAL_INT64(S(55), adjust_total(M(1), ADJUST_DOWN, false));
    TEST_ASSERT_EQUAL_INT64(H(2) - M(1), adjust_total(H(2), ADJUST_DOWN, false));
}

/* REG-01 : on part de la valeur affichée, alignée sur le pas. */
static void test_REG_01_from_displayed_value(void)
{
    /* 30 min réglées, 10 min passées : on part de 20 min, pas de 30. */
    TEST_ASSERT_EQUAL_INT64(M(21), adjust_total(M(20), ADJUST_UP, false));
    /* Temps restant en cours de décompte : 19:37,4 → 20:00 ou 19:00. */
    int64_t remaining = M(19) + S(37) + 400;
    TEST_ASSERT_EQUAL_INT64(M(20), adjust_total(remaining, ADJUST_UP, false));
    TEST_ASSERT_EQUAL_INT64(M(19),
                            adjust_total(remaining, ADJUST_DOWN, false));
}

/*
 * Parcours d'une molette tenue depuis `from`, jusqu'à `to` compris : chaque
 * valeur attendue, dans l'ordre.
 */
static void expect_held(int64_t from, adjust_direction_t direction,
                        const int64_t *expected, size_t count)
{
    int64_t v = from;
    for (size_t i = 0; i < count; i++) {
        v = adjust_total(v, direction, true);
        TEST_ASSERT_EQUAL_INT64(expected[i], v);
    }
}

#define EXPECT_HELD(from, direction, ...)                                    \
    do {                                                                     \
        const int64_t expected_[] = {__VA_ARGS__};                           \
        expect_held(from, direction, expected_,                              \
                    sizeof expected_ / sizeof expected_[0]);                 \
    } while (0)

/* REG-08, CST-13 : un jalon toutes les 30 s jusqu'à 5 min. */
static void test_REG_08_CST_13_every_30_s_up_to_5_min(void)
{
    EXPECT_HELD(0, ADJUST_UP, S(30), M(1), M(1) + S(30), M(2), M(2) + S(30),
                M(3), M(3) + S(30), M(4), M(4) + S(30), M(5), M(6));
}

/* REG-08, CST-13 : les jalons s'espacent, dans les deux sens. */
static void test_REG_08_CST_13_spacing_grows_and_shrinks(void)
{
    EXPECT_HELD(M(13), ADJUST_UP, M(14), M(15), M(20), M(25));
    EXPECT_HELD(M(55), ADJUST_UP, H(1), M(75), M(90));
    EXPECT_HELD(M(165), ADJUST_UP, H(3), M(210), H(4));
    EXPECT_HELD(H(4), ADJUST_DOWN, M(210), H(3), M(165));
    EXPECT_HELD(M(90), ADJUST_DOWN, M(75), H(1), M(55));
    EXPECT_HELD(M(25), ADJUST_DOWN, M(20), M(15), M(14));
    EXPECT_HELD(M(6), ADJUST_DOWN, M(5), M(4) + S(30), M(4));
}

/* REG-08 : depuis une valeur hors jalon, jalon strictement au-delà. */
static void test_REG_08_off_milestone_value(void)
{
    TEST_ASSERT_EQUAL_INT64(M(5), adjust_total(M(4) + S(35), ADJUST_UP, true));
    TEST_ASSERT_EQUAL_INT64(M(4) + S(30),
                            adjust_total(M(4) + S(35), ADJUST_DOWN, true));
    TEST_ASSERT_EQUAL_INT64(M(20), adjust_total(M(17), ADJUST_UP, true));
    TEST_ASSERT_EQUAL_INT64(M(15), adjust_total(M(17), ADJUST_DOWN, true));
}

/* REG-08 : au premier jalon et au-dessous, en descendant, les pas de REG-02. */
static void test_REG_08_below_first_milestone_steps_resume(void)
{
    EXPECT_HELD(M(1), ADJUST_DOWN, S(30), S(25), S(20), S(15), S(10), S(5), 0);
}

/* REG-08, ERR-06 : la molette tenue s'arrête à 0 et à 24 h. */
static void test_REG_08_ERR_06_held_stays_in_range(void)
{
    TEST_ASSERT_EQUAL_INT64(H(24), adjust_total(H(24) - M(1), ADJUST_UP, true));
    TEST_ASSERT_EQUAL_INT64(H(24), adjust_total(H(24), ADJUST_UP, true));
    TEST_ASSERT_EQUAL_INT64(H(23) + M(30),
                            adjust_total(H(24), ADJUST_DOWN, true));
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(0, ADJUST_DOWN, true));
}

/*
 * REG-01, REG-08 : molette maintenue pendant le décompte. Le temps restant
 * passe sous la valeur réglée entre deux jalons ; on repart de la valeur
 * affichée (00:30) et non de 29,85 s, sinon la valeur reste bloquée à 30 s.
 */
static void test_REG_01_REG_08_held_while_counting_down(void)
{
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_total(S(29) + 850, ADJUST_UP, true));
    TEST_ASSERT_EQUAL_INT64(S(35), adjust_total(S(29) + 850, ADJUST_UP, false));
    TEST_ASSERT_EQUAL_INT64(S(25),
                            adjust_total(S(29) + 850, ADJUST_DOWN, false));
}

/* PLG-01 : sous 5 s, on va à 5 s en montant et à 0 en descendant. */
static void test_PLG_01_minimum_5_s_and_zero(void)
{
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(S(5), ADJUST_DOWN, false));
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(S(3), ADJUST_DOWN, false));
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total(S(3), ADJUST_UP, false));
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total(1, ADJUST_UP, false));
}

/* ERR-06 : la valeur reste bloquée au minimum ou au maximum. */
static void test_ERR_06_bounds(void)
{
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(0, ADJUST_DOWN, false));
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(0, ADJUST_DOWN, true));
    TEST_ASSERT_EQUAL_INT64(H(24), adjust_total(H(24), ADJUST_UP, false));
    TEST_ASSERT_EQUAL_INT64(H(24), adjust_total(H(24) - M(1), ADJUST_UP, true));
}

/* REG-09 : le saut de M, depuis la valeur affichée, entre 0 et 24 h. */
static void test_REG_09_jump_of_30_min_stays_in_range(void)
{
    TEST_ASSERT_EQUAL_INT64(M(40), adjust_total_jump(M(10), ADJUST_UP));
    TEST_ASSERT_EQUAL_INT64(M(34) + S(35),
                            adjust_total_jump(M(4) + S(34) + 200, ADJUST_UP));
    TEST_ASSERT_EQUAL_INT64(M(15), adjust_total_jump(M(45), ADJUST_DOWN));
    TEST_ASSERT_EQUAL_INT64(0, adjust_total_jump(M(10), ADJUST_DOWN));
    TEST_ASSERT_EQUAL_INT64(H(24),
                            adjust_total_jump(H(24) - M(10), ADJUST_UP));
    /* PLG-01 : jamais entre 0 et 5 s. */
    TEST_ASSERT_EQUAL_INT64(0, adjust_total_jump(M(30) + S(2), ADJUST_DOWN));
}

/* PLG-03 : 45 s pour le micro-ondes, en quelques crans. */
static void test_PLG_03_short_countdown(void)
{
    int64_t v = 0;
    int steps = 0;
    while (v < S(45)) {
        v = adjust_total(v, ADJUST_UP, false);
        steps++;
    }
    TEST_ASSERT_EQUAL_INT64(S(45), v);
    TEST_ASSERT_EQUAL_INT(9, steps);
}

/* Monter puis descendre ramène à la même valeur (hors changement de palier). */
static void test_REG_01_round_trip(void)
{
    int64_t values[] = {S(10), M(3), M(12), M(45), H(1) + M(30), H(5)};
    for (size_t i = 0; i < sizeof values / sizeof values[0]; i++) {
        int64_t top = adjust_total(values[i], ADJUST_UP, false);
        TEST_ASSERT_EQUAL_INT64(values[i],
                                adjust_total(top, ADJUST_DOWN, false));
    }
}

/* Interface réduite : la liste des rappels, puis retour à l'arrêt (ACQ-02). */
static void test_PLG_02_reminder_walks_the_list(void)
{
    int64_t v = 0;
    for (size_t i = 1; i < CST_REMINDER_INTERVAL_COUNT; i++) {
        v = adjust_next_reminder(v, 0);
        TEST_ASSERT_EQUAL_INT64(CST_REMINDER_INTERVALS_MS[i], v);
    }
    /* PLG-02 : 1 h au plus, puis l'arrêt (90 et 120 min retirés). */
    TEST_ASSERT_EQUAL_INT64(H(1), v);
    TEST_ASSERT_EQUAL_INT64(0, adjust_next_reminder(v, 0));
}

/* Une valeur hors liste passe à la suivante de la liste. */
static void test_PLG_02_reminder_not_in_list(void)
{
    TEST_ASSERT_EQUAL_INT64(M(5), adjust_next_reminder(M(4), 0));
    TEST_ASSERT_EQUAL_INT64(0, adjust_next_reminder(H(3), 0));
    TEST_ASSERT_EQUAL_INT64(0, adjust_next_reminder(M(61), 0));
}

/* Le rappel ne dépasse pas la globale : avec 2:00, seulement 1 min. */
static void test_PLG_02_reminder_below_total(void)
{
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_next_reminder(0, M(2)));
    TEST_ASSERT_EQUAL_INT64(0, adjust_next_reminder(M(1), M(2)));
    TEST_ASSERT_EQUAL_INT64(M(3), adjust_next_reminder(M(2), M(3) + 1));
    TEST_ASSERT_EQUAL_INT64(0, adjust_next_reminder(M(2), M(3)));
    /* Globale sous la première valeur : le rappel reste à l'arrêt. */
    TEST_ASSERT_EQUAL_INT64(0, adjust_next_reminder(0, S(45)));
}

/* ---- Filtre de cohérence (PLG-04, REG-05, INK-63, INK-64) ---------------- */

static adjust_values_t vals(int64_t total, int64_t reminder, bool linked)
{
    adjust_values_t v = {total, reminder, linked};
    return v;
}

/* Règle les deux valeurs de la globale vers `target` en appuyant sur G−. */
static adjust_values_t lower_total_to(adjust_values_t v, int64_t target)
{
    while (v.total_ms > target) {
        v = adjust_apply(v, ADJUST_TOTAL_DOWN, false);
    }
    return v;
}

/* PLG-02, PLG-04 : liste du rappel sous la globale, jamais 90 ni 120 min. */
static void test_PLG_04_list_stays_below_total(void)
{
    for (int64_t total = S(5); total <= H(3); total += S(5)) {
        adjust_values_t v = vals(total, 0, false);
        for (int i = 0; i < 20; i++) {
            v = adjust_apply(v, ADJUST_REMINDER, false);
            TEST_ASSERT_TRUE(v.reminder_ms == 0 || v.reminder_ms < total);
            TEST_ASSERT_TRUE(v.reminder_ms <= H(1));
            TEST_ASSERT_EQUAL_INT64(total, v.total_ms);
            TEST_ASSERT_FALSE(v.linked);
        }
    }
}

/* PLG-04 : avec 2:00, R propose 1 min puis l'arrêt (soirée 2). */
static void test_PLG_04_reminder_button_below_total(void)
{
    adjust_values_t v = vals(M(2), 0, false);
    v = adjust_apply(v, ADJUST_REMINDER, false);
    TEST_ASSERT_EQUAL_INT64(M(1), v.reminder_ms);
    v = adjust_apply(v, ADJUST_REMINDER, false);
    TEST_ASSERT_EQUAL_INT64(0, v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(2), v.total_ms);
}

/* REG-05 : l'exemple de SPEC.md, globale 60 min, rappel 30 min. */
static void test_REG_05_example_of_spec(void)
{
    adjust_values_t v = vals(H(1), M(30), false);
    v = lower_total_to(v, M(31));
    TEST_ASSERT_EQUAL_INT64(M(30), v.reminder_ms); /* encore au-dessus */
    v = vals(H(1), M(30), false);
    v.total_ms = M(25) + S(5); /* 25:05 -> G− atteint 25:00 */
    v = adjust_apply(v, ADJUST_TOTAL_DOWN, false);
    TEST_ASSERT_EQUAL_INT64(M(25), v.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(20), v.reminder_ms);
    v = lower_total_to(v, M(15));
    TEST_ASSERT_EQUAL_INT64(M(15), v.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(10), v.reminder_ms);
    v = lower_total_to(v, M(2));
    TEST_ASSERT_EQUAL_INT64(M(2), v.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(1), v.reminder_ms);
    v = lower_total_to(v, M(1));
    TEST_ASSERT_EQUAL_INT64(M(1), v.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, v.reminder_ms);
}

/* REG-05 : un rappel déjà sous la globale ne bouge pas. */
static void test_REG_05_reminder_below_total_unchanged(void)
{
    adjust_values_t v = vals(M(30), M(10), false);
    v = adjust_apply(v, ADJUST_TOTAL_DOWN, false);
    TEST_ASSERT_EQUAL_INT64(M(10), v.reminder_ms);
    v = adjust_apply(v, ADJUST_TOTAL_UP, false);
    TEST_ASSERT_EQUAL_INT64(M(10), v.reminder_ms);
}

/* REG-05 : le rappel ne remonte pas quand la globale remonte. */
static void test_REG_05_reminder_does_not_climb_back(void)
{
    adjust_values_t v = vals(M(2), M(1), false);
    v = adjust_apply(v, ADJUST_TOTAL_DOWN, false);
    v = lower_total_to(v, M(1));
    TEST_ASSERT_EQUAL_INT64(0, v.reminder_ms);
    v = adjust_apply(v, ADJUST_TOTAL_UP, false);
    TEST_ASSERT_EQUAL_INT64(0, v.reminder_ms);
}

/* REG-05 : la plus grande valeur de la liste strictement inférieure. */
static void test_REG_05_reminder_below(void)
{
    TEST_ASSERT_EQUAL_INT64(M(30), adjust_reminder_below(M(31)));
    TEST_ASSERT_EQUAL_INT64(M(20), adjust_reminder_below(M(30)));
    TEST_ASSERT_EQUAL_INT64(M(60), adjust_reminder_below(H(5)));
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_reminder_below(M(1) + 1));
    TEST_ASSERT_EQUAL_INT64(0, adjust_reminder_below(M(1)));
    TEST_ASSERT_EQUAL_INT64(0, adjust_reminder_below(0));
}

/* REG-07 : aucun intervalle réglable quand la globale vaut 1 min ou moins. */
static void test_REG_07_reminder_available(void)
{
    TEST_ASSERT_FALSE(adjust_reminder_available(0));
    TEST_ASSERT_FALSE(adjust_reminder_available(S(45)));
    TEST_ASSERT_FALSE(adjust_reminder_available(M(1)));
    TEST_ASSERT_TRUE(adjust_reminder_available(M(1) + 1));
    TEST_ASSERT_TRUE(adjust_reminder_available(H(2)));
}

/* REG-09, REG-05 : le rappel descend avec la globale. */
static void test_REG_09_REG_05_jump_down_lowers_reminder(void)
{
    adjust_values_t v = vals(M(40), M(20), false);
    v = adjust_apply(v, ADJUST_TOTAL_JUMP_DOWN, false);
    TEST_ASSERT_EQUAL_INT64(M(10), v.total_ms);
    TEST_ASSERT_EQUAL_INT64(M(5), v.reminder_ms);
}

/* INK-64 : R part de l'intervalle réglé, pas du temps restant. */
static void test_REG_06_INK_64_reminder_starts_from_set_interval(void)
{
    /* Globale en décompte à 7:13 : la valeur passée est la globale réglée. */
    adjust_values_t v = vals(M(7) + S(13), M(5), false);
    v = adjust_apply(v, ADJUST_REMINDER, false);
    TEST_ASSERT_EQUAL_INT64(M(10) > v.total_ms ? 0 : M(10), v.reminder_ms);
    v = vals(M(40), M(5), false);
    v = adjust_apply(v, ADJUST_REMINDER, false);
    TEST_ASSERT_EQUAL_INT64(M(10), v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(40), v.total_ms);
}

/* INK-63 : de 00:00 / 00:00, R règle les deux ; 1:00 et 2:00, puis 2:00 et 4:00. */
static void test_INK_63_linked_setting_doubles_total(void)
{
    adjust_values_t v = vals(0, 0, false);
    v = adjust_apply(v, ADJUST_REMINDER, false);
    TEST_ASSERT_TRUE(v.linked);
    TEST_ASSERT_EQUAL_INT64(M(1), v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(2), v.total_ms);
    v = adjust_apply(v, ADJUST_REMINDER, false);
    TEST_ASSERT_EQUAL_INT64(M(2), v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(4), v.total_ms);
    v = adjust_apply(v, ADJUST_REMINDER, false);
    TEST_ASSERT_EQUAL_INT64(M(3), v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(6), v.total_ms);
}

/* INK-63, PLG-04 : en réglage lié, la globale reste au-dessus du rappel. */
static void test_INK_63_linked_setting_respects_PLG_04(void)
{
    adjust_values_t v = vals(0, 0, false);
    for (int i = 0; i < 10; i++) {
        v = adjust_apply(v, ADJUST_REMINDER, false);
        TEST_ASSERT_TRUE(v.linked);
        TEST_ASSERT_TRUE(v.reminder_ms < v.total_ms);
        TEST_ASSERT_EQUAL_INT64(2 * v.reminder_ms, v.total_ms);
    }
    TEST_ASSERT_EQUAL_INT64(H(1), v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(H(2), v.total_ms);
}

/* INK-63 : après 60 min, l'appui suivant remet tout à 00:00 / 00:00. */
static void test_INK_63_linked_setting_wraps_to_zero(void)
{
    adjust_values_t v = vals(H(2), H(1), true);
    v = adjust_apply(v, ADJUST_REMINDER, false);
    TEST_ASSERT_EQUAL_INT64(0, v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(0, v.total_ms);
    TEST_ASSERT_FALSE(v.linked);
    /* Et R repart du réglage lié. */
    v = adjust_apply(v, ADJUST_REMINDER, false);
    TEST_ASSERT_TRUE(v.linked);
    TEST_ASSERT_EQUAL_INT64(M(1), v.reminder_ms);
}

/* INK-63, INK-64 : G+ ou G− sort du réglage lié, règle normale ensuite. */
static void test_INK_64_leaving_linked_setting(void)
{
    adjust_values_t v = vals(M(6), M(3), true);
    v = adjust_apply(v, ADJUST_TOTAL_UP, false);
    TEST_ASSERT_FALSE(v.linked);
    TEST_ASSERT_EQUAL_INT64(M(3), v.reminder_ms);
    TEST_ASSERT_TRUE(v.total_ms > M(6));
    /* Règle normale : R plafonne sous la globale, ne la touche pas. */
    adjust_values_t t = vals(M(6), M(3), true);
    t = adjust_apply(t, ADJUST_TOTAL_DOWN, false);
    TEST_ASSERT_FALSE(t.linked);
    TEST_ASSERT_EQUAL_INT64(M(3), t.reminder_ms);
    t = adjust_apply(t, ADJUST_REMINDER, false);
    TEST_ASSERT_FALSE(t.linked);
    TEST_ASSERT_EQUAL_INT64(M(5), t.total_ms);
    TEST_ASSERT_EQUAL_INT64(0, t.reminder_ms); /* 5 min n'est pas sous 5:00 */
}

/* INK-63 : le réglage lié ne part que de 00:00 / 00:00. */
static void test_INK_63_linked_setting_only_from_zero(void)
{
    adjust_values_t v = adjust_apply(vals(M(10), 0, false), ADJUST_REMINDER, false);
    TEST_ASSERT_FALSE(v.linked);
    TEST_ASSERT_EQUAL_INT64(M(10), v.total_ms);
    /* Globale à zéro mais rappel réglé : pas de réglage lié. */
    v = adjust_apply(vals(0, M(1), false), ADJUST_REMINDER, false);
    TEST_ASSERT_FALSE(v.linked);
}

/* PLG-04 : tous les couples atteints par les actions restent cohérents. */
static void test_PLG_04_invariant_over_random_actions(void)
{
    uint32_t seed = 12345;
    adjust_values_t v = vals(0, 0, false);
    for (int i = 0; i < 5000; i++) {
        seed = seed * 1664525u + 1013904223u;
        adjust_action_t action = (adjust_action_t)((seed >> 16) % 5);
        v = adjust_apply(v, action, (seed >> 8) % 2 != 0);
        TEST_ASSERT_TRUE(v.reminder_ms == 0 || v.reminder_ms < v.total_ms);
        TEST_ASSERT_TRUE(v.reminder_ms <= H(1));
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_REG_02_from_zero_step_of_5_s);
    RUN_TEST(test_REG_02_above_5_min_step_of_1_min);
    RUN_TEST(test_REG_04_step_from_table);
    RUN_TEST(test_REG_02_going_down_uses_lower_tier);
    RUN_TEST(test_REG_01_from_displayed_value);
    RUN_TEST(test_REG_08_CST_13_every_30_s_up_to_5_min);
    RUN_TEST(test_REG_08_CST_13_spacing_grows_and_shrinks);
    RUN_TEST(test_REG_08_off_milestone_value);
    RUN_TEST(test_REG_08_below_first_milestone_steps_resume);
    RUN_TEST(test_REG_08_ERR_06_held_stays_in_range);
    RUN_TEST(test_PLG_01_minimum_5_s_and_zero);
    RUN_TEST(test_REG_09_jump_of_30_min_stays_in_range);
    RUN_TEST(test_REG_09_REG_05_jump_down_lowers_reminder);
    RUN_TEST(test_ERR_06_bounds);
    RUN_TEST(test_PLG_03_short_countdown);
    RUN_TEST(test_REG_01_round_trip);
    RUN_TEST(test_REG_01_REG_08_held_while_counting_down);
    RUN_TEST(test_PLG_02_reminder_below_total);
    RUN_TEST(test_PLG_02_reminder_walks_the_list);
    RUN_TEST(test_PLG_02_reminder_not_in_list);
    RUN_TEST(test_PLG_04_list_stays_below_total);
    RUN_TEST(test_PLG_04_reminder_button_below_total);
    RUN_TEST(test_REG_05_example_of_spec);
    RUN_TEST(test_REG_05_reminder_below_total_unchanged);
    RUN_TEST(test_REG_05_reminder_does_not_climb_back);
    RUN_TEST(test_REG_05_reminder_below);
    RUN_TEST(test_REG_06_INK_64_reminder_starts_from_set_interval);
    RUN_TEST(test_INK_63_linked_setting_doubles_total);
    RUN_TEST(test_INK_63_linked_setting_respects_PLG_04);
    RUN_TEST(test_INK_63_linked_setting_wraps_to_zero);
    RUN_TEST(test_INK_64_leaving_linked_setting);
    RUN_TEST(test_INK_63_linked_setting_only_from_zero);
    RUN_TEST(test_REG_07_reminder_available);
    RUN_TEST(test_PLG_04_invariant_over_random_actions);
    return UNITY_END();
}
