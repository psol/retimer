/*
 * Tests de la logique de saisie (docs/EINK.md, section 10) :
 * anti-rebond, répétition au maintien de la molette, correspondance des
 * commandes avec CMD-01, CMD-02, CMD-03 et CMD-09, relâchement (INK-61),
 * pas d'extinction au maintien (INK-71), lecture du bouton P.
 */
#include "constants.h"
#include "input.h"
#include "unity.h"

static input_t s;
static input_event_t ev[8];

void setUp(void) { input_init(&s); }
void tearDown(void) {}

static size_t read_input(int64_t t, uint32_t pressed)
{
    return input_process(&s, t, pressed, ev, 8);
}

#define UP INPUT_MASK(BUTTON_UP)
#define DOWN INPUT_MASK(BUTTON_DOWN)
#define PUSH INPUT_MASK(BUTTON_PUSH)
#define REMINDER INPUT_MASK(BUTTON_REMINDER)
#define PROGRAM INPUT_MASK(BUTTON_PROGRAM)

/* CMD-01 : molette haut et bas règlent la globale. */
static void test_CMD_01_wheel_up_and_down(void)
{
    read_input(0, UP);
    TEST_ASSERT_EQUAL(1, read_input(CST_DEBOUNCE_MS, UP));
    TEST_ASSERT_EQUAL(EV_TOTAL_PLUS, ev[0].type);
    TEST_ASSERT_EQUAL_UINT32(0, ev[0].repeat);
    read_input(100, 0);
    read_input(100 + CST_DEBOUNCE_MS, 0);
    read_input(200, DOWN);
    TEST_ASSERT_EQUAL(1, read_input(200 + CST_DEBOUNCE_MS, DOWN));
    TEST_ASSERT_EQUAL(EV_TOTAL_MINUS, ev[0].type);
}

/* CMD-02 : le bouton sous la molette passe au rappel suivant. */
static void test_CMD_02_reminder_button(void)
{
    read_input(0, REMINDER);
    TEST_ASSERT_EQUAL(1, read_input(CST_DEBOUNCE_MS, REMINDER));
    TEST_ASSERT_EQUAL(EV_NEXT_REMINDER, ev[0].type);
    /* Pas de répétition : un appui = un intervalle. */
    TEST_ASSERT_EQUAL(0, read_input(CST_DEBOUNCE_MS + 2999, REMINDER));
}

/*
 * INK-71 : le bouton du rappel est aussi le bouton marche, mais le maintenir
 * n'éteint plus rien : ni événement, ni réveil programmé, même après 10 s.
 */
static void test_INK_71_held_reminder_button_has_no_effect(void)
{
    read_input(0, REMINDER);
    TEST_ASSERT_EQUAL(1, read_input(CST_DEBOUNCE_MS, REMINDER));
    TEST_ASSERT_EQUAL_INT64(INT64_MAX, input_next_wakeup(&s));
    TEST_ASSERT_EQUAL(0, read_input(CST_DEBOUNCE_MS + 3000, REMINDER));
    TEST_ASSERT_EQUAL(0, read_input(10000, REMINDER));
    TEST_ASSERT_EQUAL(0, read_input(60000, REMINDER));
}

/* Lecture de P (INK-72 : l'effet est à l'étape 6) : le bouton au-dessus de l'écran donne l'action P, sans répétition. */
static void test_program_button_is_P_action(void)
{
    read_input(0, PROGRAM);
    TEST_ASSERT_EQUAL(1, read_input(CST_DEBOUNCE_MS, PROGRAM));
    TEST_ASSERT_EQUAL(EV_LAST_PROGRAM, ev[0].type);
    TEST_ASSERT_EQUAL_UINT32(0, ev[0].repeat);
    TEST_ASSERT_EQUAL_INT64(INT64_MAX, input_next_wakeup(&s));
    TEST_ASSERT_EQUAL(0, read_input(10000, PROGRAM));
}

/* Relâche le bouton à l'instant t et rend le nombre d'événements. */
static size_t release(int64_t t)
{
    read_input(t, 0);
    return read_input(t + CST_DEBOUNCE_MS, 0);
}

/* INK-61 : un cran de molette, puis le relâchement, une seule fois. */
static void test_INK_61_released_after_one_click(void)
{
    read_input(0, UP);
    TEST_ASSERT_EQUAL(1, read_input(CST_DEBOUNCE_MS, UP));
    TEST_ASSERT_EQUAL(EV_TOTAL_PLUS, ev[0].type);
    TEST_ASSERT_EQUAL(1, release(100));
    TEST_ASSERT_EQUAL(EV_RELEASED, ev[0].type);
    TEST_ASSERT_EQUAL(0, read_input(500, 0));
}

/* INK-61 : pas de relâchement tant que la molette tient, répétitions comprises. */
static void test_INK_61_released_after_repeats(void)
{
    int64_t t0 = CST_DEBOUNCE_MS;
    read_input(0, UP);
    read_input(t0, UP);
    TEST_ASSERT_EQUAL(1, read_input(t0 + CST_REPEAT_DELAY_MS, UP));
    TEST_ASSERT_EQUAL(EV_TOTAL_PLUS, ev[0].type);
    /* La répétition 1 est dessinée, puis lue : la suivante peut partir. */
    input_display_begin(&s);
    input_display_end(&s, t0 + CST_REPEAT_DELAY_MS + 100);
    TEST_ASSERT_EQUAL(1, read_input(t0 + CST_REPEAT_DELAY_MS + 100 +
                                        CST_HOLD_READ_MS, UP));
    TEST_ASSERT_EQUAL(EV_TOTAL_PLUS, ev[0].type);
    TEST_ASSERT_EQUAL(1, release(t0 + 2000));
    TEST_ASSERT_EQUAL(EV_RELEASED, ev[0].type);
}

/* INK-61 : bouton R tenu longtemps, relâchement seulement à la fin. */
static void test_INK_61_released_after_held_reminder_button(void)
{
    read_input(0, REMINDER);
    TEST_ASSERT_EQUAL(1, read_input(CST_DEBOUNCE_MS, REMINDER));
    TEST_ASSERT_EQUAL(0, read_input(5000, REMINDER));
    TEST_ASSERT_EQUAL(1, release(5100));
    TEST_ASSERT_EQUAL(EV_RELEASED, ev[0].type);
}

/* INK-61 : deux boutons, relâchement quand le dernier est lâché. */
static void test_INK_61_released_when_last_button_lets_go(void)
{
    read_input(0, UP | REMINDER);
    TEST_ASSERT_EQUAL(2, read_input(CST_DEBOUNCE_MS, UP | REMINDER));
    read_input(100, REMINDER);
    TEST_ASSERT_EQUAL(0, read_input(100 + CST_DEBOUNCE_MS, REMINDER));
    TEST_ASSERT_EQUAL(1, release(300));
    TEST_ASSERT_EQUAL(EV_RELEASED, ev[0].type);
}

/* INK-61 : le relâchement de P aussi. */
static void test_INK_61_released_after_program(void)
{
    read_input(0, PROGRAM);
    read_input(CST_DEBOUNCE_MS, PROGRAM);
    TEST_ASSERT_EQUAL(1, release(100));
    TEST_ASSERT_EQUAL(EV_RELEASED, ev[0].type);
}

/* Un rebond au relâchement ne produit pas deux relâchements. */
static void test_INK_61_released_not_on_bounce(void)
{
    read_input(0, UP);
    read_input(CST_DEBOUNCE_MS, UP);
    read_input(100, 0);
    read_input(105, UP);
    TEST_ASSERT_EQUAL(0, read_input(105 + CST_DEBOUNCE_MS, UP));
}

/* CMD-03 : l'appui sur la molette acquitte. */
static void test_CMD_03_push_acknowledges(void)
{
    read_input(0, PUSH);
    TEST_ASSERT_EQUAL(1, read_input(CST_DEBOUNCE_MS, PUSH));
    TEST_ASSERT_EQUAL(EV_ACKNOWLEDGE, ev[0].type);
    TEST_ASSERT_EQUAL(0, read_input(5000, PUSH));
}

/* Anti-rebond : un rebond plus court que CST_DEBOUNCE_MS est ignoré. */
static void test_debounce(void)
{
    read_input(0, UP);
    read_input(5, 0);
    read_input(8, UP);
    TEST_ASSERT_EQUAL(0, read_input(8 + CST_DEBOUNCE_MS - 1, UP));
    TEST_ASSERT_EQUAL(1, read_input(8 + CST_DEBOUNCE_MS, UP));
    /* Un rebond au relâchement ne crée pas de deuxième appui. */
    read_input(300, 0);
    read_input(305, UP);
    read_input(310, 0);
    TEST_ASSERT_EQUAL(1, read_input(310 + CST_DEBOUNCE_MS, 0));
    TEST_ASSERT_EQUAL(EV_RELEASED, ev[0].type);
    TEST_ASSERT_EQUAL(0, read_input(500, 0));
}

/* REG-03 (maintien) : répétition après un délai, rang croissant. */
static void test_REG_03_repeat_while_held(void)
{
    int64_t t0 = CST_DEBOUNCE_MS;
    read_input(0, UP);
    read_input(t0, UP);
    TEST_ASSERT_EQUAL(0, read_input(t0 + CST_REPEAT_DELAY_MS - 1, UP));
    TEST_ASSERT_EQUAL(1, read_input(t0 + CST_REPEAT_DELAY_MS, UP));
    TEST_ASSERT_EQUAL_UINT32(1, ev[0].repeat);
    /* La répétition 1 n'est pas dessinée : la 2 attend (INK-76). */
    int64_t t = t0 + CST_REPEAT_DELAY_MS + 10;
    TEST_ASSERT_EQUAL(0, read_input(t, UP));
    input_display_begin(&s);
    input_display_end(&s, t + 330);
    TEST_ASSERT_EQUAL(0, read_input(t + 330 + CST_HOLD_READ_MS - 1, UP));
    t = t + 330 + CST_HOLD_READ_MS;
    TEST_ASSERT_EQUAL(1, read_input(t, UP));
    TEST_ASSERT_EQUAL_UINT32(2, ev[0].repeat);
    /* Le relâchement arrête la répétition. */
    TEST_ASSERT_EQUAL(1, release(t + 10));
    TEST_ASSERT_EQUAL_INT64(INT64_MAX, input_next_wakeup(&s));
    TEST_ASSERT_FALSE(input_busy(&s));
}

/*
 * INK-76 : molette tenue, la répétition suivante n'est émise qu'une fois la
 * mise à jour de l'écran finie et la valeur restée visible CST_HOLD_READ_MS ;
 * le rythme est celui de l'écran, quelle que soit sa durée.
 */
static void test_INK_76_repeat_follows_the_display(void)
{
    int64_t t = 0;
    read_input(t, UP);
    read_input(t + CST_DEBOUNCE_MS, UP);
    t = CST_DEBOUNCE_MS;
    /* Le premier cran provoque une mise à jour de 330 ms. */
    input_display_begin(&s);
    input_display_end(&s, t + 120);
    /* Première répétition : après le délai, écran libre. */
    t += CST_REPEAT_DELAY_MS;
    TEST_ASSERT_EQUAL(1, read_input(t, UP));
    TEST_ASSERT_EQUAL_UINT32(1, ev[0].repeat);
    /* Elle déclenche une mise à jour de 650 ms (écran plus lent). */
    input_display_begin(&s);
    for (int64_t dt = 0; dt < 650; dt += 20) {
        TEST_ASSERT_EQUAL(0, read_input(t + dt, UP)); /* écran occupé */
    }
    input_display_end(&s, t + 650);
    TEST_ASSERT_EQUAL(0, read_input(t + 650 + CST_HOLD_READ_MS - 1, UP));
    TEST_ASSERT_EQUAL(1, read_input(t + 650 + CST_HOLD_READ_MS, UP));
    TEST_ASSERT_EQUAL_UINT32(2, ev[0].repeat);
}

/* INK-76 : sans mise à jour (borne atteinte), la molette ne reste pas bloquée. */
static void test_INK_76_repeat_not_stuck_without_update(void)
{
    read_input(0, UP);
    read_input(CST_DEBOUNCE_MS, UP);
    int64_t t = CST_DEBOUNCE_MS + CST_REPEAT_DELAY_MS;
    TEST_ASSERT_EQUAL(1, read_input(t, UP));
    TEST_ASSERT_EQUAL(0, read_input(t + CST_HOLD_STALL_MS - 1, UP));
    TEST_ASSERT_EQUAL(1, read_input(t + CST_HOLD_STALL_MS, UP));
}

/*
 * INK-76 : un appui distinct n'est jamais perdu, écran occupé ou non :
 * quatre appuis brefs pendant une mise à jour, quatre événements.
 */
static void test_INK_76_distinct_presses_never_lost(void)
{
    input_display_begin(&s);
    int64_t t = 0;
    int count = 0;
    for (int i = 0; i < 4; i++) {
        read_input(t, UP);
        count += (int)read_input(t + CST_DEBOUNCE_MS, UP);
        TEST_ASSERT_EQUAL_UINT32(0, ev[0].repeat);
        read_input(t + 60, 0);
        read_input(t + 60 + CST_DEBOUNCE_MS, 0);
        t += 100;
    }
    TEST_ASSERT_EQUAL(4, count);
}

/* INK-76 : le profil donne le délai de la première répétition et le temps de lecture. */
static void test_INK_76_profile_sets_delays(void)
{
    adjust_profile_t p = *adjust_default_profile();
    p.repeat_delay_ms = 300;
    p.hold_read_ms = 50;
    input_set_profile(&s, &p);
    read_input(0, UP);
    read_input(CST_DEBOUNCE_MS, UP);
    TEST_ASSERT_EQUAL(0, read_input(CST_DEBOUNCE_MS + 299, UP));
    TEST_ASSERT_EQUAL(1, read_input(CST_DEBOUNCE_MS + 300, UP));
    int64_t t = CST_DEBOUNCE_MS + 300;
    input_display_begin(&s);
    input_display_end(&s, t + 100);
    TEST_ASSERT_EQUAL(0, read_input(t + 149, UP));
    TEST_ASSERT_EQUAL(1, read_input(t + 150, UP));
}

/* Un nouvel appui repart du premier rang (pas d'accélération). */
static void test_REG_03_new_press_starts_over(void)
{
    read_input(0, UP);
    read_input(CST_DEBOUNCE_MS, UP);
    read_input(2000, UP);
    release(2100);
    read_input(3000, UP);
    TEST_ASSERT_EQUAL(1, read_input(3000 + CST_DEBOUNCE_MS, UP));
    TEST_ASSERT_EQUAL_UINT32(0, ev[0].repeat);
}

/*
 * INK-68 : l'appui qui a réveillé la carte est ignoré jusqu'au relâchement,
 * sans événement (ni action ni relâchement) : il réveille seulement.
 */
static void test_INK_68_wake_press_is_ignored_until_release(void)
{
    input_ignore_until_release(&s, BUTTON_UP);
    TEST_ASSERT_EQUAL(0, read_input(0, UP));
    TEST_ASSERT_EQUAL(0, read_input(CST_REPEAT_DELAY_MS + 100, UP));
    TEST_ASSERT_EQUAL(0, release(CST_REPEAT_DELAY_MS + 200));
    TEST_ASSERT_EQUAL(0, read_input(CST_REPEAT_DELAY_MS + 300, 0));
    /* Le geste suivant agit. */
    read_input(CST_REPEAT_DELAY_MS + 1000, UP);
    TEST_ASSERT_EQUAL(1, read_input(CST_REPEAT_DELAY_MS + 1000 + CST_DEBOUNCE_MS, UP));
    TEST_ASSERT_EQUAL(EV_TOTAL_PLUS, ev[0].type);
}

/* À l'allumage, le bouton marche encore tenu ne compte pas et n'éteint pas. */
static void test_power_on_press_is_ignored(void)
{
    input_ignore_until_release(&s, BUTTON_REMINDER);
    TEST_ASSERT_EQUAL(0, read_input(0, REMINDER));
    TEST_ASSERT_EQUAL(0, read_input(10000, REMINDER));
    read_input(10100, 0);
    /* INK-71 : le relâchement de l'appui d'allumage ne produit rien. */
    TEST_ASSERT_EQUAL(0, read_input(10100 + CST_DEBOUNCE_MS, 0));
    /* L'appui suivant compte normalement. */
    read_input(11000, REMINDER);
    TEST_ASSERT_EQUAL(1, read_input(11000 + CST_DEBOUNCE_MS, REMINDER));
    TEST_ASSERT_EQUAL(EV_NEXT_REMINDER, ev[0].type);
}

/* Deux boutons en même temps : deux événements. */
static void test_two_buttons(void)
{
    read_input(0, UP | REMINDER);
    TEST_ASSERT_EQUAL(2, read_input(CST_DEBOUNCE_MS, UP | REMINDER));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_CMD_01_wheel_up_and_down);
    RUN_TEST(test_CMD_02_reminder_button);
    RUN_TEST(test_CMD_03_push_acknowledges);
    RUN_TEST(test_INK_71_held_reminder_button_has_no_effect);
    RUN_TEST(test_program_button_is_P_action);
    RUN_TEST(test_INK_61_released_after_one_click);
    RUN_TEST(test_INK_61_released_after_repeats);
    RUN_TEST(test_INK_61_released_after_held_reminder_button);
    RUN_TEST(test_INK_61_released_when_last_button_lets_go);
    RUN_TEST(test_INK_61_released_after_program);
    RUN_TEST(test_INK_61_released_not_on_bounce);
    RUN_TEST(test_debounce);
    RUN_TEST(test_REG_03_repeat_while_held);
    RUN_TEST(test_REG_03_new_press_starts_over);
    RUN_TEST(test_INK_76_repeat_follows_the_display);
    RUN_TEST(test_INK_76_repeat_not_stuck_without_update);
    RUN_TEST(test_INK_76_distinct_presses_never_lost);
    RUN_TEST(test_INK_76_profile_sets_delays);
    RUN_TEST(test_INK_68_wake_press_is_ignored_until_release);
    RUN_TEST(test_power_on_press_is_ignored);
    RUN_TEST(test_two_buttons);
    return UNITY_END();
}
