/* Réglage des minuteries. Voir adjust.h. */
#include "adjust.h"

#include "constants.h"

static const adjust_profile_t DEFAULT_PROFILE = {
    .tiers = CST_TOTAL_TIERS,
    .acceleration = CST_ACCELERATION,
    .repeat_delay_ms = CST_REPEAT_DELAY_MS,
    .hold_read_ms = CST_HOLD_READ_MS,
};
static adjust_profile_t default_profile; /* complété au premier appel */
static const adjust_profile_t *current;

const adjust_profile_t *adjust_default_profile(void)
{
    default_profile = DEFAULT_PROFILE;
    default_profile.tier_count = CST_TOTAL_TIER_COUNT;
    default_profile.acceleration_count = CST_ACCELERATION_COUNT;
    return &default_profile;
}

void adjust_set_profile(const adjust_profile_t *profile)
{
    current = profile;
}

const adjust_profile_t *adjust_profile(void)
{
    return current != NULL ? current : adjust_default_profile();
}

/* REG-02 : pas selon la valeur de départ (CST-03). */
static int64_t step_for_value(int64_t value_ms)
{
    const adjust_profile_t *p = adjust_profile();
    int64_t step_size = p->tiers[0].step_ms;
    for (size_t i = 0; i < p->tier_count; i++) {
        if (value_ms >= p->tiers[i].threshold_ms) {
            step_size = p->tiers[i].step_ms;
        }
    }
    return step_size;
}

/* REG-03 : multiplicateur selon la durée du maintien (CST-04). */
static int64_t multiplier(uint32_t repeat)
{
    uint32_t mult = 1;
    const adjust_profile_t *p = adjust_profile();
    for (size_t i = 0; i < p->acceleration_count; i++) {
        if (repeat >= p->acceleration[i].from_repeat) {
            mult = p->acceleration[i].multiplier;
        }
    }
    return (int64_t)mult;
}

int64_t adjust_total_step(int64_t value_ms, adjust_direction_t direction,
                          uint32_t repeat)
{
    /*
     * En descendant, on prend le pas du palier situé sous la valeur : de
     * 1:00, on descend à 0:55 et non à 0:45.
     */
    int64_t start_value = (direction == ADJUST_DOWN) ? value_ms - 1 : value_ms;
    if (start_value < 0) {
        start_value = 0;
    }
    int64_t step_size = step_for_value(start_value) * multiplier(repeat);
    /* Profil D : pas rond minimal selon la durée du maintien. */
    const adjust_profile_t *p = adjust_profile();
    for (size_t i = 0; i < p->hold_floor_count; i++) {
        if (repeat >= p->hold_floors[i].from_repeat &&
            step_size < p->hold_floors[i].step_ms) {
            step_size = p->hold_floors[i].step_ms;
        }
    }
    return step_size;
}

/* Jalon strictement au-delà de value_ms dans le sens donné, ou 0 en dessous du premier. */
static int64_t milestone_beyond(const adjust_profile_t *p, int64_t value_ms,
                                adjust_direction_t direction)
{
    int64_t last = p->milestones[p->milestone_count - 1];
    int64_t tail = p->milestone_tail_ms;
    if (direction == ADJUST_UP) {
        for (size_t i = 0; i < p->milestone_count; i++) {
            if (p->milestones[i] > value_ms) {
                return p->milestones[i];
            }
        }
        return (value_ms / tail + 1) * tail; /* `last` est multiple de `tail` */
    }
    if (value_ms > last) {
        return ((value_ms + tail - 1) / tail - 1) * tail;
    }
    for (size_t i = p->milestone_count; i > 0; i--) {
        if (p->milestones[i - 1] < value_ms) {
            return p->milestones[i - 1];
        }
    }
    return 0;
}

int64_t adjust_total(int64_t value_ms, adjust_direction_t direction,
                     uint32_t repeat)
{
    if (value_ms < 0) {
        value_ms = 0;
    }
    /*
     * REG-01 : on part de la valeur affichée, arrondie à la seconde au-dessus
     * comme à l'écran. Sans cela, en cours de décompte, 29,85 s remontait à
     * 30 s au lieu de passer au cran suivant (soirée 1, C3).
     */
    value_ms = (value_ms + SECOND_MS - 1) / SECOND_MS * SECOND_MS;
    const adjust_profile_t *p = adjust_profile();
    int64_t step_size = adjust_total_step(value_ms, direction, repeat);
    int64_t updated;
    /*
     * Vers le bas, sous le premier jalon (ou sur lui), les pas du palier
     * reprennent : 0:50 descend par 5 s au lieu de tomber à 0 (essai du
     * 22/12/2026).
     */
    bool below_first_milestone = p->milestones != NULL &&
                                 direction == ADJUST_DOWN &&
                                 value_ms <= p->milestones[0];
    if (repeat == ADJUST_BONUS_REPEAT) {
        /* Profils F, G et H : saut de bonus_ms, dans le sens donné. */
        updated = value_ms + (direction == ADJUST_UP ? p->bonus_ms : -p->bonus_ms);
    } else if (p->milestones != NULL && p->milestone_count > 0 && repeat > 0 &&
        !below_first_milestone) {
        /* Molette tenue, profils à jalons : l'appui bref a déjà fait un pas. */
        updated = milestone_beyond(p, value_ms, direction);
    } else if (direction == ADJUST_UP) {
        /* Multiple du pas strictement supérieur (REG-01 : depuis l'affiché). */
        updated = (value_ms / step_size + 1) * step_size;
    } else {
        /* Multiple du pas strictement inférieur. */
        updated = ((value_ms + step_size - 1) / step_size - 1) * step_size;
    }

    /* ERR-06 : bornes. */
    if (updated > CST_TOTAL_MAX_MS) {
        updated = CST_TOTAL_MAX_MS;
    }
    if (updated < 0) {
        updated = 0;
    }
    /* PLG-01 : entre 0 et le minimum, on va au minimum ou à 0. */
    if (updated > 0 && updated < CST_TOTAL_MIN_MS) {
        updated = (direction == ADJUST_UP) ? CST_TOTAL_MIN_MS : 0;
    }
    return updated;
}

int64_t adjust_next_reminder(int64_t interval_ms, int64_t total_ms)
{
    for (size_t i = 0; i < CST_REMINDER_INTERVAL_COUNT; i++) {
        int64_t candidate = CST_REMINDER_INTERVALS_MS[i];
        if (total_ms > 0 && candidate >= total_ms) {
            break;
        }
        if (candidate > interval_ms) {
            return candidate;
        }
    }
    return 0; /* après le dernier : arrêt (ACQ-02) */
}

int64_t adjust_reminder_below(int64_t total_ms)
{
    int64_t best = 0;
    for (size_t i = 0; i < CST_REMINDER_INTERVAL_COUNT; i++) {
        if (CST_REMINDER_INTERVALS_MS[i] < total_ms) {
            best = CST_REMINDER_INTERVALS_MS[i];
        }
    }
    return best;
}

adjust_values_t adjust_apply(adjust_values_t in, adjust_action_t action,
                             uint32_t repeat)
{
    adjust_values_t out = in;

    if (action == ADJUST_TOTAL_UP || action == ADJUST_TOTAL_DOWN) {
        adjust_direction_t direction =
            action == ADJUST_TOTAL_UP ? ADJUST_UP : ADJUST_DOWN;
        out.total_ms = adjust_total(in.total_ms, direction, repeat);
        out.linked = false; /* INK-64 : retour à la règle normale */
        /* PLG-04, REG-05 : le rappel reste strictement sous la globale. */
        if (out.reminder_ms > 0 && out.reminder_ms >= out.total_ms) {
            out.reminder_ms = adjust_reminder_below(out.total_ms);
        }
        return out;
    }

    /* ADJUST_REMINDER */
    if (!in.linked && in.total_ms == 0 && in.reminder_ms == 0) {
        out.linked = true; /* INK-63 : départ du réglage lié */
    }
    if (out.linked) {
        /* La liste n'est pas limitée par la globale : c'est elle qui suit. */
        out.reminder_ms = adjust_next_reminder(in.reminder_ms, 0);
        out.total_ms = 2 * out.reminder_ms;
        if (out.reminder_ms == 0) {
            out.linked = false; /* après 60 min : retour à 00:00 / 00:00 */
        }
        return out;
    }
    /* INK-64 : depuis l'intervalle réglé, sous la globale. */
    out.reminder_ms = adjust_next_reminder(in.reminder_ms, in.total_ms);
    return out;
}

bool adjust_reminder_available(int64_t total_ms)
{
    return adjust_reminder_below(total_ms) > 0;
}
