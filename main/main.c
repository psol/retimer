/*
 * Retimer sur M5Stack CoreInk : assemblage des composants (CLAUDE.md,
 * « Architecture logicielle »).
 *
 * Boucle : lire l'heure et les boutons, traduire en événements, faire avancer
 * la minuterie, sonner, dessiner, afficher, puis dormir jusqu'au prochain
 * réveil (GEN-05).
 *
 * Vérifié sur la carte les 23 et 24 novembre 2026 (soirées 1 et 2), puis à
 * chaque étape qui le touche (docs/verifications-carte.md).
 */
#include <stdio.h>
#include <string.h>

#include "boot_cause.h"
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
#include "program_store_nvs.h"
#include "refresh_log.h"
#include "refresh_store_nvs.h"
#include "render.h"
#include "rtc_alarm.h"
#include "rtc_bus_i2c.h"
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
/* DEM-07 : dernier programme en flash (NVS). */
static const program_store_t *program_store;
/* INK-22, INK-23 : alarme de la BM8563 et journal des rafraîchissements. */
static const rtc_bus_t *rtc_bus;
static const refresh_store_t *refresh_store;
/* Négatif de l'image, dessiné seulement pour un rafraîchissement complet. */
static render_image_t negative;
/* CMD-08 : niveau affiché ; BATTERY_UNKNOWN avant la première mesure. */
static battery_level_t battery = BATTERY_UNKNOWN;
static int64_t last_battery_measure = INT64_MIN / 2;

/* Format du tampon déclaré par le pilote de l'écran (render.h, eink_display.h). */
static const render_polarity_t DISPLAY_POLARITY =
    EINK_ONE_IS_WHITE ? RENDER_ONE_IS_WHITE : RENDER_ONE_IS_BLACK;

/* Applique un événement de saisie à la minuterie (composant controller). */
static uint32_t apply(const input_event_t *ev, int64_t now)
{
    /* Tracés pour les essais sur la carte. */
    if (ev->type == EV_LAST_PROGRAM) {
        ESP_LOGI(TAG, "P (dernier programme)");
    } else if (ev->type == EV_RELEASED) {
        ESP_LOGI(TAG, "relâché");
    }
    controller_result_t r = controller_apply(&controller, &rtc.timer, ev, now);
    controller_save_program(&rtc.timer, r.signals, program_store); /* DEM-07 */
    if (r.before != r.after) {
        ESP_LOGI(TAG, "état %d -> %d", (int)r.before, (int)r.after);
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
    controller_mask_gauge(&controller, &view); /* INK-62 */
    render_options_t options = {
        .battery = battery,
        .polarity = DISPLAY_POLARITY,
    };
    render_draw(&image, &view, &options);
    ESP_LOGI(TAG, "dessin état %d globale %lld ms jauge %d/%d", (int)view.state,
             (long long)view.total_ms, view.gauge_shown ? view.gauge_filled : -1,
             view.gauge_steps);
    /*
     * Complet au premier affichage (allumage, réveil de la veille profonde),
     * à la sortie de la Veille, aux alertes inversées et après
     * CST_DISPLAY_PARTIALS_BEFORE_FULL partiels (INK-20, INK-21).
     */
    eink_frame_t frame = {
        .changed = memcmp(image.bytes, rtc.displayed.bytes,
                          sizeof image.bytes) != 0,
        .inverted = render_is_inverted(&view),
        .idle = view.state == STATE_SLEEP,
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

/*
 * INK-22 : arme l'alarme quotidienne de la BM8563 juste avant l'extinction,
 * et note l'événement (INK-23). Sous le seuil de batterie, ou si l'armement
 * échoue, la carte s'éteint sans alarme : jamais avec AF levé et AIE à 1 (F2).
 */
static void arm_refresh(void)
{
    uint32_t mv = power_battery_mv();
    bool armed = false;
    if (rtc_bus != NULL) {
        if (rtc_alarm_wake_plan(mv).rearm) {
            rtc_status_t at = {0};
            rtc_arm_result_t r =
                rtc_alarm_arm(rtc_bus, CST_REFRESH_PERIOD_MIN, &at);
            armed = r != RTC_ARM_FAILED;
            refresh_log_record(refresh_store,
                               armed ? REFRESH_ARMED : REFRESH_ARM_FAILED, &at,
                               r == RTC_ARM_TIME_SET ? REFRESH_FLAG_TIME_SET : 0,
                               (uint16_t)mv);
        } else {
            rtc_status_t at = {0};
            rtc_alarm_disarm(rtc_bus);
            rtc_alarm_read(rtc_bus, &at); /* pour dater l'entrée */
            refresh_log_record(refresh_store, REFRESH_NOT_ARMED_LOW_BATTERY,
                               &at, 0, (uint16_t)mv);
        }
    }
    refresh_store->set_motive(refresh_store->ctx, armed);
    ESP_LOGI(TAG, "alarme de 24 h %s (%lu mV)", armed ? "armée" : "non armée",
             (unsigned long)mv);
}

/*
 * INK-22 : la BM8563 a rallumé la carte éteinte. Complet silencieux de
 * l'écran d'arrêt, sans son, sans LED, sans saisie ni machine à états, puis
 * réarmement et extinction (docs/coreink.md, section 4). Ne rend pas la main.
 * Un échec de l'écran ne doit pas laisser la carte allumée.
 */
static void silent_refresh(const rtc_status_t *woke)
{
    uint32_t mv = power_battery_mv();
    rtc_wake_plan_t plan = rtc_alarm_wake_plan(mv);
    ESP_LOGI(TAG, "réveil par l'alarme de 24 h (%lu mV) : %s",
             (unsigned long)mv, plan.refresh ? "complet" : "batterie faible");
    if (plan.refresh) {
        ktimer_t off;
        ktimer_init(&off);
        off.state = STATE_OFF;
        ktimer_view_t view;
        ktimer_view(&off, power_now_ms(), &view);
        render_options_t options = {.polarity = DISPLAY_POLARITY};
        render_draw(&image, &view, &options);
        options.negative = true;
        render_draw(&negative, &view, &options);
        if (eink_init(NULL)) {
            eink_show(image.bytes, negative.bytes, EINK_FULL);
        }
        eink_sleep();
    }
    refresh_log_record(refresh_store,
                       plan.refresh ? REFRESH_DONE : REFRESH_LOW_BATTERY, woke,
                       REFRESH_FLAG_AF, (uint16_t)mv);
    arm_refresh();
    power_off(); /* ne revient pas */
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

    /*
     * INK-22 : l'état d'alarme de la BM8563 se lit avant tout autre
     * traitement ; seul le drapeau AF distingue un réveil par l'alarme d'un
     * allumage.
     */
    program_store = program_store_nvs_init(); /* initialise aussi le NVS */
    refresh_store = refresh_store_nvs_get();
    rtc_bus = rtc_bus_i2c_init();
    rtc_status_t rtc_status = {0};
    bool rtc_read_ok = rtc_bus != NULL && rtc_alarm_read(rtc_bus, &rtc_status);

    /*
     * Cause du démarrage, décidée avant la machine (boot_cause) : mise sous
     * tension (ZÉRO), bouton, minuterie de l'ESP32 (CST-12) ou alarme de la
     * BM8563 (INK-22).
     */
    boot_info_t boot = {
        .woke_from_deep_sleep = power_woke_from_deep_sleep(),
        .state_valid = rtc.signature == SIGNATURE,
        .saved_state = rtc.timer.state,
        .wake_button = power_wake_button(),
        .wake_timer = power_woke_by_timer(),
        .alarm_flag = rtc_read_ok && rtc_status.alarm_flag,
        .off_for_refresh = refresh_store->get_motive(refresh_store->ctx),
        .power_button_held = power_button_held(),
    };
    boot_cause_t cause = boot_decide(&boot);
    if (cause == BOOT_RTC_REFRESH) {
        silent_refresh(&rtc_status); /* ne revient pas */
    }
    /*
     * Tout autre démarrage : aucune alarme n'est armée pendant la Veille, un
     * décompte ou une alerte, et AF levé empêcherait la carte de s'éteindre
     * (F2). On note un drapeau levé qui n'a pas servi (INK-23).
     */
    if (rtc_bus != NULL) {
        if (boot.alarm_flag) {
            refresh_log_record(refresh_store,
                               boot.off_for_refresh ? REFRESH_MISSED_ALARM
                                                    : REFRESH_STRAY_ALARM,
                               &rtc_status, REFRESH_FLAG_AF, 0);
        }
        if (!rtc_alarm_disarm(rtc_bus)) {
            ESP_LOGW(TAG, "BM8563 : alarme non désarmée");
        }
    }
    refresh_store->set_motive(refresh_store->ctx, false);
    refresh_store_nvs_print(); /* INK-23 : relire le journal sur la console */
    bool resumed = cause != BOOT_POWER_ON;
    if (!resumed) {
        /* ERR-08, ERR-09 : allumage ou coupure, on repart de ZÉRO. */
        memset(&rtc, 0, sizeof rtc);
        rtc.signature = SIGNATURE;
        ktimer_power_on(&rtc.timer, power_now_ms());
        /* ERR-09 : seul le dernier programme survit à l'extinction. */
        controller_load_program(&rtc.timer, program_store);
        ESP_LOGI(TAG, "Retimer : allumage");
    } else {
        ESP_LOGI(TAG, "Retimer : réveil de veille profonde (%s)",
                 cause == BOOT_BUTTON ? "bouton" : "minuterie");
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
    if (cause == BOOT_BUTTON) {
        /*
         * INK-68, ETA-30 : le bouton qui a réveillé la carte réveille seulement. La
         * machine passe de VEILLE à ZÉRO, et l'appui, encore tenu, est
         * ignoré jusqu'à son relâchement : le geste suivant agit. De même
         * à l'Arrêt : le bouton marche rallume la carte sans rien régler.
         */
        uint32_t button = boot.wake_button;
        controller_result_t woke;
        if (controller_wake(&controller, &rtc.timer, button,
                            power_now_ms(), &woke)) {
            ESP_LOGI(TAG, "état %d -> %d (réveil)", (int)woke.before,
                     (int)woke.after);
            for (int b = 0; b < BUTTON_COUNT; b++) {
                if (button & INPUT_MASK(b)) {
                    input_ignore_until_release(&input, (input_button_t)b);
                }
            }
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
        uint32_t due = ktimer_advance(&rtc.timer, now);
        controller_save_program(&rtc.timer, due, program_store); /* DEM-07 */
        signals |= due;

        if (cause == BOOT_TIMER && rtc.timer.state == STATE_SLEEP) {
            /*
             * Réveil de la Veille avant l'arrêt (réveil un peu tôt) : l'écran
             * est figé (INK-68), il n'y a rien à redessiner, ni à mesurer.
             */
            controller_shown(&controller, now);
        } else {
            measure_battery(now);
            show_screen(now);
            controller_shown(&controller, now);
            ring(signals);
        }

        if (rtc.timer.state == STATE_OFF) {
            /*
             * ETA-23, INK-69 : l'écran d'arrêt est affiché ; la carte
             * s'éteint, ou dort sur USB, jusqu'au bouton marche (ETA-30).
             */
            ESP_LOGI(TAG, "arrêt");
            eink_sleep();
            arm_refresh(); /* INK-22 */
            power_off(); /* ne revient pas */
        }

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

        if (rtc.timer.state == STATE_SLEEP && wakeup - now >= MIN_SLEEP_WAIT_MS) {
            /*
             * INK-68, MAT-12 : l'écran garde le dernier affichage, avec la
             * lune, sans consommer. La minuterie de l'ESP32 réveille la
             * carte au bout de CST-12, pour l'arrêt (ETA-29).
             */
            eink_sleep();
            power_sleep(wakeup, POWER_DEEP_SLEEP); /* ne revient pas */
        }
        if (wakeup - now < MIN_SLEEP_WAIT_MS) {
            int64_t delay = wakeup - now;
            vTaskDelay(pdMS_TO_TICKS(delay > 0 ? delay : 1));
            continue;
        }
        /*
         * Tous les états sauf la Veille : veille légère, pour que toutes les
         * commandes réveillent, molette bas et appui compris
         * (docs/coreink.md, section 4).
         */
        power_sleep(wakeup, POWER_LIGHT_SLEEP);
    }
}
