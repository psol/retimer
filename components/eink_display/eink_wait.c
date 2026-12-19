/* Attente de BUSY (eink_wait.h). */
#include "eink_wait.h"

#include <stddef.h>

bool eink_wait_busy_released(const eink_config_t *config,
                             const eink_wait_hw_t *hw, int pin)
{
    int64_t deadline = hw->now_ms() + EINK_BUSY_TIMEOUT_MS;
    for (;;) {
        if (hw->read(pin) == 1) {
            return true;
        }
        int64_t left = deadline - hw->now_ms();
        if (left <= 0) {
            return false;
        }
        bool awake = config == NULL || config->sleep == NULL ||
                     left < EINK_MIN_SLEEP_MS ||
                     (config->stay_awake != NULL && config->stay_awake());
        if (awake) {
            hw->yield();
        } else {
            config->sleep(pin, 1, (uint32_t)left);
        }
    }
}
