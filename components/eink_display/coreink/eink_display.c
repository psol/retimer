/*
 * Pilote de l'écran GDEW0154M09 (contrôleur Fitipower JD79653A) du CoreInk.
 * Voir eink_display.h et docs/coreink.md, section 2.
 *
 * Vérifié sur la carte les 23 et 24 novembre 2026
 * (docs/verifications-carte.md, soirées 1 et 2).
 *
 * Ce fichier ne fait que parler au bus (SPI, broches RST, DC et BUSY) : les
 * séquences de commandes sont dans eink_controller.c, testé sur l'hôte.
 */
#include "eink_display.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "eink";

/* Brochage (docs/coreink.md, section 1). */
#define PIN_CS 9
#define PIN_DC 15
#define PIN_SCK 18
#define PIN_MOSI 23
#define PIN_RST 0
#define PIN_BUSY 4

#define SPI_FREQUENCY_HZ (10 * 1000 * 1000)

static spi_device_handle_t spi;
static bool bus_ready = false;
static eink_ctrl_t ctrl;
/*
 * Image actuellement à l'écran, au format du contrôleur (1 = blanc). Alignée
 * sur 4 octets pour être envoyée par DMA sans copie, comme les images reçues.
 */
static _Alignas(4) uint8_t displayed[EINK_SIZE];
static bool displayed_known = false;

static void send(bool data, const uint8_t *bytes, size_t n)
{
    if (n == 0) {
        return;
    }
    gpio_set_level(PIN_DC, data ? 1 : 0);
    spi_transaction_t t = {
        .length = n * 8,
        .tx_buffer = bytes,
    };
    ESP_ERROR_CHECK(spi_device_polling_transmit(spi, &t));
}

static int read_pin(int pin) { return gpio_get_level((gpio_num_t)pin); }

static int64_t now_ms(void) { return esp_timer_get_time() / 1000; }

/* Pause courte : la tâche de saisie, plus prioritaire, lit les boutons. */
static void yield(void) { vTaskDelay(1); }

static const eink_wait_hw_t wait_hw = {
    .read = read_pin,
    .now_ms = now_ms,
    .yield = yield,
};

/* Veille et maintien éveillé reçus de `main` (eink_init). */
static eink_config_t wait_config;

/* BUSY est actif à l'état BAS sur ce contrôleur. */
static bool bus_wait_ready(void *ctx)
{
    (void)ctx;
    if (!eink_wait_busy_released(&wait_config, &wait_hw, PIN_BUSY)) {
        ESP_LOGW(TAG, "BUSY toujours actif après %d ms", EINK_BUSY_TIMEOUT_MS);
        return false;
    }
    return true;
}

static void bus_command(void *ctx, uint8_t cmd)
{
    (void)ctx;
    send(false, &cmd, 1);
}

static void bus_data(void *ctx, const uint8_t *d, size_t n)
{
    (void)ctx;
    /* Le SPI de l'ESP32 envoie au plus 4092 octets par transaction (DMA). */
    while (n > 0) {
        size_t chunk = n > 4000 ? 4000 : n;
        send(true, d, chunk);
        d += chunk;
        n -= chunk;
    }
}

static void bus_reset_pin(void *ctx, int level)
{
    (void)ctx;
    gpio_set_level(PIN_RST, level);
}

static void bus_delay_ms(void *ctx, uint32_t ms)
{
    (void)ctx;
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static const eink_bus_t ctrl_bus = {
    .command = bus_command,
    .data = bus_data,
    .reset_pin = bus_reset_pin,
    .delay_ms = bus_delay_ms,
    .wait_ready = bus_wait_ready,
};

static void init_bus(void)
{
    if (bus_ready) {
        return;
    }
    gpio_config_t outputs = {
        .pin_bit_mask = (1ULL << PIN_DC) | (1ULL << PIN_RST),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&outputs));
    gpio_config_t entry = {
        .pin_bit_mask = 1ULL << PIN_BUSY,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&entry));
    gpio_set_level(PIN_RST, 1);

    spi_bus_config_t bus = {
        .mosi_io_num = PIN_MOSI,
        .miso_io_num = -1,
        .sclk_io_num = PIN_SCK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4096,
    };
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_CH_AUTO));
    spi_device_interface_config_t dev = {
        .clock_speed_hz = SPI_FREQUENCY_HZ,
        .mode = 0,
        .spics_io_num = PIN_CS,
        .queue_size = 1,
    };
    ESP_ERROR_CHECK(spi_bus_add_device(SPI3_HOST, &dev, &spi));
    bus_ready = true;
}

bool eink_init(const uint8_t *known_image, const eink_config_t *config)
{
    if (config != NULL) {
        wait_config = *config;
    } else {
        wait_config = (eink_config_t){0};
    }
    init_bus();
    /*
     * Le contrôleur dort (sommeil profond avant la veille profonde de
     * l'ESP32) ou vient d'être alimenté : il est réinitialisé à la première
     * mise à jour seulement, pas à un réveil sans rien à redessiner.
     */
    eink_ctrl_init(&ctrl, &ctrl_bus);
    if (known_image != NULL) {
        memcpy(displayed, known_image, EINK_SIZE);
        displayed_known = true;
    } else {
        displayed_known = false;
    }
    ESP_LOGI(TAG, "écran GDEW0154M09 prêt");
    return true;
}

void eink_show(const uint8_t *image, const uint8_t *negative,
               eink_update_t kind)
{
    if (kind == EINK_NONE) {
        return;
    }
    if (kind == EINK_PARTIAL && !displayed_known) {
        /* Erreur d'appel : partiel sans ancienne image connue. */
        ESP_LOGW(TAG, "partiel demandé sans image connue");
    }
    if (kind == EINK_FULL && negative == NULL) {
        /* Erreur d'appel : complet sans passer par le négatif. */
        ESP_LOGW(TAG, "complet demandé sans négatif");
        negative = image;
    }
    int64_t start = esp_timer_get_time();
    /* Rallumage mesuré à part : le délai ajouté par le repos (GEN-05). */
    eink_ctrl_power_on(&ctrl);
    int64_t on = esp_timer_get_time();
    const uint8_t *previous = displayed_known ? displayed : image;
    eink_ctrl_show(&ctrl, previous, image, kind == EINK_FULL ? negative : NULL);
    memcpy(displayed, image, EINK_SIZE);
    displayed_known = true;
    ESP_LOGI(TAG, "mise à jour %s en %lld ms (dont rallumage %lld ms)",
             kind == EINK_FULL ? "complète" : "partielle",
             (long long)((esp_timer_get_time() - start) / 1000),
             (long long)((on - start) / 1000));
}

void eink_rest(void)
{
    eink_ctrl_rest(&ctrl);
}

bool eink_powered(void)
{
    return ctrl.state == EINK_CTRL_ON;
}

void eink_sleep(void)
{
    eink_ctrl_sleep(&ctrl);
}
