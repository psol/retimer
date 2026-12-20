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
    /* Plus de période fixe : une répétition à chaque lecture (INK-76). */
    TEST_ASSERT_EQUAL(1, read_input(t0 + CST_REPEAT_DELAY_MS + 5, UP));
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

/*
 * REG-03 (maintien) : après le délai, `input` signale une répétition à chaque
 * lecture (repeat = 1) ; la file d'événements les filtre et les numérote
 * (test_event_queue.c).
 */
static void test_REG_03_repeat_while_held(void)
{
    int64_t t0 = CST_DEBOUNCE_MS;
    read_input(0, UP);
    read_input(t0, UP);
    TEST_ASSERT_EQUAL(0, read_input(t0 + CST_REPEAT_DELAY_MS - 1, UP));
    TEST_ASSERT_EQUAL_INT64(t0 + CST_REPEAT_DELAY_MS, input_next_wakeup(&s));
    for (int i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL(1, read_input(t0 + CST_REPEAT_DELAY_MS + 5 * i, UP));
        TEST_ASSERT_EQUAL(EV_TOTAL_PLUS, ev[0].type);
        TEST_ASSERT_TRUE(ev[0].repeat > 0);
    }
    /* Le relâchement arrête la répétition. */
    TEST_ASSERT_EQUAL(1, release(t0 + 1000));
    TEST_ASSERT_EQUAL(EV_RELEASED, ev[0].type);
    TEST_ASSERT_EQUAL_INT64(INT64_MAX, input_next_wakeup(&s));
    TEST_ASSERT_FALSE(input_busy(&s));
}

/* INK-76 : le profil donne le délai de la première répétition. */
static void test_INK_76_profile_sets_repeat_delay(void)
{
    adjust_profile_t p = *adjust_default_profile();
    p.repeat_delay_ms = 300;
    input_set_profile(&s, &p);
    read_input(0, UP);
    read_input(CST_DEBOUNCE_MS, UP);
    TEST_ASSERT_EQUAL(0, read_input(CST_DEBOUNCE_MS + 299, UP));
    TEST_ASSERT_EQUAL(1, read_input(CST_DEBOUNCE_MS + 300, UP));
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
    RUN_TEST(test_INK_76_profile_sets_repeat_delay);
    RUN_TEST(test_INK_68_wake_press_is_ignored_until_release);
    RUN_TEST(test_power_on_press_is_ignored);
    RUN_TEST(test_two_buttons);
    return UNITY_END();
}
