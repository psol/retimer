/*
 * Réglage des minuteries : pas selon la valeur de départ (REG-01, REG-02,
 * CST-03), jalons de la molette tenue (REG-08, CST-13), liste des
 * intervalles de rappel (docs/EINK.md, section 10).
 *
 * Fonctions pures : elles calculent une nouvelle valeur à partir de la
 * valeur affichée, sans rien savoir de la minuterie ni du matériel.
 */
#ifndef ADJUST_H
#define ADJUST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "constants.h"

typedef enum {
    ADJUST_DOWN = -1,
    ADJUST_UP = 1,
} adjust_direction_t;

/*
 * Pas d'un appui court, partant de value_ms, dans le sens donné (REG-02).
 */
int64_t adjust_total_step(int64_t value_ms, adjust_direction_t direction);

/*
 * Nouvelle valeur de la minuterie globale après un cran (REG-01 : on part de
 * la valeur affichée). Appui court (`long_press` faux) : multiple suivant du pas
 * (REG-02). Appui long : jalon strictement au-delà (REG-08). La valeur est
 * bornée à [0, CST_TOTAL_MAX_MS] (ERR-06) et ne prend jamais une valeur entre
 * 0 et CST_TOTAL_MIN_MS exclus (PLG-01).
 */
int64_t adjust_total(int64_t value_ms, adjust_direction_t direction,
                     bool long_press);

/*
 * REG-09 : la globale plus ou moins CST_PUSH_JUMP_MS, depuis la valeur
 * affichée, avec les mêmes bornes que adjust_total.
 */
int64_t adjust_total_jump(int64_t value_ms, adjust_direction_t direction);

/*
 * Intervalle de rappel suivant dans CST_REMINDER_INTERVALS_MS : le premier
 * strictement supérieur à interval_ms, ou 0 (« arrêt ») après le dernier.
 * Si total_ms est positif, la liste s'arrête aux intervalles strictement
 * inférieurs à total_ms : un rappel qui ne sonnerait qu'après la fin ne sert
 * à rien (retour de Benoît, soirée 2). total_ms = 0 : pas de limite.
 */
int64_t adjust_next_reminder(int64_t interval_ms, int64_t total_ms);

/*
 * Filtre de cohérence entre le rappel et la globale (PLG-04, REG-05,
 * INK-63, INK-64). C'est le seul endroit qui lie les deux valeurs : une
 * fonction pure, qui rend les deux valeurs corrigées.
 */
typedef enum {
    ADJUST_TOTAL_UP,   /* G+ */
    ADJUST_TOTAL_DOWN, /* G− */
    ADJUST_TOTAL_JUMP_UP,   /* M : saut de CST-13 (REG-09) */
    ADJUST_TOTAL_JUMP_DOWN,
    ADJUST_REMINDER,   /* R : intervalle suivant de la liste */
} adjust_action_t;

typedef struct {
    int64_t total_ms;    /* globale réglée */
    int64_t reminder_ms; /* intervalle de rappel réglé, non le temps restant */
    bool linked;         /* réglage lié en cours (INK-63) */
} adjust_values_t;

/*
 * Applique une action de réglage.
 *
 * `in` : les valeurs réglées et l'état du réglage lié. Le rappel est
 * l'intervalle réglé, jamais le temps restant (INK-64).
 * `long_press` : appui long sur la molette (REG-08), sans effet pour R.
 *
 * Règles :
 * - G+, G− et les sauts de M règlent la globale et font sortir du réglage lié ; si le
 *   rappel n'est plus strictement inférieur à la globale, il prend la plus
 *   grande valeur de la liste encore inférieure, ou 0 (PLG-04, REG-05) ;
 * - R, hors réglage lié, passe à l'intervalle qui suit celui réglé, parmi
 *   les valeurs inférieures à la globale, puis à l'arrêt ; la globale ne
 *   change pas (INK-64) ;
 * - R depuis 00:00 / 00:00 (ZÉRO, seul point d'entrée) commence le réglage lié, où le rappel monte dans
 *   la liste et la globale vaut deux fois le rappel ; après le dernier
 *   intervalle (60 min), l'appui suivant remet tout à 00:00 et le réglage
 *   lié se termine (INK-63).
 */
adjust_values_t adjust_apply(adjust_values_t in, adjust_action_t action,
                             bool long_press);

/*
 * Plus grande valeur de la liste du rappel strictement inférieure à
 * total_ms, ou 0 s'il n'y en a pas (REG-05).
 */
int64_t adjust_reminder_below(int64_t total_ms);

/*
 * REG-07 : vrai si la liste du rappel offre au moins un intervalle
 * réglable sous cette globale (strictement inférieur, PLG-04) ; faux quand
 * la globale vaut le plus petit intervalle ou moins, donc 1 min ou moins.
 */
bool adjust_reminder_available(int64_t total_ms);

#endif /* ADJUST_H */
