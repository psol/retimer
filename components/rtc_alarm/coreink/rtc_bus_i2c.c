/*
 * Bus I²C de la BM8563 (rtc_bus_i2c.h). Repris de l'application d'essai
 * test/board/rtc_alarm (essais F1, F2, G du 2 décembre 2026).
 */
#include "rtc_bus_i2c.h"

#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_log.h"

static const char *TAG = "rtc_bus";

#define PIN_SDA 21
#define PIN_SCL 22
#define PIN_INT 19 /* INT du BM8563 (diode D12, rappel R37 vers 3,3 V) */
#define BM8563_ADDR 0x51
#define TIMEOUT_MS 100

static i2c_master_dev_handle_t device;

static bool bus_read(void *ctx, uint8_t reg, uint8_t *buf, size_t len)
{
    (void)ctx;
    return i2c_master_transmit_receive(device, &reg, 1, buf, len,
                                       TIMEOUT_MS) == ESP_OK;
}

static bool bus_write(void *ctx, uint8_t reg, const uint8_t *buf, size_t len)
{
    (void)ctx;
    uint8_t frame[9];
    if (len > sizeof frame - 1) {
        return false;
    }
    frame[0] = reg;
    memcpy(frame + 1, buf, len);
    return i2c_master_transmit(device, frame, len + 1, TIMEOUT_MS) == ESP_OK;
}

static bool bus_int_high(void *ctx)
{
    (void)ctx;
    return gpio_get_level(PIN_INT) != 0;
}

const rtc_bus_t *rtc_bus_i2c_init(void)
{
    static const rtc_bus_t bus = {NULL, bus_read, bus_write, bus_int_high};
    if (device != NULL) {
        return &bus;
    }
    i2c_master_bus_handle_t handle;
    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BM8563_ADDR,
        .scl_speed_hz = 100000,
    };
    gpio_config_t int_pin = {
        .pin_bit_mask = 1ULL << PIN_INT,
        .mode = GPIO_MODE_INPUT,
    };
    if (i2c_new_master_bus(&bus_config, &handle) != ESP_OK ||
        i2c_master_bus_add_device(handle, &config, &device) != ESP_OK) {
        ESP_LOGW(TAG, "bus I2C de la BM8563 indisponible");
        device = NULL;
        return NULL;
    }
    gpio_config(&int_pin);
    return &bus;
}
