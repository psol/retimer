/*
 * Tests du composant rendu : CMD-05, DEM-02, MAT-04, ETA-07, ERR-07 et les
 * alertes à l'écran de docs/EINK.md (INK-41).
 *
 * Tests d'instantané : chaque écran est écrit dans build/ecrans/ et comparé
 * à test/host/references/. Pour accepter un changement voulu :
 *   RETIMER_UPDATE_REFERENCES=1 ctest --test-dir test/host/build
 * puis python3 tools/screens.py pour régénérer les images PNG de docs/ecrans/.
 */
#include <string.h>

#include "helpers.h"
#include "constants.h"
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
    ktimer_set_total(&m, T0, total);
    if (reminder > 0) {
        ktimer_set_reminder(&m, T0, reminder);
    }
    int64_t start_value = T0 + CST_START_DELAY_MS;
    ktimer_advance(&m, start_value);
    return start_value;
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

static void check_format(int64_t ms, bool reduced, const char *expected)
{
    char t[10];
    render_format_duration(ms, reduced, t);
    TEST_ASSERT_EQUAL_STRING(expected, t);
}

/* CMD-05 : temps restant arrondi à la seconde supérieure. */
static void test_CMD_05_duration_format(void)
{
    check_format(0, false, "00:00");
    check_format(1, false, "00:01");
    check_format(S(45), false, "00:45");
    check_format(M(12) + S(34), false, "12:34");
    check_format(H(1) + M(5), false, "1:05:00");
    check_format(H(24), false, "24:00:00");
}

/* MAT-04 : affichage réduit « 12:-- », minutes arrondies au-dessus. */
static void test_MAT_04_reduced_format(void)
{
    check_format(M(12), true, "12:--");
    check_format(M(12) + S(59), true, "12:--");
    check_format(M(11) + S(59) + 1, true, "12:--");
    check_format(M(11) + S(59), true, "11:--");
    check_format(H(2) + M(30), true, "2:30:--");
}

/* ---- Écrans ------------------------------------------------------------- */

static void test_ETA_08_MAT_12_idle_screen(void)
{
    draw(T0);
    snapshot("01_idle");
}

static void test_CMD_05_setting_total_and_reminder(void)
{
    ktimer_set_reminder(&m, T0, M(5));
    ktimer_set_total(&m, T0, M(20));
    draw(T0);
    snapshot("02_setting");
}

/*
 * DEM-02 : le démarrage imminent se distingue du réglage à l'écran.
 *
 * Régression temporaire acceptée par Benoît (docs/PLAN.md, étape 3) : le
 * libellé « AVANT DÉPART » est retiré (INK-50) et la jauge de démarrage
 * (INK-32) n'arrive qu'à l'étape 6. Le test est ignoré jusque-là ; l'étape 6
 * le réactive, avec l'image de référence 03_starting de la jauge.
 */
static void test_DEM_02_starting_indicator(void)
{
    TEST_IGNORE_MESSAGE("DEM-02 : pas de signal de démarrage imminent entre "
                        "l'étape 3 (libellé retiré) et l'étape 6 (jauge) "
                        "de docs/PLAN.md");
    ktimer_set_reminder(&m, T0, M(5));
    ktimer_set_total(&m, T0, M(20));
    ktimer_view_t setting = view;
    ktimer_view(&m, T0, &setting);
    render_image_t setting_image;
    render_draw(&setting_image, &setting, &options);
    draw(T0 + S(1));
    TEST_ASSERT_EQUAL(STATE_STARTING, view.state);
    TEST_ASSERT_FALSE(memcmp(setting_image.bytes, image.bytes,
                             RENDER_SIZE) == 0);
    snapshot("03_starting");
}

/* DEM-02 : phase éteinte du clignotement : les valeurs disparaissent. */
static void test_DEM_02_blink_off_phase(void)
{
    if (CST_BLINK_PERIOD_MS <= 0) {
        TEST_IGNORE_MESSAGE("clignotement désactivé dans les constantes");
    }
    ktimer_set_reminder(&m, T0, M(5));
    ktimer_set_total(&m, T0, M(20));
    draw(T0 + CST_BLINK_PERIOD_MS / 2);
    snapshot("03_starting_off");
    double off = darkness(0, RENDER_HEIGHT - 1);
    draw(T0);
    TEST_ASSERT_TRUE(darkness(0, RENDER_HEIGHT - 1) > off * 2);
}

/* MAT-04 : décompte long, affichage réduit. */
static void test_MAT_04_reduced_countdown(void)
{
    int64_t start_value = start_countdown(H(1) + M(15), M(10));
    draw(start_value + M(2) + S(20));
    TEST_ASSERT_TRUE(view.reduced);
    snapshot("04_countdown_reduced");
}

/* CMD-05 : affichage complet sur les derniers instants (CST-08). */
static void test_CMD_05_full_countdown(void)
{
    int64_t start_value = start_countdown(M(10), M(3));
    draw(start_value + M(2) + S(15));
    TEST_ASSERT_FALSE(view.reduced);
    snapshot("05_countdown_full");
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
    ktimer_acknowledge(&m, start_value + M(7));
    draw(start_value + M(7) + S(30));
    snapshot("08_reminder_spent");
}

/* ETA-07, ECH-02, INK-41 : alerte de fin, tout l'écran inversé, « 00:00 ». */
static void test_ETA_07_INK_41_end_alert_inverted_screen(void)
{
    int64_t start_value = start_countdown(M(1), 0);
    ktimer_advance(&m, start_value + M(1));
    draw(start_value + M(1) + S(5));
    snapshot("09_end_alert");
    TEST_ASSERT_TRUE(darkness(0, RENDER_HEIGHT - 1) > 0.6);
}

/* PLG-03 : décompte court sans rappel. */
static void test_PLG_03_short_countdown_without_reminder(void)
{
    int64_t start_value = start_countdown(S(45), 0);
    draw(start_value + S(12) + 300);
    snapshot("10_short_countdown");
}

/* ERR-07 : indicateur de batterie faible. */
static void test_ERR_07_low_battery(void)
{
    int64_t start_value = start_countdown(M(30), M(5));
    options.low_battery = true;
    draw(start_value + M(3));
    snapshot("11_low_battery");
    /* L'indicateur est dans le coin haut droit. */
    bool found = false;
    for (int y = 0; y < 20; y++) {
        for (int x = RENDER_WIDTH - 40; x < RENDER_WIDTH; x++) {
            found = found || render_pixel(&image, x, y);
        }
    }
    TEST_ASSERT_TRUE(found);
}

/* Le plus long texte possible tient dans l'écran (24:00:00). */
static void test_PLG_01_24_h_fit_on_screen(void)
{
    ktimer_set_total(&m, T0, H(24));
    ktimer_set_reminder(&m, T0, H(2));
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
    ktimer_set_reminder(&m, T0, M(5));
    ktimer_set_total(&m, T0, M(20));
    int64_t times[] = {T0, T0 + S(1), T0 + CST_START_DELAY_MS + S(1)};
    for (size_t i = 0; i < sizeof times / sizeof times[0]; i++) {
        ktimer_advance(&m, times[i]);
        draw(times[i]);
        /* Barre de séparation sur toute la largeur. */
        for (int x = 0; x < RENDER_WIDTH; x++) {
            TEST_ASSERT_TRUE(render_pixel(&image, x, RENDER_SEPARATOR_Y));
        }
        /* Rien au-dessus des chiffres de la globale : pas de libellé. */
        assert_blank(0, RENDER_WIDTH - 1, 0, RENDER_BAND_HEIGHT - 1);
        /* La globale est plus grande que le rappel (chiffres à droite). */
        int total = ink_height(0, RENDER_WIDTH - 1, RENDER_BAND_HEIGHT,
                               RENDER_SEPARATOR_Y - 1);
        int reminder = ink_height(RENDER_WIDTH / 2, RENDER_WIDTH - 1,
                                  RENDER_SEPARATOR_Y + 2, RENDER_HEIGHT - 1);
        TEST_ASSERT_TRUE(reminder > 0);
        TEST_ASSERT_TRUE(total > reminder);
    }
    TEST_ASSERT_EQUAL(STATE_RUNNING, view.state);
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

    options.low_battery = true;
    draw(start_value + M(3));
    assert_blank(0, RENDER_BAND_MIDDLE - 1, 0, RENDER_BAND_HEIGHT - 1);
    TEST_ASSERT_TRUE(ink_height(RENDER_BAND_MIDDLE, RENDER_WIDTH - 1, 0,
                                RENDER_BAND_HEIGHT - 1) > 0);
    /* L'indicateur ne déborde pas de la bande. */
    render_image_t with_battery = image;
    options.low_battery = false;
    draw(start_value + M(3));
    for (int y = RENDER_BAND_HEIGHT; y < RENDER_HEIGHT; y++) {
        for (int x = 0; x < RENDER_WIDTH; x++) {
            TEST_ASSERT_EQUAL(render_pixel(&with_battery, x, y),
                              render_pixel(&image, x, y));
        }
    }
}

/* Écran d'extinction (bouton du rappel maintenu, docs/EINK.md, section 10). */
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
    draw(T0); /* veille */
    check_formats(false);

    ktimer_set_reminder(&m, T0, M(5));
    ktimer_set_total(&m, T0, M(20));
    draw(T0); /* réglage */
    check_formats(false);

    ktimer_init(&m);
    int64_t start_value = start_countdown(M(30), M(5));
    options.low_battery = true;
    draw(start_value + M(3)); /* décompte, batterie faible */
    check_formats(false);
    options.low_battery = false;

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

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_CMD_05_duration_format);
    RUN_TEST(test_MAT_04_reduced_format);
    RUN_TEST(test_ETA_08_MAT_12_idle_screen);
    RUN_TEST(test_CMD_05_setting_total_and_reminder);
    RUN_TEST(test_DEM_02_starting_indicator);
    RUN_TEST(test_DEM_02_blink_off_phase);
    RUN_TEST(test_MAT_04_reduced_countdown);
    RUN_TEST(test_CMD_05_full_countdown);
    RUN_TEST(test_CMD_05_countdown_over_one_hour);
    RUN_TEST(test_ECH_01_INK_41_reminder_alert_inverted_zone);
    RUN_TEST(test_ECH_07_spent_reminder_shows_off);
    RUN_TEST(test_ETA_07_INK_41_end_alert_inverted_screen);
    RUN_TEST(test_PLG_03_short_countdown_without_reminder);
    RUN_TEST(test_ERR_07_low_battery);
    RUN_TEST(test_PLG_01_24_h_fit_on_screen);
    RUN_TEST(test_power_off_screen);
    RUN_TEST(test_INK_18_polarity_and_negative_are_bitwise_complements);
    RUN_TEST(test_INK_50_layout_without_total_label);
    RUN_TEST(test_INK_52_free_band_at_the_top);
    return UNITY_END();
}
