/*
 * Alimentation et veille de l'ESP32 du CoreInk. Voir power.h et
 * docs/coreink.md, sections 3 et 4.
 *
 * Vérifié sur la carte les 23 et 24 novembre 2026 (soirées 1 et 2), puis à
 * chaque étape qui le touche (docs/verifications-carte.md).
 */
#include "power.h"

#include <stdio.h>
#include <sys/time.h>

#include "driver/gpio.h"
#include "driver/rtc_io.h"
#include "driver/uart.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "input.h"

static const char *TAG = "power";

#define PIN_HOLD 12 /* HOLD : alimentation maintenue tant qu'à 1 */
#define PIN_UP 37
#define PIN_PUSH 38
#define PIN_DOWN 39
#define PIN_REMINDER 27 /* bouton sous la molette, aussi bouton marche */
#define PIN_PROGRAM 5   /* bouton au-dessus de l'écran : réveille la veille légère seulement */
#define BATTERY_CHANNEL ADC_CHANNEL_7 /* GPIO 35 */

void power_init(void)
{
    /*
     * Après une veille profonde, la broche est figée à 1, mais ses registres
     * sont revenus à l'état de démarrage (entrée). La libérer d'abord la
     * laissait tomber à 0 et coupait l'alimentation sur batterie : au réveil
     * par le bouton sous la molette, la carte redémarrait à froid (soirée 2,
     * B13). On prépare donc la sortie à 1 tant qu'elle est figée, puis on la
     * libère.
     */
    gpio_config_t hold = {
        .pin_bit_mask = 1ULL << PIN_HOLD,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_set_level(PIN_HOLD, 1);
    gpio_config(&hold);
    gpio_set_level(PIN_HOLD, 1);
    gpio_hold_dis(PIN_HOLD);
    /*
     * On la fige de nouveau à 1, dès maintenant, pour que la prochaine veille
     * profonde ne coupe pas l'alimentation, d'où qu'elle soit déclenchée.
     * Figée, la broche continue de sortir 1 pendant le fonctionnement.
     */
    gpio_hold_en(PIN_HOLD);
    gpio_deep_sleep_hold_en();
}

bool power_woke_from_deep_sleep(void)
{
    return esp_reset_reason() == ESP_RST_DEEPSLEEP;
}

uint32_t power_wake_button(void)
{
    switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_EXT0:
        return INPUT_MASK(BUTTON_UP);
    case ESP_SLEEP_WAKEUP_EXT1:
        /*
         * Seul le bouton sous la molette est surveillé par ext1. Soirée 2
         * (E5) : réveil par ext1 sans appui reconnu ; le registre d'état
         * peut rester à zéro en mode « toutes à 0 ». On ne s'y fie donc pas.
         */
        ESP_LOGI(TAG, "réveil ext1, état 0x%llx",
                 (unsigned long long)esp_sleep_get_ext1_wakeup_status());
        return INPUT_MASK(BUTTON_REMINDER);
    default:
        return 0;
    }
}

bool power_woke_by_timer(void)
{
    return esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_TIMER;
}

bool power_button_held(void)
{
    gpio_config_t c = {
        .pin_bit_mask = 1ULL << PIN_REMINDER,
        .mode = GPIO_MODE_INPUT,
    };
    gpio_config(&c);
    return gpio_get_level(PIN_REMINDER) == 0;
}

int64_t power_now_ms(void)
{
    /*
     * L'heure système de l'ESP32 continue pendant les veilles, comptée par
     * l'horloge lente (8 MHz interne divisé par 256, sdkconfig.defaults :
     * dérive à mesurer, docs/coreink.md, section 4).
     */
    struct timeval tv;
    gettimeofday(&tv, NULL);
    return (int64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

/* Les commandes de la carte, qui réveillent la veille légère, au niveau bas. */
static const gpio_num_t BUTTON_PINS[] = {PIN_UP, PIN_PUSH, PIN_DOWN,
                                         PIN_REMINDER, PIN_PROGRAM};
#define BUTTON_COUNT_PINS (sizeof BUTTON_PINS / sizeof BUTTON_PINS[0])

/* Moins que cela, l'entrée en veille coûte plus qu'elle ne rapporte. */
#define MIN_SLEEP_MS 3

bool power_wait_until(int pin, int level, uint32_t timeout_ms)
{
    int64_t deadline = power_now_ms() + timeout_ms;
    for (;;) {
        if (gpio_get_level((gpio_num_t)pin) == level) {
            return true;
        }
        int64_t left = deadline - power_now_ms();
        if (left <= 0) {
            return false;
        }
        bool pressed = false;
        for (size_t i = 0; i < BUTTON_COUNT_PINS; i++) {
            pressed |= gpio_get_level(BUTTON_PINS[i]) == 0;
        }
        if (pressed || left < MIN_SLEEP_MS) {
            /* Laisse la tâche de saisie lire les broches (DEM-03). */
            vTaskDelay(1);
            continue;
        }
        esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
        esp_sleep_enable_timer_wakeup((uint64_t)left * 1000);
        gpio_wakeup_enable((gpio_num_t)pin, level ? GPIO_INTR_HIGH_LEVEL
                                                  : GPIO_INTR_LOW_LEVEL);
        for (size_t i = 0; i < BUTTON_COUNT_PINS; i++) {
            gpio_wakeup_enable(BUTTON_PINS[i], GPIO_INTR_LOW_LEVEL);
        }
        esp_sleep_enable_gpio_wakeup();
        /* Erreur (broche déjà au niveau d'éveil) : on reboucle, sans dormir. */
        esp_light_sleep_start();
        gpio_wakeup_disable((gpio_num_t)pin);
        for (size_t i = 0; i < BUTTON_COUNT_PINS; i++) {
            gpio_wakeup_disable(BUTTON_PINS[i]);
        }
    }
}

void power_sleep(int64_t wakeup_ms, power_mode_t mode)
{
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    if (wakeup_ms != INT64_MAX) {
        int64_t delay = wakeup_ms - power_now_ms();
        if (delay < 1) {
            delay = 1;
        }
        esp_sleep_enable_timer_wakeup((uint64_t)delay * 1000);
    }

    if (mode == POWER_LIGHT_SLEEP) {
        /* Toutes les commandes réveillent, au niveau bas. */
        for (size_t i = 0; i < BUTTON_COUNT_PINS; i++) {
            gpio_wakeup_enable(BUTTON_PINS[i], GPIO_INTR_LOW_LEVEL);
        }
        esp_sleep_enable_gpio_wakeup();
        esp_light_sleep_start();
        for (size_t i = 0; i < BUTTON_COUNT_PINS; i++) {
            gpio_wakeup_disable(BUTTON_PINS[i]);
        }
        return;
    }

    /*
     * Veille profonde : deux commandes seulement (docs/coreink.md,
     * section 4) : molette haut par ext0, bouton du rappel par ext1
     * (ETA-10). La molette bas ne réveille pas : en Veille, la globale est
     * à zéro et ne peut pas descendre.
     */
    esp_sleep_enable_ext0_wakeup(PIN_UP, 0);
    esp_sleep_enable_ext1_wakeup(1ULL << PIN_REMINDER,
                                 ESP_EXT1_WAKEUP_ALL_LOW);
    ESP_LOGI(TAG, "veille profonde");
    /* Laisser partir les dernières lignes du journal (soirée 2). */
    fflush(stdout);
    uart_wait_tx_idle_polling(CONFIG_ESP_CONSOLE_UART_NUM);
    esp_deep_sleep_start();
}

uint32_t power_battery_mv(void)
{
    static adc_oneshot_unit_handle_t adc = NULL;
    static adc_cali_handle_t cali = NULL;
    if (adc == NULL) {
        adc_oneshot_unit_init_cfg_t unit = {.unit_id = ADC_UNIT_1};
        if (adc_oneshot_new_unit(&unit, &adc) != ESP_OK) {
            return 0;
        }
        adc_oneshot_chan_cfg_t chan = {
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        adc_oneshot_config_channel(adc, BATTERY_CHANNEL, &chan);
        adc_cali_line_fitting_config_t c = {
            .unit_id = ADC_UNIT_1,
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        };
        if (adc_cali_create_scheme_line_fitting(&c, &cali) != ESP_OK) {
            cali = NULL;
        }
    }
    int raw = 0;
    if (adc_oneshot_read(adc, BATTERY_CHANNEL, &raw) != ESP_OK) {
        return 0;
    }
    int mv = 0;
    if (cali == NULL || adc_cali_raw_to_voltage(cali, raw, &mv) != ESP_OK) {
        mv = raw * 3300 / 4095; /* approximation sans étalonnage */
    }
    /* Pont diviseur 20 kΩ / 5,1 kΩ (R41, R42). */
    return (uint32_t)((int64_t)mv * 251 / 51);
}

/*
 * Sur batterie, le GPIO 12 à 0 ne coupe pas la carte tant que l'ESP32
 * tourne : une broche encore pilotée la tient sous tension (piste : la
 * puce USB alimentée par ses broches, qui remonte USB_5V et fait conduire Q5,
 * docs/coreink.md, section 3). La carte repartait (M7), ou l'ESP32 restait
 * bloqué une fois la sortie série libérée (N1), 30/11/2026. On termine donc, comme M5Unified et M5Core-Ink, par une
 * veille profonde, broches libérées : la carte se coupe (3,3 V à 0, essai
 * N3), et le bouton marche la rallume. Sur USB, la carte reste alimentée et
 * le bouton marche (ext1) la réveille. La sortie série est libérée d'abord,
 * par précaution.
 */
#define PIN_CONSOLE_TX 1

void power_off(void)
{
    ESP_LOGI(TAG, "extinction");
    fflush(stdout);
    uart_wait_tx_idle_polling(CONFIG_ESP_CONSOLE_UART_NUM);
    gpio_reset_pin(PIN_CONSOLE_TX);
    gpio_pullup_dis(PIN_CONSOLE_TX);
    gpio_set_direction(PIN_CONSOLE_TX, GPIO_MODE_DISABLE);
    gpio_deep_sleep_hold_dis();
    gpio_hold_dis(PIN_HOLD);
    gpio_set_level(PIN_HOLD, 0);

    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    esp_sleep_enable_ext1_wakeup(1ULL << PIN_REMINDER,
                                 ESP_EXT1_WAKEUP_ALL_LOW);
    esp_deep_sleep_start();
}
