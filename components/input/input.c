/*
 * Logique de saisie, sans matériel. Voir input.h.
 *
 * Correspondance des commandes (docs/EINK.md, section 10) :
 * molette haut / bas → globale plus / moins, en appui court ou long ;
 * bouton sous la molette (aussi bouton marche) → rappel suivant, sans
 * extinction au maintien (INK-71) ; appui sur la molette → acquitter ;
 * bouton au-dessus de l'écran → dernier programme (INK-72). Le relâchement
 * du dernier bouton est un événement (INK-61).
 */
#include "input.h"

#include "constants.h"

static bool has_long_press(input_button_t b)
{
    return b == BUTTON_UP || b == BUTTON_DOWN;
}

static input_type_t type_of(input_button_t b)
{
    switch (b) {
    case BUTTON_UP:
        return EV_TOTAL_PLUS;
    case BUTTON_DOWN:
        return EV_TOTAL_MINUS;
    case BUTTON_REMINDER:
        return EV_NEXT_REMINDER;
    case BUTTON_PROGRAM:
        return EV_LAST_PROGRAM;
    case BUTTON_PUSH:
    default:
        return EV_PUSH;
    }
}

void input_init(input_t *s)
{
    for (int i = 0; i < BUTTON_COUNT; i++) {
        s->buttons[i].raw = false;
        s->buttons[i].stable = false;
        s->buttons[i].change_ms = 0;
        s->buttons[i].next_long_press_ms = INT64_MAX;
        s->buttons[i].counted = false;
    }
    s->any_down = false;
}

static size_t emit(input_type_t type, bool long_press,
                   input_event_t *out, size_t n, size_t max)
{
    if (n < max) {
        out[n].type = type;
        out[n].long_press = long_press;
        return n + 1;
    }
    return n;
}

size_t input_process(input_t *s, int64_t now, uint32_t pressed,
                     input_event_t *out, size_t max)
{
    size_t n = 0;
    for (int i = 0; i < BUTTON_COUNT; i++) {
        input_button_state_t *b = &s->buttons[i];
        bool raw = (pressed & INPUT_MASK(i)) != 0;

        if (raw != b->raw) {
            b->raw = raw;
            b->change_ms = now;
        }

        /* Anti-rebond : l'état brut doit rester stable. */
        if (b->raw != b->stable &&
            now - b->change_ms >= CST_DEBOUNCE_MS) {
            b->stable = b->raw;
            if (b->stable) {
                /* Appui : un événement tout de suite. */
                b->counted = true;
                n = emit(type_of((input_button_t)i), false, out, n, max);
                if (has_long_press((input_button_t)i)) {
                    b->next_long_press_ms = now + CST_LONG_PRESS_MS;
                } else {
                    b->next_long_press_ms = INT64_MAX;
                }
            } else {
                b->next_long_press_ms = INT64_MAX;
                b->counted = false;
            }
        }

        /*
         * Appui long (REG-08) : passé le délai, un événement à chaque
         * lecture. Le rythme est celui de l'écran (INK-76) : la file
         * d'événements n'en garde qu'un en attente.
         */
        if (b->stable && now >= b->next_long_press_ms) {
            n = emit(type_of((input_button_t)i), true, out, n, max);
        }
    }

    /* INK-61 : relâchement du dernier bouton compté. */
    bool any_down = false;
    for (int i = 0; i < BUTTON_COUNT; i++) {
        any_down = any_down || (s->buttons[i].stable && s->buttons[i].counted);
    }
    if (s->any_down && !any_down) {
        n = emit(EV_RELEASED, false, out, n, max);
    }
    s->any_down = any_down;
    return n;
}

void input_ignore_until_release(input_t *s, input_button_t button)
{
    if (button >= BUTTON_COUNT) {
        return;
    }
    input_button_state_t *b = &s->buttons[button];
    b->raw = true;
    b->stable = true;
    b->counted = false;
    b->next_long_press_ms = INT64_MAX;
}

bool input_busy(const input_t *s)
{
    for (int i = 0; i < BUTTON_COUNT; i++) {
        const input_button_state_t *b = &s->buttons[i];
        if (b->raw || b->stable) {
            return true;
        }
    }
    return false;
}

int64_t input_next_wakeup(const input_t *s)
{
    int64_t t = INT64_MAX;
    for (int i = 0; i < BUTTON_COUNT; i++) {
        if (s->buttons[i].next_long_press_ms < t) {
            t = s->buttons[i].next_long_press_ms;
        }
    }
    return t;
}
