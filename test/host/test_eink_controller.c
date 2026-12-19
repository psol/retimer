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
 *
 * Étape 2 du plan (consommation) : contrôleur endormi entre deux mises à
 * jour (GEN-05 ; docs/coreink.md, section 6, piste 2).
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

/* L'initialisation n'envoie rien : un réveil sans dessin laisse dormir. */
void test_GEN_05_init_sends_nothing(void)
{
    TEST_ASSERT_EQUAL(0, sim.commands);
    TEST_ASSERT_EQUAL(0, sim.resets);
    TEST_ASSERT_EQUAL(EINK_CTRL_ASLEEP, ctrl.state);
}

/*
 * Première mise à jour : réinitialisation et séquence complète ; les pompes
 * restent allumées (l'appelant décide du repos), puis eink_ctrl_rest les
 * éteint.
 */
void test_GEN_05_first_update_initializes_and_rest_powers_off(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(1, sim.resets);
    TEST_ASSERT_EQUAL(1, sim.power_ons);
    TEST_ASSERT_EQUAL(1, sim.refreshes);
    TEST_ASSERT_EQUAL(0, sim.power_offs);
    TEST_ASSERT_TRUE(sim.powered);
    TEST_ASSERT_EQUAL(EINK_CTRL_ON, ctrl.state);
    eink_ctrl_rest(&ctrl);
    TEST_ASSERT_EQUAL(1, sim.power_offs);
    TEST_ASSERT_FALSE(sim.powered);
    TEST_ASSERT_EQUAL(EINK_CTRL_RESTING, ctrl.state);
    eink_ctrl_rest(&ctrl); /* déjà au repos : rien */
    TEST_ASSERT_EQUAL(1, sim.power_offs);
    TEST_ASSERT_EQUAL(0, sim.errors);
}

/*
 * Pendant les manipulations, les pompes restent allumées : une mise à jour
 * ne rallume rien et n'ajoute aucun délai (le rallumage coûte 130 à 180 ms,
 * essai C2).
 */
void test_GEN_05_updates_while_on_do_not_power_on_again(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    clear_counts();
    eink_ctrl_show(&ctrl, image, previous, NULL);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(0, sim.power_ons);
    TEST_ASSERT_EQUAL(0, sim.power_offs);
    TEST_ASSERT_EQUAL(1, sim.refreshes);
    TEST_ASSERT_EQUAL_UINT32(10, sim.delay_total_ms);
}

/*
 * Mise à jour après le repos : POWER_ON seulement, sans réinitialisation ni délai
 * fixe ajouté (seul reste celui de 10 ms après REFRESH) ; les formes d'onde
 * et la polarité des données sont restaurées (B3).
 */
void test_GEN_05_next_update_only_powers_on(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    eink_ctrl_rest(&ctrl);
    clear_counts();
    eink_ctrl_show(&ctrl, image, previous, NULL);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(0, sim.resets);
    TEST_ASSERT_EQUAL(1, sim.power_ons);
    TEST_ASSERT_EQUAL(1, sim.refreshes);
    TEST_ASSERT_EQUAL(0, sim.power_offs);
    TEST_ASSERT_EQUAL_UINT32(10, sim.delay_total_ms);
}

/*
 * Au repos, la polarité « sans ancienne image » est envoyée avant POWER_OFF
 * (M5GFX, setPowerSave) ; elle est remplacée au rallumage, sinon la mise à
 * jour suivante serait faite avec la mauvaise polarité (le contrôleur simulé
 * compte une erreur).
 */
void test_GEN_05_rest_sets_rest_polarity_and_wake_restores_it(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    eink_ctrl_rest(&ctrl);
    TEST_ASSERT_EQUAL_HEX8(EINK_CDI_REST, sim.cdi);
    eink_ctrl_power_on(&ctrl);
    TEST_ASSERT_EQUAL_HEX8(EINK_CDI_ACTIVE, sim.cdi);
    TEST_ASSERT_TRUE(sim.powered);
    TEST_ASSERT_EQUAL(0, sim.errors);
}

/*
 * Complet (INK-18, INK-20) : négatif puis image sous un seul allumage, pas
 * une extinction entre les deux passes.
 */
void test_GEN_05_INK_20_full_update_keeps_power_for_both_passes(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    eink_ctrl_rest(&ctrl);
    clear_counts();
    eink_ctrl_show(&ctrl, image, previous, negative);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(1, sim.power_ons);
    TEST_ASSERT_EQUAL(2, sim.refreshes);
    TEST_ASSERT_EQUAL(0, sim.power_offs);
}

/*
 * Le rallumage est attendu jusqu'au bout dans eink_ctrl_power_on (le pilote
 * en journalise la durée) ; l'extinction n'est pas attendue : le contrôleur
 * la mène seul, et la commande suivante attend BUSY.
 */
void test_GEN_05_power_on_is_awaited_power_off_is_not(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    eink_ctrl_rest(&ctrl);
    TEST_ASSERT_TRUE(sim.busy); /* POWER_OFF en cours */
    eink_ctrl_power_on(&ctrl);
    TEST_ASSERT_FALSE(sim.busy);
    TEST_ASSERT_EQUAL(EINK_CTRL_ON, ctrl.state);
    TEST_ASSERT_EQUAL(0, sim.errors);
}

/* Rallumer un contrôleur déjà allumé n'envoie rien. */
void test_INK_18_power_on_twice_sends_nothing(void)
{
    eink_ctrl_power_on(&ctrl);
    clear_counts();
    eink_ctrl_power_on(&ctrl);
    TEST_ASSERT_EQUAL(0, sim.commands);
}

/*
 * Sommeil profond depuis le repos (avant la veille profonde de l'ESP32 ou
 * l'extinction) : pas de rallumage, DEEP_SLEEP après la fin de POWER_OFF.
 */
void test_GEN_05_sleep_from_rest(void)
{
    eink_ctrl_show(&ctrl, previous, image, NULL);
    eink_ctrl_rest(&ctrl);
    clear_counts();
    eink_ctrl_sleep(&ctrl);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_EQUAL(0, sim.power_ons);
    TEST_ASSERT_EQUAL(0, sim.power_offs);
    TEST_ASSERT_EQUAL(1, sim.deep_sleeps);
    TEST_ASSERT_TRUE(sim.deep_sleep);
    TEST_ASSERT_EQUAL(EINK_CTRL_ASLEEP, ctrl.state);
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
 * délai fixe de 160 ms : c'est le coût qui écarte ce niveau entre deux mises
 * à jour.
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
        if (i % 3 == 2) {
            eink_ctrl_rest(&ctrl);
        }
        if (i == 25) {
            eink_ctrl_sleep(&ctrl);
        }
    }
    eink_ctrl_rest(&ctrl);
    TEST_ASSERT_EQUAL(0, sim.errors);
    TEST_ASSERT_FALSE(sim.powered);
    TEST_ASSERT_EQUAL(2, sim.resets);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_GEN_05_init_sends_nothing);
    RUN_TEST(test_GEN_05_first_update_initializes_and_rest_powers_off);
    RUN_TEST(test_GEN_05_updates_while_on_do_not_power_on_again);
    RUN_TEST(test_GEN_05_next_update_only_powers_on);
    RUN_TEST(test_GEN_05_rest_sets_rest_polarity_and_wake_restores_it);
    RUN_TEST(test_GEN_05_INK_20_full_update_keeps_power_for_both_passes);
    RUN_TEST(test_GEN_05_power_on_is_awaited_power_off_is_not);
    RUN_TEST(test_INK_18_power_on_twice_sends_nothing);
    RUN_TEST(test_GEN_05_sleep_from_rest);
    RUN_TEST(test_INK_18_sleep_while_on_powers_off_first);
    RUN_TEST(test_INK_18_sleep_when_asleep_sends_nothing);
    RUN_TEST(test_INK_18_update_after_deep_sleep_reinitializes);
    RUN_TEST(test_INK_18_many_updates_never_violate_busy);
    return UNITY_END();
}
