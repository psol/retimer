/*
 * Tests du choix partiel ou complet de l'écran e-ink (eink_refresh.h,
 * docs/EINK.md, INK-20 et INK-21), seuls ou avec la vraie minuterie.
 */
#include <string.h>

#include "constants.h"
#include "controller.h"
#include "eink_refresh.h"
#include "fixtures.h"
#include "render.h"
#include "unity.h"

#define S(x) ((int64_t)(x) * SECOND_MS)
#define M(x) ((int64_t)(x) * MINUTE_MS)

#define T0 ((int64_t)1000000)

static eink_refresh_t r;
static controller_t c;
static ktimer_t m;
static ktimer_view_t view;

void setUp(void)
{
    eink_refresh_init(&r);
    controller_init(&c);
    ktimer_init(&m);
    m.state = STATE_SLEEP; /* VEILLE (INK-68) */
}
void tearDown(void) {}

static void look(int64_t t) { ktimer_view(&m, t, &view); }

static controller_result_t press(input_type_t type, bool long_press,
                                 int64_t now)
{
    input_event_t ev = {type, long_press};
    return controller_apply(&c, &m, &ev, now);
}

/* Règle la globale, laisse démarrer le décompte, rend l'instant du départ. */
static int64_t start_countdown(int64_t total)
{
    int64_t start = fixture_countdown(&m, T0, total, 0);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, m.state);
    return start;
}

static ktimer_view_t alert_view(bool reminder, bool end, bool inverted)
{
    ktimer_view_t v;
    memset(&v, 0, sizeof v);
    v.state = end ? STATE_OVERRUN : STATE_COUNTDOWN;
    v.reminder_alert = reminder;
    v.end_alert = end;
    v.alert_inverted = inverted;
    return v;
}

/* Mise à jour choisie pour l'image de la vue `v`. */
static eink_update_t choose(const ktimer_view_t *v, bool changed)
{
    eink_frame_t frame = {
        .changed = changed,
        .inverted = render_is_inverted(v),
        .idle = v->state == STATE_SLEEP,
        .dimmed = v->reminder_unavailable,
    };
    return eink_refresh_choose(&r, &frame);
}

/* Mise à jour choisie pour une image changée. */
static eink_update_t update_of(const ktimer_view_t *v)
{
    return choose(v, true);
}

static bool full(const ktimer_view_t *v)
{
    return update_of(v) == EINK_FULL;
}

/*
 * Premier affichage après eink_refresh_init : complet (INK-20), consommé ici
 * pour que les tests des alertes partent d'un écran connu.
 */
static void first_display(const ktimer_view_t *v)
{
    TEST_ASSERT_TRUE(full(v));
}

/* INK-21, soirée 1, B5 : complet à l'entrée et à la sortie d'une alerte inversée. */
static void test_INK_21_B5_full_refresh_around_inverted_alert(void)
{
    ktimer_view_t normal = alert_view(false, false, false);
    ktimer_view_t reminder = alert_view(true, false, true);
    ktimer_view_t end = alert_view(false, true, true);

    first_display(&normal);
    TEST_ASSERT_FALSE(full(&normal));
    TEST_ASSERT_TRUE(full(&reminder));
    TEST_ASSERT_FALSE(full(&reminder));
    TEST_ASSERT_TRUE(full(&normal));
    TEST_ASSERT_FALSE(full(&normal));
    TEST_ASSERT_TRUE(full(&end));
    /* Du rappel à la fin, l'écran reste inversé : partiel suffit. */
    eink_refresh_init(&r);
    first_display(&reminder);
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&end));
}

/*
 * INK-78 : complet à la sortie du grisé de la zone du rappel (0:59 → 1:00 au
 * réglage), pas à l'entrée, ni tant que la zone reste grisée.
 */
static void test_INK_78_full_refresh_when_leaving_dimmed_reminder(void)
{
    ktimer_view_t normal = alert_view(false, false, false);
    ktimer_view_t dimmed = normal;
    dimmed.reminder_unavailable = true;
    first_display(&normal);
    TEST_ASSERT_FALSE(full(&dimmed));  /* entrée : partiel */
    TEST_ASSERT_FALSE(full(&dimmed));  /* reste grisé : partiel */
    TEST_ASSERT_TRUE(full(&normal));   /* sortie : complet */
    TEST_ASSERT_FALSE(full(&normal));
}

/* Une alerte non inversée compte comme un affichage normal. */
static void test_INK_21_B5_non_inverted_phase_counts_as_normal(void)
{
    ktimer_view_t normal = alert_view(false, false, false);
    ktimer_view_t other = alert_view(true, false, false);
    first_display(&normal);
    TEST_ASSERT_FALSE(full(&other));
}

/* Avec la vraie minuterie : entrée en alerte de fin, puis acquittement. */
static void test_INK_21_B5_with_timer(void)
{
    int64_t start = start_countdown(S(30));
    look(start + S(1));
    first_display(&view);
    TEST_ASSERT_FALSE(full(&view));
    int64_t t = start + S(31);
    ktimer_advance(&m, t);
    look(t);
    TEST_ASSERT_TRUE(view.end_alert && view.alert_inverted);
    TEST_ASSERT_TRUE(full(&view));
    press(EV_PUSH, false, t + 1);
    look(t + 1);
    TEST_ASSERT_TRUE(full(&view));
}

/* ---- Complet à l'allumage, à la sortie de la Veille, borne (INK-20) ------ */

/*
 * INK-20 : le premier affichage après eink_refresh_init (démarrage du
 * programme, allumage) est complet, même si l'image paraît identique à celle
 * qu'on croit affichée ; ensuite, une image identique ne fait rien.
 */
static void test_INK_20_first_display_is_full(void)
{
    look(T0);
    TEST_ASSERT_EQUAL(STATE_SLEEP, view.state);
    TEST_ASSERT_EQUAL(EINK_FULL,
                      choose(&view, false));
    TEST_ASSERT_EQUAL(EINK_NONE,
                      choose(&view, false));
    TEST_ASSERT_EQUAL(EINK_PARTIAL,
                      choose(&view, true));
}

/* INK-20 : la borne vient de la table des constantes (300 aujourd'hui). */
static void test_INK_20_bound_is_constant(void)
{
    TEST_ASSERT_EQUAL_UINT32(CST_DISPLAY_PARTIALS_BEFORE_FULL,
                             r.partials_before_full);
    TEST_ASSERT_EQUAL_UINT32(300, CST_DISPLAY_PARTIALS_BEFORE_FULL);
}

/*
 * INK-20 : au plus `partials_before_full` partiels consécutifs, puis un
 * complet, qui remet le compteur à zéro. Borne ramenée à 3 pour le test.
 */
static void test_INK_20_full_after_bound_partials(void)
{
    ktimer_view_t normal = alert_view(false, false, false);
    r.partials_before_full = 3;
    first_display(&normal);
    for (int round = 0; round < 3; round++) {
        for (int i = 0; i < 3; i++) {
            TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&normal));
        }
        TEST_ASSERT_EQUAL(EINK_FULL, update_of(&normal));
    }
}

/* INK-20 : la même chose avec la vraie borne, 300 partiels puis un complet. */
static void test_INK_20_full_after_300_partials(void)
{
    ktimer_view_t normal = alert_view(false, false, false);
    first_display(&normal);
    for (uint32_t i = 0; i < CST_DISPLAY_PARTIALS_BEFORE_FULL; i++) {
        TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&normal));
    }
    TEST_ASSERT_EQUAL(EINK_FULL, update_of(&normal));
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&normal));
}

/* INK-20 : une image inchangée n'est pas une mise à jour, elle ne compte pas. */
static void test_INK_20_unchanged_image_not_counted(void)
{
    ktimer_view_t normal = alert_view(false, false, false);
    r.partials_before_full = 2;
    first_display(&normal);
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&normal));
    for (int i = 0; i < 10; i++) {
        TEST_ASSERT_EQUAL(EINK_NONE,
                          choose(&normal, false));
    }
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&normal));
    TEST_ASSERT_EQUAL(EINK_FULL, update_of(&normal));
}

/*
 * INK-20, INK-21 : les complets des alertes remettent aussi le compteur à
 * zéro ; la borne repart de chacun d'eux.
 */
static void test_INK_20_INK_21_alert_full_resets_count(void)
{
    ktimer_view_t normal = alert_view(false, false, false);
    ktimer_view_t reminder = alert_view(true, false, true);
    r.partials_before_full = 3;
    first_display(&normal);
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&normal));
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&normal));
    TEST_ASSERT_EQUAL(EINK_FULL, update_of(&reminder));
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&reminder));
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&reminder));
    TEST_ASSERT_EQUAL(EINK_FULL, update_of(&normal));
    for (int i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&normal));
    }
    TEST_ASSERT_EQUAL(EINK_FULL, update_of(&normal));
}

/*
 * INK-20 : sortie de la Veille sans passer par la veille profonde (molette
 * tournée alors que la carte est encore éveillée, juste après un
 * acquittement) : complet, puis partiels pendant le réglage.
 */
static void test_INK_20_full_when_leaving_idle_awake(void)
{
    look(T0);
    first_display(&view);
    TEST_ASSERT_EQUAL(EINK_NONE,
                      choose(&view, false));
    press(EV_TOTAL_PLUS, false, T0 + S(1)); /* INK-68 : réveille seulement */
    look(T0 + S(1));
    TEST_ASSERT_EQUAL(STATE_ZERO, view.state);
    TEST_ASSERT_EQUAL(EINK_FULL, update_of(&view));
    press(EV_TOTAL_PLUS, false, T0 + S(2));
    look(T0 + S(2));
    TEST_ASSERT_EQUAL(STATE_SETTING, view.state);
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&view));
}

/*
 * INK-20 : après un acquittement de fin, la minuterie revient à ZÉRO, éveillée
 * (la Veille vient seulement après l'inactivité) : le complet de sortie
 * d'alerte (INK-21) suffit, le réglage suivant est partiel.
 */
static void test_INK_20_no_full_after_end_acknowledged(void)
{
    int64_t start = start_countdown(S(10));
    look(start);
    first_display(&view);
    int64_t t = start + S(11);
    ktimer_advance(&m, t);
    look(t);
    TEST_ASSERT_TRUE(full(&view)); /* entrée en alerte inversée */
    press(EV_PUSH, false, t + 1);
    look(t + 1);
    TEST_ASSERT_TRUE(full(&view)); /* sortie de l'alerte */
    TEST_ASSERT_EQUAL(STATE_ZERO, view.state);
    press(EV_TOTAL_PLUS, false, t + S(1));
    look(t + S(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, view.state);
    TEST_ASSERT_FALSE(full(&view));
}

/*
 * INK-20 : réveil de la veille profonde. La minuterie est en mémoire RTC, le
 * choix du complet en RAM ordinaire : `main` refait eink_refresh_init, et
 * le premier affichage est complet, même si l'image est celle que l'écran garde.
 */
static void test_INK_20_full_after_deep_sleep_wake(void)
{
    look(T0);
    first_display(&view);
    ktimer_t rtc_copy = m; /* ce qui survit à la veille profonde */

    controller_init(&c); /* réveil : RAM ordinaire perdue */
    eink_refresh_init(&r);
    m = rtc_copy;
    press(EV_TOTAL_PLUS, false, T0 + M(10)); /* appui qui réveille seulement */
    look(T0 + M(10));
    TEST_ASSERT_EQUAL(STATE_ZERO, view.state);
    TEST_ASSERT_EQUAL(EINK_FULL,
                      choose(&view, false));
    press(EV_TOTAL_PLUS, false, T0 + M(10) + S(1));
    look(T0 + M(10) + S(1));
    TEST_ASSERT_EQUAL(STATE_SETTING, view.state);
    TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&view));
}

/*
 * INK-20, INK-36 : seuls le premier affichage et la sortie de la Veille sont
 * des complets ; le départ du décompte, à la fin du délai de démarrage
 * (disparition de la jauge), reste une mise à jour partielle.
 */
static void test_INK_20_INK_36_countdown_start_is_partial(void)
{
    look(T0);
    first_display(&view);
    press(EV_TOTAL_PLUS, false, T0); /* INK-68 : réveille seulement */
    look(T0);
    TEST_ASSERT_TRUE(full(&view)); /* sortie de la Veille */
    press(EV_TOTAL_PLUS, false, T0 + 1);
    look(T0 + 1);
    TEST_ASSERT_FALSE(full(&view));
    press(EV_RELEASED, false, T0 + 1);
    for (int64_t s = 1; s <= CST_START_DELAY_MS / SECOND_MS; s++) {
        int64_t t = T0 + 1 + S(s);
        ktimer_advance(&m, t);
        look(t);
        TEST_ASSERT_EQUAL(EINK_PARTIAL, update_of(&view));
    }
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, view.state);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_21_B5_full_refresh_around_inverted_alert);
    RUN_TEST(test_INK_21_B5_non_inverted_phase_counts_as_normal);
    RUN_TEST(test_INK_78_full_refresh_when_leaving_dimmed_reminder);
    RUN_TEST(test_INK_21_B5_with_timer);
    RUN_TEST(test_INK_20_first_display_is_full);
    RUN_TEST(test_INK_20_bound_is_constant);
    RUN_TEST(test_INK_20_full_after_bound_partials);
    RUN_TEST(test_INK_20_full_after_300_partials);
    RUN_TEST(test_INK_20_unchanged_image_not_counted);
    RUN_TEST(test_INK_20_INK_21_alert_full_resets_count);
    RUN_TEST(test_INK_20_full_when_leaving_idle_awake);
    RUN_TEST(test_INK_20_no_full_after_end_acknowledged);
    RUN_TEST(test_INK_20_full_after_deep_sleep_wake);
    RUN_TEST(test_INK_20_INK_36_countdown_start_is_partial);
    return UNITY_END();
}
