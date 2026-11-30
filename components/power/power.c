/*
 * Alimentation et veille de l'ESP32 du CoreInk. Voir power.h et
 * docs/coreink.md, sections 3 et 4.
 *
 * Vérifié sur la carte les 23 et 24 novembre 2026
 * (docs/verifications-carte.md, soirées 1 et 2).
 */
#include "power.h"

#include <stdio.h>
#include <sys/time.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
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
#define BATTERY_CHANNEL ADC_CHANNEL_7 /* GPIO 35 */
#define PIN_RTC_INT 19 /* INT de la BM8563, actif bas, aussi sur PWR_TRIG */
#define PIN_SDA 21
#define PIN_SCL 22
#define BM8563_ADDRESS 0x51
#define BM8563_CONTROL_2 0x01 /* TI/TP, AF, TF, AIE, TIE */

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
        .mode = GPIO_MODE_INPUT_OUTPUT, /* relue par power_off */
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
        const gpio_num_t pins[] = {PIN_UP, PIN_PUSH, PIN_DOWN,
                                      PIN_REMINDER};
        for (size_t i = 0; i < sizeof pins / sizeof pins[0]; i++) {
            gpio_wakeup_enable(pins[i], GPIO_INTR_LOW_LEVEL);
        }
        esp_sleep_enable_gpio_wakeup();
        esp_light_sleep_start();
        for (size_t i = 0; i < sizeof pins / sizeof pins[0]; i++) {
            gpio_wakeup_disable(pins[i]);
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
 * Lit puis efface le registre de contrôle 2 de la BM8563 : drapeaux
 * d'alarme (AF) et de minuterie (TF), et leurs interruptions (AIE, TIE).
 * Un drapeau levé avec son interruption active tient INT à 0, donc
 * PWR_TRIG, et garde la carte alimentée (docs/coreink.md, section 4).
 * Rend la valeur lue, ou -1 si l'horloge ne répond pas.
 */
static int rtc_clear_interrupts(void)
{
    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
    };
    i2c_master_bus_handle_t bus = NULL;
    if (i2c_new_master_bus(&bus_config, &bus) != ESP_OK) {
        return -1;
    }
    i2c_device_config_t device_config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BM8563_ADDRESS,
        .scl_speed_hz = 100000,
    };
    i2c_master_dev_handle_t rtc = NULL;
    int value = -1;
    if (i2c_master_bus_add_device(bus, &device_config, &rtc) == ESP_OK) {
        uint8_t reg = BM8563_CONTROL_2;
        uint8_t control = 0;
        if (i2c_master_transmit_receive(rtc, &reg, 1, &control, 1, 100) ==
            ESP_OK) {
            value = control;
            uint8_t cleared[2] = {BM8563_CONTROL_2, 0x00};
            i2c_master_transmit(rtc, cleared, sizeof cleared, 100);
        }
        i2c_master_bus_rm_device(rtc);
    }
    i2c_del_master_bus(bus);
    return value;
}

void power_off(void)
{
    /*
     * Diagnostic de l'extinction manquée sur batterie (essais M6 et M7,
     * 30/11/2026) : état de la ligne INT de la BM8563 avant et après
     * l'effacement de ses interruptions.
     */
    gpio_config_t interrupt = {
        .pin_bit_mask = 1ULL << PIN_RTC_INT,
        .mode = GPIO_MODE_INPUT,
    };
    gpio_config(&interrupt);
    int int_before = gpio_get_level(PIN_RTC_INT);
    int control = rtc_clear_interrupts();
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_LOGI(TAG, "extinction : INT %d avant, %d après ; BM8563 contrôle 2 = "
                  "0x%02x (-1 = pas de réponse)",
             int_before, gpio_get_level(PIN_RTC_INT), control);
    gpio_hold_dis(PIN_HOLD);
    gpio_set_level(PIN_HOLD, 0);
    ESP_LOGI(TAG, "extinction : GPIO 12 relu %d", gpio_get_level(PIN_HOLD));
}
