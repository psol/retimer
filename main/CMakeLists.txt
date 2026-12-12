idf_component_register(SRCS "main.c"
                       PRIV_REQUIRES boot_cause constants controller adjust kitchen_timer render input
                                     eink_display signals power program_store esp_hw_support)
