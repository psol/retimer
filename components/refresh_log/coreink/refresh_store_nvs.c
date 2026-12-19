/*
 * Journal des rafraîchissements en flash (refresh_store_nvs.h). Un blob pour
 * le journal et un octet pour le motif, dans l'espace de noms « refresh ».
 */
#include "refresh_store_nvs.h"

#include <stdio.h>

#include "esp_log.h"
#include "nvs.h"

static const char *TAG = "refresh_store";
static const char *NAMESPACE = "refresh";
static const char *KEY_LOG = "log";
static const char *KEY_MOTIVE = "motive";

static bool load_log(void *ctx, refresh_log_t *log)
{
    (void)ctx;
    nvs_handle_t h;
    if (nvs_open(NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        return false; /* jamais écrit */
    }
    size_t size = sizeof *log;
    bool ok = nvs_get_blob(h, KEY_LOG, log, &size) == ESP_OK &&
              size == sizeof *log;
    nvs_close(h);
    return ok;
}

static void save_log(void *ctx, const refresh_log_t *log)
{
    (void)ctx;
    nvs_handle_t h;
    if (nvs_open(NAMESPACE, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGW(TAG, "NVS indisponible : journal non écrit");
        return;
    }
    esp_err_t err = nvs_set_blob(h, KEY_LOG, log, sizeof *log);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    nvs_close(h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "écriture du journal échouée (%d)", (int)err);
    }
}

static bool get_motive(void *ctx)
{
    (void)ctx;
    nvs_handle_t h;
    uint8_t value = 0;
    if (nvs_open(NAMESPACE, NVS_READONLY, &h) != ESP_OK) {
        return false;
    }
    if (nvs_get_u8(h, KEY_MOTIVE, &value) != ESP_OK) {
        value = 0;
    }
    nvs_close(h);
    return value != 0;
}

static void set_motive(void *ctx, bool value)
{
    (void)ctx;
    if (get_motive(NULL) == value) {
        return; /* pas d'écriture inutile */
    }
    nvs_handle_t h;
    if (nvs_open(NAMESPACE, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    if (nvs_set_u8(h, KEY_MOTIVE, value ? 1 : 0) == ESP_OK) {
        nvs_commit(h);
    }
    nvs_close(h);
}

const refresh_store_t *refresh_store_nvs_get(void)
{
    static const refresh_store_t store = {NULL, load_log, save_log, get_motive,
                                          set_motive};
    return &store;
}

/*
 * Passe par le journal d'ESP-IDF et non par printf : le niveau de journal
 * (sdkconfig.quiet) coupe alors aussi cette sortie.
 */
void refresh_store_nvs_print(void)
{
    static refresh_log_t log;
    if (!load_log(NULL, &log)) {
        ESP_LOGI(TAG, "---- JOURNAL DES RAFRAICHISSEMENTS : vide ----");
        return;
    }
    ESP_LOGI(TAG, "---- DEBUT DU JOURNAL DES RAFRAICHISSEMENTS ----");
    for (size_t i = 0; i < refresh_log_count(&log); i++) {
        char line[128];
        refresh_log_format(refresh_log_at(&log, i), line, sizeof line);
        ESP_LOGI(TAG, "%s", line);
    }
    ESP_LOGI(TAG, "---- FIN DU JOURNAL DES RAFRAICHISSEMENTS ----");
}
