/*
 * Alarme quotidienne de la BM8563 (rtc_alarm.h). Sans dépendance au matériel.
 */
#include "rtc_alarm.h"

#include <string.h>

#include "constants.h"

#define ATTEMPTS 3
#define DAY_MINUTES (24 * 60)

static uint8_t from_bcd(uint8_t v) { return (uint8_t)((v >> 4) * 10 + (v & 0x0f)); }
static uint8_t to_bcd(uint8_t v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }

bool rtc_alarm_read(const rtc_bus_t *bus, rtc_status_t *status)
{
    uint8_t r[8]; /* contrôle 2, puis secondes à année */
    if (!bus->read(bus->ctx, RTC_REG_CTRL2, r, sizeof r)) {
        return false;
    }
    memset(status, 0, sizeof *status);
    status->alarm_flag = (r[0] & RTC_CTRL2_AF) != 0;
    status->alarm_enabled = (r[0] & RTC_CTRL2_AIE) != 0;
    status->time_invalid = (r[1] & RTC_VL) != 0;
    status->second = from_bcd(r[1] & 0x7f);
    status->minute = from_bcd(r[2] & 0x7f);
    status->hour = from_bcd(r[3] & 0x3f);
    status->day = from_bcd(r[4] & 0x3f);
    status->month = from_bcd(r[6] & 0x1f);
    status->year = from_bcd(r[7]);
    return true;
}

/* AF à 0 et INT haut (si on sait le lire) : la carte peut s'éteindre. */
static bool flag_clear(const rtc_bus_t *bus, uint8_t expected_aie)
{
    uint8_t ctrl2;
    if (!bus->read(bus->ctx, RTC_REG_CTRL2, &ctrl2, 1)) {
        return false;
    }
    if ((ctrl2 & RTC_CTRL2_AF) != 0 || (ctrl2 & RTC_CTRL2_AIE) != expected_aie) {
        return false;
    }
    return bus->int_high == NULL || bus->int_high(bus->ctx);
}

bool rtc_alarm_disarm(const rtc_bus_t *bus)
{
    const uint8_t off[4] = {RTC_AE, RTC_AE, RTC_AE, RTC_AE};
    const uint8_t ctrl2 = 0;
    for (int i = 0; i < ATTEMPTS; i++) {
        if (bus->write(bus->ctx, RTC_REG_ALARM, off, sizeof off) &&
            bus->write(bus->ctx, RTC_REG_CTRL2, &ctrl2, 1) &&
            flag_clear(bus, 0)) {
            return true;
        }
    }
    return false;
}

void rtc_alarm_target(uint8_t hour, uint8_t minute, int period_min,
                      uint8_t *target_hour, uint8_t *target_minute)
{
    int now = hour * 60 + minute;
    int period = period_min % DAY_MINUTES;
    int target = (now + period_min) % DAY_MINUTES;
    if (period == 0) {
        target = (now + DAY_MINUTES - 1) % DAY_MINUTES;
    }
    *target_hour = (uint8_t)(target / 60);
    *target_minute = (uint8_t)(target % 60);
}

/* Heure arbitraire : 01/01/26 00:00:00 (VL tombe en écrivant les secondes). */
static bool set_arbitrary_time(const rtc_bus_t *bus)
{
    const uint8_t time[7] = {0x00, 0x00, 0x00, 0x01, 0x04, 0x01, 0x26};
    return bus->write(bus->ctx, RTC_REG_SECONDS, time, sizeof time);
}

rtc_arm_result_t rtc_alarm_arm(const rtc_bus_t *bus, int period_min,
                               rtc_status_t *at)
{
    bool time_set = false;
    for (int i = 0; i < ATTEMPTS; i++) {
        rtc_status_t s;
        if (!rtc_alarm_read(bus, &s)) {
            continue;
        }
        if (s.time_invalid) {
            if (!set_arbitrary_time(bus) || !rtc_alarm_read(bus, &s) ||
                s.time_invalid) {
                continue;
            }
            time_set = true;
        }
        uint8_t hour, minute;
        rtc_alarm_target(s.hour, s.minute, period_min, &hour, &minute);
        const uint8_t alarm[4] = {to_bcd(minute), to_bcd(hour), RTC_AE, RTC_AE};
        const uint8_t ctrl2 = RTC_CTRL2_AIE; /* AF écrit à 0 : effacé */
        uint8_t back[4];
        if (bus->write(bus->ctx, RTC_REG_ALARM, alarm, sizeof alarm) &&
            bus->write(bus->ctx, RTC_REG_CTRL2, &ctrl2, 1) &&
            flag_clear(bus, RTC_CTRL2_AIE) &&
            bus->read(bus->ctx, RTC_REG_ALARM, back, sizeof back) &&
            memcmp(back, alarm, sizeof alarm) == 0) {
            if (at != NULL) {
                *at = s;
            }
            return time_set ? RTC_ARM_TIME_SET : RTC_ARM_OK;
        }
    }
    /* Jamais d'extinction avec AF levé et AIE à 1 (F2). */
    rtc_alarm_disarm(bus);
    return RTC_ARM_FAILED;
}

rtc_wake_plan_t rtc_alarm_wake_plan(uint32_t battery_mv)
{
    rtc_wake_plan_t plan = {true, true};
    if (battery_mv != 0 && battery_mv < CST_BATTERY_10_MV) {
        plan.refresh = false;
        plan.rearm = false;
    }
    return plan;
}
