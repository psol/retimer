/*
 * Bus I²C du CoreInk vers la BM8563 (GPIO 21 SDA, 22 SCL, INT sur le
 * GPIO 19), réalisant `rtc_bus_t` de rtc_alarm.h.
 */
#ifndef RTC_BUS_I2C_H
#define RTC_BUS_I2C_H

#include "rtc_alarm.h"

/* Initialise le bus (une fois) et le rend ; NULL si l'initialisation échoue. */
const rtc_bus_t *rtc_bus_i2c_init(void);

#endif /* RTC_BUS_I2C_H */
