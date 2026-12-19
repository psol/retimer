# eink_refresh.c et eink_wait.c sont sans matériel (testé sur l'hôte) ; coreink/ pilote
# l'écran GDEW0154M09.
idf_component_register(SRCS "eink_refresh.c" "eink_wait.c" "coreink/eink_display.c"
                       INCLUDE_DIRS "include"
                       PRIV_REQUIRES constants esp_driver_gpio esp_driver_spi
                                     esp_timer)
