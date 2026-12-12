# rtc_alarm.c est sans matériel (testé sur l'hôte) ; coreink/ parle à la
# BM8563 par I²C.
idf_component_register(SRCS "rtc_alarm.c" "coreink/rtc_bus_i2c.c"
                       INCLUDE_DIRS "include"
                       REQUIRES constants
                       PRIV_REQUIRES esp_driver_gpio esp_driver_i2c)
