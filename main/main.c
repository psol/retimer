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

#include "adjust.h"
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
#include "event_queue.h"
#include "input.h"
#include "input_hw.h"
#include "kitchen_timer.h"
#include "power.h"
#include "program_store_nvs.h"
#include "refresh_log.h"
#include "refresh_sequence.h"
#include "refresh_store_nvs.h"
#include "render.h"
#include "rtc_alarm.h"
#include "rtc_bus_i2c.h"
#include "signals.h"

static const char *TAG = "retimer";

/*
 * Ce qui survit à la veille profonde (mémoire RTC). ERR-09 : une coupure
 * d'alimentation efface tout, et la signature permet de le savoir.
 */
#define SIGNATURE 0x52544D52u /* « RTMR » */
typedef struct {
    uint32_t signature;
    ktimer_t timer;
    render_image_t displayed;
#ifdef RETIMER_TRIAL_PROFILES
    uint8_t trial_profile; /* profil de réglage d'essai (étape 4) : 0 = A */
#endif
} rtc_memory_t;

static RTC_DATA_ATTR rtc_memory_t rtc;

/*
 * Saisie : une tâche lit les boutons toutes les CST_INPUT_PERIOD_MS, y compris
 * pendant les mises à jour de l'écran (environ 330 ms, bloquantes), et met
 * les événements en file. Sans elle, un cran de molette donné pendant une
 * mise à jour était perdu : en Démarrage imminent, l'écran clignote et le
 * délai n'était pas relancé (DEM-03, essai du 23 novembre 2026).
 */
static input_t input;
static SemaphoreHandle_t input_lock;
/* Événements de saisie, filtrés (INK-76) ; protégés par input_lock. */
static event_queue_t input_queue;
static controller_t controller;
/* Choix partiel ou complet de l'écran (RAM ordinaire, INK-20, INK-21). */
static eink_refresh_t refresh;
/* L'écran attend BUSY en veille légère (docs/coreink.md, section 6). */
static bool input_settling(void);
/*
 * Veille légère pendant les mises à jour de l'écran (étape 1), sauf tant
 * que la saisie a besoin de lire les boutons (eink_wait.h).
 */
static const eink_config_t eink_config = {
    .sleep = power_light_sleep,
    .stay_awake = input_settling,
};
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
#ifdef RETIMER_TRIAL_PROFILES
    /* Étape 4 : P à ZÉRO choisit le profil de réglage, il ne va pas à la machine. */
    if (controller_trial_profile(&controller, &rtc.timer, ev, now,
                                 &rtc.trial_profile)) {
        ESP_LOGI(TAG, "profil %c",
                 adjust_trial_profile_letter(rtc.trial_profile));
        return SIGNAL_NONE;
    }
    int64_t before_ms = rtc.timer.total_ms;
#endif
    /* Trace pour les essais sur la carte. */
    if (ev->type == EV_LAST_PROGRAM) {
        ESP_LOGI(TAG, "P (dernier programme)");
    }
    controller_result_t r = controller_apply(&controller, &rtc.timer, ev, now);
    controller_save_program(&rtc.timer, r.signals, program_store); /* DEM-07 */
    if (r.before != r.after) {
        ESP_LOGI(TAG, "état %d -> %d", (int)r.before, (int)r.after);
    }
#ifdef RETIMER_TRIAL_PROFILES
    /* Journal des gestes : appui (repeat 0), répétition, relâchement. */
    if (ev->type == EV_RELEASED) {
        ESP_LOGI(TAG, "geste profil %c : relâchement, valeur réglée %lld ms",
                 adjust_trial_profile_letter(rtc.trial_profile),
                 (long long)rtc.timer.total_ms);
    } else {
        ESP_LOGI(TAG, "geste profil %c : action %d repeat %lu, %lld -> %lld ms",
                 adjust_trial_profile_letter(rtc.trial_profile),
                 (int)ev->type, (unsigned long)ev->repeat,
                 (long long)before_ms, (long long)rtc.timer.total_ms);
    }
#endif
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
    if (now - last_battery_measure < CST_BATTERY_PERIOD_MS) {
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
#ifdef RETIMER_TRIAL_PROFILES
        .trial_letter = adjust_trial_profile_letter(rtc.trial_profile),
#endif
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
        .idle = view.state == STATE_SLEEP,
        .dimmed = view.reminder_unavailable, /* INK-78 */
    };
    eink_update_t kind = eink_refresh_choose(&refresh, &frame);
    if (kind == EINK_FULL) {
        /* Le négatif est un second rendu (complet : négatif, puis image). */
        options.negative = true;
        render_draw(&negative, &view, &options);
    }
    eink_show(image.bytes, negative.bytes, kind);
    if (kind != EINK_NONE) {
#ifdef RETIMER_TRIAL_PROFILES
        ESP_LOGI(TAG, "affiché : %lld ms (état %d)", (long long)view.total_ms,
                 (int)view.state);
#endif
        /* INK-76 : le temps de lecture court depuis la fin du dessin. */
        xSemaphoreTake(input_lock, portMAX_DELAY);
        event_queue_hold_repeats(&input_queue, power_now_ms());
        xSemaphoreGive(input_lock);
    }
    rtc.displayed = image;
}

/*
 * INK-22 : arme l'alarme quotidienne de la BM8563 juste avant l'extinction,
 * et note l'événement (INK-23) ; séquence testée sur l'hôte
 * (refresh_sequence.h).
 */
static void arm_refresh(void)
{
    uint32_t mv = power_battery_mv();
    bool armed = refresh_on_power_off(rtc_bus, refresh_store, mv,
                                      CST_REFRESH_PERIOD_MIN);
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
        if (eink_init(NULL, &eink_config)) {
            eink_show(image.bytes, negative.bytes, EINK_FULL);
        }
        eink_sleep();
    }
    bool armed = refresh_after_wake(rtc_bus, refresh_store, woke, plan.refresh,
                                    mv, CST_REFRESH_PERIOD_MIN);
    ESP_LOGI(TAG, "alarme de 24 h %s", armed ? "réarmée" : "non réarmée");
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
        for (size_t i = 0; i < n; i++) {
            event_queue_push(&input_queue, evs[i]);
        }
        xSemaphoreGive(input_lock);
        vTaskDelay(pdMS_TO_TICKS(CST_INPUT_PERIOD_MS));
    }
}

/*
 * Une commande enfoncée, ou l'anti-rebond pas encore tranché : la tâche de
 * saisie doit lire les boutons à son pas, sans veille entre deux lectures.
 */
static bool input_settling(void)
{
    if (power_buttons_pressed()) {
        return true;
    }
    if (input_lock == NULL) {
        return false; /* pas encore de saisie (complet silencieux, INK-22) */
    }
    xSemaphoreTake(input_lock, portMAX_DELAY);
    bool busy = input_busy(&input);
    xSemaphoreGive(input_lock);
    return busy;
}

/* Un bouton tenu, ou des événements pas encore traités. */
static bool input_pending(void)
{
    xSemaphoreTake(input_lock, portMAX_DELAY);
    bool busy = input_busy(&input) || event_queue_pending(&input_queue);
    xSemaphoreGive(input_lock);
    return busy;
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
    if (!refresh_on_normal_boot(rtc_bus, refresh_store,
                                rtc_read_ok ? &rtc_status : NULL)) {
        ESP_LOGW(TAG, "BM8563 : alarme non désarmée");
    }
    refresh_store_nvs_print(); /* INK-23 : relire le journal sur la console */
    bool resumed = cause != BOOT_POWER_ON;
    if (!resumed) {
        /* ERR-09 : allumage ou coupure, on repart de ZÉRO. */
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
#ifdef RETIMER_TRIAL_PROFILES
    /* Le profil survit à la veille profonde ; un allumage repart de A. */
    adjust_set_profile(adjust_trial_profile(rtc.trial_profile));
    ESP_LOGI(TAG, "firmware d'essai : profil %c",
             adjust_trial_profile_letter(rtc.trial_profile));
#endif
    eink_refresh_init(&refresh);
    signals_init();
    input_hw_init();
    input_init(&input);
    if (!resumed) {
        /* Le bouton marche, qui sert aussi au rappel, est encore tenu. */
        input_ignore_until_release(&input, BUTTON_REMINDER);
    }
    eink_init(resumed ? rtc.displayed.bytes : NULL, &eink_config);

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
    event_queue_init(&input_queue, adjust_profile()->hold_read_ms);
    /* Priorité au-dessus de la boucle principale, qui attend l'écran. */
    xTaskCreate(input_task, "saisie", 3072, NULL, 5, NULL);

    for (;;) {
        int64_t now = power_now_ms();
        uint32_t signals = SIGNAL_NONE;

        xSemaphoreTake(input_lock, portMAX_DELAY);
        n = event_queue_pop(&input_queue, now, events, 8);
        xSemaphoreGive(input_lock);
        for (size_t i = 0; i < n; i++) {
            signals |= apply(&events[i], now);
        }
        n = 0;
        uint32_t due = ktimer_advance(&rtc.timer, now);
        controller_save_program(&rtc.timer, due, program_store); /* DEM-07 */
        signals |= due;
        /*
         * INK-74 : la sonnerie de rappel part au passage suivant l'alerte
         * (une seconde plus tard), avant le dessin partiel : le dessin
         * complet de l'alerte et la sonnerie ne s'additionnent plus.
         */
        signals = controller_defer_ring(&controller, signals, now);
        uint32_t deferred_ring = controller_due_ring(&controller, now);

        if (cause == BOOT_TIMER && rtc.timer.state == STATE_SLEEP) {
            /*
             * Réveil de la Veille avant l'arrêt (réveil un peu tôt) : l'écran
             * est figé (INK-68), il n'y a rien à redessiner, ni à mesurer.
             */
            controller_shown(&controller, now);
        } else {
            measure_battery(now);
            ring(deferred_ring);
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
            vTaskDelay(pdMS_TO_TICKS(CST_HELD_POLL_PERIOD_MS));
            continue;
        }

        /*
         * INK-74 : la sonnerie bloque la boucle plus d'une seconde ; sans
         * cela, le dessin en retard serait suivi d'un autre moins d'une
         * seconde plus tard (controller_coalesce).
         */
        controller_coalesce(&controller, &rtc.timer, power_now_ms());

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
        /* Pompes de charge de l'écran éteintes au calme (étape 2). */
        if (controller_display_rest(&controller, eink_powered(), now,
                                    &wakeup)) {
            eink_rest();
        }

        switch (controller_wait(rtc.timer.state, now, wakeup)) {
        case WAIT_AWAKE: {
            int64_t delay = wakeup - now;
            vTaskDelay(pdMS_TO_TICKS(delay > 0 ? delay : 1));
            break;
        }
        case WAIT_DEEP_SLEEP:
            /* INK-68 : écran figé avec la lune ; CST-12 réveille (ETA-29). */
            eink_sleep();
            power_sleep(wakeup, POWER_DEEP_SLEEP); /* ne revient pas */
            break;
        case WAIT_LIGHT_SLEEP:
            power_sleep(wakeup, POWER_LIGHT_SLEEP);
            break;
        }
    }
}
