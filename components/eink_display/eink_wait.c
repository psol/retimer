/* Attente de BUSY (eink_wait.h). */
#include "eink_wait.h"

bool eink_wait_busy_released(eink_wait_fn wait, eink_read_fn read, int pin)
{
    if (read(pin) == 1) {
        return true;
    }
    return wait(pin, 1, EINK_BUSY_TIMEOUT_MS);
}
