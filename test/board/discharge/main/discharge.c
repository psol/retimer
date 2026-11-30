/*
 * Décharge du CoreInk : vide la batterie en quelques heures et note sa
 * tension chaque minute, pour calibrer les seuils de l'indicateur de
 * batterie (CST-11 ; point d'attention de docs/EINK.md, section 12).
 *
 * Mode d'emploi (docs/verifications-carte.md, étape 8, M6) :
 *   1. batterie chargée, flasher sur USB ; au démarrage, l'application
 *      écrit sur la console le journal de la décharge précédente ;
 *   2. débrancher l'USB (sur batterie, la carte ne redémarre pas), puis
 *      appuyer sur la molette : le journal est effacé et la décharge part ;
 *   3. la carte consomme le plus possible (Wi-Fi qui balaie les canaux en
 *      continu, deux cœurs occupés à 240 MHz). Chaque minute, la charge
 *      s'arrête 3 s, la tension « au repos » est mesurée, puis la tension
 *      « en charge » ; les deux sont gardées en flash (NVS) ;
 *   4. sous ENDING_MV au repos, l'application note la fin et éteint la
 *      carte (GPIO 12 à 0), avant que la batterie ne soit trop basse ; si
 *      la carte reste alimentée, elle passe en veille profonde ;
 *   5. le soir, rebrancher l'USB et ouvrir la console : la carte démarre et
 *      écrit le journal (CSV entre « DÉBUT DU JOURNAL » et « FIN DU
 *      JOURNAL »), puis le réécrit toutes les 30 s.
 *
 * Si la carte s'arrête d'elle-même avant ENDING_MV (protection de la
 * batterie, chute de tension), le journal le dit (« fin : coupure ») et
 * garde toutes les minutes enregistrées.
 *
 * Les seuils se lisent sur la courbe : la durée totale fait 100 %, le
 * niveau 66 % tombe au tiers du temps, 33 % aux deux tiers, 10 % à 90 %
 * (la consommation est à peu près constante).
 */
#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "eink_display.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "power.h"
#include "render.h"

static const char *TAG = "decharge";

/* Appui sur la molette (actif bas, docs/coreink.md, section 1). */
#define BUTTON_PUSH_GPIO 38
#define MEASURE_PERIOD_MS (60 * 1000)
/* Pause de la charge avant la mesure au repos. */
#define REST_MS 3000
/* Reprise de la charge avant la mesure en charge. */
#define LOADED_MS 2000
/* Sous cette tension au repos, fin propre et extinction. */
#define ENDING_MV 3300
/* Douze heures de mesures, une par minute. */
#define MAX_SAMPLES 720
#define SAMPLES_PER_MEASURE 16

typedef enum {
    LOG_EMPTY = 0,
    LOG_RUNNING, /* décharge en cours, ou carte coupée avant la fin */
    LOG_ENDED,   /* ENDING_MV atteint, extinction par le programme */
} log_state_t;

typedef struct {
    uint16_t rest_mv;
    uint16_t loaded_mv;
} sample_t;

typedef struct {
    uint32_t state;
    uint32_t count;
    sample_t samples[MAX_SAMPLES];
} discharge_log_t;

static discharge_log_t log_data;
static nvs_handle_t nvs;

static render_image_t image;
static render_image_t negative;
static bool shown = false;

static volatile bool load_on = false;

/* ---- Écran -------------------------------------------------------------- */

static void show_message(const char *line1, const char *line2)
{
    render_options_t normal = {
        .polarity =
            EINK_ONE_IS_WHITE ? RENDER_ONE_IS_WHITE : RENDER_ONE_IS_BLACK,
    };
    render_options_t inverted = normal;
    inverted.negative = true;
    render_message(&image, line1, line2, &normal);
    render_message(&negative, line1, line2, &inverted);
    eink_show(image.bytes, negative.bytes, shown ? EINK_PARTIAL : EINK_FULL);
    shown = true;
}

/* ---- Journal en flash --------------------------------------------------- */

static void log_load(void)
{
    size_t size = sizeof log_data;
    memset(&log_data, 0, sizeof log_data);
    if (nvs_get_blob(nvs, "log", &log_data, &size) != ESP_OK ||
        log_data.count > MAX_SAMPLES) {
        memset(&log_data, 0, sizeof log_data);
    }
}

static void log_save(void)
{
    /* Seule la partie remplie est écrite, pour ménager la flash. */
    size_t size = offsetof(discharge_log_t, samples) +
                  log_data.count * sizeof(sample_t);
    ESP_ERROR_CHECK(nvs_set_blob(nvs, "log", &log_data, size));
    ESP_ERROR_CHECK(nvs_commit(nvs));
}

static void log_print(void)
{
    static const char *const STATES[] = {"vide", "coupure", "seuil atteint"};
    printf("\n---- DÉBUT DU JOURNAL ----\n");
    printf("# mesures : %lu, fin : %s, une mesure par minute\n",
           (unsigned long)log_data.count,
           log_data.state <= LOG_ENDED ? STATES[log_data.state] : "?");
    printf("minute;repos_mV;charge_mV\n");
    for (uint32_t i = 0; i < log_data.count; i++) {
        printf("%lu;%u;%u\n", (unsigned long)i + 1,
               log_data.samples[i].rest_mv, log_data.samples[i].loaded_mv);
    }
    printf("---- FIN DU JOURNAL ----\n\n");
    fflush(stdout);
}

/* ---- Charge ------------------------------------------------------------- */

/* Occupe un cœur ; laisse la main un instant pour le chien de garde. */
static void busy_task(void *arg)
{
    (void)arg;
    volatile uint32_t sink = 0;
    for (;;) {
        if (!load_on) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        int64_t until = esp_timer_get_time() + 50 * 1000;
        while (esp_timer_get_time() < until) {
            sink = sink * 1103515245u + 12345u;
        }
        vTaskDelay(1);
    }
}

/* Balaye les canaux Wi-Fi sans arrêt : radio en réception, ~100 mA. */
static void wifi_task(void *arg)
{
    (void)arg;
    for (;;) {
        if (!load_on) {
            vTaskDelay(pdMS_TO_TICKS(50));
            continue;
        }
        esp_wifi_scan_start(NULL, true);
        esp_wifi_clear_ap_list();
        /* Si le balayage échoue tout de suite, ne pas affamer le cœur. */
        vTaskDelay(1);
    }
}

static void wifi_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&config));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
}

static void load_start(void)
{
    ESP_ERROR_CHECK(esp_wifi_start());
    load_on = true;
}

static void load_stop(void)
{
    load_on = false;
    esp_wifi_scan_stop();
    esp_wifi_stop();
}

/* ---- Mesure ------------------------------------------------------------- */

static uint16_t battery_mv(void)
{
    uint32_t sum = 0;
    for (int i = 0; i < SAMPLES_PER_MEASURE; i++) {
        sum += power_battery_mv();
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    return (uint16_t)(sum / SAMPLES_PER_MEASURE);
}

static void wait_for_press(void)
{
    int64_t next_print = esp_timer_get_time() + 30 * 1000 * 1000;
    while (gpio_get_level(BUTTON_PUSH_GPIO) == 1) {
        vTaskDelay(pdMS_TO_TICKS(20));
        /* La console peut s'ouvrir après le démarrage : on réécrit. */
        if (esp_timer_get_time() >= next_print) {
            log_print();
            next_print += 30 * 1000 * 1000;
        }
    }
    while (gpio_get_level(BUTTON_PUSH_GPIO) == 0) {
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

static void discharge(void)
{
    char line1[24];
    char line2[24];
    memset(&log_data, 0, sizeof log_data);
    log_data.state = LOG_RUNNING;
    log_save();
    ESP_LOGI(TAG, "décharge : départ, %u mV au repos", battery_mv());
    show_message("DÉCHARGE", "EN COURS");

    xTaskCreatePinnedToCore(busy_task, "occupe0", 2048, NULL, 1, NULL, 0);
    xTaskCreatePinnedToCore(busy_task, "occupe1", 2048, NULL, 1, NULL, 1);
    xTaskCreatePinnedToCore(wifi_task, "wifi", 4096, NULL, 2, NULL, 0);
    load_start();

    int64_t next = esp_timer_get_time() / 1000 + MEASURE_PERIOD_MS;
    for (;;) {
        int64_t now = esp_timer_get_time() / 1000;
        if (now < next) {
            vTaskDelay(pdMS_TO_TICKS(next - now));
        }
        next += MEASURE_PERIOD_MS;

        load_stop();
        vTaskDelay(pdMS_TO_TICKS(REST_MS));
        uint16_t rest = battery_mv();
        load_start();
        vTaskDelay(pdMS_TO_TICKS(LOADED_MS));
        uint16_t loaded = battery_mv();

        if (log_data.count < MAX_SAMPLES) {
            log_data.samples[log_data.count].rest_mv = rest;
            log_data.samples[log_data.count].loaded_mv = loaded;
            log_data.count++;
        }
        bool ending = rest < ENDING_MV || log_data.count >= MAX_SAMPLES;
        if (ending) {
            log_data.state = LOG_ENDED;
        }
        log_save();
        ESP_LOGI(TAG, "minute %lu : %u mV au repos, %u mV en charge",
                 (unsigned long)log_data.count, rest, loaded);

        snprintf(line1, sizeof line1, "%u MV", rest);
        snprintf(line2, sizeof line2, "%lu:%02lu %s",
                 (unsigned long)(log_data.count / 60),
                 (unsigned long)(log_data.count % 60),
                 ending ? "FIN" : "EN COURS");
        show_message(line1, line2);

        if (ending) {
            load_stop();
            eink_sleep();
            ESP_LOGI(TAG, "fin de la décharge : extinction");
            fflush(stdout);
            vTaskDelay(pdMS_TO_TICKS(200));
            power_off();
            vTaskDelay(pdMS_TO_TICKS(500));
            /*
             * Toujours là : sur USB, ou extinction ratée sur batterie (essai
             * du 30/11/2026, docs/mesures.md). La veille profonde, sans
             * réveil, arrête la consommation ; brancher l'USB et ouvrir la
             * console redémarre la carte, qui réécrit le journal.
             */
            show_message("DÉCHARGE", "FINIE : VEILLE");
            eink_sleep();
            ESP_LOGI(TAG, "toujours alimentée : veille profonde");
            fflush(stdout);
            esp_deep_sleep_start();
        }
    }
}

void app_main(void)
{
    power_init();

    gpio_config_t button = {
        .pin_bit_mask = 1ULL << BUTTON_PUSH_GPIO,
        .mode = GPIO_MODE_INPUT,
    };
    gpio_config(&button);

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(nvs_open("decharge", NVS_READWRITE, &nvs));
    log_load();

    eink_init(NULL);
    wifi_init();

    char line2[24];
    snprintf(line2, sizeof line2, "%lu MESURES", (unsigned long)log_data.count);
    show_message("JOURNAL", line2);
    log_print();

    for (;;) {
        ESP_LOGI(TAG, "batterie : %u mV. Débrancher l'USB, puis appuyer sur "
                      "la molette pour lancer la décharge (efface le journal).",
                 battery_mv());
        wait_for_press();
        discharge(); /* ne revient pas */
    }
}
