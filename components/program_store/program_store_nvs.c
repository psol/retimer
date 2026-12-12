/*
 * Dernier programme en flash (program_store_nvs.h). Deux valeurs en
 * millisecondes dans l'espace de noms « retimer ». L'écriture n'a lieu qu'au
 * premier départ d'un décompte dont le programme a changé (docs/coreink.md,
 * section 4) : l'usure est négligeable.
 */
#include "program_store_nvs.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "program_store";
static const char *NAMESPACE = "retimer";
static const char *KEY_TOTAL = "prog_total";
static const char *KEY_INTERVAL = "prog_interval";

static bool nvs_ready;

static bool load(void *ctx, int64_t *total_ms, int64_t *interval_ms)
{
    (void)ctx;
    nvs_handle_t h;
    if (!nvs_ready || nvs_open(NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        return false; /* jamais écrit : aucun programme */
    }
    bool ok = nvs_get_i64(h, KEY_TOTAL, total_ms) == ESP_OK &&
              nvs_get_i64(h, KEY_INTERVAL, interval_ms) == ESP_OK;
    nvs_close(h);
    return ok;
}

static void save(void *ctx, int64_t total_ms, int64_t interval_ms)
{
    (void)ctx;
    nvs_handle_t h;
    if (!nvs_ready || nvs_open(NAMESPACE, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGW(TAG, "NVS indisponible : programme non mémorisé");
        return;
    }
    esp_err_t err = nvs_set_i64(h, KEY_TOTAL, total_ms);
    if (err == ESP_OK) {
        err = nvs_set_i64(h, KEY_INTERVAL, interval_ms);
    }
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    ESP_LOGI(TAG, "dernier programme mémorisé : %lld ms, rappel %lld ms (%s)",
             (long long)total_ms, (long long)interval_ms,
             err == ESP_OK ? "ok" : "ÉCHEC");
}

const program_store_t *program_store_nvs_init(void)
{
    static const program_store_t store = {NULL, load, save};
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        /* Partition vide ou d'une autre version : on repart de zéro. */
        nvs_flash_erase();
        err = nvs_flash_init();
    }
    nvs_ready = err == ESP_OK;
    if (!nvs_ready) {
        ESP_LOGW(TAG, "nvs_flash_init a échoué (%d)", (int)err);
    }
    return &store;
}
