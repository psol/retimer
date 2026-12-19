/*
 * Séquences de commandes du contrôleur de l'écran (Fitipower JD79653A du
 * GDEW0154M09), sans matériel : le bus (SPI, broches RST et BUSY) est injecté
 * (`eink_bus_t`), ce qui permet de tester sur l'hôte avec un contrôleur
 * simulé (test/host/test_eink_controller.c). Même découpage que `rtc_alarm` :
 * `coreink/eink_display.c` ne fait que parler au bus.
 *
 * Au calme, entre deux mises à jour, le contrôleur dort pompes de charge
 * éteintes (GEN-05 ; docs/coreink.md, section 6, piste 2) : une mise à jour
 * le rallume et le laisse allumé, l'appelant l'éteint (eink_ctrl_rest) quand
 * l'utilisateur ne manipule plus, car le rallumage retarde la mise à jour
 * (essai C2). Le sommeil profond n'est utilisé qu'avant la veille profonde
 * de l'ESP32 ou l'extinction (eink_ctrl_sleep).
 */
#ifndef EINK_CONTROLLER_H
#define EINK_CONTROLLER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EINK_WIDTH 200
#define EINK_HEIGHT 200
#define EINK_SIZE (EINK_WIDTH / 8 * EINK_HEIGHT)

/* Commandes du JD79653A (famille UC8151) utilisées hors de la séquence
 * d'initialisation. */
#define EINK_CMD_POWER_OFF 0x02
#define EINK_CMD_POWER_ON 0x04
#define EINK_CMD_DEEP_SLEEP 0x07
#define EINK_CMD_OLD_IMAGE 0x10
#define EINK_CMD_REFRESH 0x12
#define EINK_CMD_NEW_IMAGE 0x13
#define EINK_CMD_VCOM_INTERVAL 0x50
#define EINK_CMD_WINDOW 0x90
#define EINK_CMD_PARTIAL_IN 0x91
#define EINK_CMD_PARTIAL_OUT 0x92

/* Code de contrôle du sommeil profond. */
#define EINK_DEEP_SLEEP_CHECK 0xA5
/*
 * Réglage VCOM et données (CDI) : polarité des données pour les mises à jour
 * (d'après M5GFX, vérifié en B3), et valeur « sans ancienne image » envoyée
 * avant d'éteindre les pompes de charge (M5GFX, setPowerSave et setSleep).
 */
#define EINK_CDI_ACTIVE 0xD7
#define EINK_CDI_REST 0xF7

/* Délai fixe de la séquence d'initialisation, après le chargement des
 * formes d'onde (ms). */
#define EINK_INIT_DELAY_MS 160

typedef struct {
    void *ctx;
    /* Envoie un octet de commande (DC à 0). */
    void (*command)(void *ctx, uint8_t cmd);
    /* Envoie des octets de données (DC à 1). */
    void (*data)(void *ctx, const uint8_t *bytes, size_t n);
    /* Met la broche RST au niveau donné. */
    void (*reset_pin)(void *ctx, int level);
    void (*delay_ms)(void *ctx, uint32_t ms);
    /* Attend que BUSY se relâche (eink_wait.h) ; faux au délai de garde. */
    bool (*wait_ready)(void *ctx);
} eink_bus_t;

typedef enum {
    /* Sommeil profond, ou état inconnu (démarrage de l'ESP32) : il faut une
     * réinitialisation matérielle et toute la séquence d'initialisation. */
    EINK_CTRL_ASLEEP,
    /* Pompes de charge éteintes (POF) : registres et formes d'onde
     * conservés, rallumage par POWER_ON. */
    EINK_CTRL_RESTING,
    /* Pompes de charge en marche : prêt pour une mise à jour. */
    EINK_CTRL_ON,
} eink_ctrl_state_t;

typedef struct {
    const eink_bus_t *bus;
    eink_ctrl_state_t state;
} eink_ctrl_t;

/*
 * Prend le bus ; n'envoie rien. Le contrôleur est supposé endormi (ou d'état
 * inconnu) : la première mise à jour le réinitialise.
 */
void eink_ctrl_init(eink_ctrl_t *c, const eink_bus_t *bus);

/*
 * Rend le contrôleur prêt pour une mise à jour : depuis le sommeil profond,
 * réinitialisation et séquence complète ; pompes éteintes, polarité des
 * données puis POWER_ON, attendu jusqu'au bout ; déjà allumé, rien. Appelée
 * par eink_ctrl_show ; le pilote l'appelle d'abord pour en journaliser la
 * durée.
 */
void eink_ctrl_power_on(eink_ctrl_t *c);

/*
 * Affiche image en mise à jour de tout l'écran, previous étant l'image
 * affichée. negative non NULL : rafraîchissement complet en deux temps,
 * négatif puis image (INK-18, INK-20), sous un seul allumage. Le contrôleur
 * reste allumé à la fin.
 */
void eink_ctrl_show(eink_ctrl_t *c, const uint8_t *previous,
                    const uint8_t *image, const uint8_t *negative);

/*
 * Éteint les pompes de charge (CDI « sans ancienne image », puis POWER_OFF)
 * si elles sont allumées. N'attend pas la fin de l'extinction, que le
 * contrôleur mène seul : la commande suivante attendra BUSY.
 */
void eink_ctrl_rest(eink_ctrl_t *c);

/*
 * Sommeil profond du contrôleur, avant la veille profonde de l'ESP32 ou
 * l'extinction ; l'image reste affichée. Rien s'il dort déjà.
 */
void eink_ctrl_sleep(eink_ctrl_t *c);

#endif /* EINK_CONTROLLER_H */
