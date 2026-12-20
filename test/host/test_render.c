/*
 * Tests du composant rendu : CMD-05, DEM-02, INK-01 à INK-05, ETA-09, ERR-07, et les
 * niveaux d'affichage (INK-01 à INK-05, INK-16), la jauge de démarrage
 * (INK-32 à INK-38) et les alertes à l'écran (INK-41) de docs/EINK.md.
 *
 * Tests d'instantané : chaque écran est écrit dans build/ecrans/ et comparé
 * à test/host/references/. Pour accepter un changement voulu :
 *   RETIMER_UPDATE_REFERENCES=1 ctest --test-dir test/host/build
 * puis python3 tools/screens.py pour régénérer les images PNG de docs/ecrans/.
 */
#include <string.h>

#include "helpers.h"
#include "constants.h"
#include "fixtures.h"
#include "kitchen_timer.h"
#include "render.h"
#include "unity.h"

#define S(x) ((int64_t)(x) * SECOND_MS)
#define M(x) ((int64_t)(x) * MINUTE_MS)
#define H(x) ((int64_t)(x) * HOUR_MS)
#define T0 ((int64_t)1000000)

static ktimer_t m;
static ktimer_view_t view;
static render_image_t image;
static render_options_t options;

void setUp(void)
{
    ktimer_init(&m);
    memset(&options, 0, sizeof options);
}
void tearDown(void) {}

static void draw(int64_t t)
{
    ktimer_view(&m, t, &view);
    render_draw(&image, &view, &options);
}

static void snapshot(const char *name)
{
    long d = helpers_snapshot(name, image.bytes, RENDER_WIDTH, RENDER_HEIGHT);
    if (d < 0) {
        TEST_FAIL_MESSAGE("Référence absente : lancer avec "
                          "RETIMER_UPDATE_REFERENCES=1");
    }
    TEST_ASSERT_EQUAL_MESSAGE(0, d, "L'écran diffère de sa référence");
}

static int64_t start_countdown(int64_t total, int64_t reminder)
{
    return fixture_countdown(&m, T0, total, reminder);
}

/* Proportion de points noirs dans une bande de lignes. */
static double darkness(int y0, int y1)
{
    long black_count = 0;
    for (int y = y0; y <= y1; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            black_count += render_pixel(&image, x, y);
        }
    }
    return (double)black_count / ((double)(y1 - y0 + 1) * RENDER_WIDTH);
}

/* ---- Format des durées -------------------------------------------------- */

static void check_format(int64_t ms, ktimer_level_t level,
                         const char *expected)
{
    char t[10];
    render_format_duration(ms, level, t);
    TEST_ASSERT_EQUAL_STRING(expected, t);
}

/* CMD-05 : temps restant arrondi à la seconde supérieure. */
static void test_CMD_05_duration_format(void)
{
    check_format(0, LEVEL_PRECISE, "00:00");
    check_format(1, LEVEL_PRECISE, "00:01");
    check_format(S(45), LEVEL_PRECISE, "00:45");
    check_format(M(12) + S(34), LEVEL_PRECISE, "12:34");
    check_format(H(1) + M(5), LEVEL_PRECISE, "1:05:00");
    check_format(H(24), LEVEL_PRECISE, "24:00:00");
}

/*
 * INK-01, INK-03 : trois niveaux ; un tiret remplace un chiffre de la valeur
 * précise, sans l'arrondir. Exemples d'EINK.md.
 */
static void test_INK_01_INK_03_dash_rule(void)
{
    /* « 32:-- » : entre 32:00 et 32:59. */
    check_format(M(32), LEVEL_MINUTES, "32:--");
    check_format(M(32) + S(59), LEVEL_MINUTES, "32:--");
    check_format(M(31) + S(59) + 1, LEVEL_MINUTES, "32:--"); /* 32:00 */
    check_format(M(31) + S(59), LEVEL_MINUTES, "31:--");
    check_format(M(59) + S(59), LEVEL_MINUTES, "59:--");
    /* « 04:1- » : entre 4:10 et 4:19. */
    check_format(M(4) + S(10), LEVEL_TENS, "04:1-");
    check_format(M(4) + S(19), LEVEL_TENS, "04:1-");
    check_format(M(4) + S(9) + 300, LEVEL_TENS, "04:1-"); /* 9,3 s → 4:10 */
    check_format(M(4) + S(9), LEVEL_TENS, "04:0-");
    check_format(M(5) + S(23), LEVEL_TENS, "05:2-");
    check_format(M(12) + S(57), LEVEL_TENS, "12:5-");
    check_format(S(54), LEVEL_TENS, "00:5-");
    /* Au-delà d'une heure. */
    check_format(H(1) + M(32), LEVEL_MINUTES, "1:32:--");
    check_format(H(1) + M(32) + S(59), LEVEL_MINUTES, "1:32:--");
    check_format(H(1) + M(5) + S(27), LEVEL_TENS, "1:05:2-");
    check_format(H(1) + M(32) + S(7), LEVEL_PRECISE, "1:32:07");
}

/*
 * INK-05 : exemples d'EINK.md, niveau et texte ensemble. La globale à 20:00
 * s'affiche « 20:-- », puis « 19:5- » (essai I1 : « 20:0- » pendant une
 * seconde n'apportait rien) ; à 2:00 elle s'affiche « 02:00 ».
 */
static void check_total(int64_t remaining, const char *expected)
{
    char t[10];
    render_format_duration(
        remaining,
        ktimer_level(remaining, CST_TOTAL_TENS_ABOVE_MS,
                     CST_TOTAL_MINUTES_ABOVE_MS),
        t);
    TEST_ASSERT_EQUAL_STRING(expected, t);
}

static void test_INK_05_threshold_examples(void)
{
    check_total(M(20) + S(1), "20:--");
    check_total(M(20), "20:--");
    check_total(M(19) + S(59) + 1, "20:--");
    check_total(M(19) + S(59), "19:5-");
    check_total(M(2) + S(1), "02:0-");
    check_total(M(2), "02:00");
    check_total(M(1) + S(59), "01:59");
}

/* ---- Écrans ------------------------------------------------------------- */

/*
 * INK-68 : en VEILLE après ZÉRO, le dernier affichage reste (`00:00` /
 * `00:00`), avec la lune à la place du libellé « RAPPEL ».
 */
static void test_ETA_08_INK_68_sleep_after_zero_screen(void)
{
    draw(T0);
    render_image_t zero = image;
    m.state = STATE_SLEEP;
    draw(T0);
    TEST_ASSERT_EQUAL(STATE_SLEEP, view.state);
    snapshot("01_sleep_after_zero");
    /* Même image que ZÉRO partout hors de la zone du libellé. */
    int differing = 0;
    for (int y = 0; y < RENDER_HEIGHT; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            if (render_pixel(&zero, x, y) != render_pixel(&image, x, y)) {
                differing++;
                TEST_ASSERT_TRUE(y > RENDER_SEPARATOR_Y + 1 && x < 80);
            }
        }
    }
    TEST_ASSERT_TRUE(differing > 0);
}

static void test_CMD_05_setting_total_and_reminder(void)
{
    fixture_starting(&m, T0, M(20), M(5));
    draw(T0);
    snapshot("02_setting");
}

/* Points noirs de la moitié gauche de la bande libre (jauge, INK-52). */
static long gauge_ink(void)
{
    long count = 0;
    for (int y = 0; y < RENDER_BAND_HEIGHT; y++) {
        for (int x = 0; x < RENDER_BAND_MIDDLE; x++) {
            count += render_pixel(&image, x, y);
        }
    }
    return count;
}

/* ZÉRO : 00:00 / 00:00, sans jauge (INK-38). Batterie « inconnue » : pas d'icône. */
static void test_ETA_02_INK_38_zero_screen(void)
{
    draw(T0);
    TEST_ASSERT_EQUAL(STATE_ZERO, view.state);
    TEST_ASSERT_EQUAL_INT(0, gauge_ink());
    snapshot("01b_zero");
}

/*
 * Crans remplis de la jauge, comptés sur une ligne qui traverse les crans ;
 * widths reçoit la largeur de chacun (au plus 16).
 */
static int gauge_steps_drawn(int *widths)
{
    int count = 0;
    int run = 0;
    int y = RENDER_GAUGE_Y + RENDER_GAUGE_STEP_HEIGHT / 2;
    for (int x = 0; x <= RENDER_BAND_MIDDLE; x++) {
        bool black = x < RENDER_BAND_MIDDLE && render_pixel(&image, x, y);
        if (black) {
            run++;
        } else if (run > 0) {
            if (count < 16) {
                widths[count] = run;
            }
            count++;
            run = 0;
        }
    }
    return count;
}

/*
 * DEM-02, INK-32 : le démarrage imminent se voit à l'écran, par la jauge de
 * démarrage dans la bande libre : vide juste après l'action, un cran après
 * une seconde, pleine pendant la dernière seconde. Les valeurs restent
 * affichées (INK-30). Images de référence 03a à 03c.
 */
static void test_DEM_02_starting_indicator(void)
{
    fixture_starting(&m, T0, M(20), M(5));
    int widths[16];

    draw(T0);
    TEST_ASSERT_EQUAL(STATE_STARTING, view.state);
    TEST_ASSERT_TRUE(gauge_ink() > 0); /* la ligne seule */
    TEST_ASSERT_EQUAL_INT(0, gauge_steps_drawn(widths));
    snapshot("03a_gauge_empty");

    draw(T0 + S(1));
    TEST_ASSERT_EQUAL_INT(1, gauge_steps_drawn(widths));
    snapshot("03b_gauge_one_step");

    draw(T0 + S(3));
    TEST_ASSERT_EQUAL_INT(3, gauge_steps_drawn(widths));
    snapshot("03c_gauge_full");
}

/*
 * INK-33, INK-34 : dessin retenu (docs/EINK.md, section 7, variante B) :
 * une ligne de bout en bout et des crans séparés, de largeurs égales à un
 * point près, le dernier finissant au bout de la ligne. Vérifié aussi pour 5
 * crans (délai de 6 s), qui doivent rester lisibles (au moins 12 px).
 */
static void test_INK_33_INK_34_gauge_drawing(void)
{
    int counts[] = {3, 5};
    for (int c = 0; c < 2; c++) {
        int steps = counts[c];
        fixture_starting(&m, T0, M(20), 0);
        draw(T0);
        view.gauge_steps = steps;
        view.gauge_filled = steps;
        render_draw(&image, &view, &options);

        /* La ligne : x = 6 à 95, rien au-delà. */
        for (int x = 0; x < RENDER_BAND_MIDDLE; x++) {
            bool inside = x >= RENDER_GAUGE_X &&
                          x < RENDER_GAUGE_X + RENDER_GAUGE_LENGTH;
            TEST_ASSERT_EQUAL(inside,
                              render_pixel(&image, x, RENDER_GAUGE_LINE_Y));
        }
        /* Un point blanc entre les crans et la ligne. */
        for (int x = 0; x < RENDER_BAND_MIDDLE; x++) {
            TEST_ASSERT_FALSE(render_pixel(&image, x, RENDER_GAUGE_LINE_Y - 1));
        }
        int widths[16];
        TEST_ASSERT_EQUAL_INT(steps, gauge_steps_drawn(widths));
        for (int i = 0; i < steps; i++) {
            TEST_ASSERT_TRUE(widths[i] >= 12);
            TEST_ASSERT_TRUE(widths[i] - widths[0] <= 1);
        }
        /* Le dernier cran finit au bout de la ligne. */
        int y = RENDER_GAUGE_Y + RENDER_GAUGE_STEP_HEIGHT / 2;
        TEST_ASSERT_TRUE(render_pixel(
            &image, RENDER_GAUGE_X + RENDER_GAUGE_LENGTH - 1, y));
        /* Remplissage partiel : un cran de moins, crans de même largeur. */
        view.gauge_filled = steps - 1;
        render_draw(&image, &view, &options);
        TEST_ASSERT_EQUAL_INT(steps - 1, gauge_steps_drawn(widths));
    }
}

/*
 * INK-62, INK-34 : un réglage masque la jauge, ligne comprise, tant que le
 * bouton est tenu ; au relâchement elle revient vide ; au démarrage, elle
 * disparaît entièrement.
 */
static void test_INK_62_INK_34_gauge_hidden_then_empty_then_removed(void)
{
    fixture_starting(&m, T0, M(20), 0);
    int widths[16];
    draw(T0 + S(2) + 500);
    TEST_ASSERT_EQUAL_INT(2, gauge_steps_drawn(widths));
    ktimer_event(&m, T0 + S(2) + 500, KEV_TOTAL_UP, 0);
    draw(T0 + S(2) + 500);
    TEST_ASSERT_EQUAL(STATE_SETTING, view.state);
    TEST_ASSERT_EQUAL_INT(0, gauge_ink());
    draw(T0 + S(9)); /* tenu longtemps : toujours masquée */
    TEST_ASSERT_EQUAL_INT(0, gauge_ink());
    ktimer_event(&m, T0 + S(9), KEV_RELEASED, 0);
    draw(T0 + S(9));
    TEST_ASSERT_EQUAL_INT(0, gauge_steps_drawn(widths));
    TEST_ASSERT_TRUE(gauge_ink() > 0);

    int64_t start = T0 + S(9) + CST_START_DELAY_MS;
    ktimer_advance(&m, start);
    draw(start);
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, view.state);
    TEST_ASSERT_EQUAL_INT(0, gauge_ink());
}

/*
 * INK-38 : globale à zéro (seul le rappel est réglé) : le décompte ne
 * démarrera pas (ERR-01), donc rien dans la bande, pas même la ligne.
 */
static void test_INK_38_ERR_01_no_gauge_when_total_is_zero(void)
{
    fixture_setting(&m, 0, M(5));
    for (int64_t t = T0; t < T0 + S(5); t += 500) {
        draw(t);
        TEST_ASSERT_EQUAL(STATE_SETTING, view.state);
        TEST_ASSERT_EQUAL_INT(0, gauge_ink());
    }
}

/*
 * INK-36 : pendant le délai de démarrage, l'image change exactement aux
 * réveils (un par cran), et à aucun autre moment.
 */
static void test_INK_36_gauge_image_changes_only_at_wakeups(void)
{
    fixture_starting(&m, T0, M(20), 0);
    int64_t t = T0;
    int wakeups = 0;
    while (m.state == STATE_STARTING) {
        int64_t w = ktimer_next_wakeup(&m, t);
        TEST_ASSERT_TRUE(w > t);
        draw(t);
        render_image_t before = image;
        for (int64_t u = t + 50; u < w; u += 50) {
            draw(u);
            TEST_ASSERT_EQUAL_MEMORY(before.bytes, image.bytes, RENDER_SIZE);
        }
        draw(w);
        TEST_ASSERT_FALSE(memcmp(before.bytes, image.bytes, RENDER_SIZE) == 0);
        ktimer_advance(&m, w);
        t = w;
        wakeups++;
    }
    /* 3 crans, puis le départ. */
    TEST_ASSERT_EQUAL_INT(4, wakeups);
}

/* INK-01 : décompte long, globale et rappel au niveau minute. */
static void test_INK_01_countdown_minute_level(void)
{
    int64_t start_value = start_countdown(H(1) + M(15), M(15));
    draw(start_value + M(2) + S(20)); /* 1:12:40 et 12:40 */
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_MINUTES, view.reminder_level);
    snapshot("04_countdown_minutes");
}

/* INK-01 : globale et rappel au niveau dizaine. */
static void test_INK_01_countdown_tens_level(void)
{
    int64_t start_value = start_countdown(M(10), M(3));
    draw(start_value + M(2) + S(15)); /* 7:45 et 0:45 */
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.reminder_level);
    snapshot("05_countdown_tens");
}

/* INK-04 : globale en dizaine « 05:4- », rappel en précis « 00:12 ». */
static void test_INK_04_reminder_finer_than_total_on_screen(void)
{
    int64_t start_value = start_countdown(M(6), S(30));
    draw(start_value + S(18));
    TEST_ASSERT_EQUAL(LEVEL_TENS, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    snapshot("14_reminder_finer_than_total");
}

/* INK-04 : globale précise « 01:59 », rappel précis aussi « 00:54 ». */
static void test_INK_04_total_precise_reminder_precise_on_screen(void)
{
    int64_t start_value = start_countdown(M(2) + S(30), S(85));
    draw(start_value + S(31));
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.total_level);
    TEST_ASSERT_EQUAL(LEVEL_PRECISE, view.reminder_level);
    snapshot("15_total_precise_reminder_precise");
}

static void test_CMD_05_countdown_over_one_hour(void)
{
    int64_t start_value = start_countdown(H(2) + M(30), M(20));
    draw(start_value + M(14) + S(30));
    snapshot("06_countdown_hours");
}

/* INK-41 : alerte de rappel, seule la zone du rappel est inversée. */
static void test_ECH_01_INK_41_reminder_alert_inverted_zone(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    ktimer_advance(&m, start_value + M(5));
    draw(start_value + M(5) + S(20));
    snapshot("07_reminder_alert");
    TEST_ASSERT_TRUE(darkness(RENDER_SEPARATOR_Y + 2, RENDER_HEIGHT - 1) > 0.6);
    TEST_ASSERT_TRUE(darkness(0, RENDER_SEPARATOR_Y - 1) < 0.4);
}

/* ECH-07 : plus de rappel avant la fin. */
static void test_ECH_07_spent_reminder_shows_off(void)
{
    int64_t start_value = start_countdown(M(10), M(4));
    ktimer_advance(&m, start_value + M(4));
    ktimer_event(&m, start_value + M(7), KEV_ACKNOWLEDGE, 0);
    draw(start_value + M(7) + S(30));
    snapshot("08_reminder_spent");
}

/* Globale d'une minute arrivée à l'échéance : DÉPASSEMENT, à `after` de là. */
static int64_t overrun_at(int64_t after)
{
    int64_t start_value = start_countdown(M(1), 0);
    ktimer_advance(&m, start_value + M(1));
    return start_value + M(1) + after;
}

/*
 * ETA-09, ECH-02, INK-41, INK-66, INK-67 : dépassement, tout l'écran inversé,
 * « 00:00 », cloche et chronomètre à la place du rappel.
 */
static void test_ETA_09_INK_41_INK_66_overrun_screen(void)
{
    draw(overrun_at(S(5)));
    snapshot("09_overrun_precise");
    TEST_ASSERT_TRUE(render_is_inverted(&view));
    TEST_ASSERT_TRUE(darkness(0, RENDER_HEIGHT - 1) > 0.6);
}

/* INK-67 : chronomètre aux trois niveaux, arrondi à la seconde inférieure. */
static void test_INK_67_chronometer_screens(void)
{
    draw(overrun_at(M(2) + S(37)));
    snapshot("09b_overrun_tens");
    draw(overrun_at(M(7) + S(12)));
    snapshot("09c_overrun_minutes");
}

/*
 * INK-68 : en VEILLE après un dépassement, la lune prend la place de la
 * cloche ; le reste (« >10:00 », écran inversé) ne change pas.
 */
static void test_INK_68_sleep_after_overrun_has_moon_instead_of_bell(void)
{
    int64_t t = overrun_at(CST_END_GIVE_UP_DELAY_MS - S(1));
    draw(t);
    TEST_ASSERT_EQUAL(STATE_OVERRUN, view.state);
    render_image_t before = image;
    t = overrun_at(CST_END_GIVE_UP_DELAY_MS);
    draw(t);
    TEST_ASSERT_EQUAL(STATE_SLEEP, view.state);
    snapshot("09e_sleep_after_overrun");
    TEST_ASSERT_TRUE(render_is_inverted(&view));
    /* À gauche, le dessin n'est plus celui de la cloche. */
    int differing = 0;
    for (int y = RENDER_SEPARATOR_Y + 2; y < RENDER_HEIGHT; y++) {
        for (int x = 0; x < 80; x++) {
            differing += render_pixel(&before, x, y) !=
                         render_pixel(&image, x, y);
        }
    }
    TEST_ASSERT_TRUE(differing > 100);
}

/* ETA-28, INK-67 : au bout de CST-10, le dernier affichage reste, « >10:00 ». */
static void test_ETA_28_INK_67_overrun_expired_screen(void)
{
    int64_t t = overrun_at(CST_END_GIVE_UP_DELAY_MS);
    draw(t);
    TEST_ASSERT_EQUAL(STATE_SLEEP, view.state);
    TEST_ASSERT_TRUE(view.overrun_expired);
    snapshot("09d_overrun_expired");
    TEST_ASSERT_TRUE(render_is_inverted(&view));
}

/* INK-66 : la cloche remplace le libellé « RAPPEL », qui n'est plus dessiné. */
static void test_INK_66_bell_replaces_the_reminder_label(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    draw(start_value + S(30));
    render_image_t countdown = image;
    ktimer_advance(&m, start_value + M(1));
    draw(start_value + M(1) + S(5));
    /* Hors inversion, la zone de gauche n'a pas le même dessin. */
    int differing = 0;
    for (int y = RENDER_SEPARATOR_Y + 2; y < RENDER_HEIGHT; y++) {
        for (int x = 0; x < 80; x++) {
            differing += render_pixel(&countdown, x, y) ==
                         render_pixel(&image, x, y);
        }
    }
    /* Inversé : presque tous les points diffèrent, sauf ceux où cloche et
     * libellé se recouvrent par hasard. */
    TEST_ASSERT_TRUE(differing < 80 * 70 / 4);
}

/* PLG-03 : décompte court sans rappel. */
static void test_PLG_03_short_countdown_without_reminder(void)
{
    int64_t start_value = start_countdown(S(45), 0);
    draw(start_value + S(12) + 300);
    snapshot("10_short_countdown");
}

/*
 * INK-75 : la zone du rappel grisée est une trame d'un point noir sur deux ;
 * le reste de l'écran (globale, séparateur) ne change pas.
 */
static void test_INK_75_unavailable_reminder_zone_is_gray(void)
{
    int64_t start_value = start_countdown(S(45), 0);
    int64_t t = start_value + S(12) + 300;
    ktimer_view(&m, t, &view);
    TEST_ASSERT_TRUE(view.reminder_unavailable);
    render_draw(&image, &view, &options);
    render_image_t gray = image;
    view.reminder_unavailable = false;
    render_draw(&image, &view, &options);
    render_image_t solid = image;

    int solid_ink = 0;
    int gray_ink = 0;
    for (int y = 0; y < RENDER_HEIGHT; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            bool g = render_pixel(&gray, x, y);
            bool b = render_pixel(&solid, x, y);
            if (y < RENDER_SEPARATOR_Y + 2) {
                TEST_ASSERT_EQUAL(b, g); /* globale et séparateur intacts */
                continue;
            }
            solid_ink += b;
            gray_ink += g;
            /* Trame : seuls les points noirs de parité paire restent. */
            TEST_ASSERT_EQUAL(b && (x + y) % 2 == 0, g);
        }
    }
    TEST_ASSERT_TRUE(solid_ink > 0);
    TEST_ASSERT_TRUE(gray_ink > solid_ink / 4);
    TEST_ASSERT_TRUE(gray_ink < solid_ink * 3 / 4);
}

/* INK-75 : réglage de 45 s (micro-ondes) : zone du rappel grisée. */
static void test_INK_75_setting_without_reminder_is_gray(void)
{
    fixture_setting(&m, S(45), 0);
    draw(T0);
    snapshot("20_setting_last_minute_reminder_gray");
}

/* INK-75 : rappel en cours dans la dernière minute : noir plein. */
static void test_INK_75_running_reminder_in_last_minute_is_black(void)
{
    int64_t start_value = start_countdown(M(3), 0);
    int64_t end = start_value + M(3);
    ktimer_advance(&m, end - S(21));
    m.interval_ms = M(1);
    m.reminder_ms = end - S(10);
    draw(end - S(20));
    TEST_ASSERT_FALSE(view.reminder_unavailable);
    snapshot("21_last_minute_reminder_running");
}

/* Définies plus bas, avec les tests de la bande libre (INK-52). */
static int ink_height(int x0, int x1, int y0, int y1);
static void assert_blank(int x0, int x1, int y0, int y1);

/* Points noirs dans un rectangle (bornes comprises). */
static int ink_count(int x0, int x1, int y0, int y1)
{
    int count = 0;
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            count += render_pixel(&image, x, y) ? 1 : 0;
        }
    }
    return count;
}

/* Intérieur de l'icône de batterie (contour 24 × 12 en x = 168, y = 6). */
#define BATTERY_INSIDE_X0 (RENDER_WIDTH - 6 - 26 + 2)
#define BATTERY_INSIDE_X1 (RENDER_WIDTH - 6 - 26 + 21)
#define BATTERY_INSIDE_Y0 (RENDER_GAUGE_Y + 2)
#define BATTERY_INSIDE_Y1 (RENDER_GAUGE_Y + 9)

/*
 * CMD-08, INK-53 : icône de batterie dont seul le remplissage varie, sans
 * chiffre : trois, deux, un ou aucun segment (moins de 10 % : batterie
 * faible, ERR-07). Le contour est le même à tous les niveaux.
 */
static void test_CMD_08_INK_53_ERR_07_battery_levels(void)
{
    static const struct {
        battery_level_t level;
        int segments;
        const char *reference;
    } cases[] = {
        {BATTERY_FULL, 3, "16_battery_full"},
        {BATTERY_66, 2, "17_battery_66"},
        {BATTERY_33, 1, "18_battery_33"},
        {BATTERY_LOW, 0, "11_low_battery"},
    };
    int64_t start_value = start_countdown(M(30), M(5));
    options.battery = BATTERY_UNKNOWN;
    draw(start_value + M(3));
    render_image_t without = image;
    int outline = -1;
    for (size_t c = 0; c < sizeof cases / sizeof cases[0]; c++) {
        options.battery = cases[c].level;
        draw(start_value + M(3));
        snapshot(cases[c].reference);
        /* Segments de 4 × 4 dans l'intérieur. */
        TEST_ASSERT_EQUAL_INT(cases[c].segments * 16,
                              ink_count(BATTERY_INSIDE_X0, BATTERY_INSIDE_X1,
                                        BATTERY_INSIDE_Y0, BATTERY_INSIDE_Y1));
        /* Le reste de l'icône (contour, borne) ne change pas. */
        int all = ink_count(RENDER_BAND_MIDDLE, RENDER_WIDTH - 1, 0,
                            RENDER_BAND_HEIGHT - 1);
        int rest = all - cases[c].segments * 16;
        if (outline < 0) {
            outline = rest;
        }
        TEST_ASSERT_EQUAL_INT(outline, rest);
        /* Rien d'autre ne change à l'écran. */
        for (int y = RENDER_BAND_HEIGHT; y < RENDER_HEIGHT; y++) {
            for (int x = 0; x < RENDER_WIDTH; x++) {
                TEST_ASSERT_EQUAL(render_pixel(&without, x, y),
                                  render_pixel(&image, x, y));
            }
        }
    }
    TEST_ASSERT_TRUE(outline > 0);
}

/* CMD-08 : mesure impossible, pas d'icône. */
static void test_CMD_08_no_icon_when_level_unknown(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    options.battery = BATTERY_UNKNOWN;
    draw(start_value + M(3));
    assert_blank(0, RENDER_WIDTH - 1, 0, RENDER_BAND_HEIGHT - 1);
}

/*
 * CMD-08, INK-70 : en VEILLE, l'icône est figée à sa dernière valeur : elle
 * est dessinée, comme dans l'état d'où l'on vient.
 */
static void test_CMD_08_INK_70_battery_frozen_in_sleep(void)
{
    options.battery = BATTERY_33;
    draw(T0);
    render_image_t zero = image;
    m.state = STATE_SLEEP;
    draw(T0);
    TEST_ASSERT_EQUAL(STATE_SLEEP, view.state);
    for (int y = 0; y < RENDER_BAND_HEIGHT; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            TEST_ASSERT_EQUAL(render_pixel(&zero, x, y),
                              render_pixel(&image, x, y));
        }
    }
    TEST_ASSERT_TRUE(ink_count(BATTERY_INSIDE_X0, BATTERY_INSIDE_X1,
                               BATTERY_INSIDE_Y0, BATTERY_INSIDE_Y1) > 0);
}

/*
 * CMD-08, INK-52, INK-53 : hors Veille, l'icône est là dans chaque état
 * (réglage, démarrage imminent avec la jauge, décompte, Terminé), à la même
 * hauteur que la jauge.
 */
static void test_CMD_08_INK_52_battery_in_every_state(void)
{
    options.battery = BATTERY_66;
    fixture_starting(&m, T0, M(10), 0);
    /* Jauge pleine, pour que ses crans montent jusqu'en haut. */
    int64_t full_gauge = T0 + CST_START_DELAY_MS - 500;
    ktimer_advance(&m, full_gauge);
    draw(full_gauge);
    TEST_ASSERT_EQUAL(STATE_STARTING, view.state);
    TEST_ASSERT_TRUE(view.gauge_shown);
    TEST_ASSERT_EQUAL_INT(view.gauge_steps, view.gauge_filled);
    /* Même hauteur : mêmes lignes du haut et du bas, jauge et icône. */
    TEST_ASSERT_EQUAL_INT(ink_height(0, RENDER_BAND_MIDDLE - 1, 0,
                                     RENDER_BAND_HEIGHT - 1),
                          ink_height(RENDER_BAND_MIDDLE, RENDER_WIDTH - 1, 0,
                                     RENDER_BAND_HEIGHT - 1));
    TEST_ASSERT_TRUE(render_pixel(&image, BATTERY_INSIDE_X0 - 1,
                                  RENDER_GAUGE_Y));
    TEST_ASSERT_TRUE(render_pixel(&image, BATTERY_INSIDE_X0 - 1,
                                  RENDER_GAUGE_LINE_Y +
                                      RENDER_GAUGE_LINE_THICKNESS - 1));
    TEST_ASSERT_FALSE(render_pixel(&image, BATTERY_INSIDE_X0 - 1,
                                   RENDER_GAUGE_Y - 1));
    TEST_ASSERT_FALSE(render_pixel(&image, BATTERY_INSIDE_X0 - 1,
                                   RENDER_GAUGE_LINE_Y +
                                       RENDER_GAUGE_LINE_THICKNESS));

    int64_t start_value = T0 + CST_START_DELAY_MS;
    ktimer_advance(&m, start_value);
    draw(start_value + S(30));
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN, view.state);
    TEST_ASSERT_EQUAL_INT(2 * 16, ink_count(BATTERY_INSIDE_X0,
                                            BATTERY_INSIDE_X1,
                                            BATTERY_INSIDE_Y0,
                                            BATTERY_INSIDE_Y1));

    ktimer_advance(&m, start_value + M(10));
    draw(start_value + M(10));
    TEST_ASSERT_EQUAL(STATE_OVERRUN, view.state);
    /* Écran inversé (INK-41) : l'icône l'est aussi, deux segments blancs. */
    TEST_ASSERT_TRUE(render_is_inverted(&view));
    int inside = (BATTERY_INSIDE_X1 - BATTERY_INSIDE_X0 + 1) *
                 (BATTERY_INSIDE_Y1 - BATTERY_INSIDE_Y0 + 1);
    TEST_ASSERT_EQUAL_INT(inside - 2 * 16,
                          ink_count(BATTERY_INSIDE_X0, BATTERY_INSIDE_X1,
                                    BATTERY_INSIDE_Y0, BATTERY_INSIDE_Y1));
}

/* Le plus long texte possible tient dans l'écran (24:00:00). */
static void test_PLG_01_24_h_fit_on_screen(void)
{
    fixture_starting(&m, T0, H(24), H(1)); /* PLG-02 : 1 h au plus */
    draw(T0);
    snapshot("12_setting_maximum");
    /* Rien ne touche les bords, hormis la ligne de séparation. */
    for (int y = 0; y < RENDER_HEIGHT; y++) {
        if (y == RENDER_SEPARATOR_Y || y == RENDER_SEPARATOR_Y + 1) {
            continue;
        }
        TEST_ASSERT_FALSE(render_pixel(&image, 0, y));
        TEST_ASSERT_FALSE(render_pixel(&image, RENDER_WIDTH - 1, y));
    }
}

/* ---- Cadence (docs/EINK.md, section 4) ------------------------------- */

/* Ce que l'écran montre, en texte : il change si et seulement si l'image change. */
typedef struct {
    ktimer_state_t state;
    ktimer_reminder_t reminder;
    bool inverted;
    char total[10];
    char reminder_text[10];
} shown_t;

static shown_t shown_at(int64_t t)
{
    shown_t v;
    memset(&v, 0, sizeof v);
    ktimer_view(&m, t, &view);
    v.state = view.state;
    v.reminder = view.reminder;
    v.inverted = view.alert_inverted;
    render_format_duration(view.total_ms, view.total_level, v.total);
    render_format_duration(view.reminder_ms, view.reminder_level,
                           v.reminder_text);
    return v;
}

static bool same_shown(const shown_t *a, const shown_t *b)
{
    return a->state == b->state && a->reminder == b->reminder &&
           a->inverted == b->inverted &&
           strcmp(a->total, b->total) == 0 &&
           strcmp(a->reminder_text, b->reminder_text) == 0;
}

/*
 * INK-16, GEN-05 : sur tout un décompte (globale 1:05, rappel 12 min
 * acquitté à chaque échéance avec un retard), le texte affiché ne change
 * jamais entre deux réveils, et chaque réveil tombe sur un changement : pas
 * de mise à jour manquée, pas de réveil inutile (hors fins de précision
 * temporaire, qui peuvent ne rien changer si le niveau est déjà précis).
 */
static void test_INK_16_GEN_05_wakeups_match_text_changes(void)
{
    int64_t start_value = start_countdown(H(1) + M(5), M(12));
    int64_t t = start_value;
    int wakeups = 0;
    for (;;) {
        ktimer_advance(&m, t);
        if (m.state == STATE_OVERRUN) {
            break; /* le chronomètre a ses propres réveils (INK-67) */
        }
        if (m.state == STATE_REMINDER || m.state == STATE_REMINDER_PRECISE) {
            ktimer_event(&m, t + 700, KEV_ACKNOWLEDGE, 0); /* retard de l'appui */
            t += 700;
            continue;
        }
        int64_t w = ktimer_next_wakeup(&m, t);
        TEST_ASSERT_TRUE(w > t);
        shown_t before = shown_at(t);
        for (int64_t u = t + 100; u < w; u += 100) {
            shown_t during = shown_at(u);
            TEST_ASSERT_TRUE_MESSAGE(same_shown(&before, &during),
                                     "texte changé sans réveil");
        }
        shown_t after = shown_at(w);
        if (w != m.precise_until_ms) {
            TEST_ASSERT_FALSE_MESSAGE(same_shown(&before, &after),
                                      "réveil sans changement");
        }
        t = w;
        wakeups++;
    }
    /*
     * Ordre de grandeur : un réveil par minute au-delà de 20 min, toutes
     * les 10 s jusqu'à 2 min, chaque seconde ensuite, plus le rythme du
     * rappel : bien moins qu'un réveil par seconde (3 900).
     */
    TEST_ASSERT_TRUE(wakeups > 300);
    TEST_ASSERT_TRUE(wakeups < 1500);
}

/* ---- Disposition (docs/EINK.md, section 9) ----------------------------- */

/* Rectangle englobant les points noirs d'une zone, -1 si aucun. */
static int ink_height(int x0, int x1, int y0, int y1)
{
    int top = -1;
    int bottom = -1;
    for (int y = y0; y <= y1; y++) {
        for (int x = x0; x <= x1; x++) {
            if (render_pixel(&image, x, y)) {
                if (top < 0) {
                    top = y;
                }
                bottom = y;
            }
        }
    }
    return top < 0 ? -1 : bottom - top + 1;
}

/* Aucun point noir dans la zone. */
static void assert_blank(int x0, int x1, int y0, int y1)
{
    TEST_ASSERT_EQUAL_INT(-1, ink_height(x0, x1, y0, y1));
}

/*
 * INK-50 : la globale en grand en haut, sans libellé ; le rappel plus petit
 * en bas, après une barre horizontale. Vérifié en réglage, au démarrage
 * imminent et en décompte.
 */
static void test_INK_50_layout_without_total_label(void)
{
    fixture_starting(&m, T0, M(20), M(5));
    int64_t times[] = {T0, T0 + S(1), T0 + CST_START_DELAY_MS + S(1)};
    for (size_t i = 0; i < sizeof times / sizeof times[0]; i++) {
        ktimer_advance(&m, times[i]);
        draw(times[i]);
        /* Barre de séparation sur toute la largeur. */
        for (int x = 0; x < RENDER_WIDTH; x++) {
            TEST_ASSERT_TRUE(render_pixel(&image, x, RENDER_SEPARATOR_Y));
        }
        /*
         * Rien au-dessus des chiffres de la globale : pas de libellé. Seule
         * la jauge de démarrage occupe la moitié gauche de la bande pendant
         * le délai (INK-52).
         */
        assert_blank(view.state == STATE_STARTING ? RENDER_BAND_MIDDLE : 0,
                     RENDER_WIDTH - 1, 0, RENDER_BAND_HEIGHT - 1);
        /* La globale est plus grande que le rappel (chiffres à droite). */
        int total = ink_height(0, RENDER_WIDTH - 1, RENDER_BAND_HEIGHT,
                               RENDER_SEPARATOR_Y - 1);
        int reminder = ink_height(RENDER_WIDTH / 2, RENDER_WIDTH - 1,
                                  RENDER_SEPARATOR_Y + 2, RENDER_HEIGHT - 1);
        TEST_ASSERT_TRUE(reminder > 0);
        TEST_ASSERT_TRUE(total > reminder);
    }
    TEST_ASSERT_EQUAL(STATE_COUNTDOWN_PRECISE, view.state);
}

/*
 * INK-52 : bande libre en haut. Rien n'y est dessiné, sauf l'indicateur de
 * batterie dans sa moitié droite ; la moitié gauche reste pour la jauge.
 */
static void test_INK_52_free_band_at_the_top(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    draw(start_value + M(3));
    assert_blank(0, RENDER_WIDTH - 1, 0, RENDER_BAND_HEIGHT - 1);

    options.battery = BATTERY_LOW;
    draw(start_value + M(3));
    assert_blank(0, RENDER_BAND_MIDDLE - 1, 0, RENDER_BAND_HEIGHT - 1);
    TEST_ASSERT_TRUE(ink_height(RENDER_BAND_MIDDLE, RENDER_WIDTH - 1, 0,
                                RENDER_BAND_HEIGHT - 1) > 0);
    /* L'indicateur ne déborde pas de la bande. */
    render_image_t with_battery = image;
    options.battery = BATTERY_UNKNOWN;
    draw(start_value + M(3));
    for (int y = RENDER_BAND_HEIGHT; y < RENDER_HEIGHT; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            TEST_ASSERT_EQUAL(render_pixel(&with_battery, x, y),
                              render_pixel(&image, x, y));
        }
    }
}

static void check_formats(bool message_screen);

/*
 * INK-69, ETA-23 : écran d'arrêt : « 00:00 » dans la zone de la globale, ni
 * jauge ni batterie ; dans la zone du rappel, le symbole de veille, à droite,
 * près du bouton marche.
 */
static void test_ETA_23_INK_69_off_screen(void)
{
    options.battery = BATTERY_FULL;
    m.state = STATE_OFF;
    draw(T0);
    TEST_ASSERT_EQUAL(STATE_OFF, view.state);
    snapshot("19_off_screen");
    check_formats(false);
    /* INK-70 : pas d'icône de batterie à l'arrêt, même mesurée. */
    TEST_ASSERT_EQUAL_DOUBLE(0.0, darkness(0, RENDER_BAND_HEIGHT - 1));
    /* Pas d'alerte inversée. */
    TEST_ASSERT_FALSE(render_is_inverted(&view));
    /* Le symbole de veille est à droite, à hauteur de la zone du rappel (près
     * du bouton marche) ; la moitié gauche de la zone est libre, sans flèche. */
    int top = RENDER_SEPARATOR_Y + 2;
    long right = 0, left = 0;
    for (int y = top; y < RENDER_HEIGHT; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            (x >= RENDER_WIDTH / 2 ? &right : &left)[0] +=
                render_pixel(&image, x, y);
        }
    }
    TEST_ASSERT_TRUE(right > 300);
    TEST_ASSERT_EQUAL(0, left);
    /* « 00:00 » : la zone de la globale est la même que celle de ZÉRO. */
    render_image_t off = image;
    m.state = STATE_ZERO;
    draw(T0);
    for (int y = RENDER_BAND_HEIGHT; y < RENDER_SEPARATOR_Y; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            TEST_ASSERT_EQUAL(render_pixel(&image, x, y),
                              render_pixel(&off, x, y));
        }
    }
}

/* Écran de message (applications de diagnostic) : deux lignes centrées. */
static void test_power_off_screen(void)
{
    render_message(&image, "RETIMER", "ÉTEINT", NULL);
    snapshot("13_power_off");
}

/* ---- Format du tampon (polarité, négatif) ------------------------------- */

/*
 * Vérifie, pour la vue en cours (ou un message si message_screen), que les
 * quatre formats de tampon sont cohérents : l'autre polarité et le négatif
 * sont le complément bit à bit du rendu par défaut, le négatif dans l'autre
 * polarité lui est identique, et render_pixel lit la couleur affichée.
 */
static void check_formats(bool message_screen)
{
    static render_image_t formats[2][2]; /* [polarité][négatif] */
    for (int p = 0; p < 2; p++) {
        for (int n = 0; n < 2; n++) {
            render_options_t o = options;
            o.polarity = p ? RENDER_ONE_IS_WHITE : RENDER_ONE_IS_BLACK;
            o.negative = n != 0;
            if (message_screen) {
                render_message(&formats[p][n], "RETIMER", "ÉTEINT", &o);
            } else {
                render_draw(&formats[p][n], &view, &o);
            }
        }
    }
    const render_image_t *base = &formats[0][0];
    /* Les images de référence restent en « bit à 1 = noir ». */
    TEST_ASSERT_EQUAL_MEMORY(image.bytes, base->bytes, RENDER_SIZE);
    for (int i = 0; i < RENDER_SIZE; i++) {
        uint8_t complement = (uint8_t)~base->bytes[i];
        TEST_ASSERT_EQUAL_HEX8(complement, formats[1][0].bytes[i]);
        TEST_ASSERT_EQUAL_HEX8(complement, formats[0][1].bytes[i]);
        TEST_ASSERT_EQUAL_HEX8(base->bytes[i], formats[1][1].bytes[i]);
    }
    for (int y = 0; y < RENDER_HEIGHT; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            bool black = render_pixel(base, x, y);
            TEST_ASSERT_EQUAL(black, render_pixel(&formats[1][0], x, y));
            TEST_ASSERT_EQUAL(!black, render_pixel(&formats[0][1], x, y));
            TEST_ASSERT_EQUAL(!black, render_pixel(&formats[1][1], x, y));
        }
    }
}

/*
 * INK-18 : le tampon est dessiné au format du contrôleur (polarité des
 * points) et le négatif du rafraîchissement complet est un second rendu.
 * Les deux polarités sont le complément bit à bit l'une de l'autre, sur des
 * écrans de chaque sorte, alertes inversées et batterie faible comprises.
 */
static void test_INK_18_polarity_and_negative_are_bitwise_complements(void)
{
    m.state = STATE_SLEEP;
    draw(T0); /* veille */
    check_formats(false);

    fixture_starting(&m, T0, M(20), M(5));
    draw(T0); /* réglage */
    check_formats(false);

    ktimer_init(&m);
    int64_t start_value = start_countdown(M(30), M(5));
    options.battery = BATTERY_LOW;
    draw(start_value + M(3)); /* décompte, batterie faible */
    check_formats(false);
    options.battery = BATTERY_FULL;
    draw(start_value + M(3)); /* décompte, batterie pleine */
    check_formats(false);
    options.battery = BATTERY_UNKNOWN;

    ktimer_advance(&m, start_value + M(5));
    draw(start_value + M(5) + S(20)); /* alerte de rappel */
    TEST_ASSERT_TRUE(view.reminder_alert && view.alert_inverted);
    check_formats(false);

    ktimer_init(&m);
    start_value = start_countdown(M(1), 0);
    ktimer_advance(&m, start_value + M(1));
    draw(start_value + M(1) + S(5)); /* alerte de fin */
    TEST_ASSERT_TRUE(view.end_alert && view.alert_inverted);
    check_formats(false);

    render_message(&image, "RETIMER", "ÉTEINT", NULL); /* message */
    check_formats(true);
}

/* Firmware d'essai à profils (étape 4) : la lettre du profil, seule, dans la bande du haut. */
static void test_INK_52_trial_profile_letter_in_the_band(void)
{
    ktimer_event(&m, T0, KEV_TOTAL_UP, 0);
    draw(T0);
    render_image_t without = image;
    options.trial_letter = 'B';
    draw(T0);
    int changed_outside = 0, changed_inside = 0;
    for (int y = 0; y < RENDER_HEIGHT; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            if (render_pixel(&image, x, y) != render_pixel(&without, x, y)) {
                if (y < RENDER_BAND_HEIGHT && x > 96 && x < 168) {
                    changed_inside++;
                } else {
                    changed_outside++;
                }
            }
        }
    }
    TEST_ASSERT_GREATER_THAN(20, changed_inside);
    TEST_ASSERT_EQUAL(0, changed_outside);
    snapshot("17_trial_profile_letter");
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_CMD_05_duration_format);
    RUN_TEST(test_INK_01_INK_03_dash_rule);
    RUN_TEST(test_INK_05_threshold_examples);
    RUN_TEST(test_ETA_08_INK_68_sleep_after_zero_screen);
    RUN_TEST(test_INK_68_sleep_after_overrun_has_moon_instead_of_bell);
    RUN_TEST(test_ETA_02_INK_38_zero_screen);
    RUN_TEST(test_CMD_05_setting_total_and_reminder);
    RUN_TEST(test_DEM_02_starting_indicator);
    RUN_TEST(test_INK_33_INK_34_gauge_drawing);
    RUN_TEST(test_INK_62_INK_34_gauge_hidden_then_empty_then_removed);
    RUN_TEST(test_INK_36_gauge_image_changes_only_at_wakeups);
    RUN_TEST(test_INK_38_ERR_01_no_gauge_when_total_is_zero);
    RUN_TEST(test_INK_01_countdown_minute_level);
    RUN_TEST(test_INK_01_countdown_tens_level);
    RUN_TEST(test_INK_04_reminder_finer_than_total_on_screen);
    RUN_TEST(test_INK_04_total_precise_reminder_precise_on_screen);
    RUN_TEST(test_CMD_05_countdown_over_one_hour);
    RUN_TEST(test_ECH_01_INK_41_reminder_alert_inverted_zone);
    RUN_TEST(test_ECH_07_spent_reminder_shows_off);
    RUN_TEST(test_ETA_09_INK_41_INK_66_overrun_screen);
    RUN_TEST(test_INK_67_chronometer_screens);
    RUN_TEST(test_ETA_28_INK_67_overrun_expired_screen);
    RUN_TEST(test_INK_66_bell_replaces_the_reminder_label);
    RUN_TEST(test_PLG_03_short_countdown_without_reminder);
    RUN_TEST(test_INK_75_unavailable_reminder_zone_is_gray);
    RUN_TEST(test_INK_75_setting_without_reminder_is_gray);
    RUN_TEST(test_INK_75_running_reminder_in_last_minute_is_black);
    RUN_TEST(test_CMD_08_INK_53_ERR_07_battery_levels);
    RUN_TEST(test_CMD_08_no_icon_when_level_unknown);
    RUN_TEST(test_CMD_08_INK_70_battery_frozen_in_sleep);
    RUN_TEST(test_CMD_08_INK_52_battery_in_every_state);
    RUN_TEST(test_PLG_01_24_h_fit_on_screen);
    RUN_TEST(test_ETA_23_INK_69_off_screen);
    RUN_TEST(test_power_off_screen);
    RUN_TEST(test_INK_18_polarity_and_negative_are_bitwise_complements);
    RUN_TEST(test_INK_50_layout_without_total_label);
    RUN_TEST(test_INK_52_free_band_at_the_top);
    RUN_TEST(test_INK_16_GEN_05_wakeups_match_text_changes);
    RUN_TEST(test_INK_52_trial_profile_letter_in_the_band);
    return UNITY_END();
}
