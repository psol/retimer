/*
 * Tests des séquences du complet de 24 h (INK-22, INK-23), sorties de `main`
 * (refresh_sequence.h) : extinction, démarrage normal, réveil par l'alarme.
 * BM8563 et flash simulées.
 */
#include <string.h>

#include "bm8563_sim.h"
#include "constants.h"
#include "refresh_sequence.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

/* Flash simulée : journal et motif. */
typedef struct {
    refresh_log_t log;
    bool has_log;
    bool motive;
} mem_store_t;

static bool mem_load(void *ctx, refresh_log_t *log)
{
    mem_store_t *m = ctx;
    if (!m->has_log) {
        return false;
    }
    *log = m->log;
    return true;
}

static void mem_save(void *ctx, const refresh_log_t *log)
{
    mem_store_t *m = ctx;
    m->log = *log;
    m->has_log = true;
}

static bool mem_get_motive(void *ctx) { return ((mem_store_t *)ctx)->motive; }
static void mem_set_motive(void *ctx, bool v) { ((mem_store_t *)ctx)->motive = v; }

static refresh_store_t store_of(mem_store_t *m)
{
    memset(m, 0, sizeof *m);
    refresh_store_t s = {m, mem_load, mem_save, mem_get_motive, mem_set_motive};
    return s;
}

static size_t count(const mem_store_t *m)
{
    return m->has_log ? refresh_log_count(&m->log) : 0;
}

static const refresh_entry_t *last(const mem_store_t *m)
{
    return refresh_log_at(&m->log, refresh_log_count(&m->log) - 1);
}

#define GOOD_MV 4100u
#define DAY (24 * 60)

static bool alarm_armed(const sim_t *s)
{
    return (s->reg[RTC_REG_CTRL2] & RTC_CTRL2_AIE) &&
           !(s->reg[RTC_REG_ALARM] & RTC_AE);
}

/* INK-22, INK-23 : à l'extinction, alarme armée, motif écrit, « armée » noté. */
static void test_INK_22_INK_23_power_off_arms_and_records(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    TEST_ASSERT_TRUE(refresh_on_power_off(&bus, &store, GOOD_MV, DAY));
    TEST_ASSERT_TRUE(alarm_armed(&s));
    TEST_ASSERT_TRUE(m.motive);
    TEST_ASSERT_EQUAL_size_t(1, count(&m));
    TEST_ASSERT_EQUAL_UINT8(REFRESH_ARMED, last(&m)->kind);
    TEST_ASSERT_EQUAL_UINT8(0, last(&m)->flags);
    TEST_ASSERT_EQUAL_UINT16(GOOD_MV, last(&m)->battery_mv);
    TEST_ASSERT_EQUAL_UINT8(21, last(&m)->hour);
}

/* INK-22 : batterie faible, pas d'alarme ni de motif, l'entrée le dit. */
static void test_INK_22_power_off_low_battery_does_not_arm(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    m.motive = true; /* reste d'un réveil précédent */
    TEST_ASSERT_FALSE(
        refresh_on_power_off(&bus, &store, CST_BATTERY_10_MV - 1, DAY));
    TEST_ASSERT_FALSE(alarm_armed(&s));
    TEST_ASSERT_FALSE(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF);
    TEST_ASSERT_FALSE(m.motive);
    TEST_ASSERT_EQUAL_UINT8(REFRESH_NOT_ARMED_LOW_BATTERY, last(&m)->kind);
    TEST_ASSERT_EQUAL_UINT8(21, last(&m)->hour); /* datée par la BM8563 */
}

/* INK-22 : batterie illisible (0 mV) : on arme quand même. */
static void test_INK_22_power_off_unknown_battery_arms(void)
{
    sim_t s;
    sim_init(&s, 8, 0);
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    TEST_ASSERT_TRUE(refresh_on_power_off(&bus, &store, 0, DAY));
    TEST_ASSERT_TRUE(m.motive);
}

/* INK-22, F2 : armement impossible : désarmé, pas de motif, anomalie notée. */
static void test_INK_22_power_off_arm_failure_records_anomaly(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    s.write_failures = 1000;
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    TEST_ASSERT_FALSE(refresh_on_power_off(&bus, &store, GOOD_MV, DAY));
    TEST_ASSERT_FALSE(m.motive);
    TEST_ASSERT_EQUAL_UINT8(REFRESH_ARM_FAILED, last(&m)->kind);
}

/* INK-22 : heure invalide (VL) : heure réglée, alarme armée, drapeau noté. */
static void test_INK_22_power_off_invalid_time_flagged(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    s.reg[RTC_REG_SECONDS] |= RTC_VL;
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    TEST_ASSERT_TRUE(refresh_on_power_off(&bus, &store, GOOD_MV, DAY));
    TEST_ASSERT_EQUAL_UINT8(REFRESH_ARMED, last(&m)->kind);
    TEST_ASSERT_EQUAL_UINT8(REFRESH_FLAG_TIME_SET, last(&m)->flags);
}

/* INK-22 : BM8563 injoignable : rien d'armé, motif effacé, pas de journal. */
static void test_INK_22_power_off_without_bus(void)
{
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    m.motive = true;
    TEST_ASSERT_FALSE(refresh_on_power_off(NULL, &store, GOOD_MV, DAY));
    TEST_ASSERT_FALSE(m.motive);
    TEST_ASSERT_EQUAL_size_t(0, count(&m));
}

/* INK-22 : démarrage normal sans drapeau : désarmé, motif effacé, rien noté. */
static void test_INK_22_normal_boot_disarms_and_clears_motive(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    refresh_on_power_off(&bus, &store, GOOD_MV, DAY);
    rtc_status_t st;
    TEST_ASSERT_TRUE(rtc_alarm_read(&bus, &st));
    TEST_ASSERT_TRUE(refresh_on_normal_boot(&bus, &store, &st));
    TEST_ASSERT_FALSE(alarm_armed(&s));
    TEST_ASSERT_FALSE(m.motive);
    TEST_ASSERT_EQUAL_size_t(1, count(&m)); /* seulement « armée » */
}

/* INK-23 : AF levé avec le motif (USB, bouton tenu) : « alarme manquée ». */
static void test_INK_23_normal_boot_records_missed_alarm(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    refresh_on_power_off(&bus, &store, GOOD_MV, DAY);
    for (int i = 0; i < DAY; i++) {
        sim_tick_minute(&s);
    }
    rtc_status_t st;
    TEST_ASSERT_TRUE(rtc_alarm_read(&bus, &st));
    TEST_ASSERT_TRUE(st.alarm_flag);
    TEST_ASSERT_TRUE(refresh_on_normal_boot(&bus, &store, &st));
    TEST_ASSERT_EQUAL_UINT8(REFRESH_MISSED_ALARM, last(&m)->kind);
    TEST_ASSERT_EQUAL_UINT8(REFRESH_FLAG_AF, last(&m)->flags);
    TEST_ASSERT_FALSE(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF);
    TEST_ASSERT_FALSE(m.motive);
}

/* INK-23 : AF levé sans motif (après un flashage, essai F1) : « sans motif ». */
static void test_INK_23_normal_boot_records_stray_alarm(void)
{
    sim_t s;
    sim_init(&s, 6, 55);
    s.reg[RTC_REG_CTRL2] = RTC_CTRL2_AF;
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    rtc_status_t st;
    TEST_ASSERT_TRUE(rtc_alarm_read(&bus, &st));
    TEST_ASSERT_TRUE(refresh_on_normal_boot(&bus, &store, &st));
    TEST_ASSERT_EQUAL_UINT8(REFRESH_STRAY_ALARM, last(&m)->kind);
    TEST_ASSERT_FALSE(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF);
}

/* INK-22 : lecture impossible au démarrage : on désarme quand même. */
static void test_INK_22_normal_boot_without_status(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    s.reg[RTC_REG_CTRL2] = RTC_CTRL2_AF | RTC_CTRL2_AIE;
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    TEST_ASSERT_TRUE(refresh_on_normal_boot(&bus, &store, NULL));
    TEST_ASSERT_FALSE(s.reg[RTC_REG_CTRL2] & (RTC_CTRL2_AF | RTC_CTRL2_AIE));
    TEST_ASSERT_EQUAL_size_t(0, count(&m));
}

/* INK-22, F2 : désarmement impossible à vérifier : signalé à `main`. */
static void test_INK_22_normal_boot_reports_disarm_failure(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    s.write_failures = 1000;
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    TEST_ASSERT_FALSE(refresh_on_normal_boot(&bus, &store, NULL));
    TEST_ASSERT_FALSE(m.motive);
}

/*
 * INK-22, INK-23 : cycle complet : extinction, alarme 24 h plus tard, réveil
 * (complet fait, réarmée), alarme le lendemain encore.
 */
static void test_INK_22_INK_23_wake_records_and_rearms(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    refresh_on_power_off(&bus, &store, GOOD_MV, DAY);
    for (int day = 0; day < 2; day++) {
        int minutes = 0;
        while (!(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF) && minutes <= DAY) {
            sim_tick_minute(&s);
            minutes++;
        }
        TEST_ASSERT_EQUAL_INT(DAY - 1, minutes); /* 24 h moins une minute */
        rtc_status_t woke;
        TEST_ASSERT_TRUE(rtc_alarm_read(&bus, &woke));
        TEST_ASSERT_TRUE(
            refresh_after_wake(&bus, &store, &woke, true, GOOD_MV, DAY));
        TEST_ASSERT_FALSE(s.reg[RTC_REG_CTRL2] & RTC_CTRL2_AF);
        TEST_ASSERT_TRUE(alarm_armed(&s));
        TEST_ASSERT_TRUE(m.motive);
    }
    /* armée, puis deux fois : complet fait, armée. */
    TEST_ASSERT_EQUAL_size_t(5, count(&m));
    TEST_ASSERT_EQUAL_UINT8(REFRESH_DONE, refresh_log_at(&m.log, 1)->kind);
    TEST_ASSERT_EQUAL_UINT8(REFRESH_FLAG_AF, refresh_log_at(&m.log, 1)->flags);
    TEST_ASSERT_EQUAL_UINT8(REFRESH_ARMED, refresh_log_at(&m.log, 2)->kind);
}

/* INK-22 : réveil avec batterie faible : noté, plus d'alarme, pas de motif. */
static void test_INK_22_wake_low_battery_stops_rearming(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    rtc_bus_t bus = bus_of(&s);
    mem_store_t m;
    refresh_store_t store = store_of(&m);
    refresh_on_power_off(&bus, &store, GOOD_MV, DAY);
    rtc_status_t woke;
    rtc_alarm_read(&bus, &woke);
    uint32_t low = CST_BATTERY_10_MV - 1;
    TEST_ASSERT_FALSE(refresh_after_wake(&bus, &store, &woke, false, low, DAY));
    TEST_ASSERT_EQUAL_UINT8(REFRESH_LOW_BATTERY, refresh_log_at(&m.log, 1)->kind);
    TEST_ASSERT_EQUAL_UINT8(REFRESH_NOT_ARMED_LOW_BATTERY, last(&m)->kind);
    TEST_ASSERT_FALSE(alarm_armed(&s));
    TEST_ASSERT_FALSE(m.motive);
}

/* Sans stockage (flash indisponible) : la séquence ne plante pas. */
static void test_INK_22_sequences_without_store(void)
{
    sim_t s;
    sim_init(&s, 21, 30);
    s.reg[RTC_REG_CTRL2] = RTC_CTRL2_AF;
    rtc_bus_t bus = bus_of(&s);
    rtc_status_t st;
    TEST_ASSERT_TRUE(rtc_alarm_read(&bus, &st));
    TEST_ASSERT_TRUE(refresh_on_normal_boot(&bus, NULL, &st));
    TEST_ASSERT_TRUE(refresh_on_power_off(&bus, NULL, GOOD_MV, DAY));
    TEST_ASSERT_TRUE(refresh_after_wake(&bus, NULL, &st, true, GOOD_MV, DAY));
    TEST_ASSERT_TRUE(refresh_on_normal_boot(NULL, NULL, NULL));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_22_INK_23_power_off_arms_and_records);
    RUN_TEST(test_INK_22_power_off_low_battery_does_not_arm);
    RUN_TEST(test_INK_22_power_off_unknown_battery_arms);
    RUN_TEST(test_INK_22_power_off_arm_failure_records_anomaly);
    RUN_TEST(test_INK_22_power_off_invalid_time_flagged);
    RUN_TEST(test_INK_22_power_off_without_bus);
    RUN_TEST(test_INK_22_normal_boot_disarms_and_clears_motive);
    RUN_TEST(test_INK_23_normal_boot_records_missed_alarm);
    RUN_TEST(test_INK_23_normal_boot_records_stray_alarm);
    RUN_TEST(test_INK_22_normal_boot_without_status);
    RUN_TEST(test_INK_22_normal_boot_reports_disarm_failure);
    RUN_TEST(test_INK_22_INK_23_wake_records_and_rearms);
    RUN_TEST(test_INK_22_wake_low_battery_stops_rearming);
    RUN_TEST(test_INK_22_sequences_without_store);
    return UNITY_END();
}
