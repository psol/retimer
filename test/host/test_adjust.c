/* Tests du composant reglage : REG-01 à REG-05, PLG-01, PLG-02, PLG-04, ERR-06, INK-63, INK-64. */
#include "constants.h"
#include "adjust.h"
#include "unity.h"

void setUp(void) { adjust_set_profile(NULL); }
void tearDown(void) {}

#define S(x) ((int64_t)(x) * SECOND_MS)
#define M(x) ((int64_t)(x) * MINUTE_MS)
#define H(x) ((int64_t)(x) * HOUR_MS)

/* REG-02 : partant de 0, on avance de 5 s. */
static void test_REG_02_from_zero_step_of_5_s(void)
{
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total_step(0, ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total(0, ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(S(10), adjust_total(S(5), ADJUST_UP, 0));
}

/* REG-02 : partant de 2 h, on avance directement de 5 min. */
static void test_REG_02_from_2_h_step_of_5_min(void)
{
    TEST_ASSERT_EQUAL_INT64(M(5), adjust_total_step(H(2), ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(H(2) + M(5), adjust_total(H(2), ADJUST_UP, 0));
}

/* REG-02, REG-04 : le pas suit la table CST-03, palier par palier. */
static void test_REG_04_step_from_table(void)
{
    for (size_t i = 0; i < CST_TOTAL_TIER_COUNT; i++) {
        TEST_ASSERT_EQUAL_INT64(
            CST_TOTAL_TIERS[i].step_ms,
            adjust_total_step(CST_TOTAL_TIERS[i].threshold_ms, ADJUST_UP,
                              0));
    }
}

/* INK-76 : le profil par défaut reprend les tables de constantes. */
static void test_INK_76_default_profile_is_the_constants(void)
{
    const adjust_profile_t *p = adjust_default_profile();
    TEST_ASSERT_TRUE(p->tiers == CST_TOTAL_TIERS);
    TEST_ASSERT_EQUAL_size_t(CST_TOTAL_TIER_COUNT, p->tier_count);
    TEST_ASSERT_TRUE(p->acceleration == CST_ACCELERATION);
    TEST_ASSERT_EQUAL_size_t(CST_ACCELERATION_COUNT, p->acceleration_count);
    TEST_ASSERT_EQUAL_INT64(CST_REPEAT_DELAY_MS, p->repeat_delay_ms);
    TEST_ASSERT_EQUAL_INT64(CST_HOLD_READ_MS, p->hold_read_ms);
    TEST_ASSERT_TRUE(adjust_profile() == p || adjust_profile()->tiers == p->tiers);
}

/* INK-76 : un autre profil change les pas et l'accélération, puis on revient. */
static void test_INK_76_profile_changes_steps(void)
{
    static const cst_tier_t tiers[] = {{0, 10 * SECOND_MS}};
    static const cst_acceleration_t accel[] = {{0, 1}, {2, 3}};
    adjust_profile_t p = *adjust_default_profile();
    p.tiers = tiers;
    p.tier_count = 1;
    p.acceleration = accel;
    p.acceleration_count = 2;
    adjust_set_profile(&p);
    TEST_ASSERT_EQUAL_INT64(S(10), adjust_total_step(M(30), ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(S(30), adjust_total_step(M(30), ADJUST_UP, 2));
    adjust_set_profile(NULL);
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_total_step(M(30), ADJUST_UP, 0));
}

/* En descendant, on prend le pas du palier inférieur : 1:00 → 0:55. */
static void test_REG_02_going_down_uses_lower_tier(void)
{
    TEST_ASSERT_EQUAL_INT64(S(55), adjust_total(M(1), ADJUST_DOWN, 0));
    TEST_ASSERT_EQUAL_INT64(H(2) - M(2), adjust_total(H(2), ADJUST_DOWN, 0));
}

/* REG-01 : on part de la valeur affichée, alignée sur le pas. */
static void test_REG_01_from_displayed_value(void)
{
    /* 30 min réglées, 10 min passées : on part de 20 min, pas de 30. */
    TEST_ASSERT_EQUAL_INT64(M(21), adjust_total(M(20), ADJUST_UP, 0));
    /* Temps restant en cours de décompte : 19:37,4 → 20:00 ou 19:30. */
    int64_t remaining = M(19) + S(37) + 400;
    TEST_ASSERT_EQUAL_INT64(M(20), adjust_total(remaining, ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(M(19) + S(30),
                            adjust_total(remaining, ADJUST_DOWN, 0));
}

/* REG-03 : le pas grandit avec le maintien (CST-04 : ×1, ×2, ×6). */
static void test_REG_03_acceleration_while_held(void)
{
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total_step(0, ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(S(10), adjust_total_step(0, ADJUST_UP, 6));
    TEST_ASSERT_EQUAL_INT64(S(30), adjust_total_step(0, ADJUST_UP, 14));
    TEST_ASSERT_EQUAL_INT64(M(10), adjust_total_step(H(3), ADJUST_UP, 6));
}

/*
 * REG-01, REG-03 : molette maintenue pendant le décompte. Le temps restant
 * passe sous la valeur réglée entre deux répétitions ; on repart de la valeur
 * affichée (00:30) et non de 29,85 s, sinon la valeur reste bloquée à 30 s.
 */
static void test_REG_03_held_while_counting_down(void)
{
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_total(S(29) + 850, ADJUST_UP, 14));
    TEST_ASSERT_EQUAL_INT64(S(35), adjust_total(S(29) + 850, ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(S(25), adjust_total(S(29) + 850, ADJUST_DOWN, 0));
}

/* PLG-01 : sous 5 s, on va à 5 s en montant et à 0 en descendant. */
static void test_PLG_01_minimum_5_s_and_zero(void)
{
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(S(5), ADJUST_DOWN, 0));
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(S(3), ADJUST_DOWN, 0));
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total(S(3), ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total(1, ADJUST_UP, 0));
}

/* ERR-06 : la valeur reste bloquée au minimum ou au maximum. */
static void test_ERR_06_bounds(void)
{
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(0, ADJUST_DOWN, 0));
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(0, ADJUST_DOWN, 20));
    TEST_ASSERT_EQUAL_INT64(H(24), adjust_total(H(24), ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(H(24), adjust_total(H(24) - M(1), ADJUST_UP, 20));
}

/* PLG-03 : 45 s pour le micro-ondes, en quelques crans. */
static void test_PLG_03_short_countdown(void)
{
    int64_t v = 0;
    int steps = 0;
    while (v < S(45)) {
        v = adjust_total(v, ADJUST_UP, 0);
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
        int64_t top = adjust_total(values[i], ADJUST_UP, 0);
        TEST_ASSERT_EQUAL_INT64(values[i],
                                adjust_total(top, ADJUST_DOWN, 0));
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
        v = adjust_apply(v, ADJUST_TOTAL_DOWN, 0);
    }
    return v;
}

/* PLG-02, PLG-04 : liste du rappel sous la globale, jamais 90 ni 120 min. */
static void test_PLG_04_list_stays_below_total(void)
{
    for (int64_t total = S(5); total <= H(3); total += S(5)) {
        adjust_values_t v = vals(total, 0, false);
        for (int i = 0; i < 20; i++) {
            v = adjust_apply(v, ADJUST_REMINDER, 0);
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
    v = adjust_apply(v, ADJUST_REMINDER, 0);
    TEST_ASSERT_EQUAL_INT64(M(1), v.reminder_ms);
    v = adjust_apply(v, ADJUST_REMINDER, 0);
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
    v = adjust_apply(v, ADJUST_TOTAL_DOWN, 0);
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
    v = adjust_apply(v, ADJUST_TOTAL_DOWN, 0);
    TEST_ASSERT_EQUAL_INT64(M(10), v.reminder_ms);
    v = adjust_apply(v, ADJUST_TOTAL_UP, 0);
    TEST_ASSERT_EQUAL_INT64(M(10), v.reminder_ms);
}

/* REG-05 : le rappel ne remonte pas quand la globale remonte. */
static void test_REG_05_reminder_does_not_climb_back(void)
{
    adjust_values_t v = vals(M(2), M(1), false);
    v = adjust_apply(v, ADJUST_TOTAL_DOWN, 0);
    v = lower_total_to(v, M(1));
    TEST_ASSERT_EQUAL_INT64(0, v.reminder_ms);
    v = adjust_apply(v, ADJUST_TOTAL_UP, 0);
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

/* INK-64 : R part de l'intervalle réglé, pas du temps restant. */
static void test_REG_06_INK_64_reminder_starts_from_set_interval(void)
{
    /* Globale en décompte à 7:13 : la valeur passée est la globale réglée. */
    adjust_values_t v = vals(M(7) + S(13), M(5), false);
    v = adjust_apply(v, ADJUST_REMINDER, 0);
    TEST_ASSERT_EQUAL_INT64(M(10) > v.total_ms ? 0 : M(10), v.reminder_ms);
    v = vals(M(40), M(5), false);
    v = adjust_apply(v, ADJUST_REMINDER, 0);
    TEST_ASSERT_EQUAL_INT64(M(10), v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(40), v.total_ms);
}

/* INK-63 : de 00:00 / 00:00, R règle les deux ; 1:00 et 2:00, puis 2:00 et 4:00. */
static void test_INK_63_linked_setting_doubles_total(void)
{
    adjust_values_t v = vals(0, 0, false);
    v = adjust_apply(v, ADJUST_REMINDER, 0);
    TEST_ASSERT_TRUE(v.linked);
    TEST_ASSERT_EQUAL_INT64(M(1), v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(2), v.total_ms);
    v = adjust_apply(v, ADJUST_REMINDER, 0);
    TEST_ASSERT_EQUAL_INT64(M(2), v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(4), v.total_ms);
    v = adjust_apply(v, ADJUST_REMINDER, 0);
    TEST_ASSERT_EQUAL_INT64(M(3), v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(M(6), v.total_ms);
}

/* INK-63, PLG-04 : en réglage lié, la globale reste au-dessus du rappel. */
static void test_INK_63_linked_setting_respects_PLG_04(void)
{
    adjust_values_t v = vals(0, 0, false);
    for (int i = 0; i < 10; i++) {
        v = adjust_apply(v, ADJUST_REMINDER, 0);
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
    v = adjust_apply(v, ADJUST_REMINDER, 0);
    TEST_ASSERT_EQUAL_INT64(0, v.reminder_ms);
    TEST_ASSERT_EQUAL_INT64(0, v.total_ms);
    TEST_ASSERT_FALSE(v.linked);
    /* Et R repart du réglage lié. */
    v = adjust_apply(v, ADJUST_REMINDER, 0);
    TEST_ASSERT_TRUE(v.linked);
    TEST_ASSERT_EQUAL_INT64(M(1), v.reminder_ms);
}

/* INK-63, INK-64 : G+ ou G− sort du réglage lié, règle normale ensuite. */
static void test_INK_64_leaving_linked_setting(void)
{
    adjust_values_t v = vals(M(6), M(3), true);
    v = adjust_apply(v, ADJUST_TOTAL_UP, 0);
    TEST_ASSERT_FALSE(v.linked);
    TEST_ASSERT_EQUAL_INT64(M(3), v.reminder_ms);
    TEST_ASSERT_TRUE(v.total_ms > M(6));
    /* Règle normale : R plafonne sous la globale, ne la touche pas. */
    adjust_values_t t = vals(M(6), M(3), true);
    t = adjust_apply(t, ADJUST_TOTAL_DOWN, 0);
    TEST_ASSERT_FALSE(t.linked);
    TEST_ASSERT_EQUAL_INT64(M(3), t.reminder_ms);
    t = adjust_apply(t, ADJUST_REMINDER, 0);
    TEST_ASSERT_FALSE(t.linked);
    TEST_ASSERT_EQUAL_INT64(M(5) > t.total_ms ? 0 : M(5), t.reminder_ms);
}

/* INK-63 : le réglage lié ne part que de 00:00 / 00:00. */
static void test_INK_63_linked_setting_only_from_zero(void)
{
    adjust_values_t v = adjust_apply(vals(M(10), 0, false), ADJUST_REMINDER, 0);
    TEST_ASSERT_FALSE(v.linked);
    TEST_ASSERT_EQUAL_INT64(M(10), v.total_ms);
    /* Globale à zéro mais rappel réglé : pas de réglage lié. */
    v = adjust_apply(vals(0, M(1), false), ADJUST_REMINDER, 0);
    TEST_ASSERT_FALSE(v.linked);
}

/* PLG-04 : tous les couples atteints par les actions restent cohérents. */
static void test_PLG_04_invariant_over_random_actions(void)
{
    uint32_t seed = 12345;
    adjust_values_t v = vals(0, 0, false);
    for (int i = 0; i < 5000; i++) {
        seed = seed * 1664525u + 1013904223u;
        adjust_action_t action = (adjust_action_t)((seed >> 16) % 3);
        v = adjust_apply(v, action, (seed >> 8) % 20);
        TEST_ASSERT_TRUE(v.reminder_ms == 0 || v.reminder_ms < v.total_ms);
        TEST_ASSERT_TRUE(v.reminder_ms <= H(1));
    }
}

/* ---- Profils du firmware d'essai (docs/PLAN.md, étape 4) ---------------- */

static void use_trial(size_t index)
{
    adjust_set_profile(adjust_trial_profile(index));
}

/* Mène la globale par `repeats` répétitions de la molette tenue. */
static int64_t hold(int64_t from, adjust_direction_t d, uint32_t repeats)
{
    int64_t v = adjust_total(from, d, 0); /* pas immédiat de l'appui (INK-61) */
    for (uint32_t r = 1; r <= repeats; r++) {
        v = adjust_total(v, d, r);
    }
    return v;
}

/* REG-02 : les profils d'essai ont les pas à trois paliers (5 s, 30 s, 1 min). */
static void test_REG_02_trial_profiles_three_tiers(void)
{
    for (size_t i = 0; i < adjust_trial_profile_count(); i++) {
        use_trial(i);
        TEST_ASSERT_EQUAL_INT64(S(5), adjust_total(0, ADJUST_UP, 0));
        TEST_ASSERT_EQUAL_INT64(S(55), adjust_total(S(50), ADJUST_UP, 0));
        TEST_ASSERT_EQUAL_INT64(M(1) + S(30), adjust_total(M(1), ADJUST_UP, 0));
        TEST_ASSERT_EQUAL_INT64(M(5), adjust_total(M(4) + S(30), ADJUST_UP, 0));
        TEST_ASSERT_EQUAL_INT64(M(11), adjust_total(M(10), ADJUST_UP, 0));
        TEST_ASSERT_EQUAL_INT64(H(1) + M(11), adjust_total(H(1) + M(10), ADJUST_UP, 0));
        TEST_ASSERT_EQUAL_INT64(M(4) + S(30), adjust_total(M(5), ADJUST_DOWN, 0));
    }
    TEST_ASSERT_EQUAL_CHAR('A', adjust_trial_profile_letter(0));
    TEST_ASSERT_EQUAL_CHAR('D', adjust_trial_profile_letter(3));
    TEST_ASSERT_EQUAL_CHAR('E', adjust_trial_profile_letter(4));
}

/* Profil A : un appui bref n'est jamais un saut de jalon (INK-61). */
static void test_REG_03_milestones_short_press_is_one_step(void)
{
    use_trial(0);
    TEST_ASSERT_EQUAL_INT64(M(5) + M(1), adjust_total(M(5), ADJUST_UP, 0));
    TEST_ASSERT_EQUAL_INT64(M(4) + S(30), adjust_total(M(5), ADJUST_DOWN, 0));
}

/* Profil A, vers le haut : chaque répétition va au jalon strictement au-delà. */
static void test_REG_03_milestones_A_up(void)
{
    use_trial(0);
    int64_t v = adjust_total(0, ADJUST_UP, 0);
    TEST_ASSERT_EQUAL_INT64(S(5), v);
    const int64_t expected[] = {M(1), M(2), M(3), M(4), M(5), M(8), M(10), M(15),
                                M(20), M(25), M(30), M(40), M(45), H(1),
                                H(1) + M(15), H(1) + M(30), H(2), H(2) + M(30),
                                H(3), H(3) + M(30), H(4)};
    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++) {
        v = adjust_total(v, ADJUST_UP, (uint32_t)i + 1);
        TEST_ASSERT_EQUAL_INT64(expected[i], v);
    }
}

/* Profil A, vers le bas : jalons strictement en dessous, puis les pas de 5 s. */
static void test_REG_03_milestones_A_down(void)
{
    use_trial(0);
    int64_t v = H(4);
    const int64_t expected[] = {H(3) + M(30), H(3), H(2) + M(30), H(2), M(90),
                                M(75), M(60), M(45), M(40), M(30), M(25), M(20),
                                M(15), M(10), M(8), M(5), M(4), M(3), M(2), M(1), S(55)};
    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++) {
        v = adjust_total(v, ADJUST_DOWN, (uint32_t)i + 1);
        TEST_ASSERT_EQUAL_INT64(expected[i], v);
    }
}

/* Depuis une valeur hors jalon : 4 h 34 mène à 5 h 00 (vers le bas, 4 h 30). */
static void test_REG_03_milestones_from_off_milestone_value(void)
{
    use_trial(0);
    int64_t v = H(4) + M(34);
    TEST_ASSERT_EQUAL_INT64(H(5), adjust_total(v, ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(H(4) + M(30), adjust_total(v, ADJUST_DOWN, 1));
    /* Appui long complet : le pas immédiat, puis le jalon. */
    TEST_ASSERT_EQUAL_INT64(H(5), hold(v, ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(H(4) + M(30), hold(v, ADJUST_DOWN, 1));
    /* 3 min 30 : vers le haut 4 min, vers le bas 3 min. */
    TEST_ASSERT_EQUAL_INT64(M(4), adjust_total(M(3) + S(30), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(3), adjust_total(M(3) + S(30), ADJUST_DOWN, 1));
}

/* Un jalon exact : le jalon suivant, jamais le même. */
static void test_REG_03_milestones_strictly_beyond(void)
{
    use_trial(0);
    TEST_ASSERT_EQUAL_INT64(M(8), adjust_total(M(5), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(4), adjust_total(M(5), ADJUST_DOWN, 1));
    TEST_ASSERT_EQUAL_INT64(H(3) + M(30), adjust_total(H(3), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(150), adjust_total(H(3), ADJUST_DOWN, 1));
}

/* ERR-06 : la liste s'arrête à 24 h, dans les deux sens. */
static void test_ERR_06_milestones_stop_at_24_h(void)
{
    use_trial(0);
    TEST_ASSERT_EQUAL_INT64(H(24), adjust_total(H(23) + M(45), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(H(24), adjust_total(H(24), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(H(23) + M(30), adjust_total(H(24), ADJUST_DOWN, 1));
}

/* Profil B : les temps des paquets de pâtes sont des jalons. */
static void test_REG_03_milestones_B_pasta_times(void)
{
    use_trial(1);
    const int64_t expected[] = {M(1), M(2), M(3), M(4), M(5), M(6), M(7), M(8),
                                M(9), M(10), M(11), M(14), M(15), M(20)};
    int64_t v = 0;
    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++) {
        v = adjust_total(v, ADJUST_UP, 1);
        TEST_ASSERT_EQUAL_INT64(expected[i], v);
    }
}

/* Profil C : chaque minute, puis chaque 5 min, puis chaque quart d'heure. */
static void test_REG_03_milestones_C_fine_lists(void)
{
    use_trial(2);
    TEST_ASSERT_EQUAL_INT64(M(13), adjust_total(M(12), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(15), adjust_total(M(14), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(20), adjust_total(M(15), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(60), adjust_total(M(55), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(75), adjust_total(M(60), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(180), adjust_total(M(165), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(H(3) + M(30), adjust_total(M(180), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(14), adjust_total(M(15), ADJUST_DOWN, 1));
}

/* Toute minute entière reste atteignable par appuis brefs (11 min, 1 h 11). */
static void test_REG_02_trial_every_whole_minute_reachable(void)
{
    for (size_t i = 0; i < adjust_trial_profile_count(); i++) {
        use_trial(i);
        int64_t v = 0;
        bool seen_11 = false, seen_1h11 = false;
        for (int n = 0; n < 200 && v < H(2); n++) {
            v = adjust_total(v, ADJUST_UP, 0);
            seen_11 |= v == M(11);
            seen_1h11 |= v == H(1) + M(11);
        }
        TEST_ASSERT_TRUE(seen_11);
        TEST_ASSERT_TRUE(seen_1h11);
    }
}

/* Profil D : le pas passe aux valeurs rondes 1 min, 5 min, 15 min. */
static void test_REG_03_D_round_steps_while_held(void)
{
    use_trial(3);
    /* Au début du maintien : le pas du palier. */
    TEST_ASSERT_EQUAL_INT64(M(10) + M(1), adjust_total(M(10), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(S(5), adjust_total_step(0, ADJUST_UP, 3));
    /* Plancher d'une minute, puis 5 min, puis 15 min (jamais ×6). */
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_total_step(0, ADJUST_UP, 4));
    TEST_ASSERT_EQUAL_INT64(M(5), adjust_total_step(M(10), ADJUST_UP, 10));
    TEST_ASSERT_EQUAL_INT64(M(15), adjust_total_step(M(10), ADJUST_UP, 20));
    /* Alignement sur le pas, dans les deux sens. */
    TEST_ASSERT_EQUAL_INT64(M(35), adjust_total(M(33), ADJUST_UP, 10));
    TEST_ASSERT_EQUAL_INT64(M(30), adjust_total(M(33), ADJUST_DOWN, 10));
    TEST_ASSERT_EQUAL_INT64(M(45), adjust_total(M(33), ADJUST_UP, 20));
}

/* Profil D : le plancher ne diminue jamais le pas du palier. */
static void test_REG_02_D_floor_never_below_tier(void)
{
    use_trial(3);
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_total_step(H(2), ADJUST_UP, 4));
}

/*
 * Essai du 20/12 : le profil D héritait du ×2 et du ×6 de CST-04 (pas de 6 min
 * entre 30 min et 1 h). Aucun profil d'essai n'a de multiplicateur.
 */
static void test_REG_03_D_no_inherited_multiplier(void)
{
    use_trial(3);
    TEST_ASSERT_EQUAL_INT64(M(5), adjust_total_step(M(30), ADJUST_UP, 15));
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_total_step(M(30), ADJUST_UP, 4));
    TEST_ASSERT_EQUAL_INT64(M(15), adjust_total_step(M(30), ADJUST_UP, 20));
    TEST_ASSERT_EQUAL_INT64(M(35), adjust_total(M(30), ADJUST_UP, 15));
    for (size_t i = 0; i < adjust_trial_profile_count(); i++) {
        use_trial(i);
        TEST_ASSERT_EQUAL_INT64(S(30), adjust_total_step(M(2), ADJUST_UP, 3));
    }
}

/* Profil E : 3:30 est un arrêt de la molette tenue, dans les deux sens. */
static void test_REG_03_milestones_E_every_30_s_up_to_5_min(void)
{
    use_trial(4);
    int64_t v = adjust_total(0, ADJUST_UP, 0); /* 0:05 */
    const int64_t expected[] = {S(30), M(1), M(1) + S(30), M(2), M(2) + S(30), M(3),
                                M(3) + S(30), M(4), M(4) + S(30), M(5), M(8), M(10)};
    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++) {
        v = adjust_total(v, ADJUST_UP, (uint32_t)i + 1);
        TEST_ASSERT_EQUAL_INT64(expected[i], v);
    }
    TEST_ASSERT_EQUAL_INT64(M(3) + S(30), adjust_total(M(4), ADJUST_DOWN, 1));
}

/* Essai du 22/12 : sous le premier jalon, vers le bas, les pas de 5 s reprennent. */
static void test_REG_03_milestones_down_below_first_milestone_uses_steps(void)
{
    use_trial(0); /* premier jalon : 1 min */
    TEST_ASSERT_EQUAL_INT64(S(45), adjust_total(S(50), ADJUST_DOWN, 1));
    TEST_ASSERT_EQUAL_INT64(S(55), adjust_total(M(1), ADJUST_DOWN, 1));
    TEST_ASSERT_EQUAL_INT64(M(1), adjust_total(M(1) + S(30), ADJUST_DOWN, 1));
    use_trial(4); /* premier jalon : 30 s */
    TEST_ASSERT_EQUAL_INT64(S(25), adjust_total(S(30), ADJUST_DOWN, 1));
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(S(5), ADJUST_DOWN, 1));
}

/* Profils F et G : le bonus ajoute 30 min, borné à 24 h, sans toucher aux autres profils. */
static void test_REG_02_bonus_adds_30_min(void)
{
    for (size_t i = 5; i < 7; i++) {
        use_trial(i);
        TEST_ASSERT_EQUAL_INT64(M(35), adjust_total(M(5), ADJUST_UP, ADJUST_BONUS_REPEAT));
        TEST_ASSERT_EQUAL_INT64(H(1) + M(11), adjust_total(H(1) + M(11) - M(30), ADJUST_UP, ADJUST_BONUS_REPEAT));
        TEST_ASSERT_EQUAL_INT64(M(30), adjust_total(0, ADJUST_UP, ADJUST_BONUS_REPEAT));
        TEST_ASSERT_EQUAL_INT64(H(24), adjust_total(H(23) + M(45), ADJUST_UP, ADJUST_BONUS_REPEAT));
    }
    TEST_ASSERT_EQUAL_CHAR('F', adjust_trial_profile_letter(5));
    TEST_ASSERT_EQUAL_CHAR('G', adjust_trial_profile_letter(6));
    TEST_ASSERT_EQUAL(ADJUST_BONUS_PROGRAM, adjust_trial_profile(5)->bonus_button);
    TEST_ASSERT_EQUAL(ADJUST_BONUS_PUSH, adjust_trial_profile(6)->bonus_button);
    for (size_t i = 0; i < 5; i++) {
        TEST_ASSERT_EQUAL(ADJUST_BONUS_NONE, adjust_trial_profile(i)->bonus_button);
    }
}

/* F et G : 11 et 14 min, 35 min sont des arrêts de la molette tenue. */
static void test_REG_03_milestones_FG_reach_11_14_35(void)
{
    use_trial(5);
    TEST_ASSERT_EQUAL_INT64(M(11), adjust_total(M(10), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(14), adjust_total(M(13), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(35), adjust_total(M(30), ADJUST_UP, 1));
    TEST_ASSERT_EQUAL_INT64(M(3) + S(30), adjust_total(M(3), ADJUST_UP, 1));
}

/* Profil H : le bonus peut aussi retirer 30 min, borné à 0. */
static void test_REG_02_bonus_down_subtracts_30_min(void)
{
    use_trial(7);
    TEST_ASSERT_EQUAL_CHAR('H', adjust_trial_profile_letter(7));
    TEST_ASSERT_TRUE(adjust_trial_profile(7)->bonus_follows_direction);
    TEST_ASSERT_FALSE(adjust_trial_profile(6)->bonus_follows_direction);
    TEST_ASSERT_EQUAL_INT64(H(1), adjust_total(H(1) + M(30), ADJUST_DOWN, ADJUST_BONUS_REPEAT));
    TEST_ASSERT_EQUAL_INT64(0, adjust_total(M(20), ADJUST_DOWN, ADJUST_BONUS_REPEAT));
    TEST_ASSERT_EQUAL_INT64(M(5), adjust_total(M(35), ADJUST_DOWN, ADJUST_BONUS_REPEAT));
}

/* Le profil par défaut ne change pas : ni jalons ni plancher. */
static void test_REG_03_default_profile_has_no_milestones(void)
{
    const adjust_profile_t *p = adjust_default_profile();
    TEST_ASSERT_NULL(p->milestones);
    TEST_ASSERT_NULL(p->hold_floors);
    TEST_ASSERT_EQUAL_INT64(M(5) + S(30), adjust_total(M(5), ADJUST_UP, 1));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_76_default_profile_is_the_constants);
    RUN_TEST(test_INK_76_profile_changes_steps);
    RUN_TEST(test_REG_02_from_zero_step_of_5_s);
    RUN_TEST(test_REG_02_from_2_h_step_of_5_min);
    RUN_TEST(test_REG_04_step_from_table);
    RUN_TEST(test_REG_02_going_down_uses_lower_tier);
    RUN_TEST(test_REG_01_from_displayed_value);
    RUN_TEST(test_REG_03_acceleration_while_held);
    RUN_TEST(test_PLG_01_minimum_5_s_and_zero);
    RUN_TEST(test_ERR_06_bounds);
    RUN_TEST(test_PLG_03_short_countdown);
    RUN_TEST(test_REG_01_round_trip);
    RUN_TEST(test_REG_03_held_while_counting_down);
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
    RUN_TEST(test_REG_02_trial_profiles_three_tiers);
    RUN_TEST(test_REG_03_milestones_short_press_is_one_step);
    RUN_TEST(test_REG_03_milestones_A_up);
    RUN_TEST(test_REG_03_milestones_A_down);
    RUN_TEST(test_REG_03_milestones_from_off_milestone_value);
    RUN_TEST(test_REG_03_milestones_strictly_beyond);
    RUN_TEST(test_ERR_06_milestones_stop_at_24_h);
    RUN_TEST(test_REG_03_milestones_B_pasta_times);
    RUN_TEST(test_REG_03_milestones_C_fine_lists);
    RUN_TEST(test_REG_02_trial_every_whole_minute_reachable);
    RUN_TEST(test_REG_03_D_round_steps_while_held);
    RUN_TEST(test_REG_02_D_floor_never_below_tier);
    RUN_TEST(test_REG_03_D_no_inherited_multiplier);
    RUN_TEST(test_REG_02_bonus_adds_30_min);
    RUN_TEST(test_REG_02_bonus_down_subtracts_30_min);
    RUN_TEST(test_REG_03_milestones_FG_reach_11_14_35);
    RUN_TEST(test_REG_03_milestones_E_every_30_s_up_to_5_min);
    RUN_TEST(test_REG_03_milestones_down_below_first_milestone_uses_steps);
    RUN_TEST(test_REG_03_default_profile_has_no_milestones);
    return UNITY_END();
}
