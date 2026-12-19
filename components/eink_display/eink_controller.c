/*
 * Séquences de commandes du contrôleur de l'écran (eink_controller.h), sans
 * matériel.
 *
 * La séquence d'initialisation, les formes d'onde de mise à jour rapide et
 * l'ordre des commandes viennent de Panel_GDEW0154M09 dans M5GFX
 * (https://github.com/m5stack/M5GFX, licence MIT, LICENSES/M5GFX.txt), qui
 * reprend LovyanGFX (https://github.com/lovyan03/LovyanGFX, licence FreeBSD,
 * LICENSES/LovyanGFX.txt), y compris l'extinction des pompes de charge entre
 * deux mises à jour (setPowerSave). Le reste du fichier est propre à Retimer.
 */
#include "eink_controller.h"

/*
 * Liste d'initialisation : commande, nombre d'octets de données, données.
 * Un nombre de 0x80 | n ajoute une attente (octet suivant les données, en
 * ms). 0xFF termine la liste.
 */
#define WAIT_BUSY 0x80
static const uint8_t INIT_SEQUENCE[] = {
    0x00, 2, 0xdf, 0x0e, /* réglage du panneau */
    0x4D, 1, 0x55,       /* réglages internes Fitipower */
    0xaa, 1, 0x0f,
    0xe9, 1, 0x02,
    0xb6, 1, 0x11,
    0xf3, 1, 0x0a,
    0x61, 3, 0xc8, 0x00, 0xc8, /* résolution 200 × 200 */
    0x60, 1, 0x00,             /* TCON */
    0xe3, 1, 0x00,
    0x04, 0,                   /* allumage */
    /* Formes d'onde lues dans les registres. */
    0x00, WAIT_BUSY | 2, 0xff, 0x0e, EINK_INIT_DELAY_MS,
    /* Formes d'onde de mise à jour rapide (0x20 VCOM, 0x21 à 0x24). */
    0x20, 56, 0x01, 0x04, 0x04, 0x03, 0x01, 0x01, 0x01,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x21, 42, 0x01, 0x04, 0x04, 0x03, 0x01, 0x01, 0x01,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x22, 56, 0x01, 0x84, 0x84, 0x83, 0x01, 0x01, 0x01,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x23, 56, 0x01, 0x44, 0x44, 0x43, 0x01, 0x01, 0x01,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x24, 56, 0x01, 0x04, 0x04, 0x03, 0x01, 0x01, 0x01,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0xFF,
};

static void command(const eink_ctrl_t *c, uint8_t cmd)
{
    c->bus->command(c->bus->ctx, cmd);
}

static void data_bytes(const eink_ctrl_t *c, const uint8_t *d, size_t n)
{
    if (n > 0) {
        c->bus->data(c->bus->ctx, d, n);
    }
}

static void data(const eink_ctrl_t *c, uint8_t d) { data_bytes(c, &d, 1); }

static void wait_ready(const eink_ctrl_t *c) { (void)c->bus->wait_ready(c->bus->ctx); }

static void delay_ms(const eink_ctrl_t *c, uint32_t ms)
{
    c->bus->delay_ms(c->bus->ctx, ms);
}

static void reset(const eink_ctrl_t *c)
{
    c->bus->reset_pin(c->bus->ctx, 0);
    delay_ms(c, 10);
    c->bus->reset_pin(c->bus->ctx, 1);
    delay_ms(c, 10);
    wait_ready(c);
}

static void run_sequence(const eink_ctrl_t *c, const uint8_t *sequence)
{
    while (*sequence != 0xFF) {
        uint8_t cmd = *sequence++;
        uint8_t n = *sequence++;
        bool with_wait = (n & WAIT_BUSY) != 0;
        n &= (uint8_t)~WAIT_BUSY;
        wait_ready(c);
        command(c, cmd);
        data_bytes(c, sequence, n);
        sequence += n;
        if (with_wait) {
            delay_ms(c, *sequence++);
        }
    }
}

void eink_ctrl_init(eink_ctrl_t *c, const eink_bus_t *bus)
{
    c->bus = bus;
    c->state = EINK_CTRL_ASLEEP;
}

void eink_ctrl_power_on(eink_ctrl_t *c)
{
    switch (c->state) {
    case EINK_CTRL_ON:
        return;
    case EINK_CTRL_ASLEEP:
        /* La séquence allume aussi les pompes de charge (0x04). */
        reset(c);
        run_sequence(c, INIT_SEQUENCE);
        break;
    case EINK_CTRL_RESTING:
        break;
    }
    /* Polarité des données (B3), remplacée par EINK_CDI_REST à l'extinction. */
    wait_ready(c);
    command(c, EINK_CMD_VCOM_INTERVAL);
    data(c, EINK_CDI_ACTIVE);
    if (c->state == EINK_CTRL_RESTING) {
        command(c, EINK_CMD_POWER_ON);
    }
    /* Attendu ici pour que le pilote mesure le délai du rallumage. */
    wait_ready(c);
    c->state = EINK_CTRL_ON;
}

/* Envoie une image, déjà au format du contrôleur, telle quelle. */
static void send_image(const eink_ctrl_t *c, uint8_t cmd, const uint8_t *image)
{
    wait_ready(c);
    command(c, cmd);
    data_bytes(c, image, EINK_SIZE);
}

/* Mise à jour de tout l'écran par la fenêtre partielle. */
static void update(const eink_ctrl_t *c, const uint8_t *previous,
                   const uint8_t *updated)
{
    wait_ready(c);
    command(c, EINK_CMD_PARTIAL_IN);
    command(c, EINK_CMD_WINDOW);
    const uint8_t window[] = {
        0x00, (EINK_WIDTH - 1) | 0x07, /* x de 0 à 199 */
        0x00, 0x00,                    /* y début */
        0x00, EINK_HEIGHT - 1,         /* y fin */
        0x01,                          /* balayage dans la fenêtre */
    };
    data_bytes(c, window, sizeof window);
    send_image(c, EINK_CMD_OLD_IMAGE, previous);
    send_image(c, EINK_CMD_NEW_IMAGE, updated);
    command(c, EINK_CMD_REFRESH);
    delay_ms(c, 10);
    wait_ready(c);
    command(c, EINK_CMD_PARTIAL_OUT);
}

void eink_ctrl_show(eink_ctrl_t *c, const uint8_t *previous,
                    const uint8_t *image, const uint8_t *negative)
{
    eink_ctrl_power_on(c);
    if (negative != NULL) {
        /*
         * Contre les traces : on passe par le négatif de la nouvelle image,
         * puis on affiche l'image (comme le mode « qualité » de M5GFX).
         */
        update(c, previous, negative);
        update(c, negative, image);
    } else {
        update(c, previous, image);
    }
}

void eink_ctrl_rest(eink_ctrl_t *c)
{
    if (c->state != EINK_CTRL_ON) {
        return;
    }
    wait_ready(c);
    command(c, EINK_CMD_VCOM_INTERVAL);
    data(c, EINK_CDI_REST);
    command(c, EINK_CMD_POWER_OFF);
    c->state = EINK_CTRL_RESTING;
}

void eink_ctrl_sleep(eink_ctrl_t *c)
{
    if (c->state == EINK_CTRL_ASLEEP) {
        return;
    }
    eink_ctrl_rest(c);
    wait_ready(c);
    command(c, EINK_CMD_DEEP_SLEEP);
    data(c, EINK_DEEP_SLEEP_CHECK);
    c->state = EINK_CTRL_ASLEEP;
}
