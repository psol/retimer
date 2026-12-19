/*
 * Tests de l'attente de BUSY du pilote de l'écran (eink_wait.h) : la veille
 * légère de l'étape 1 du plan, branchée par `main` sur `power_light_sleep`,
 * et le maintien éveillé tant que la saisie lit les boutons (DEM-03).
 */
#include "eink_wait.h"
#include "unity.h"

static int64_t clock_ms;
static int64_t busy_until; /* BUSY relâché à cet instant */
static int64_t awake_until; /* stay_awake vrai jusqu'à cet instant */
static int sleep_calls, yield_calls;
static int sleep_pin, sleep_level;
static uint32_t sleep_timeout;
static int64_t first_sleep_ms;

void setUp(void)
{
    clock_ms = 1000;
    busy_until = 1300;
    awake_until = 0;
    sleep_calls = yield_calls = 0;
    first_sleep_ms = -1;
}

void tearDown(void) {}

static int read_busy(int pin)
{
    (void)pin;
    return clock_ms >= busy_until ? 1 : 0;
}

static int64_t now(void) { return clock_ms; }

static void yield(void)
{
    yield_calls++;
    clock_ms += 1;
}

/* Veille : jusqu'au relâchement de BUSY ou au délai. */
static void fake_sleep(int pin, int level, uint32_t timeout_ms)
{
    if (sleep_calls++ == 0) {
        first_sleep_ms = clock_ms;
    }
    sleep_pin = pin;
    sleep_level = level;
    sleep_timeout = timeout_ms;
    int64_t end = clock_ms + timeout_ms;
    clock_ms = busy_until < end ? busy_until : end;
}

static bool stay_awake(void) { return clock_ms < awake_until; }

static const eink_wait_hw_t hw = {.read = read_busy, .now_ms = now,
                                  .yield = yield};
static const eink_config_t config = {.sleep = fake_sleep,
                                     .stay_awake = stay_awake};

/* Écran déjà prêt : on ne dort pas (pas de veille inutile avant chaque commande). */
void test_INK_20_ready_screen_does_not_sleep(void)
{
    busy_until = 0;
    TEST_ASSERT_TRUE(eink_wait_busy_released(&config, &hw, 4));
    TEST_ASSERT_EQUAL(0, sleep_calls);
    TEST_ASSERT_EQUAL(0, yield_calls);
}

/* Écran occupé : veille jusqu'à la broche à 1, avec le délai de garde. */
void test_INK_20_busy_screen_sleeps_until_high_with_guard_delay(void)
{
    TEST_ASSERT_TRUE(eink_wait_busy_released(&config, &hw, 4));
    TEST_ASSERT_EQUAL(1, sleep_calls);
    TEST_ASSERT_EQUAL(4, sleep_pin);
    TEST_ASSERT_EQUAL(1, sleep_level);
    TEST_ASSERT_EQUAL_UINT32(EINK_BUSY_TIMEOUT_MS, sleep_timeout);
    TEST_ASSERT_EQUAL_INT64(1300, clock_ms);
}

/*
 * DEM-03, défaut de l'étape 1 (essai C2 du 19 décembre 2026) : la veille ne
 * regardait que les broches des boutons. Une commande relâchée, l'anti-rebond
 * n'avait pas encore tranché, et la tâche de saisie ne lisait plus les
 * boutons qu'aux réveils : deux rebonds à plus de CST_DEBOUNCE_MS d'écart
 * suffisaient à compter un second appui. Tant que la saisie le demande, on
 * cède la main sans dormir.
 */
void test_DEM_03_no_sleep_while_input_is_settling(void)
{
    awake_until = 1030;
    TEST_ASSERT_TRUE(eink_wait_busy_released(&config, &hw, 4));
    TEST_ASSERT_TRUE(yield_calls >= 30);
    TEST_ASSERT_EQUAL(1, sleep_calls);
    TEST_ASSERT_TRUE(first_sleep_ms >= 1030);
}

/* Saisie active pendant toute la mise à jour : jamais de veille. */
void test_DEM_03_input_active_all_along_never_sleeps(void)
{
    awake_until = 5000;
    TEST_ASSERT_TRUE(eink_wait_busy_released(&config, &hw, 4));
    TEST_ASSERT_EQUAL(0, sleep_calls);
}

/* Sans veille fournie (hôte, applications d'essai) : scrutation. */
void test_INK_20_without_sleep_polls(void)
{
    eink_config_t none = {0};
    TEST_ASSERT_TRUE(eink_wait_busy_released(&none, &hw, 4));
    TEST_ASSERT_EQUAL(0, sleep_calls);
    TEST_ASSERT_EQUAL(300, yield_calls);
    TEST_ASSERT_TRUE(eink_wait_busy_released(NULL, &hw, 4));
}

/* Le délai de garde est rendu à l'appelant, qui le journalise. */
void test_INK_20_guard_delay_is_reported(void)
{
    busy_until = INT64_MAX;
    TEST_ASSERT_FALSE(eink_wait_busy_released(&config, &hw, 4));
    TEST_ASSERT_EQUAL_INT64(1000 + EINK_BUSY_TIMEOUT_MS, clock_ms);
}

/* Presque au délai de garde : pas de veille, trop courte pour valoir. */
void test_INK_20_no_sleep_shorter_than_minimum(void)
{
    busy_until = INT64_MAX;
    awake_until = 1000 + EINK_BUSY_TIMEOUT_MS - EINK_MIN_SLEEP_MS + 1;
    TEST_ASSERT_FALSE(eink_wait_busy_released(&config, &hw, 4));
    TEST_ASSERT_EQUAL(0, sleep_calls);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_20_ready_screen_does_not_sleep);
    RUN_TEST(test_INK_20_busy_screen_sleeps_until_high_with_guard_delay);
    RUN_TEST(test_DEM_03_no_sleep_while_input_is_settling);
    RUN_TEST(test_DEM_03_input_active_all_along_never_sleeps);
    RUN_TEST(test_INK_20_without_sleep_polls);
    RUN_TEST(test_INK_20_guard_delay_is_reported);
    RUN_TEST(test_INK_20_no_sleep_shorter_than_minimum);
    return UNITY_END();
}
