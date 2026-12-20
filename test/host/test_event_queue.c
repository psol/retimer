/*
 * Tests de la file des événements de saisie (INK-76, docs/coreink.md,
 * section 2) : molette tenue au rythme de l'écran, une seule répétition en
 * attente, numérotation, temps de lecture, appuis distincts jamais perdus,
 * et enchaînement avec `input` et la machine `kitchen_timer`.
 */
#include "adjust.h"
#include "constants.h"
#include "event_queue.h"
#include "input.h"
#include "kitchen_timer.h"
#include "unity.h"

static event_queue_t q;
static input_event_t out[16];

void setUp(void) { event_queue_init(&q, CST_HOLD_READ_MS); }
void tearDown(void) {}

static input_event_t ev(input_type_t type, uint32_t repeat)
{
    input_event_t e = {type, repeat};
    return e;
}

/* Une seule répétition en attente : les suivantes sont écartées. */
static void test_INK_76_only_one_repeat_waits(void)
{
    for (int i = 0; i < 100; i++) {
        event_queue_push(&q, ev(EV_TOTAL_PLUS, 1));
    }
    TEST_ASSERT_EQUAL(1, event_queue_pop(&q, 0, out, 16));
    TEST_ASSERT_EQUAL(EV_TOTAL_PLUS, out[0].type);
    TEST_ASSERT_FALSE(event_queue_pending(&q));
}

/* REG-03 : les répétitions gardées sont numérotées 1, 2, 3… */
static void test_INK_76_REG_03_repeats_numbered_when_kept(void)
{
    event_queue_push(&q, ev(EV_TOTAL_PLUS, 0));
    for (uint32_t k = 1; k <= 3; k++) {
        event_queue_push(&q, ev(EV_TOTAL_PLUS, 1));
        event_queue_push(&q, ev(EV_TOTAL_PLUS, 1)); /* écartée */
        size_t n = event_queue_pop(&q, 1000 * k, out, 16);
        TEST_ASSERT_EQUAL(k == 1 ? 2 : 1, n);
        TEST_ASSERT_EQUAL_UINT32(k, out[n - 1].repeat);
    }
    /* Un nouvel appui puis sa première répétition repartent de 1. */
    event_queue_push(&q, ev(EV_TOTAL_MINUS, 0));
    event_queue_push(&q, ev(EV_TOTAL_MINUS, 1));
    size_t n = event_queue_pop(&q, 9000, out, 16);
    TEST_ASSERT_EQUAL(2, n);
    TEST_ASSERT_EQUAL_UINT32(0, out[0].repeat);
    TEST_ASSERT_EQUAL_UINT32(1, out[1].repeat);
}

/* INK-76 : la répétition attend le temps de lecture après la fin du dessin. */
static void test_INK_76_repeat_waits_for_read_time(void)
{
    event_queue_hold_repeats(&q, 1000);
    event_queue_push(&q, ev(EV_TOTAL_PLUS, 1));
    TEST_ASSERT_EQUAL(0, event_queue_pop(&q, 1000 + CST_HOLD_READ_MS - 1, out, 16));
    TEST_ASSERT_TRUE(event_queue_pending(&q));
    TEST_ASSERT_EQUAL(1, event_queue_pop(&q, 1000 + CST_HOLD_READ_MS, out, 16));
}

/*
 * INK-76 : appuis distincts jamais perdus ni retardés, même pendant le temps
 * de lecture : quatre appuis brefs, quatre pas, dans l'ordre.
 */
static void test_INK_76_distinct_presses_never_lost_or_delayed(void)
{
    event_queue_hold_repeats(&q, 1000);
    event_queue_push(&q, ev(EV_TOTAL_PLUS, 1)); /* retenue */
    for (int i = 0; i < 4; i++) {
        event_queue_push(&q, ev(EV_TOTAL_PLUS, 0));
        event_queue_push(&q, ev(EV_RELEASED, 0));
    }
    /* Le premier appui distinct écarte-t-il la répétition ? Non : seul le relâchement. */
    size_t n = event_queue_pop(&q, 1010, out, 16);
    int presses = 0;
    for (size_t i = 0; i < n; i++) {
        presses += out[i].type == EV_TOTAL_PLUS && out[i].repeat == 0;
    }
    TEST_ASSERT_EQUAL(4, presses);
}

/*
 * INK-76 : tenu, relâché pendant le dessin d'une valeur, puis appui bref :
 * la répétition non appliquée disparaît (la valeur réglée est celle
 * affichée) et l'appui bref est livré aussitôt.
 */
static void test_INK_76_release_drops_pending_repeat_then_short_press(void)
{
    event_queue_hold_repeats(&q, 1000);
    event_queue_push(&q, ev(EV_TOTAL_PLUS, 1));
    event_queue_push(&q, ev(EV_RELEASED, 0));
    event_queue_push(&q, ev(EV_TOTAL_PLUS, 0));
    size_t n = event_queue_pop(&q, 1010, out, 16);
    TEST_ASSERT_EQUAL(2, n);
    TEST_ASSERT_EQUAL(EV_RELEASED, out[0].type);
    TEST_ASSERT_EQUAL(EV_TOTAL_PLUS, out[1].type);
    TEST_ASSERT_EQUAL_UINT32(0, out[1].repeat);
}

/* La file ne déborde pas, même si la boucle principale ne la vide pas. */
static void test_INK_76_queue_never_overflows(void)
{
    for (int i = 0; i < 10000; i++) {
        event_queue_push(&q, ev(EV_TOTAL_PLUS, 1));
    }
    TEST_ASSERT_EQUAL(1, event_queue_pop(&q, 0, out, 16));
}

/*
 * INK-76, enchaînement `input` → file → `kitchen_timer` avec un écran de
 * durée variable : molette tenue 10 s puis relâchée. À chaque dessin, une
 * seule valeur a été appliquée : la suite des valeurs dessinées est celle du
 * réglage pas à pas (aucun saut), et au relâchement la valeur réglée est la
 * dernière dessinée.
 */
static int run_held_wheel(int draw_ms)
{
    input_t in;
    input_init(&in);
    event_queue_t eq;
    event_queue_init(&eq, CST_HOLD_READ_MS);
    ktimer_t m;
    ktimer_init(&m);
    input_event_t evs[8], popped[8];
    int64_t draw_end = -1000;
    int draws = 0;
    int64_t last_drawn = 0;

    for (int64_t t = 0; t < 12000; t += 5) {
        uint32_t pressed = t < 10000 ? INPUT_MASK(BUTTON_UP) : 0;
        size_t k = input_process(&in, t, pressed, evs, 8);
        for (size_t i = 0; i < k; i++) {
            event_queue_push(&eq, evs[i]);
        }
        if (t < draw_end) {
            continue; /* la boucle principale est bloquée par le dessin */
        }
        size_t n = event_queue_pop(&eq, t, popped, 8);
        int steps = 0;
        for (size_t i = 0; i < n; i++) {
            if (popped[i].type == EV_TOTAL_PLUS) {
                ktimer_event(&m, t, KEV_TOTAL_UP, popped[i].repeat);
                steps++;
            } else if (popped[i].type == EV_RELEASED) {
                ktimer_event(&m, t, KEV_RELEASED, 0);
            }
        }
        TEST_ASSERT_TRUE(steps <= 1); /* jamais plusieurs valeurs d'un coup */
        if (steps == 1) {
            draws++;
            draw_end = t + draw_ms;
            event_queue_hold_repeats(&eq, draw_end);
            last_drawn = m.total_ms;
        }
    }
    TEST_ASSERT_TRUE(draws > 5);
    TEST_ASSERT_EQUAL_INT64(last_drawn, m.total_ms);
    return draws;
}

static void test_INK_76_held_wheel_every_value_is_drawn(void)
{
    int previous = 1000000;
    for (int draw_ms = 100; draw_ms <= 700; draw_ms += 200) {
        int draws = run_held_wheel(draw_ms);
        /* Le rythme est celui de l'écran : plus lent, moins de valeurs. */
        TEST_ASSERT_TRUE(draws < previous);
        previous = draws;
    }
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_76_only_one_repeat_waits);
    RUN_TEST(test_INK_76_REG_03_repeats_numbered_when_kept);
    RUN_TEST(test_INK_76_repeat_waits_for_read_time);
    RUN_TEST(test_INK_76_distinct_presses_never_lost_or_delayed);
    RUN_TEST(test_INK_76_release_drops_pending_repeat_then_short_press);
    RUN_TEST(test_INK_76_queue_never_overflows);
    RUN_TEST(test_INK_76_held_wheel_every_value_is_drawn);
    return UNITY_END();
}
