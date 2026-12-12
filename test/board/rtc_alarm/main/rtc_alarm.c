/*
 * Essais de l'alarme du BM8563 sur le CoreInk (étape 9, INK-22) : la
 * carte éteinte se rallume-t-elle par l'alarme, et que fait l'alarme quand
 * la carte est déjà allumée ? Aucun de ces comportements n'a encore été
 * observé (docs/coreink.md, section 4, « La BM8563 »).
 *
 * Mode d'emploi : docs/verifications-carte.md, « Étape 9 ». Au démarrage,
 * l'application lit l'heure et les drapeaux du BM8563, les note dans un
 * journal en flash (NVS, 30 lignes, le plus ancien est écrasé), l'écrit
 * sur la console et l'affiche. Le journal survit aux redémarrages : on le
 * relit en ouvrant la console après coup. Puis on choisit un essai :
 *
 *   molette haut  F1 : alarme dans 1 min, drapeau effacé, extinction ;
 *   molette bas   F2 : alarme dans 1 min, on attend qu'elle sonne (carte
 *                 allumée, drapeau levé), extinction SANS effacer le
 *                 drapeau ;
 *   appui molette G  : alarme dans 1 min pendant que la carte « mesure »
 *                 (compteur de 150 s) : la carte redémarre-t-elle ? Le
 *                 drapeau reste levé jusqu'à la fin ;
 *   bouton au-dessus de l'écran (GPIO 5)
 *                 V  : alarme dans 1 min, puis veille profonde (alimentation
 *                 maintenue, comme en Veille) : que se passe-t-il ?
 *   bouton marche H  : alarme quotidienne (heure et minute) armée sur la
 *                 minute EN COURS : se déclenche-t-elle aussitôt ?
 *
 * L'alarme du BM8563 a la résolution de la minute. Ici seule la minute est
 * comparée (elle revient donc toutes les heures) ; en usage, heure et minute
 * seraient comparées pour une alarme quotidienne.
 */
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "eink_display.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "power.h"
#include "render.h"

static const char *TAG = "alarme";

#define PIN_SDA 21
#define PIN_SCL 22
#define PIN_INT 19 /* INT du BM8563 (diode D12, rappel R37 vers 3,3 V) */
#define BM8563_ADDR 0x51

#define PIN_UP 37
#define PIN_PUSH 38
#define PIN_DOWN 39
#define PIN_TOP 5 /* bouton au-dessus de l'écran */
#define PIN_POWER 27 /* bouton marche */

/* Registres du BM8563 (famille PCF8563). */
#define REG_CTRL2 0x01 /* bit 3 AF, bit 2 TF, bit 1 AIE, bit 0 TIE */
#define REG_SECONDS 0x02 /* bit 7 VL : heure non fiable */
#define REG_ALARM 0x09 /* minute, heure, jour, jour de semaine ; bit 7 : AE */
#define CTRL2_AF 0x08
#define CTRL2_AIE 0x02

#define LOG_LINES 30
#define LOG_WIDTH 112
#define MEASURE_S 150

typedef struct {
    uint32_t next; /* nombre total de lignes écrites */
    char lines[LOG_LINES][LOG_WIDTH];
} journal_t;

static journal_t journal;
static nvs_handle_t nvs;
static i2c_master_dev_handle_t rtc;

static render_image_t image;
static render_image_t negative;
static bool shown = false;

/* ---- BM8563 ------------------------------------------------------------- */

static void rtc_init(void)
{
    i2c_master_bus_handle_t bus;
    i2c_master_bus_config_t bus_config = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = PIN_SDA,
        .scl_io_num = PIN_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    ESP_ERROR_CHECK(i2c_new_master_bus(&bus_config, &bus));
    i2c_device_config_t device = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BM8563_ADDR,
        .scl_speed_hz = 100000,
    };
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &device, &rtc));
}

static esp_err_t rtc_read(uint8_t reg, uint8_t *data, size_t length)
{
    return i2c_master_transmit_receive(rtc, &reg, 1, data, length, 100);
}

static esp_err_t rtc_write(uint8_t reg, const uint8_t *data, size_t length)
{
    uint8_t buffer[8];
    buffer[0] = reg;
    memcpy(buffer + 1, data, length);
    return i2c_master_transmit(rtc, buffer, length + 1, 100);
}

static uint8_t bcd_to_int(uint8_t v) { return (v >> 4) * 10 + (v & 0x0f); }
static uint8_t int_to_bcd(uint8_t v) { return (uint8_t)((v / 10) << 4 | v % 10); }

typedef struct {
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    bool invalid; /* bit VL : l'heure n'est pas fiable */
    uint8_t ctrl2;
    bool ok; /* lecture I²C réussie */
} rtc_state_t;

static rtc_state_t rtc_state(void)
{
    rtc_state_t s = {0};
    uint8_t time[3];
    uint8_t ctrl2;
    if (rtc_read(REG_CTRL2, &ctrl2, 1) != ESP_OK ||
        rtc_read(REG_SECONDS, time, 3) != ESP_OK) {
        return s;
    }
    s.ok = true;
    s.ctrl2 = ctrl2;
    s.invalid = (time[0] & 0x80) != 0;
    s.second = bcd_to_int(time[0] & 0x7f);
    s.minute = bcd_to_int(time[1] & 0x7f);
    s.hour = bcd_to_int(time[2] & 0x3f);
    return s;
}

/* Fixe une heure connue si celle du BM8563 n'est pas fiable (VL). */
static void rtc_set_time_if_invalid(void)
{
    rtc_state_t s = rtc_state();
    if (s.ok && s.invalid) {
        /* 30/11/2026 (lundi), 20:00:00. */
        uint8_t time[7] = {0x00, 0x00, int_to_bcd(20), int_to_bcd(30),
                           0x01, int_to_bcd(11), int_to_bcd(26)};
        ESP_ERROR_CHECK(rtc_write(REG_SECONDS, time, sizeof time));
        ESP_LOGW(TAG, "heure du BM8563 non fiable : mise à 20:00:00");
    }
}

/* Efface le drapeau d'alarme, laisse l'interruption d'alarme autorisée. */
static void rtc_clear_flag(void)
{
    uint8_t ctrl2 = CTRL2_AIE;
    ESP_ERROR_CHECK(rtc_write(REG_CTRL2, &ctrl2, 1));
}

/* Alarme à la prochaine minute (ou la suivante si la seconde approche). */
static rtc_state_t rtc_arm(void)
{
    rtc_state_t s = rtc_state();
    uint8_t target = (uint8_t)((s.minute + (s.second > 50 ? 2 : 1)) % 60);
    uint8_t alarm[4] = {int_to_bcd(target), 0x80, 0x80, 0x80};
    ESP_ERROR_CHECK(rtc_write(REG_ALARM, alarm, sizeof alarm));
    rtc_clear_flag();
    return s;
}

static int int_level(void)
{
    return gpio_get_level(PIN_INT);
}

/* ---- Journal en flash --------------------------------------------------- */

static void journal_load(void)
{
    size_t size = sizeof journal;
    memset(&journal, 0, sizeof journal);
    if (nvs_get_blob(nvs, "journal", &journal, &size) != ESP_OK ||
        size != sizeof journal) {
        memset(&journal, 0, sizeof journal);
    }
}

static void journal_print(void)
{
    printf("\n---- DÉBUT DU JOURNAL ----\n");
    uint32_t first = journal.next > LOG_LINES ? journal.next - LOG_LINES : 0;
    for (uint32_t i = first; i < journal.next; i++) {
        printf("%lu : %s\n", (unsigned long)i, journal.lines[i % LOG_LINES]);
    }
    printf("---- FIN DU JOURNAL ----\n\n");
    fflush(stdout);
}

/* Ajoute une ligne, datée par le BM8563, et l'écrit tout de suite. */
static void note(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void note(const char *format, ...)
{
    char text[LOG_WIDTH - 24];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof text, format, args);
    va_end(args);
    rtc_state_t s = rtc_state();
    char *line = journal.lines[journal.next % LOG_LINES];
    snprintf(line, LOG_WIDTH, "%02u:%02u:%02u %s", s.hour, s.minute, s.second,
             text);
    journal.next++;
    ESP_ERROR_CHECK(nvs_set_blob(nvs, "journal", &journal, sizeof journal));
    ESP_ERROR_CHECK(nvs_commit(nvs));
    ESP_LOGI(TAG, "%s", line);
}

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

/* ---- Entrées ------------------------------------------------------------ */

static void buttons_init(void)
{
    const gpio_num_t pins[] = {PIN_UP, PIN_PUSH, PIN_DOWN, PIN_TOP, PIN_POWER,
                               PIN_INT};
    for (size_t i = 0; i < sizeof pins / sizeof pins[0]; i++) {
        gpio_config_t c = {
            .pin_bit_mask = 1ULL << pins[i],
            .mode = GPIO_MODE_INPUT,
        };
        gpio_config(&c);
    }
}

static bool pressed(int pin)
{
    return gpio_get_level(pin) == 0;
}

/* Attend que tous les boutons soient relâchés, puis encore un instant. */
static void wait_release(void)
{
    for (;;) {
        bool any = pressed(PIN_UP) || pressed(PIN_PUSH) || pressed(PIN_DOWN) ||
                   pressed(PIN_TOP) || pressed(PIN_POWER);
        if (!any) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
    vTaskDelay(pdMS_TO_TICKS(300));
}

static const char *reset_name(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON: return "allumage";
    case ESP_RST_EXT: return "reset";
    case ESP_RST_SW: return "logiciel";
    case ESP_RST_PANIC: return "panique";
    case ESP_RST_DEEPSLEEP: return "veille-profonde";
    case ESP_RST_BROWNOUT: return "tension";
    default: return "autre";
    }
}

static const char *wake_name(void)
{
    switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_EXT0: return "ext0-molette-haut";
    case ESP_SLEEP_WAKEUP_EXT1: return "ext1-bouton-marche";
    case ESP_SLEEP_WAKEUP_UNDEFINED: return "aucun";
    default: return "autre";
    }
}

/* ---- Essais ------------------------------------------------------------- */

static void turn_off(const char *why)
{
    note("%s : extinction (power_off)", why);
    eink_sleep();
    fflush(stdout);
    /* Le bouton tenu garde la carte alimentée : on attend qu'il soit relâché. */
    wait_release();
    power_off(); /* ne revient pas */
}

/* F1 : alarme, drapeau effacé, extinction. */
static void test_f1(void)
{
    rtc_state_t s = rtc_arm();
    note("F1 : alarme armée à +1 min (heure lue %02u:%02u:%02u), drapeau "
         "effacé, INT=%d",
         s.hour, s.minute, s.second, int_level());
    show_message("F1 ALARME", "+1 MIN");
    turn_off("F1");
}

/* F2 : on laisse l'alarme sonner carte allumée, puis extinction sans effacer. */
static void test_f2(void)
{
    rtc_state_t s = rtc_arm();
    note("F2 : alarme armée à +1 min (%02u:%02u:%02u), attente du drapeau",
         s.hour, s.minute, s.second);
    show_message("F2 ATTENTE", "ALARME");
    for (int i = 0; i < 180 * 2; i++) {
        s = rtc_state();
        if (s.ctrl2 & CTRL2_AF) {
            break;
        }
        vTaskDelay(pdMS_TO_TICKS(500));
    }
    if (!(s.ctrl2 & CTRL2_AF)) {
        note("F2 : l'alarme n'a pas sonné en 3 min (ctrl2=0x%02x)", s.ctrl2);
        show_message("F2 ECHEC", "PAS D'ALARME");
        return;
    }
    note("F2 : drapeau levé (ctrl2=0x%02x), INT=%d, drapeau NON effacé",
         s.ctrl2, int_level());
    show_message("F2 ETEINT", "DRAPEAU LEVE");
    turn_off("F2");
}

/* G : l'alarme sonne pendant que la carte « mesure » ; redémarre-t-elle ? */
static void test_g(void)
{
    rtc_state_t s = rtc_arm();
    note("G : alarme armée à +1 min (%02u:%02u:%02u), mesure de %d s",
         s.hour, s.minute, s.second, MEASURE_S);
    char line2[24];
    bool flag_seen = false;
    for (int t = 1; t <= MEASURE_S; t++) {
        vTaskDelay(pdMS_TO_TICKS(1000));
        s = rtc_state();
        bool flag = (s.ctrl2 & CTRL2_AF) != 0;
        if (flag && !flag_seen) {
            flag_seen = true;
            note("G : drapeau levé à t=%d s, INT=%d, la mesure continue", t,
                 int_level());
        }
        if (t % 10 == 0) {
            note("G : mesure t=%d s, AF=%d, INT=%d", t, flag, int_level());
            snprintf(line2, sizeof line2, "T=%d S AF=%d", t, flag);
            show_message("G MESURE", line2);
        }
    }
    rtc_clear_flag();
    note("G : fin de la mesure sans redémarrage, drapeau effacé, INT=%d",
         int_level());
    show_message("G FINI", "SANS REDEMARRAGE");
}

/* V : veille profonde, alimentation maintenue ; l'alarme réveille-t-elle ? */
static void test_v(void)
{
    rtc_state_t s = rtc_arm();
    note("V : alarme armée à +1 min (%02u:%02u:%02u), veille profonde",
         s.hour, s.minute, s.second);
    show_message("V VEILLE", "PROFONDE");
    eink_sleep();
    fflush(stdout);
    wait_release();
    /* Ne rend pas la main. Réveil : molette haut ou bouton marche. */
    power_sleep(INT64_MAX, POWER_DEEP_SLEEP);
}

/*
 * H : alarme quotidienne armée sur l'heure et la minute EN COURS (heure et
 * minute comparées, comme en usage). Se déclenche-t-elle aussitôt, à la
 * minute suivante, ou pas du tout (donc 24 h plus tard) ? On surveille AF
 * 3 min et on note la seconde de l'armement, pour répondre à la question de
 * docs/coreink.md, section 4 (étape 8 : « 24 h moins une minute »).
 */
static void test_h(void)
{
    rtc_state_t s = rtc_state();
    uint8_t alarm[4] = {int_to_bcd(s.minute), int_to_bcd(s.hour), 0x80, 0x80};
    ESP_ERROR_CHECK(rtc_write(REG_ALARM, alarm, sizeof alarm));
    rtc_clear_flag();
    note("H : alarme armée sur la minute en cours %02u:%02u:%02u, INT=%d",
         s.hour, s.minute, s.second, int_level());
    show_message("H MEME MINUTE", "ATTENTE 3 MIN");
    bool seen = false;
    for (int i = 0; i < 180 * 2 && !seen; i++) {
        vTaskDelay(pdMS_TO_TICKS(500));
        rtc_state_t now = rtc_state();
        if (now.ctrl2 & CTRL2_AF) {
            seen = true;
            note("H : drapeau LEVÉ à %02u:%02u:%02u (armée à %02u:%02u:%02u), "
                 "INT=%d",
                 now.hour, now.minute, now.second, s.hour, s.minute, s.second,
                 int_level());
        }
    }
    if (!seen) {
        note("H : AUCUN déclenchement en 3 min : la minute même ne revient "
             "pas aussitôt (donc 24 h plus tard)");
    }
    rtc_clear_flag();
    show_message(seen ? "H DECLENCHE" : "H PAS DE", seen ? "AUSSITOT" : "DECLENCHEMENT");
}

void app_main(void)
{
    power_init();
    buttons_init();

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
        err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
    ESP_ERROR_CHECK(nvs_open("alarme", NVS_READWRITE, &nvs));
    journal_load();

    rtc_init();
    rtc_set_time_if_invalid();
    rtc_state_t s = rtc_state();
    note("DÉMARRAGE cause=%s réveil=%s INT=%d AF=%d ctrl2=0x%02x%s", reset_name(),
         wake_name(), int_level(), (s.ctrl2 & CTRL2_AF) != 0, s.ctrl2,
         s.ok ? "" : " (BM8563 muet)");
    if (s.ctrl2 & CTRL2_AF) {
        /* Un drapeau levé tient INT à 0 (consommation, PWR_TRIG) : on l'efface. */
        rtc_clear_flag();
        note("drapeau d'alarme effacé, INT=%d", int_level());
    }

    eink_init(NULL);
    char line2[24];
    snprintf(line2, sizeof line2, "%02u:%02u:%02u", s.hour, s.minute, s.second);
    show_message((s.ctrl2 & CTRL2_AF) ? "ALARME RECUE" : "ALARME TEST", line2);
    journal_print();

    /* On laisse passer l'appui qui a réveillé ou allumé la carte. */
    wait_release();

    int64_t next_print = esp_timer_get_time() + 30 * 1000 * 1000;
    ESP_LOGI(TAG, "molette haut F1, molette bas F2, appui molette G, bouton "
                  "au-dessus de l'écran V, bouton marche H");
    for (;;) {
        if (pressed(PIN_UP)) {
            test_f1();
        } else if (pressed(PIN_DOWN)) {
            test_f2();
        } else if (pressed(PIN_PUSH)) {
            test_g();
        } else if (pressed(PIN_TOP)) {
            test_v();
        } else if (pressed(PIN_POWER)) {
            test_h();
        } else {
            vTaskDelay(pdMS_TO_TICKS(20));
            if (esp_timer_get_time() >= next_print) {
                journal_print(); /* la console peut s'ouvrir après coup */
                next_print += 30 * 1000 * 1000;
            }
            continue;
        }
        wait_release();
    }
}
