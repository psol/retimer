/*
 * Dernier programme (DEM-07) en flash, dans le NVS de l'ESP32 : il survit à
 * l'extinction et aux coupures (ERR-09). Réalise l'interface `program_store_t`
 * de controller.h.
 */
#ifndef PROGRAM_STORE_NVS_H
#define PROGRAM_STORE_NVS_H

#include "controller.h"

/* Initialise le NVS, et rend le stockage à passer à la commande. */
const program_store_t *program_store_nvs_init(void);

#endif /* PROGRAM_STORE_NVS_H */
