/*
 * Retimer sur M5Stack CoreInk : assemblage des composants (CLAUDE.md,
 * « Architecture logicielle »).
 *
 * Boucle : lire l'heure et les boutons, traduire en événements, faire avancer
 * la minuterie, sonner, dessiner, afficher, puis dormir jusqu'au prochain
 * réveil (GEN-05).
 *
 * Vérifié sur la carte les 23 et 24 novembre 2026
 * (docs/verifications-carte.md, soirées 1 et 2).
 */
#include <stdio.h>
#include <string.h>

#include "constants.h"
#include "controller.h"
#include "eink_display.h"
#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "input.h"
#include "input_hw.h"
#include "kitchen_timer.h"
#include "power.h"
#include "render.h"
#include "signals.h"

static const char *TAG = "retimer";

/* Pas de boucle pendant qu'un bouton est tenu (anti-rebond, répétition). */
#define POLL_PERIOD_MS 10
/* Sous ce délai, on attend éveillé plutôt que de dormir. */
#define MIN_SLEEP_WAIT_MS 20
/* La batterie se mesure au plus une fois par minute. */
#define BATTERY_PERIOD_MS (60 * 1000)

/*
 * Ce qui survit à la veille profonde (mémoire RTC). ERR-08 : une coupure
 * d'alimentation efface tout, et la signature permet de le savoir.
 */
#define SIGNATURE 0x52544D52u /* « RTMR » */
typedef struct {
    uint32_t signature;
    ktimer_t timer;
    render_image_t displayed;
} rtc_memory_t;

static RTC_DATA_ATTR rtc_memory_t rtc;

/*
 * Saisie : une tâche lit les boutons toutes les INPUT_PERIOD_MS, y compris
 * pendant les mises à jour de l'écran (environ 330 ms, bloquantes), et met
 * les événements en file. Sans elle, un cran de molette donné pendant une
 * mise à jour était perdu : en Démarrage imminent, l'écran clignote et le
 * délai n'était pas relancé (DEM-03, essai du 23 novembre 2026).
 */
#define INPUT_PERIOD_MS 5
static input_t input;
static SemaphoreHandle_t input_lock;
static QueueHandle_t input_queue;
static controller_t controller;
/* Choix partiel ou complet de l'écran (RAM ordinaire, INK-20, INK-21). */
static eink_refresh_t refresh;
static render_image_t image;
/* Négatif de l'image, dessiné seulement pour un rafraîchissement complet. */
static render_image_t negative;
/* CMD-08 : niveau affiché ; BATTERY_UNKNOWN avant la première mesure. */
static battery_level_t battery = BATTERY_UNKNOWN;
static int64_t last_battery_measure = INT64_MIN / 2;

/* Format du tampon déclaré par le pilote de l'écran (render.h, eink_display.h). */
static const render_polarity_t DISPLAY_POLARITY =
    EINK_ONE_IS_WHITE ? RENDER_ONE_IS_WHITE : RENDER_ONE_IS_BLACK;

/*
 * Bouton du rappel maintenu (c'est aussi le bouton marche, docs/EINK.md, section 10) :
 * message à l'écran, puis extinction. Sur USB, la carte reste alimentée :
 * on repart alors de la Veille, comme après une coupure (ERR-08).
 */
static void turn_off(void)
{
    render_options_t options = {.polarity = DISPLAY_POLARITY};
    render_message(&image, "RETIMER", "ÉTEINT", &options);
    options.negative = true;
    render_message(&negative, "RETIMER", "ÉTEINT", &options);
    eink_show(image.bytes, negative.bytes, EINK_FULL);
    rtc.displayed = image;
    eink_sleep();
    power_off();
    /*
     * Le bouton tenu tire lui-même PWR_TRIG vers le bas et garde la carte
     * alimentée (docs/coreink.md, section 3) : la coupure n'a lieu qu'au
     * relâchement. On l'attend (10 s au plus) avant de conclure qu'on est
     * sur USB (essai M7, 30/11/2026).
     */
    for (int i = 0; i < 1000 &&
                    (input_hw_read() & INPUT_MASK(BUTTON_REMINDER)) != 0;
         i++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    vTaskDelay(pdMS_TO_TICKS(1000));
    power_off_failed();
    ESP_LOGI(TAG, "toujours alimentée (USB) : retour en veille");
    ktimer_init(&rtc.timer);
    /* Comme après une coupure : premier affichage complet (INK-20). */
    eink_refresh_init(&refresh);
}

/* Applique un événement de saisie à la minuterie (composant controller). */
static uint32_t apply(const input_event_t *ev, int64_t now)
{
    controller_result_t r = controller_apply(&controller, &rtc.timer, ev, now);
    switch (r.action) {
    case CONTROLLER_REVEALED:
        ESP_LOGI(TAG, "affichage complet, sans réglage");
        break;
    case CONTROLLER_ADJUSTED:
        ESP_LOGI(TAG, "%s %lld -> %lld ms",
                 ev->type == EV_NEXT_REMINDER ? "rappel" : "globale",
                 (long long)r.before_ms, (long long)r.after_ms);
        break;
    case CONTROLLER_ACKNOWLEDGED:
        ESP_LOGI(TAG, "acquitter");
        break;
    case CONTROLLER_POWER_OFF:
        turn_off();
        break;
    case CONTROLLER_NONE:
        break;
    }
    return r.signals;
}

static void ring(uint32_t signals)
{
    size_t count;
    const cst_note_t *notes = controller_ring(signals, &count);
    if (notes != NULL) {
        ESP_LOGI(TAG, "sonnerie de %s",
                 notes == CST_END_RING ? "fin" : "rappel");
        signals_ring(notes, count);
    }
}

static void measure_battery(int64_t now)
{
    if (now - last_battery_measure < BATTERY_PERIOD_MS) {
        return;
    }
    last_battery_measure = now;
    uint32_t mv = power_battery_mv();
    battery = controller_battery_level(battery, mv); /* CMD-08, ERR-07 */
    ESP_LOGI(TAG, "batterie %lu mV, niveau %d", (unsigned long)mv,
             (int)battery);
}

static void show_screen(int64_t now)
{
    ktimer_view_t view;
    ktimer_view(&rtc.timer, now, &view);
    render_options_t options = {
        .battery = battery,
        .polarity = DISPLAY_POLARITY,
    };
    render_draw(&image, &view, &options);
    /*
     * Complet au premier affichage (allumage, réveil de la veille profonde),
     * à la sortie de la Veille, aux alertes inversées et après
     * CST_DISPLAY_PARTIALS_BEFORE_FULL partiels (INK-20, INK-21).
     */
    eink_frame_t frame = {
        .changed = memcmp(image.bytes, rtc.displayed.bytes,
                          sizeof image.bytes) != 0,
        .inverted = render_is_inverted(&view),
        .idle = view.state == STATE_IDLE,
    };
    eink_update_t kind = eink_refresh_choose(&refresh, &frame);
    if (kind == EINK_FULL) {
        /* Le négatif est un second rendu (complet : négatif, puis image). */
        options.negative = true;
        render_draw(&negative, &view, &options);
    }
    eink_show(image.bytes, negative.bytes, kind);
    rtc.displayed = image;

    /* CST-06 : éclat de la LED en complément d'une alerte. */
    if (view.led_flash) {
        signals_led(true);
        vTaskDelay(pdMS_TO_TICKS(CST_ALERT_LED_FLASH_MS));
        signals_led(false);
    }
}

static void input_task(void *arg)
{
    (void)arg;
    for (;;) {
        input_event_t evs[8];
        xSemaphoreTake(input_lock, portMAX_DELAY);
        size_t n = input_process(&input, power_now_ms(), input_hw_read(),
                                 evs, 8);
        xSemaphoreGive(input_lock);
        for (size_t i = 0; i < n; i++) {
            xQueueSend(input_queue, &evs[i], 0);
        }
        vTaskDelay(pdMS_TO_TICKS(INPUT_PERIOD_MS));
    }
}

/* Un bouton tenu, ou des événements pas encore traités. */
static bool input_pending(void)
{
    xSemaphoreTake(input_lock, portMAX_DELAY);
    bool busy = input_busy(&input);
    xSemaphoreGive(input_lock);
    return busy || uxQueueMessagesWaiting(input_queue) > 0;
}

void app_main(void)
{
    power_init(); /* maintenir l'alimentation avant tout */

    bool resumed = power_woke_from_deep_sleep() &&
                   rtc.signature == SIGNATURE;
    if (!resumed) {
        /* ERR-08 : allumage ou coupure, on repart de la Veille. */
        memset(&rtc, 0, sizeof rtc);
        rtc.signature = SIGNATURE;
        ktimer_init(&rtc.timer);
        ESP_LOGI(TAG, "Retimer : allumage");
    } else {
        ESP_LOGI(TAG, "Retimer : réveil de veille profonde");
    }

    controller_init(&controller);
    eink_refresh_init(&refresh);
    signals_init();
    input_hw_init();
    input_init(&input);
    if (!resumed) {
        /* Le bouton marche, qui sert aussi au rappel, est encore tenu. */
        input_ignore_until_release(&input, BUTTON_REMINDER);
    }
    eink_init(resumed ? rtc.displayed.bytes : NULL);

    input_event_t events[8];
    size_t n = 0;
    uint32_t button = resumed ? power_wake_button() : 0;
    for (int b = 0; b < BUTTON_COUNT && n == 0; b++) {
        if (button & INPUT_MASK(b)) {
            n = input_wake_press(&input, (input_button_t)b, events,
                                 8);
        }
    }

    input_lock = xSemaphoreCreateMutex();
    input_queue = xQueueCreate(16, sizeof(input_event_t));
    /* Priorité au-dessus de la boucle principale, qui attend l'écran. */
    xTaskCreate(input_task, "saisie", 3072, NULL, 5, NULL);

    for (;;) {
        int64_t now = power_now_ms();
        uint32_t signals = SIGNAL_NONE;

        while (n < 8 && xQueueReceive(input_queue, &events[n], 0)) {
            n++;
        }
        for (size_t i = 0; i < n; i++) {
            signals |= apply(&events[i], now);
        }
        n = 0;
        signals |= ktimer_advance(&rtc.timer, now);

        measure_battery(now);
        show_screen(now);
        controller_shown(&controller, now);
        ring(signals);

        /* Tant qu'un bouton est tenu, on reste éveillé et on scrute. */
        if (input_pending()) {
            vTaskDelay(pdMS_TO_TICKS(POLL_PERIOD_MS));
            continue;
        }

        now = power_now_ms();
        xSemaphoreTake(input_lock, portMAX_DELAY);
        int64_t input_wakeup = input_next_wakeup(&input);
        xSemaphoreGive(input_lock);
        /*
         * Compté depuis l'image affichée : un changement survenu pendant la
         * mise à jour de l'écran donne un réveil déjà passé, et l'on
         * redessine tout de suite (essai J2).
         */
        int64_t wakeup =
            controller_next_wakeup(&controller, &rtc.timer, input_wakeup);

        if (rtc.timer.state == STATE_IDLE) {
            /* MAT-12 : l'écran garde le message de veille sans consommer. */
            eink_sleep();
            power_sleep(INT64_MAX, POWER_DEEP_SLEEP); /* ne revient pas */
        }
        if (wakeup - now < MIN_SLEEP_WAIT_MS) {
            int64_t delay = wakeup - now;
            vTaskDelay(pdMS_TO_TICKS(delay > 0 ? delay : 1));
            continue;
        }
        /*
         * Décompte, Terminé, Réglage : veille légère, pour que toutes les
         * commandes réveillent, molette bas et appui compris
         * (docs/coreink.md, section 4).
         */
        power_sleep(wakeup, POWER_LIGHT_SLEEP);
    }
}
