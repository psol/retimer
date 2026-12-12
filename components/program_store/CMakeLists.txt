# Stockage du dernier programme en flash (NVS) : dépend de l'ESP32.
idf_component_register(SRCS "program_store_nvs.c" INCLUDE_DIRS "include"
                       REQUIRES controller
                       PRIV_REQUIRES nvs_flash)
