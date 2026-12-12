/*
 * Mises en place des tests de la machine : elles posent un état directement,
 * sans passer par les gestes, pour que les tests des autres composants (rendu,
 * rafraîchissement, commande) ne dépendent pas des détails du réglage. Les
 * tests de la machine elle-même (test_kitchen_timer.c) passent par les gestes.
 */
#ifndef FIXTURES_H
#define FIXTURES_H

#include "constants.h"
#include "kitchen_timer.h"

/* DÉMARRAGE : valeurs réglées, relâchées à `now` (la jauge part de là). */
static inline void fixture_starting(ktimer_t *m, int64_t now, int64_t total,
                                    int64_t reminder)
{
    ktimer_init(m);
    m->state = STATE_STARTING;
    m->total_ms = total;
    m->interval_ms = reminder;
    m->last_action_ms = now;
    m->limit_ms = now + CST_START_DELAY_MS;
}

/* RÉGLAGE : un bouton est tenu, valeurs en cours de réglage. */
static inline void fixture_setting(ktimer_t *m, int64_t total,
                                   int64_t reminder)
{
    ktimer_init(m);
    m->state = STATE_SETTING;
    m->total_ms = total;
    m->interval_ms = reminder;
}

/*
 * Décompte parti à l'instant de départ rendu (DÉCOMPTE PRÉCIS), après le délai
 * de démarrage compté depuis `t0`.
 */
static inline int64_t fixture_countdown(ktimer_t *m, int64_t t0,
                                        int64_t total, int64_t reminder)
{
    fixture_starting(m, t0, total, reminder);
    int64_t start = t0 + CST_START_DELAY_MS;
    ktimer_advance(m, start);
    return start;
}

#endif /* FIXTURES_H */
