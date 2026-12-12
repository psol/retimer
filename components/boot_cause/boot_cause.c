/*
 * Cause du démarrage (boot_cause.h). Sans dépendance au matériel.
 */
#include "boot_cause.h"

boot_cause_t boot_decide(const boot_info_t *info)
{
    if (!info->woke_from_deep_sleep && info->alarm_flag &&
        info->off_for_refresh && !info->power_button_held) {
        return BOOT_RTC_REFRESH; /* INK-22 */
    }
    if (!info->woke_from_deep_sleep || !info->state_valid) {
        return BOOT_POWER_ON; /* ERR-08, ERR-09 */
    }
    if (info->saved_state != STATE_SLEEP && info->saved_state != STATE_OFF) {
        return BOOT_POWER_ON; /* la veille profonde ne vient que de ces états */
    }
    if (info->wake_button != 0) {
        return BOOT_BUTTON;
    }
    if (info->wake_timer) {
        return BOOT_TIMER;
    }
    return BOOT_POWER_ON; /* cause inconnue : on repart de ZÉRO */
}
