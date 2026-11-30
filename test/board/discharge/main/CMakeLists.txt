idf_component_register(SRCS "discharge.c"
                       PRIV_REQUIRES render eink_display power
                                     esp_driver_gpio esp_wifi esp_netif
                                     esp_event nvs_flash esp_timer esp_hw_support)
