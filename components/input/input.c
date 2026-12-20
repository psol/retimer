/*
 * Logique de saisie, sans matériel. Voir input.h.
 *
 * Correspondance des commandes (docs/EINK.md, section 10) :
 * molette haut / bas → globale plus / moins, avec répétition au maintien ;
 * bouton sous la molette (aussi bouton marche) → rappel suivant, sans
 * extinction au maintien (INK-71) ; appui sur la molette → acquitter ;
 * bouton au-dessus de l'écran → dernier programme (INK-72). Le relâchement
 * du dernier bouton est un événement (INK-61).
 */
#include "input.h"

#include "constants.h"

static bool repeated(input_button_t b)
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
        return EV_ACKNOWLEDGE;
    }
}

void input_init(input_t *s)
{
    for (int i = 0; i < BUTTON_COUNT; i++) {
        s->buttons[i].raw = false;
        s->buttons[i].stable = false;
        s->buttons[i].change_ms = 0;
        s->buttons[i].next_repeat_ms = INT64_MAX;
        s->buttons[i].repeat = 0;
        s->buttons[i].counted = false;
    }
    s->held = false;
    s->display_busy = false;
    s->display_end_ms = INT64_MIN / 2;
    s->display_updates = 0;
    s->repeat_updates = 0;
    s->repeat_emit_ms = INT64_MIN / 2;
    s->profile = NULL;
}

static const adjust_profile_t *profile_of(const input_t *s)
{
    return s->profile != NULL ? s->profile : adjust_default_profile();
}

void input_set_profile(input_t *s, const adjust_profile_t *profile)
{
    s->profile = profile;
}

void input_display_begin(input_t *s)
{
    s->display_busy = true;
    s->display_updates++;
}

void input_display_end(input_t *s, int64_t now)
{
    s->display_busy = false;
    s->display_end_ms = now;
}

/*
 * INK-76 : la répétition suivante attend que l'écran soit libre, que la
 * dernière mise à jour soit finie depuis le temps de lecture, et que la
 * répétition précédente ait été dessinée (ou, faute de mise à jour,
 * CST_HOLD_STALL_MS).
 */
static bool display_allows_repeat(const input_t *s, int64_t now)
{
    if (s->display_busy) {
        return false;
    }
    if (s->display_updates == s->repeat_updates &&
        now - s->repeat_emit_ms < CST_HOLD_STALL_MS) {
        return false; /* la répétition précédente n'est pas encore dessinée */
    }
    return now - s->display_end_ms >= profile_of(s)->hold_read_ms;
}

static size_t emit(input_type_t type, uint32_t repeat,
                   input_event_t *out, size_t n, size_t max)
{
    if (n < max) {
        out[n].type = type;
        out[n].repeat = repeat;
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
                b->repeat = 0;
                b->counted = true;
                n = emit(type_of((input_button_t)i), 0, out, n, max);
                if (repeated((input_button_t)i)) {
                    b->next_repeat_ms =
                        now + profile_of(s)->repeat_delay_ms;
                } else {
                    b->next_repeat_ms = INT64_MAX;
                }
            } else {
                b->next_repeat_ms = INT64_MAX;
                b->counted = false;
            }
        }

        /*
         * Répétition au maintien (REG-03), au rythme de l'écran (INK-76) :
         * elle reste due (next_repeat_ms ne bouge pas) tant que l'écran ne
         * la permet pas, et sa suivante ne part qu'après son dessin.
         */
        if (b->stable && now >= b->next_repeat_ms &&
            display_allows_repeat(s, now)) {
            b->repeat++;
            n = emit(type_of((input_button_t)i), b->repeat, out, n,
                     max);
            s->repeat_updates = s->display_updates;
            s->repeat_emit_ms = now;
        }
    }

    /* INK-61 : relâchement du dernier bouton compté. */
    bool held = false;
    for (int i = 0; i < BUTTON_COUNT; i++) {
        held = held || (s->buttons[i].stable && s->buttons[i].counted);
    }
    if (s->held && !held) {
        n = emit(EV_RELEASED, 0, out, n, max);
    }
    s->held = held;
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
    b->repeat = 0;
    b->counted = false;
    b->next_repeat_ms = INT64_MAX;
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
        if (s->buttons[i].next_repeat_ms < t) {
            t = s->buttons[i].next_repeat_ms;
        }
    }
    return t;
}
