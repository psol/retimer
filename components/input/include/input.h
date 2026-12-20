/*
 * Traduction des commandes en événements abstraits (docs/EINK.md,
 * section 10) : anti-rebond et répétition au maintien de la molette.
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

#include "adjust.h"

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
    EV_ACKNOWLEDGE,    /* CMD-03 */
    EV_LAST_PROGRAM,   /* P : dernier programme (INK-72, CMD-09) */
    EV_RELEASED,       /* plus aucun bouton enfoncé (INK-61) */
} input_type_t;

typedef struct {
    input_type_t type;
    /* 0 au premier cran d'un appui, puis 1, 2… pendant le maintien (REG-03). */
    uint32_t repeat;
} input_event_t;

typedef struct {
    bool raw;          /* dernier état lu */
    bool stable;       /* état après anti-rebond */
    int64_t change_ms; /* instant du dernier changement brut */
    int64_t next_repeat_ms;
    uint32_t repeat;
    /*
     * Vrai si l'appui a produit une action : le relâchement d'un appui
     * ignoré (allumage) ne produit pas d'événement.
     */
    bool counted;
} input_button_state_t;

typedef struct {
    input_button_state_t buttons[BUTTON_COUNT];
    /* Un bouton compté était enfoncé au dernier appel (pour EV_RELEASED). */
    bool held;
    /*
     * État de l'écran (INK-76), donné par input_display_begin/end : mise à
     * jour en cours, fin de la dernière, nombre de mises à jour commencées.
     */
    bool display_busy;
    int64_t display_end_ms;
    uint32_t display_updates;
    /* Mises à jour comptées et instant de la dernière répétition émise. */
    uint32_t repeat_updates;
    int64_t repeat_emit_ms;
    const adjust_profile_t *profile;
} input_t;

void input_init(input_t *s);

/*
 * Profil de répétition (délai de la première répétition, temps de lecture) ;
 * NULL : profil par défaut. Appeler après input_init.
 */
void input_set_profile(input_t *s, const adjust_profile_t *profile);

/*
 * INK-76 : `main` signale le début et la fin de chaque mise à jour de
 * l'écran (BUSY). Molette tenue, une répétition n'est émise que si l'écran
 * est libre, que la dernière mise à jour est finie depuis le temps de
 * lecture, et que la répétition précédente a été dessinée.
 */
void input_display_begin(input_t *s);
void input_display_end(input_t *s, int64_t now);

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
 * Instant à partir duquel la prochaine répétition peut partir, ou INT64_MAX
 * (elle attend en outre la fin de la mise à jour de l'écran).
 */
int64_t input_next_wakeup(const input_t *s);

#endif /* INPUT_H */
