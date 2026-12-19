/*
 * Tests des séquences du contrôleur de l'écran (eink_controller.h), avec un
 * JD79653A simulé d'après sa fiche (Fitipower, rév. 0.01, sections 8.2.3,
 * 8.2.5, 8.2.8 et 9.1) :
 * - une commande n'est acceptée que BUSY relâché (POF, PON et DSLP : « only
 *   active when BUSY_N = 1 ») ; PON, POF, la mise à jour et la
 *   réinitialisation tiennent BUSY bas ;
 * - en sommeil profond, tout est ignoré jusqu'à une réinitialisation
 *   matérielle, qui efface les registres (formes d'onde comprises) ;
 * - POF éteint les pompes de charge mais garde registres et mémoire ;
 * - une mise à jour demande les pompes allumées, les formes d'onde chargées
 *   et la polarité des données de B3 (EINK_CDI_ACTIVE).
 * Toute infraction est comptée dans `errors`, vérifié à zéro par chaque test.
 */
#include <string.h>

#include "eink_controller.h"
#include "unity.h"

typedef struct {
    bool deep_sleep;  /* sommeil profond : seule RST le réveille */
    bool powered;     /* pompes de charge allumées (PON) */
    bool busy;        /* BUSY tenu bas */
    bool rst_low;
    bool lut_loaded;  /* formes d'onde rapides écrites (0x20 à 0x24) */
    uint8_t cdi;      /* dernière valeur de VCOM_INTERVAL */
    uint8_t last_command;
    size_t data_count; /* octets reçus depuis la dernière commande */
    int errors;
    int resets;
    int power_ons;   /* PON reçus, séquence d'initialisation comprise */
    int power_offs;
    int refreshes;
    int deep_sleeps;
    int commands;    /* commandes reçues (pompes éteintes ou non) */
    uint32_t delay_total_ms;
} sim_t;

static sim_t sim;

static void sim_command(void *ctx, uint8_t cmd)
{
    sim_t *s = ctx;
    s->commands++;
    if (s->deep_sleep || s->rst_low) {
        s->errors++; /* ignorée par le vrai contrôleur */
        return;
    }
    if (s->busy) {
        s->errors++; /* commande envoyée sans attendre BUSY */
    }
    s->last_command = cmd;
    s->data_count = 0;
    switch (cmd) {
    case EINK_CMD_POWER_ON:
        s->powered = true;
        s->power_ons++;
        s->busy = true;
        break;
    case EINK_CMD_POWER_OFF:
        s->powered = false;
        s->power_offs++;
        s->busy = true;
        break;
    case EINK_CMD_REFRESH:
        if (!s->powered || !s->lut_loaded || s->cdi != EINK_CDI_ACTIVE) {
            s->errors++;
        }
        s->refreshes++;
        s->busy = true;
        break;
    case 0x20: case 0x21: case 0x22: case 0x23: case 0x24:
        s->lut_loaded = true;
        break;
    default:
        break;
    }
}

static void sim_data(void *ctx, const uint8_t *bytes, size_t n)
{
    sim_t *s = ctx;
    if (s->deep_sleep || s->rst_low) {
        s->errors++;
        return;
    }
    if (s->last_command == EINK_CMD_VCOM_INTERVAL && s->data_count == 0) {
        s->cdi = bytes[0];
    }
    if (s->last_command == EINK_CMD_DEEP_SLEEP && s->data_count == 0) {
        if (bytes[0] == EINK_DEEP_SLEEP_CHECK) {
            s->deep_sleep = true;
            s->deep_sleeps++;
        } else {
            s->errors++;
        }
    }
    s->data_count += n;
}

static void sim_reset_pin(void *ctx, int level)
{
    sim_t *s = ctx;
    if (level == 0) {
        s->rst_low = true;
        return;
    }
    if (s->rst_low) {
        /* Réinitialisation : registres effacés, BUSY bas le temps du démarrage. */
        s->rst_low = false;
        s->deep_sleep = false;
        s->powered = false;
        s->lut_loaded = false;
        s->cdi = 0;
        s->busy = true;
        s->resets++;
    }
}

static void sim_delay_ms(void *ctx, uint32_t ms)
{
    sim_t *s = ctx;
    s->delay_total_ms += ms;
}

static bool sim_wait_ready(void *ctx)
{
    sim_t *s = ctx;
    s->busy = false;
    return true;
}

static const eink_bus_t bus = {
    .ctx = &sim,
    .command = sim_command,
    .data = sim_data,
    .reset_pin = sim_reset_pin,
    .delay_ms = sim_delay_ms,
    .wait_ready = sim_wait_ready,
};

static eink_ctrl_t ctrl;
static uint8_t previous[EINK_SIZE], image[EINK_SIZE], negative[EINK_SIZE];

void setUp(void)
{
    memset(&sim, 0, sizeof sim);
    /* État inconnu au démarrage de l'ESP32 : on le suppose endormi. */
    sim.deep_sleep = true;
    eink_ctrl_init(&ctrl, &bus);
}

void tearDown(void) {}

/* Remet les compteurs à zéro, en gardant l'état du contrôleur simulé. */
static void clear_counts(void)
{
    sim.resets = sim.power_ons = sim.power_offs = 0;
    sim.refreshes = sim.deep_sleeps = sim.commands = 0;
    sim.delay_total_ms = 0;
}

/* Première mise à jour : réinitialisation et séquence complète. */
void test_INK_18_first_update_initializes(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(1, sim.resets);
    TEST_ASSERT_EQUAL(1, sim.power_ons);
    TEST_ASSERT_EQUAL(1, sim.refreshes);
}

/* Complet (INK-18, INK-20) : négatif puis image, deux passes. */
void test_INK_20_full_update_has_two_passes(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    clear_counts();
    eink_ctrl_show(&ctrl, image, previous, negative);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(0, sim.resets);
    TEST_ASSERT_EQUAL(2, sim.refreshes);
}

/* Rallumer un contrôleur déjà allumé n'envoie rien. */
void test_INK_18_power_on_twice_sends_nothing(void)
{
    eink_ctrl_power_on(&ctrl);
    clear_counts();
    eink_ctrl_power_on(&ctrl);
    TEST_ASSERT_EQUAL(0, sim.commands);
}

/* Sommeil profond depuis l'état allumé : pompes éteintes d'abord. */
void test_INK_18_sleep_while_on_powers_off_first(void)
{
    eink_ctrl_power_on(&ctrl);
    clear_counts();
    eink_ctrl_sleep(&ctrl);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(1, sim.power_offs);
    TEST_ASSERT_EQUAL(1, sim.deep_sleeps);
}

/* Contrôleur jamais réveillé (Veille sans dessin) : rien à envoyer. */
void test_INK_18_sleep_when_asleep_sends_nothing(void)
{
    eink_ctrl_sleep(&ctrl);
    TEST_ASSERT_EQUAL(0, sim.commands);
    TEST_ASSERT_EQUAL(0, sim.errors);
}

/*
 * Après le sommeil profond, la mise à jour suivante refait la
 * réinitialisation et toute la séquence (formes d'onde effacées), avec son
 * délai fixe de 160 ms.
 */
void test_INK_18_update_after_deep_sleep_reinitializes(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    eink_ctrl_sleep(&ctrl);
    clear_counts();
    eink_ctrl_show(&ctrl, image, previous, NULL);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(1, sim.resets);
    TEST_ASSERT_TRUE(sim.lut_loaded);
    TEST_ASSERT_EQUAL(1, sim.refreshes);
    TEST_ASSERT_TRUE(sim.delay_total_ms >= EINK_INIT_DELAY_MS + 20);
}

/* Une séance de mises à jour : jamais de commande pendant BUSY. */
void test_INK_18_many_updates_never_violate_busy(void)
{
    for (int i = 0; i < 50; i++) {
        eink_ctrl_show(&ctrl, previous, image, (i % 10 == 9) ? negative : NULL);
        if (i == 25) {
            eink_ctrl_sleep(&ctrl);
        }
    }
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(2, sim.resets);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_INK_18_first_update_initializes);
    RUN_TEST(test_INK_20_full_update_has_two_passes);
    RUN_TEST(test_INK_18_power_on_twice_sends_nothing);
    RUN_TEST(test_INK_18_sleep_while_on_powers_off_first);
    RUN_TEST(test_INK_18_sleep_when_asleep_sends_nothing);
    RUN_TEST(test_INK_18_update_after_deep_sleep_reinitializes);
    RUN_TEST(test_INK_18_many_updates_never_violate_busy);
    return UNITY_END();
}
