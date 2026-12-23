/*
 * Commande de la minuterie (controller.h). Sans dépendance au matériel.
 */
#include "controller.h"

#include "adjust.h"

void controller_init(controller_t *c)
{
    c->shown_ms = 0;
    c->set_since_shown = false;
    c->gauge_lag = false;
    c->input_ms = 0;
    c->input_seen = false;
    c->ring_pending = SIGNAL_NONE;
    c->ring_at_ms = 0;
    c->last_turn_down = false;
}

/* Action abstraite de la saisie → événement de la machine. */
static ktimer_event_t to_event(input_type_t type)
{
    switch (type) {
    case EV_TOTAL_PLUS:
        return KEV_TOTAL_UP;
    case EV_TOTAL_MINUS:
        return KEV_TOTAL_DOWN;
    case EV_NEXT_REMINDER:
        return KEV_REMINDER;
    case EV_ACKNOWLEDGE:
        return KEV_ACKNOWLEDGE;
    case EV_LAST_PROGRAM:
        return KEV_PROGRAM;
    case EV_RELEASED:
        break;
    }
    return KEV_RELEASED;
}

/*
 * Profils F et G du firmware d'essai : pendant un réglage ou son démarrage
 * (RÉGLAGE, DÉMARRAGE, et leurs formes liées), le bouton du profil (P ou
 * l'appui de la molette) vaut un cran de globale de `bonus_ms`. Ailleurs, le
 * bouton garde son rôle (dernier programme, acquittement).
 */
static bool bonus_event(const controller_t *c, const ktimer_t *m,
                        const input_event_t *ev, input_event_t *out)
{
    const adjust_profile_t *p = adjust_profile();
    if (p->bonus_button == ADJUST_BONUS_NONE) {
        return false;
    }
    input_type_t button = p->bonus_button == ADJUST_BONUS_PROGRAM
                              ? EV_LAST_PROGRAM
                              : EV_ACKNOWLEDGE;
    bool setting = m->state == STATE_SETTING || m->state == STATE_STARTING ||
                   m->state == STATE_LINKED_SETTING ||
                   m->state == STATE_LINKED_STARTING;
    if (ev->type != button || !setting) {
        return false;
    }
    out->type = p->bonus_follows_direction && c->last_turn_down
                    ? EV_TOTAL_MINUS
                    : EV_TOTAL_PLUS;
    out->repeat = ADJUST_BONUS_REPEAT;
    return true;
}

controller_result_t controller_apply(controller_t *c, ktimer_t *m,
                                     const input_event_t *ev, int64_t now)
{
    controller_result_t r = {SIGNAL_NONE, m->state, m->state};
    c->input_ms = now;
    c->input_seen = true;
    c->ring_pending = SIGNAL_NONE; /* un geste annule la sonnerie en attente */
    input_event_t bonus;
    if (bonus_event(c, m, ev, &bonus)) {
        ev = &bonus;
    } else if (ev->type == EV_TOTAL_PLUS || ev->type == EV_TOTAL_MINUS) {
        c->last_turn_down = ev->type == EV_TOTAL_MINUS;
    }
    r.signals = ktimer_event(m, now, to_event(ev->type), ev->repeat);
    r.after = m->state;
    if (r.after == STATE_SETTING || r.after == STATE_LINKED_SETTING) {
        c->set_since_shown = true;
        c->gauge_lag = false;
    }
    return r;
}

bool controller_trial_profile(controller_t *c, const ktimer_t *m,
                              const input_event_t *ev, int64_t now,
                              uint8_t *profile)
{
    if (ev->type != EV_LAST_PROGRAM || m->state != STATE_ZERO) {
        return false;
    }
    size_t count = adjust_trial_profile_count();
    *profile = (uint8_t)((*profile + 1) % count);
    adjust_set_profile(adjust_trial_profile(*profile));
    /* Un geste comme un autre : il retarde la veille et annule une sonnerie. */
    c->input_ms = now;
    c->input_seen = true;
    c->ring_pending = SIGNAL_NONE;
    return true;
}

bool controller_wake(controller_t *c, ktimer_t *m, uint32_t wake_button,
                     int64_t now, controller_result_t *result)
{
    input_event_t ev;
    ev.repeat = 0;
    if (wake_button & INPUT_MASK(BUTTON_UP)) {
        ev.type = EV_TOTAL_PLUS;
    } else if (wake_button & INPUT_MASK(BUTTON_REMINDER)) {
        ev.type = EV_NEXT_REMINDER;
    } else {
        return false;
    }
    /* INK-68 : la table de la VEILLE sait seulement réveiller (G+ et R). */
    *result = controller_apply(c, m, &ev, now);
    return true;
}

void controller_mask_gauge(controller_t *c, ktimer_view_t *view)
{
    if (c->set_since_shown) {
        /* INK-62 : réglage non montré (appui plus bref qu'une mise à jour) :
         * la jauge n'est pas dessinée, elle reviendra vide une seconde plus
         * tard puis suivra avec une seconde de retard. */
        c->gauge_lag = view->gauge_shown;
        view->gauge_shown = false;
    } else if (c->gauge_lag && view->gauge_shown && view->gauge_filled > 0) {
        view->gauge_filled--;
    }
    c->set_since_shown = false;
}

void controller_load_program(ktimer_t *m, const program_store_t *store)
{
    int64_t total_ms = 0, interval_ms = 0;
    if (store->load(store->ctx, &total_ms, &interval_ms)) {
        ktimer_set_program(m, total_ms, interval_ms);
    }
}

void controller_save_program(const ktimer_t *m, uint32_t signals,
                             const program_store_t *store)
{
    if ((signals & SIGNAL_PROGRAM_CHANGED) && m->program_valid) {
        store->save(store->ctx, m->program_total_ms, m->program_interval_ms);
    }
}

const cst_note_t *controller_ring(uint32_t signals, size_t *count)
{
    if (signals & SIGNAL_END_RING) {
        *count = CST_END_RING_NOTE_COUNT;
        return CST_END_RING;
    }
    if (signals & SIGNAL_REMINDER_RING) {
        *count = CST_REMINDER_RING_NOTE_COUNT;
        return CST_REMINDER_RING;
    }
    *count = 0;
    return NULL;
}

/* Niveau sans hystérésis : `margin` s'ajoute à chaque seuil. */
static battery_level_t battery_level_above(uint32_t mv, uint32_t margin)
{
    if (mv >= CST_BATTERY_66_MV + margin) {
        return BATTERY_FULL;
    }
    if (mv >= CST_BATTERY_33_MV + margin) {
        return BATTERY_66;
    }
    if (mv >= CST_BATTERY_10_MV + margin) {
        return BATTERY_33;
    }
    return BATTERY_LOW;
}

battery_level_t controller_battery_level(battery_level_t previous,
                                         uint32_t battery_mv)
{
    if (battery_mv == 0) {
        return BATTERY_UNKNOWN;
    }
    battery_level_t down = battery_level_above(battery_mv, 0);
    if (previous == BATTERY_UNKNOWN || down < previous) {
        return down;
    }
    /*
     * Pour remonter, il faut dépasser le seuil plus l'hystérésis ; sinon on
     * garde le niveau affiché. Sur USB, la mesure lit la tension de charge
     * et l'icône remonte comme la batterie.
     */
    battery_level_t up = battery_level_above(battery_mv,
                                             CST_BATTERY_HYSTERESIS_MV);
    return up > previous ? up : previous;
}

void controller_shown(controller_t *c, int64_t shown_ms)
{
    c->shown_ms = shown_ms;
}

uint32_t controller_defer_ring(controller_t *c, uint32_t signals, int64_t now)
{
    if ((signals & SIGNAL_REMINDER_RING) && !(signals & SIGNAL_END_RING)) {
        c->ring_pending = SIGNAL_REMINDER_RING;
        c->ring_at_ms = now + SECOND_MS;
        signals &= ~(uint32_t)SIGNAL_REMINDER_RING;
    }
    return signals;
}

uint32_t controller_due_ring(controller_t *c, int64_t now)
{
    if (c->ring_pending != SIGNAL_NONE && now >= c->ring_at_ms) {
        uint32_t due = c->ring_pending;
        c->ring_pending = SIGNAL_NONE;
        return due;
    }
    return SIGNAL_NONE;
}

bool controller_coalesce(controller_t *c, const ktimer_t *m, int64_t now)
{
    int64_t first = ktimer_next_wakeup(m, c->shown_ms);
    if (first == KTIMER_NEVER || first > now) {
        return false; /* rien en retard */
    }
    if (now - first <= CST_COALESCE_LATE_MS) {
        return false; /* à peine en retard : on affiche cette seconde */
    }
    int64_t second = ktimer_next_wakeup(m, now);
    if (second == KTIMER_NEVER || second - first > SECOND_MS) {
        return false; /* changement isolé : on le dessine (essai J2) */
    }
    c->shown_ms = now;
    return true;
}

int64_t controller_next_wakeup(const controller_t *c, const ktimer_t *m,
                               int64_t input_wakeup)
{
    int64_t wakeup = ktimer_next_wakeup(m, c->shown_ms);
    if (c->ring_pending != SIGNAL_NONE && c->ring_at_ms < wakeup) {
        wakeup = c->ring_at_ms; /* sonnerie différée (INK-74) */
    }
    return input_wakeup < wakeup ? input_wakeup : wakeup;
}

controller_wait_t controller_wait(ktimer_state_t state, int64_t now,
                                  int64_t wakeup)
{
    if (wakeup - now < CST_MIN_SLEEP_MS) {
        return WAIT_AWAKE;
    }
    return state == STATE_SLEEP ? WAIT_DEEP_SLEEP : WAIT_LIGHT_SLEEP;
}

bool controller_display_rest(const controller_t *c, bool display_on,
                             int64_t now, int64_t *wakeup)
{
    if (!display_on) {
        return false;
    }
    if (!c->input_seen) {
        return true;
    }
    int64_t rest_at = c->input_ms + CST_DISPLAY_REST_DELAY_MS;
    if (now >= rest_at) {
        return true;
    }
    if (rest_at < *wakeup) {
        *wakeup = rest_at;
    }
    return false;
}
