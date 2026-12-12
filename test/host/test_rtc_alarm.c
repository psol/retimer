/*
 * Tests de l'alarme quotidienne de la BM8563 : INK-22 (complet toutes les
 * 24 h). Une BM8563 simulée reproduit ce que les essais F1 et F2 ont
 * observé : à la minute de l'alarme, AF se lève ; tant qu'il est levé avec
 * AIE à 1, INT reste bas (et la carte ne s'éteindrait pas).
 */
#include <string.h>

#include "constants.h"
#include "rtc_alarm.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

/* ---- BM8563 simulée ------------------------------------------------------ */

typedef struct {
    uint8_t reg[16];
    int write_failures;  /* nombre d'écritures à refuser */
    int read_failures;   /* nombre de lectures à refuser */
    bool stuck_flag;     /* AF revient aussitôt effacé (défaut simulé) */
    bool no_int;         /* int_high absent */
} sim_t;

static uint8_t bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static int unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 0x0f); }

static bool sim_read(void *ctx, uint8_t reg, uint8_t *buf, size_t len)
{
    sim_t *s = ctx;
    if (s->read_failures > 0) {
        s->read_failures--;
        return false;
    }
    memcpy(buf, &s->reg[reg], len);
    return true;
}

static bool sim_write(void *ctx, uint8_t reg, const uint8_t *buf, size_t len)
{
    sim_t *s = ctx;
    if (s->write_failures > 0) {
        s->write_failures--;
        return false;
    }
    memcpy(&s->reg[reg], buf, len);
    if (reg <= RTC_REG_CTRL2 && reg + len > RTC_REG_CTRL2 &&
        s->reg[RTC_REG_CTRL2] & RTC_CTRL2_AF) {
        /* Écrire AF à 1 ne le lève pas : seul l'écrire à 0 l'efface. */
    }
    if (reg == RTC_REG_SECONDS) {
        s->reg[RTC_REG_SECONDS] &= 0x7f; /* écrire les secondes efface VL */
    }
    return true;
}

static bool sim_int_high(void *ctx)
{
    sim_t *s = ctx;
    /* INT est bas tant que AF est levé et l'interruption autorisée (F2). */
    return !((s->reg[RTC_REG_CTRL2] & RTC_CTRL2_AF) &&
             (s->reg[RTC_REG_CTRL2] & RTC_CTRL2_AIE));
}

static rtc_bus_t bus_of(sim_t *s)
{
    rtc_bus_t b = {s, sim_read, sim_write, s->no_int ? NULL : sim_int_high};
    return b;
}

static void sim_set_time(sim_t *s, int hour, int minute, int second)
{
    s->reg[RTC_REG_SECONDS] = bcd(second);
    s->reg[3] = bcd(minute);
    s->reg[4] = bcd(hour);
    s->reg[5] = 0x12;
    s->reg[7] = 0x12;
    s->reg[6] = 0x05;
    s->reg[8] = 0x26;
}

static void sim_init(sim_t *s, int hour, int minute)
{
    memset(s, 0, sizeof *s);
    sim_set_time(s, hour, minute, 10);
    memset(&s->reg[RTC_REG_ALARM], RTC_AE, 4);
}

/* Une minute passe : l'heure avance, l'alarme (si autorisée) lève AF. */
static void sim_tick_minute(sim_t *s)
{
    int minute = unbcd(s->reg[3] & 0x7f) + 1;
    int hour = unbcd(s->reg[4] & 0x3f);
    if (minute == 60) {
        minute = 0;
        hour = (hour + 1) % 24;
    }
    s->reg[3] = bcd(minute);
    s->reg[4] = bcd(hour);
    bool minute_match = !(s->reg[RTC_REG_ALARM] & RTC_AE) &&
                        unbcd(s->reg[RTC_REG_ALARM]) == minute;
    bool hour_match = !(s->reg[RTC_REG_ALARM + 1] & RTC_AE) &&
                      unbcd(s->reg[RTC_REG_ALARM + 1]) == hour;
    bool fields_ok = (s->reg[RTC_REG_ALARM] & RTC_AE) == 0 &&
                     (s->reg[RTC_REG_ALARM + 1] & RTC_AE) == 0;
    if (fields_ok && minute_match && hour_match) {
        s->reg[RTC_REG_CTRL2] |= RTC_CTRL2_AF; /* même AIE à 0 : AF se lève */
    }
}

/* ---- Tests --------------------------------------------------------------- */

/* INK-22 : la lecture rend l'heure, la date et les drapeaux. */
static void test_INK_22_read_status(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    s.reg[RTC_REG_CTRL2] = RTC_CTRL2_AF | RTC_CTRL2_AIE;
    rtc_bus_t bus = bus_of(&s);
    rtc_status_t st;
    TEST_ASSERT_TRUE(rtc_alarm_read(&bus, &st));
    TEST_ASSERT_EQUAL_UINT8(21, st.hour);
    TEST_ASSERT_EQUAL_UINT8(30, st.minute);
    TEST_ASSERT_EQUAL_UINT8(10, st.second);
    TEST_ASSERT_EQUAL_UINT8(12, st.day);
    TEST_ASSERT_EQUAL_UINT8(12, st.month);
    TEST_ASSERT_EQUAL_UINT8(26, st.year);
    TEST_ASSERT_TRUE(st.alarm_flag);
    TEST_ASSERT_TRUE(st.alarm_enabled);
    TEST_ASSERT_FALSE(st.time_invalid);
    s.reg[RTC_REG_SECONDS] |= RTC_VL;
    TEST_ASSERT_TRUE(rtc_alarm_read(&bus, &st));
    TEST_ASSERT_TRUE(st.time_invalid);
    s.read_failures = 1;
    TEST_ASSERT_FALSE(rtc_alarm_read(&bus, &st));
}

/* INK-22 : heure et minute de l'alarme, et le cas de la minute même. */
static void test_INK_22_target_time(void)
{
    uint8_t h, m;
    rtc_alarm_target(21, 30, 2, &h, &m);
    TEST_ASSERT_EQUAL_UINT8(21, h);
    TEST_ASSERT_EQUAL_UINT8(32, m);
    rtc_alarm_target(23, 59, 2, &h, &m); /* passage de minuit */
    TEST_ASSERT_EQUAL_UINT8(0, h);
    TEST_ASSERT_EQUAL_UINT8(1, m);
    /* 24 h : la minute précédente, jamais la minute même. */
    rtc_alarm_target(21, 30, 24 * 60, &h, &m);
    TEST_ASSERT_EQUAL_UINT8(21, h);
    TEST_ASSERT_EQUAL_UINT8(29, m);
    rtc_alarm_target(0, 0, 24 * 60, &h, &m);
    TEST_ASSERT_EQUAL_UINT8(23, h);
    TEST_ASSERT_EQUAL_UINT8(59, m);
}

/* INK-22 : l'armement écrit l'alarme et vérifie AF, AIE et INT. */
static void test_INK_22_arm_writes_alarm_and_verifies(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    s.reg[RTC_REG_CTRL2] = RTC_CTRL2_AF; /* reste d'une alarme précédente */
    rtc_bus_t bus = bus_of(&s);
    rtc_status_t at;
    TEST_ASSERT_EQUAL(RTC_ARM_OK, rtc_alarm_arm(&bus, 24 * 60, &at));
    TEST_ASSERT_EQUAL_UINT8(0x29, s.reg[RTC_REG_ALARM]);     /* minute 29 */
    TEST_ASSERT_EQUAL_UINT8(0x21, s.reg[RTC_REG_ALARM + 1]); /* heure 21 */
    TEST_ASSERT_EQUAL_UINT8(RTC_AE, s.reg[RTC_REG_ALARM + 2]);
    TEST_ASSERT_EQUAL_UINT8(RTC_AE, s.reg[RTC_REG_ALARM + 3]);
    TEST_ASSERT_EQUAL_UINT8(RTC_CTRL2_AIE, s.reg[RTC_REG_CTRL2]);
    TEST_ASSERT_EQUAL_UINT8(30, at.minute);
    TEST_ASSERT_TRUE(sim_int_high(&s));
}

/*
 * INK-22 : 24 h écoulées. Carte éteinte à 21:30, l'alarme se déclenche à la minute
 * précédente, 23 h 59 plus tard, pas avant (temps simulé par la BM8563).
 */
static void test_INK_22_alarm_fires_after_24_hours(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    rtc_bus_t bus = bus_of(&s);
    TEST_ASSERT_EQUAL(RTC_ARM_OK, rtc_alarm_arm(&bus, CST_REFRESH_PERIOD_MIN,
                                                NULL));
    int minutes = 0;
    while (!(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF) && minutes < 3 * 24 * 60) {
        sim_tick_minute(&s);
        minutes++;
        if (!(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF)) {
            TEST_ASSERT_TRUE(sim_int_high(&s));
        }
    }
    TEST_ASSERT_EQUAL_INT(24 * 60 - 1, minutes);
    TEST_ASSERT_FALSE(sim_int_high(&s)); /* INT bas : la carte se rallume */
}

/* INK-22 : période réduite pour l'essai sur la carte : l'alarme se déclenche à l'heure. */
static void test_INK_22_reduced_period_for_board_test(void)
{
    sim_t s;
    sim_init(&s, 23, 58);
    rtc_bus_t bus = bus_of(&s);
    TEST_ASSERT_EQUAL(RTC_ARM_OK, rtc_alarm_arm(&bus, 3, NULL));
    for (int i = 0; i < 2; i++) {
        sim_tick_minute(&s);
        TEST_ASSERT_FALSE(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF);
    }
    sim_tick_minute(&s); /* 00:01 : trois minutes après 23:58 */
    TEST_ASSERT_TRUE(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF);
}

/* INK-22 : VL levé : une heure arbitraire est réglée avant d'armer. */
static void test_INK_22_invalid_time_is_set_before_arming(void)
{
    sim_t s;
    sim_init(&s, 0, 0);
    s.reg[RTC_REG_SECONDS] |= RTC_VL;
    rtc_bus_t bus = bus_of(&s);
    rtc_status_t at;
    TEST_ASSERT_EQUAL(RTC_ARM_TIME_SET,
                      rtc_alarm_arm(&bus, 24 * 60, &at));
    TEST_ASSERT_FALSE(s.reg[RTC_REG_SECONDS] & RTC_VL);
    TEST_ASSERT_EQUAL_UINT8(RTC_CTRL2_AIE, s.reg[RTC_REG_CTRL2]);
    TEST_ASSERT_EQUAL_UINT8(0x59, s.reg[RTC_REG_ALARM]);     /* 23:59 */
    TEST_ASSERT_EQUAL_UINT8(0x23, s.reg[RTC_REG_ALARM + 1]);
}

/* INK-22 : un échec d'écriture isolé est réessayé. */
static void test_INK_22_arm_retries_after_write_failure(void)
{
    sim_t s;
    sim_init(&s, 8, 15);
    s.write_failures = 1;
    rtc_bus_t bus = bus_of(&s);
    TEST_ASSERT_EQUAL(RTC_ARM_OK, rtc_alarm_arm(&bus, 24 * 60, NULL));
    TEST_ASSERT_EQUAL_UINT8(RTC_CTRL2_AIE, s.reg[RTC_REG_CTRL2]);
}

/*
 * INK-22, F2 : si l'armement échoue après trois essais, l'alarme est
 * désarmée : jamais d'extinction avec AF levé et AIE à 1.
 */
static void test_INK_22_arm_failure_leaves_alarm_disarmed(void)
{
    sim_t s;
    sim_init(&s, 8, 15);
    s.reg[RTC_REG_CTRL2] = RTC_CTRL2_AF | RTC_CTRL2_AIE;
    s.write_failures = 3; /* la première écriture de chacun des 3 essais échoue */
    rtc_bus_t bus = bus_of(&s);
    TEST_ASSERT_EQUAL(RTC_ARM_FAILED, rtc_alarm_arm(&bus, 24 * 60, NULL));
    TEST_ASSERT_EQUAL_UINT8(0, s.reg[RTC_REG_CTRL2]);
    TEST_ASSERT_EQUAL_UINT8(RTC_AE, s.reg[RTC_REG_ALARM]);
    TEST_ASSERT_EQUAL_UINT8(RTC_AE, s.reg[RTC_REG_ALARM + 1]);
    TEST_ASSERT_TRUE(sim_int_high(&s));
}

/* INK-22 : la lecture qui échoue partout donne aussi un échec propre. */
static void test_INK_22_arm_failure_on_unreadable_bus(void)
{
    sim_t s;
    sim_init(&s, 8, 15);
    s.read_failures = 100;
    rtc_bus_t bus = bus_of(&s);
    TEST_ASSERT_EQUAL(RTC_ARM_FAILED, rtc_alarm_arm(&bus, 24 * 60, NULL));
}

/* INK-22 : le désarmement efface AF et désactive l'alarme (à chaque démarrage). */
static void test_INK_22_disarm_clears_flag_and_alarm(void)
{
    sim_t s;
    sim_init(&s, 8, 15);
    s.reg[RTC_REG_CTRL2] = RTC_CTRL2_AF | RTC_CTRL2_AIE;
    s.reg[RTC_REG_ALARM] = 0x15;
    s.reg[RTC_REG_ALARM + 1] = 0x08;
    rtc_bus_t bus = bus_of(&s);
    TEST_ASSERT_TRUE(rtc_alarm_disarm(&bus));
    TEST_ASSERT_EQUAL_UINT8(0, s.reg[RTC_REG_CTRL2]);
    for (int i = 0; i < 4; i++) {
        TEST_ASSERT_EQUAL_UINT8(RTC_AE, s.reg[RTC_REG_ALARM + i]);
    }
    TEST_ASSERT_TRUE(sim_int_high(&s));
    /* Désarmée, l'alarme ne se déclenche plus, même 24 h plus tard. */
    for (int i = 0; i < 24 * 60; i++) {
        sim_tick_minute(&s);
    }
    TEST_ASSERT_FALSE(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF);
}

/* INK-22 : sans lecture de INT (bus sans int_high), la vérification de AF suffit. */
static void test_INK_22_arm_without_int_pin(void)
{
    sim_t s;
    sim_init(&s, 8, 15);
    s.no_int = true;
    rtc_bus_t bus = bus_of(&s);
    TEST_ASSERT_EQUAL(RTC_ARM_OK, rtc_alarm_arm(&bus, 24 * 60, NULL));
}

/* INK-22 : batterie faible (CST-09) : ni rafraîchissement ni réarmement. */
static void test_INK_22_low_battery_skips_refresh_and_rearm(void)
{
    rtc_wake_plan_t low = rtc_alarm_wake_plan(CST_BATTERY_10_MV - 1);
    TEST_ASSERT_FALSE(low.refresh);
    TEST_ASSERT_FALSE(low.rearm);
    rtc_wake_plan_t ok = rtc_alarm_wake_plan(CST_BATTERY_10_MV);
    TEST_ASSERT_TRUE(ok.refresh);
    TEST_ASSERT_TRUE(ok.rearm);
    /* ERR-07 : mesure impossible (0 mV) : on rafraîchit quand même. */
    rtc_wake_plan_t unknown = rtc_alarm_wake_plan(0);
    TEST_ASSERT_TRUE(unknown.refresh);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_22_read_status);
    RUN_TEST(test_INK_22_target_time);
    RUN_TEST(test_INK_22_arm_writes_alarm_and_verifies);
    RUN_TEST(test_INK_22_alarm_fires_after_24_hours);
    RUN_TEST(test_INK_22_reduced_period_for_board_test);
    RUN_TEST(test_INK_22_invalid_time_is_set_before_arming);
    RUN_TEST(test_INK_22_arm_retries_after_write_failure);
    RUN_TEST(test_INK_22_arm_failure_leaves_alarm_disarmed);
    RUN_TEST(test_INK_22_arm_failure_on_unreadable_bus);
    RUN_TEST(test_INK_22_disarm_clears_flag_and_alarm);
    RUN_TEST(test_INK_22_arm_without_int_pin);
    RUN_TEST(test_INK_22_low_battery_skips_refresh_and_rearm);
    return UNITY_END();
}
