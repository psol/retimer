/*
 * Traduction des commandes en événements abstraits (docs/EINK.md,
 * section 10) : anti-rebond et appui court ou long sur la molette.
 *
 * Deux parties :
 * - la logique (input.c), sans matériel, testée sur l'hôte : elle reçoit
 *   l'état des boutons et l'instant présent ;
 * - la lecture des boutons du CoreInk (input_coreink.c), seule dépendance au
 *   matériel, déclarée dans input_hw.h.
 */
#ifndef INPUT_H
#define INPUT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    BUTTON_UP = 0,   /* molette haut */
    BUTTON_PUSH,     /* appui sur la molette */
    BUTTON_DOWN,     /* molette bas */
    BUTTON_REMINDER, /* bouton sous la molette (bouton marche) */
    BUTTON_PROGRAM,  /* bouton au-dessus de l'écran (GPIO 5) */
    BUTTON_COUNT,
} input_button_t;

#define INPUT_MASK(b) (1u << (b))

typedef enum {
    EV_TOTAL_PLUS = 0, /* remplace CMD-01 */
    EV_TOTAL_MINUS,    /* remplace CMD-01 */
    EV_NEXT_REMINDER,  /* remplace CMD-02 */
    EV_PUSH,    /* CMD-03 */
    EV_LAST_PROGRAM,   /* P : dernier programme (INK-72, CMD-09) */
    EV_RELEASED,       /* plus aucun bouton enfoncé (INK-61) */
} input_type_t;

typedef struct {
    input_type_t type;
    /*
     * Faux pour l'appui court, signalé dès l'appui ; vrai pour l'appui long
     * sur la molette (REG-08), que `input` signale à chaque lecture tant qu'il
     * dure et que la file d'événements (event_queue.h) filtre (INK-76).
     */
    bool long_press;
} input_event_t;

typedef struct {
    bool raw;          /* dernier état lu */
    bool stable;       /* état après anti-rebond */
    int64_t change_ms; /* instant du dernier changement brut */
    int64_t next_long_press_ms;
    /*
     * Vrai si l'appui a produit une action : le relâchement d'un appui
     * ignoré (allumage) ne produit pas d'événement.
     */
    bool counted;
} input_button_state_t;

typedef struct {
    input_button_state_t buttons[BUTTON_COUNT];
    /* Un bouton compté était enfoncé au dernier appel (pour EV_RELEASED). */
    bool any_down;
} input_t;

void input_init(input_t *s);

/*
 * Traite l'état des boutons (masque INPUT_MASK des boutons enfoncés) à
 * l'instant donné. Chaque appui produit son action tout de suite (INK-61) ;
 * quand le dernier bouton compté est relâché, un seul EV_RELEASED suit : c'est
 * de lui que partent les délais (jauge, temps précis). Maintenir un bouton,
 * le bouton marche compris, n'a pas d'autre effet (INK-71). Écrit au plus max événements dans sortie et rend leur
 * nombre.
 */
size_t input_process(input_t *s, int64_t now, uint32_t pressed,
                     input_event_t *out, size_t max);

/*
 * Ignore un bouton déjà enfoncé jusqu'à son relâchement, sans événement :
 * à l'allumage, le bouton marche (qui est aussi celui du rappel) est souvent
 * encore tenu ; au réveil de la veille profonde, le bouton qui a réveillé la
 * carte réveille seulement (INK-68, controller_wake).
 */
void input_ignore_until_release(input_t *s, input_button_t button);

/* Vrai tant qu'un bouton est enfoncé ou qu'un changement est en attente. */
bool input_busy(const input_t *s);

/*
 * Instant où un appui devient long (dès lors, il est signalé à chaque
 * lecture), ou INT64_MAX.
 */
int64_t input_next_wakeup(const input_t *s);

#endif /* INPUT_H */
