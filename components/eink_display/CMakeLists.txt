# eink_refresh.c, eink_wait.c et eink_controller.c sont sans matériel (testés sur
# l'hôte) ; coreink/ pilote l'écran GDEW0154M09.
idf_component_register(SRCS "eink_refresh.c" "eink_wait.c" "eink_controller.c"
                            "coreink/eink_display.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES constants esp_driver_gpio esp_driver_spi
                                     esp_timer)
