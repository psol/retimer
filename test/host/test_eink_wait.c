/*
 * Tests de l'attente de BUSY du pilote de l'écran (eink_wait.h) : la veille
 * légère de l'étape 1 du plan, branchée par `main` sur `power_wait_until`.
 */
#include "eink_wait.h"
#include "unity.h"

static int busy_level;
static int wait_calls;
static int wait_pin, wait_level;
static uint32_t wait_timeout;
static bool wait_result;

void setUp(void)
{
    busy_level = 0;
    wait_calls = 0;
    wait_result = true;
}

void tearDown(void) {}

static int read_busy(int pin)
{
    (void)pin;
    return busy_level;
}

static bool fake_wait(int pin, int level, uint32_t timeout_ms)
{
    wait_calls++;
    wait_pin = pin;
    wait_level = level;
    wait_timeout = timeout_ms;
    return wait_result;
}

/* Écran déjà prêt : on ne dort pas (pas de veille inutile avant chaque commande). */
void test_INK_20_ready_screen_does_not_sleep(void)
{
    busy_level = 1;
    TEST_ASSERT_TRUE(eink_wait_busy_released(fake_wait, read_busy, 4));
    TEST_ASSERT_EQUAL(0, wait_calls);
}

/* Écran occupé : attente de la broche à 1, avec le délai de garde. */
void test_INK_20_busy_screen_waits_for_high_with_guard_delay(void)
{
    TEST_ASSERT_TRUE(eink_wait_busy_released(fake_wait, read_busy, 4));
    TEST_ASSERT_EQUAL(1, wait_calls);
    TEST_ASSERT_EQUAL(4, wait_pin);
    TEST_ASSERT_EQUAL(1, wait_level);
    TEST_ASSERT_EQUAL_UINT32(EINK_BUSY_TIMEOUT_MS, wait_timeout);
}

/* Le délai de garde est rendu à l'appelant, qui le journalise. */
void test_INK_20_guard_delay_is_reported(void)
{
    wait_result = false;
    TEST_ASSERT_FALSE(eink_wait_busy_released(fake_wait, read_busy, 4));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_20_ready_screen_does_not_sleep);
    RUN_TEST(test_INK_20_busy_screen_waits_for_high_with_guard_delay);
    RUN_TEST(test_INK_20_guard_delay_is_reported);
    return UNITY_END();
}
