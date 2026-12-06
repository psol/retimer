/*
 * Commande de la minuterie (controller.h). Sans dépendance au matériel.
 */
#include "controller.h"

#include "adjust.h"

void controller_init(controller_t *c)
{
    c->revealing = false;
    c->revealed_type = EV_TOTAL_PLUS;
    c->shown_ms = 0;
}

static bool is_adjustment(input_type_t type)
{
    return type == EV_TOTAL_PLUS || type == EV_TOTAL_MINUS ||
           type == EV_NEXT_REMINDER;
}

controller_result_t controller_apply(controller_t *c, ktimer_t *m,
                                     const input_event_t *ev, int64_t now)
{
    controller_result_t r = {CONTROLLER_NONE, SIGNAL_NONE, 0, 0};
    ktimer_view_t view;
    ktimer_view(m, now, &view);

    /*
     * INK-14 : sur une minuterie en niveau partiel (dizaine ou minute), le
     * premier cran ne règle rien : il montre les secondes des deux
     * minuteries pour la rémanence du réglage (INK-12). C'est le niveau de
     * la minuterie réglée qui décide : la molette regarde la globale, le
     * bouton regarde le rappel. Un rappel à l'arrêt est en précis (INK-06) :
     * le bouton le règle tout de suite (INK-15). Pendant la rémanence, les
     * deux minuteries sont en précis : tout règle (INK-15).
     * Les répétitions de ce même appui, si la molette reste tenue, ne
     * règlent pas non plus (soirée 2, E18 : 44:02 devenait 44:00).
     */
    if (ev->type == EV_RELEASED || ev->type == EV_LAST_PROGRAM) {
        return r;
    }
    if (ev->repeat == 0) {
        c->revealing = false;
    } else if (c->revealing && ev->type == c->revealed_type) {
        return r;
    }
    ktimer_level_t level = ev->type == EV_NEXT_REMINDER ? view.reminder_level
                                                        : view.total_level;
    if (level != LEVEL_PRECISE && ev->repeat == 0 &&
        is_adjustment(ev->type)) {
        ktimer_reveal(m, now);
        c->revealing = true;
        c->revealed_type = ev->type;
        r.action = CONTROLLER_REVEALED;
        return r;
    }

    switch (ev->type) {
    case EV_TOTAL_PLUS:
    case EV_TOTAL_MINUS: {
        /* REG-01 : on part de la valeur affichée. */
        adjust_direction_t direction =
            ev->type == EV_TOTAL_PLUS ? ADJUST_UP : ADJUST_DOWN;
        r.before_ms = view.state == STATE_FINISHED ? 0 : view.total_ms;
        r.after_ms = adjust_total(r.before_ms, direction, ev->repeat);
        r.signals = ktimer_set_total(m, now, r.after_ms);
        r.action = CONTROLLER_ADJUSTED;
        break;
    }
    case EV_NEXT_REMINDER: {
        r.before_ms = view.state == STATE_FINISHED ? 0 : m->interval_ms;
        int64_t total = view.state == STATE_FINISHED ? 0 : view.total_ms;
        r.after_ms = adjust_next_reminder(r.before_ms, total);
        r.signals = ktimer_set_reminder(m, now, r.after_ms);
        r.action = CONTROLLER_ADJUSTED;
        break;
    }
    case EV_ACKNOWLEDGE:
        r.signals = ktimer_acknowledge(m, now);
        r.action = CONTROLLER_ACKNOWLEDGED;
        break;
    case EV_LAST_PROGRAM:
    case EV_RELEASED:
        /* Réalisés par la machine à états (étapes 3 et 6 de docs/PLAN.md). */
        break;
    }
    return r;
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

int64_t controller_next_wakeup(const controller_t *c, const ktimer_t *m,
                               int64_t input_wakeup)
{
    int64_t wakeup = ktimer_next_wakeup(m, c->shown_ms);
    return input_wakeup < wakeup ? input_wakeup : wakeup;
}
