/* Réglage des minuteries. Voir adjust.h. */
#include "adjust.h"

#include "constants.h"

/*
 * Pas de la ligne qui contient la valeur de départ. En descendant, on prend
 * la ligne située sous la valeur : de 1:00, on descend à 0:55 et non à 0:30.
 */
static int64_t step_in(const cst_tier_t *tiers, size_t count, int64_t value_ms,
                       adjust_direction_t direction)
{
    int64_t start_value = (direction == ADJUST_DOWN) ? value_ms - 1 : value_ms;
    int64_t step_size = tiers[0].step_ms;
    for (size_t i = 0; i < count; i++) {
        if (start_value >= tiers[i].threshold_ms) {
            step_size = tiers[i].step_ms;
        }
    }
    return step_size;
}

/*
 * REG-01 : on part de la valeur affichée, arrondie à la seconde au-dessus
 * comme à l'écran. Sans cela, en cours de décompte, 29,85 s remontait à 30 s
 * au lieu de passer au cran suivant (soirée 1, C3).
 */
static int64_t displayed_value(int64_t value_ms)
{
    if (value_ms < 0) {
        return 0;
    }
    return (value_ms + SECOND_MS - 1) / SECOND_MS * SECOND_MS;
}

/*
 * ERR-06 : bornes. PLG-01 : entre 0 et le minimum, on va au minimum en
 * montant, à 0 en descendant.
 */
static int64_t bounded(int64_t value_ms, adjust_direction_t direction)
{
    if (value_ms > CST_TOTAL_MAX_MS) {
        return CST_TOTAL_MAX_MS;
    }
    if (value_ms <= 0) {
        return 0;
    }
    if (value_ms < CST_TOTAL_MIN_MS) {
        return direction == ADJUST_UP ? CST_TOTAL_MIN_MS : 0;
    }
    return value_ms;
}

int64_t adjust_total_step(int64_t value_ms, adjust_direction_t direction)
{
    return step_in(CST_TOTAL_TIERS, CST_TOTAL_TIER_COUNT, value_ms, direction);
}

int64_t adjust_total(int64_t value_ms, adjust_direction_t direction,
                     bool long_press)
{
    value_ms = displayed_value(value_ms);
    /*
     * REG-08 : appui long, on passe de jalon en jalon, sauf en descendant
     * depuis le premier jalon ou au-dessous (0:25 descend à 0:20, pas à 0).
     */
    bool milestones =
        long_press && !(direction == ADJUST_DOWN &&
                  value_ms <= CST_TOTAL_MILESTONES[0].step_ms);
    int64_t step_size =
        milestones ? step_in(CST_TOTAL_MILESTONES, CST_TOTAL_MILESTONE_COUNT,
                             value_ms, direction)
                   : adjust_total_step(value_ms, direction);
    /* Multiple du pas strictement au-delà de la valeur, dans le sens voulu. */
    int64_t updated = direction == ADJUST_UP
                          ? (value_ms / step_size + 1) * step_size
                          : ((value_ms + step_size - 1) / step_size - 1) *
                                step_size;
    return bounded(updated, direction);
}

int64_t adjust_total_jump(int64_t value_ms, adjust_direction_t direction)
{
    int64_t jump = direction == ADJUST_UP ? CST_PUSH_JUMP_MS : -CST_PUSH_JUMP_MS;
    return bounded(displayed_value(value_ms) + jump, direction);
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
                             bool long_press)
{
    adjust_values_t out = in;

    if (action != ADJUST_REMINDER) {
        adjust_direction_t direction =
            (action == ADJUST_TOTAL_UP || action == ADJUST_TOTAL_JUMP_UP)
                ? ADJUST_UP
                : ADJUST_DOWN;
        out.total_ms =
            (action == ADJUST_TOTAL_JUMP_UP || action == ADJUST_TOTAL_JUMP_DOWN)
                ? adjust_total_jump(in.total_ms, direction)
                : adjust_total(in.total_ms, direction, long_press);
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
