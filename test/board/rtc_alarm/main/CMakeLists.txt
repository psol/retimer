idf_component_register(SRCS "rtc_alarm.c"
                       PRIV_REQUIRES render eink_display power
                                     esp_driver_gpio esp_driver_i2c
                                     nvs_flash esp_timer esp_hw_support)
