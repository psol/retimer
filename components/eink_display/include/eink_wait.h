/*
 * Attente de la fin d'une opération de l'écran (broche BUSY), sans matériel :
 * testée sur l'hôte (test/host/test_eink_wait.c). Le pilote ne connaît pas
 * `power` : il reçoit la fonction d'attente à l'initialisation
 * (docs/coreink.md, section 6, décision d'implémentation du 24 novembre 2026).
 */
#ifndef EINK_WAIT_H
#define EINK_WAIT_H

#include <stdbool.h>
#include <stdint.h>

/* Délai de garde : au-delà, l'écran est jugé bloqué. */
#define EINK_BUSY_TIMEOUT_MS 4000

/*
 * Attend que la broche prenne le niveau, au plus timeout_ms ; vrai si elle l'a
 * pris. Réalisée par `power_wait_until` (veille légère) sur la carte.
 */
typedef bool (*eink_wait_fn)(int pin, int level, uint32_t timeout_ms);

/* Lit le niveau d'une broche. */
typedef int (*eink_read_fn)(int pin);

/* Réglages reçus à l'initialisation du pilote. */
typedef struct {
    /* Attente de BUSY ; NULL : attente simple par scrutation (hôte, essais). */
    eink_wait_fn wait;
} eink_config_t;

/*
 * Attend que BUSY (actif à l'état bas) se relâche. Si l'écran est déjà prêt,
 * ne dort pas : l'attente n'est appelée que pour une opération en cours.
 * Rend faux au délai de garde EINK_BUSY_TIMEOUT_MS.
 */
bool eink_wait_busy_released(eink_wait_fn wait, eink_read_fn read, int pin);

#endif /* EINK_WAIT_H */
