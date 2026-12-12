# refresh_log.c et refresh_sequence.c sont sans matériel (testés sur l'hôte) ;
# coreink/ garde le journal et le motif dans la flash (NVS).
idf_component_register(SRCS "refresh_log.c" "refresh_sequence.c"
                            "coreink/refresh_store_nvs.c"
                       INCLUDE_DIRS "include"
                       REQUIRES constants rtc_alarm
                       PRIV_REQUIRES nvs_flash)
