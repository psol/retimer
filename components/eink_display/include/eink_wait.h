/*
 * Attente de la fin d'une opération de l'écran (broche BUSY), sans matériel :
 * testée sur l'hôte (test/host/test_eink_wait.c). Le pilote ne connaît pas
 * `power` : il reçoit la veille à l'initialisation (docs/coreink.md,
 * section 6, décision d'implémentation du 24 novembre 2026).
 */
#ifndef EINK_WAIT_H
#define EINK_WAIT_H

#include <stdbool.h>
#include <stdint.h>

/* Délai de garde : au-delà, l'écran est jugé bloqué. */
#define EINK_BUSY_TIMEOUT_MS 4000
/* En dessous de ce délai restant, on ne s'endort pas (coût du réveil). */
#define EINK_MIN_SLEEP_MS 3

/*
 * Dort une fois, en veille légère, au plus timeout_ms : réveil quand la
 * broche prend le niveau, au délai, ou par une commande. Réalisée par
 * `power_light_sleep` sur la carte.
 */
typedef void (*eink_sleep_fn)(int pin, int level, uint32_t timeout_ms);

/*
 * Vrai tant qu'il faut rester éveillé pour la saisie : une commande enfoncée,
 * ou l'anti-rebond qui n'a pas encore tranché (DEM-03).
 */
typedef bool (*eink_awake_fn)(void);

/* Réglages reçus à l'initialisation du pilote. */
typedef struct {
    /* Veille ; NULL : attente simple par scrutation (hôte, essais). */
    eink_sleep_fn sleep;
    /* Rester éveillé pour la saisie ; NULL : jamais. */
    eink_awake_fn stay_awake;
} eink_config_t;

/* Ce que le pilote fournit : lecture de broche, horloge, pause courte. */
typedef struct {
    int (*read)(int pin);
    int64_t (*now_ms)(void);
    /* Cède la main quelques millisecondes (tâche de saisie). */
    void (*yield)(void);
} eink_wait_hw_t;

/*
 * Attend que BUSY (actif à l'état bas) se relâche. Si l'écran est déjà prêt,
 * ne dort pas. Ne s'endort pas tant que stay_awake est vrai : l'anti-rebond
 * de la saisie mesure le temps entre deux lectures des boutons, et une
 * veille au milieu d'un rebond lui ferait prendre un rebond pour un nouvel
 * appui (essai C2 du 19 décembre 2026). Rend faux au délai de garde
 * EINK_BUSY_TIMEOUT_MS.
 */
bool eink_wait_busy_released(const eink_config_t *config,
                             const eink_wait_hw_t *hw, int pin);

#endif /* EINK_WAIT_H */
