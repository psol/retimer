/*
 * Réglage des minuteries : pas selon la valeur de départ et accélération
 * (REG-01 à REG-04, CST-03, CST-04), liste des intervalles de rappel
 * (docs/EINK.md, section 10).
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

/*
 * Profil de réglage : tout ce qui donne à la molette son toucher (pas,
 * accélération, délai avant la répétition, temps de lecture d'une valeur,
 * INK-76). Le profil par défaut reprend les tables de `constants` ; un autre
 * profil se donne à `adjust_set_profile` (et à `input_set_profile` pour les
 * deux délais) : les essais comparent ainsi plusieurs profils sans changer la
 * logique.
 */
/* Bouton qui ajoute `bonus_ms` pendant un réglage (profils F, G et H). */
typedef enum {
    ADJUST_BONUS_NONE = 0,
    ADJUST_BONUS_PROGRAM, /* F : P */
    ADJUST_BONUS_PUSH,    /* G : appui de la molette */
} adjust_bonus_button_t;

/*
 * `repeat` d'un cran qui ajoute `bonus_ms` à la globale au lieu d'un pas
 * (profils F et G) ; aucune molette n'atteint cette valeur.
 */
#define ADJUST_BONUS_REPEAT UINT32_MAX

typedef struct {
    const cst_tier_t *tiers;               /* pas selon la valeur (CST-03) */
    size_t tier_count;
    const cst_acceleration_t *acceleration; /* multiplicateur (CST-04) */
    size_t acceleration_count;
    int64_t repeat_delay_ms; /* appui bref ou long : délai de la 1re répétition */
    int64_t hold_read_ms;    /* temps de lecture d'une valeur (INK-76) */
    /*
     * Molette tenue, profils d'essai (étape 4), tous facultatifs (NULL, 0) :
     * - jalons : à partir de la première répétition, la globale passe au
     *   jalon strictement au-delà de la valeur affichée, dans le sens du
     *   geste ; au-delà du dernier, un jalon tous les `milestone_tail_ms` ;
     * - pas minimal selon la durée du maintien (profil D).
     */
    const int64_t *milestones; /* croissants */
    size_t milestone_count;
    int64_t milestone_tail_ms;
    const cst_hold_floor_t *hold_floors;
    size_t hold_floor_count;
    /* Profils F et G : un bouton ajoute bonus_ms (ADJUST_BONUS_REPEAT). */
    adjust_bonus_button_t bonus_button;
    int64_t bonus_ms;
    /* Profil H : le bonus suit le sens du dernier geste de molette (+ ou −). */
    bool bonus_follows_direction;
} adjust_profile_t;

/*
 * Profils du firmware d'essai (RETIMER_TRIAL_PROFILES) : A, B, C, E (jalons) et
 * D (pas ronds). Toujours compilés, pour les tests sur l'hôte.
 */
size_t adjust_trial_profile_count(void);
const adjust_profile_t *adjust_trial_profile(size_t index);
char adjust_trial_profile_letter(size_t index);

/* Profil par défaut : CST_TOTAL_TIERS, CST_ACCELERATION, CST_REPEAT_DELAY_MS,
 * CST_HOLD_READ_MS. */
const adjust_profile_t *adjust_default_profile(void);

/* Profil en vigueur ; NULL rétablit le profil par défaut. */
void adjust_set_profile(const adjust_profile_t *profile);
const adjust_profile_t *adjust_profile(void);

typedef enum {
    ADJUST_DOWN = -1,
    ADJUST_UP = 1,
} adjust_direction_t;

/*
 * Pas d'un cran de la minuterie globale, partant de value_ms, dans le sens
 * donné, à la répétition donnée (0 = premier cran d'un appui, puis 1, 2…
 * pendant le maintien). Implémente REG-02 et REG-03.
 */
int64_t adjust_total_step(int64_t value_ms, adjust_direction_t direction,
                          uint32_t repeat);

/*
 * Nouvelle valeur de la minuterie globale après un cran (REG-01 : on part de
 * la valeur affichée). La valeur est alignée sur le pas, bornée à
 * [0, CST_TOTAL_MAX_MS] (ERR-06), et ne prend jamais une valeur entre 0 et
 * CST_TOTAL_MIN_MS exclus (PLG-01).
 */
int64_t adjust_total(int64_t value_ms, adjust_direction_t direction,
                     uint32_t repeat);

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
 * `repeat` : répétition de la molette (REG-03), sans effet pour R.
 *
 * Règles :
 * - G+ et G− règlent la globale et font sortir du réglage lié ; si le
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
                             uint32_t repeat);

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
