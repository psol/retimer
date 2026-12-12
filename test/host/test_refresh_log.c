/*
 * Tests du journal des rafraîchissements de 24 h : INK-23.
 */
#include <string.h>

#include "refresh_log.h"
#include "unity.h"

void setUp(void) {}
void tearDown(void) {}

/* Stockage simulé : une copie du journal, comme la flash. */
typedef struct {
    refresh_log_t log;
    bool has_log;
    bool motive;
    int saves;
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
    m->saves++;
}

static bool mem_get_motive(void *ctx) { return ((mem_store_t *)ctx)->motive; }
static void mem_set_motive(void *ctx, bool v) { ((mem_store_t *)ctx)->motive = v; }

static refresh_store_t store_of(mem_store_t *m)
{
    refresh_store_t s = {m, mem_load, mem_save, mem_get_motive, mem_set_motive};
    return s;
}

static rtc_status_t at(uint8_t day, uint8_t hour)
{
    rtc_status_t s = {0};
    s.year = 26;
    s.month = 12;
    s.day = day;
    s.hour = hour;
    s.minute = 30;
    s.second = 5;
    return s;
}

/* INK-23 : un événement est écrit avec sa date, sa nature et la batterie. */
static void test_INK_23_records_event(void)
{
    mem_store_t m = {0};
    refresh_store_t s = store_of(&m);
    rtc_status_t t = at(12, 21);
    refresh_log_record(&s, REFRESH_ARMED, &t, REFRESH_FLAG_TIME_SET, 3912);
    TEST_ASSERT_EQUAL_UINT32(1, m.log.next);
    TEST_ASSERT_EQUAL_size_t(1, refresh_log_count(&m.log));
    const refresh_entry_t *e = refresh_log_at(&m.log, 0);
    TEST_ASSERT_EQUAL_UINT32(0, e->seq);
    TEST_ASSERT_EQUAL_UINT8(REFRESH_ARMED, e->kind);
    TEST_ASSERT_EQUAL_UINT8(21, e->hour);
    TEST_ASSERT_EQUAL_UINT8(12, e->day);
    TEST_ASSERT_EQUAL_UINT8(REFRESH_FLAG_TIME_SET, e->flags);
    TEST_ASSERT_EQUAL_UINT16(3912, e->battery_mv);
}

/* INK-23 : les entrées s'ajoutent, relues de la plus ancienne à la plus récente. */
static void test_INK_23_appends_in_order(void)
{
    mem_store_t m = {0};
    refresh_store_t s = store_of(&m);
    for (uint8_t d = 1; d <= 3; d++) {
        rtc_status_t t = at(d, 20);
        refresh_log_record(&s, REFRESH_DONE, &t, 0, 4000);
    }
    TEST_ASSERT_EQUAL_size_t(3, refresh_log_count(&m.log));
    for (size_t i = 0; i < 3; i++) {
        TEST_ASSERT_EQUAL_UINT8(i + 1, refresh_log_at(&m.log, i)->day);
    }
    TEST_ASSERT_NULL(refresh_log_at(&m.log, 3));
}

/* INK-23 : au bout de 50 entrées, la plus ancienne est écrasée (les 50 dernières restent). */
static void test_INK_23_keeps_last_50_entries(void)
{
    mem_store_t m = {0};
    refresh_store_t s = store_of(&m);
    for (int i = 0; i < 120; i++) {
        rtc_status_t t = at((uint8_t)(1 + i % 28), (uint8_t)(i % 24));
        refresh_log_record(&s, REFRESH_ARMED, &t, 0, (uint16_t)(3800 + i));
    }
    TEST_ASSERT_EQUAL_size_t(50, refresh_log_count(&m.log));
    TEST_ASSERT_EQUAL_UINT32(70, refresh_log_at(&m.log, 0)->seq);
    TEST_ASSERT_EQUAL_UINT16(3870, refresh_log_at(&m.log, 0)->battery_mv);
    TEST_ASSERT_EQUAL_UINT32(119, refresh_log_at(&m.log, 49)->seq);
}

/* INK-23 : un journal illisible ou jamais écrit repart de zéro. */
static void test_INK_23_missing_log_starts_empty(void)
{
    mem_store_t m = {0};
    refresh_store_t s = store_of(&m);
    refresh_log_record(&s, REFRESH_STRAY_ALARM, NULL, REFRESH_FLAG_AF, 0);
    TEST_ASSERT_EQUAL_size_t(1, refresh_log_count(&m.log));
    TEST_ASSERT_EQUAL_UINT8(REFRESH_STRAY_ALARM, refresh_log_at(&m.log, 0)->kind);
    refresh_log_record(NULL, REFRESH_DONE, NULL, 0, 0); /* sans stockage : rien */
}

/* INK-23 : la ligne de console porte la séquence, la date, la nature et la batterie. */
static void test_INK_23_console_line(void)
{
    mem_store_t m = {0};
    refresh_store_t s = store_of(&m);
    rtc_status_t t = at(13, 9);
    refresh_log_record(&s, REFRESH_DONE, &t, REFRESH_FLAG_AF, 4012);
    char line[128];
    refresh_log_format(refresh_log_at(&m.log, 0), line, sizeof line);
    TEST_ASSERT_NOT_NULL(strstr(line, "0 : 2026-12-13 09:30:05"));
    TEST_ASSERT_NOT_NULL(strstr(line, "complet fait"));
    TEST_ASSERT_NOT_NULL(strstr(line, "AF levé"));
    TEST_ASSERT_NOT_NULL(strstr(line, "4012 mV"));
}

/* INK-23 : l'extinction sans alarme (batterie faible) n'est pas un réveil. */
static void test_INK_23_low_battery_not_armed_wording(void)
{
    mem_store_t m = {0};
    refresh_store_t s = store_of(&m);
    rtc_status_t t = at(12, 22);
    refresh_log_record(&s, REFRESH_NOT_ARMED_LOW_BATTERY, &t, 0, 3700);
    char line[128];
    refresh_log_format(refresh_log_at(&m.log, 0), line, sizeof line);
    TEST_ASSERT_NOT_NULL(strstr(line, "extinction sans alarme"));
    TEST_ASSERT_NULL(strstr(line, "réveil"));
    TEST_ASSERT_NOT_NULL(strstr(line, "2026-12-12"));
}

/* INK-23 : chaque nature d'entrée a son libellé, les anomalies sont signalées. */
static void test_INK_23_every_kind_has_its_wording(void)
{
    static const struct {
        refresh_kind_t kind;
        const char *text;
    } cases[] = {
        {REFRESH_ARMED, "alarme armée"},
        {REFRESH_DONE, "complet fait"},
        {REFRESH_LOW_BATTERY, "réveil par l'alarme, batterie faible"},
        {REFRESH_ARM_FAILED, "ANOMALIE armement impossible"},
        {REFRESH_STRAY_ALARM, "ANOMALIE alarme sans motif"},
        {REFRESH_MISSED_ALARM, "ANOMALIE alarme manquée"},
        {REFRESH_NOT_ARMED_LOW_BATTERY, "extinction sans alarme"},
    };
    TEST_ASSERT_EQUAL_size_t(REFRESH_KIND_COUNT, sizeof cases / sizeof cases[0]);
    char line[128];
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        refresh_entry_t e = {0};
        e.kind = (uint8_t)cases[i].kind;
        refresh_log_format(&e, line, sizeof line);
        TEST_ASSERT_NOT_NULL_MESSAGE(strstr(line, cases[i].text), line);
    }
    refresh_entry_t e = {0};
    e.kind = REFRESH_KIND_COUNT; /* entrée abîmée */
    e.flags = REFRESH_FLAG_TIME_SET;
    refresh_log_format(&e, line, sizeof line);
    TEST_ASSERT_NOT_NULL(strstr(line, "inconnu"));
    TEST_ASSERT_NOT_NULL(strstr(line, "heure réglée"));
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_23_records_event);
    RUN_TEST(test_INK_23_appends_in_order);
    RUN_TEST(test_INK_23_keeps_last_50_entries);
    RUN_TEST(test_INK_23_missing_log_starts_empty);
    RUN_TEST(test_INK_23_console_line);
    RUN_TEST(test_INK_23_low_battery_not_armed_wording);
    RUN_TEST(test_INK_23_every_kind_has_its_wording);
    return UNITY_END();
}
