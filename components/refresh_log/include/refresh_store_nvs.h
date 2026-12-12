/*
 * Journal des rafraîchissements et motif d'extinction en flash (NVS),
 * réalisant `refresh_store_t` de refresh_log.h. Un événement par jour au
 * plus : l'usure est négligeable (docs/coreink.md, section 4).
 */
#ifndef REFRESH_STORE_NVS_H
#define REFRESH_STORE_NVS_H

#include "refresh_log.h"

/* Le NVS doit être initialisé (program_store_nvs_init). */
const refresh_store_t *refresh_store_nvs_get(void);

/* Écrit le journal complet sur la console série (INK-23), le plus ancien d'abord. */
void refresh_store_nvs_print(void);

#endif /* REFRESH_STORE_NVS_H */
