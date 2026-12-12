/*
 * Séquences du complet de 24 h (refresh_sequence.h). Sans dépendance au
 * matériel.
 */
#include "refresh_sequence.h"

#include <stddef.h>

bool refresh_on_power_off(const rtc_bus_t *bus, const refresh_store_t *store,
                          uint32_t battery_mv, int period_min)
{
    bool armed = false;
    if (bus != NULL) {
        rtc_status_t at = {0};
        if (rtc_alarm_wake_plan(battery_mv).rearm) {
            rtc_arm_result_t r = rtc_alarm_arm(bus, period_min, &at);
            armed = r != RTC_ARM_FAILED;
            refresh_log_record(store,
                               armed ? REFRESH_ARMED : REFRESH_ARM_FAILED, &at,
                               r == RTC_ARM_TIME_SET ? REFRESH_FLAG_TIME_SET : 0,
                               (uint16_t)battery_mv);
        } else {
            rtc_alarm_disarm(bus);
            rtc_alarm_read(bus, &at); /* pour dater l'entrée */
            refresh_log_record(store, REFRESH_NOT_ARMED_LOW_BATTERY, &at, 0,
                               (uint16_t)battery_mv);
        }
    }
    if (store != NULL) {
        store->set_motive(store->ctx, armed);
    }
    return armed;
}

bool refresh_on_normal_boot(const rtc_bus_t *bus, const refresh_store_t *store,
                            const rtc_status_t *status)
{
    bool disarmed = true;
    if (bus != NULL) {
        if (status != NULL && status->alarm_flag) {
            bool motive = store != NULL && store->get_motive(store->ctx);
            refresh_log_record(store,
                               motive ? REFRESH_MISSED_ALARM
                                      : REFRESH_STRAY_ALARM,
                               status, REFRESH_FLAG_AF, 0);
        }
        disarmed = rtc_alarm_disarm(bus);
    }
    if (store != NULL) {
        store->set_motive(store->ctx, false);
    }
    return disarmed;
}

bool refresh_after_wake(const rtc_bus_t *bus, const refresh_store_t *store,
                        const rtc_status_t *woke, bool refreshed,
                        uint32_t battery_mv, int period_min)
{
    refresh_log_record(store, refreshed ? REFRESH_DONE : REFRESH_LOW_BATTERY,
                       woke, REFRESH_FLAG_AF, (uint16_t)battery_mv);
    return refresh_on_power_off(bus, store, battery_mv, period_min);
}
