/* Valeurs des tables de constantes (GEN-06). Voir constants.h. */
#include "constants.h"

#define COUNT_OF(t) (sizeof(t) / sizeof((t)[0]))

/*
 * CST-03 : 5 s à partir de 0, 5 min à partir de 2 h (REG-02).
 * Paliers intermédiaires : valeurs de départ, à régler en essai.
 */
const cst_tier_t CST_TOTAL_TIERS[] = {
    {0, 5 * SECOND_MS},
    {1 * MINUTE_MS, 15 * SECOND_MS},
    {5 * MINUTE_MS, 30 * SECOND_MS},
    {20 * MINUTE_MS, 1 * MINUTE_MS},
    {1 * HOUR_MS, 2 * MINUTE_MS},
    {2 * HOUR_MS, 5 * MINUTE_MS},
};
const size_t CST_TOTAL_TIER_COUNT = COUNT_OF(CST_TOTAL_TIERS);

/* Étape 4 : pas des profils d'essai (constants.h). */
const cst_tier_t CST_TRIAL_TIERS[] = {
    {0, 5 * SECOND_MS},
    {1 * MINUTE_MS, 30 * SECOND_MS},
    {5 * MINUTE_MS, 1 * MINUTE_MS},
};
const size_t CST_TRIAL_TIER_COUNT = COUNT_OF(CST_TRIAL_TIERS);
const cst_acceleration_t CST_TRIAL_NO_ACCELERATION[] = {{0, 1}};
const size_t CST_TRIAL_NO_ACCELERATION_COUNT = COUNT_OF(CST_TRIAL_NO_ACCELERATION);

/* A : les durées de cuisson les plus fréquentes (étude des recettes). */
const int64_t CST_MILESTONES_A_MS[] = {
    1 * MINUTE_MS,  2 * MINUTE_MS,  3 * MINUTE_MS,  4 * MINUTE_MS,
    5 * MINUTE_MS,  8 * MINUTE_MS,  10 * MINUTE_MS, 15 * MINUTE_MS,
    20 * MINUTE_MS, 25 * MINUTE_MS, 30 * MINUTE_MS, 40 * MINUTE_MS,
    45 * MINUTE_MS, 60 * MINUTE_MS, 75 * MINUTE_MS, 90 * MINUTE_MS,
    120 * MINUTE_MS, 150 * MINUTE_MS, 180 * MINUTE_MS,
};
const size_t CST_MILESTONES_A_COUNT = COUNT_OF(CST_MILESTONES_A_MS);

/* B : A, avec les temps des paquets de pâtes (6, 7, 9, 11, 14 min). */
const int64_t CST_MILESTONES_B_MS[] = {
    1 * MINUTE_MS,  2 * MINUTE_MS,  3 * MINUTE_MS,  4 * MINUTE_MS,
    5 * MINUTE_MS,  6 * MINUTE_MS,  7 * MINUTE_MS,  8 * MINUTE_MS,
    9 * MINUTE_MS,  10 * MINUTE_MS, 11 * MINUTE_MS, 14 * MINUTE_MS,
    15 * MINUTE_MS, 20 * MINUTE_MS, 25 * MINUTE_MS, 30 * MINUTE_MS,
    40 * MINUTE_MS, 45 * MINUTE_MS, 60 * MINUTE_MS, 75 * MINUTE_MS,
    90 * MINUTE_MS, 120 * MINUTE_MS, 150 * MINUTE_MS, 180 * MINUTE_MS,
};
const size_t CST_MILESTONES_B_COUNT = COUNT_OF(CST_MILESTONES_B_MS);

/* C : chaque minute jusqu'à 15 min, chaque 5 min jusqu'à 1 h, chaque quart d'heure jusqu'à 3 h. */
const int64_t CST_MILESTONES_C_MS[] = {
    1 * MINUTE_MS,  2 * MINUTE_MS,  3 * MINUTE_MS,  4 * MINUTE_MS,
    5 * MINUTE_MS,  6 * MINUTE_MS,  7 * MINUTE_MS,  8 * MINUTE_MS,
    9 * MINUTE_MS,  10 * MINUTE_MS, 11 * MINUTE_MS, 12 * MINUTE_MS,
    13 * MINUTE_MS, 14 * MINUTE_MS, 15 * MINUTE_MS, 20 * MINUTE_MS,
    25 * MINUTE_MS, 30 * MINUTE_MS, 35 * MINUTE_MS, 40 * MINUTE_MS,
    45 * MINUTE_MS, 50 * MINUTE_MS, 55 * MINUTE_MS, 60 * MINUTE_MS,
    75 * MINUTE_MS, 90 * MINUTE_MS, 105 * MINUTE_MS, 120 * MINUTE_MS,
    135 * MINUTE_MS, 150 * MINUTE_MS, 165 * MINUTE_MS, 180 * MINUTE_MS,
};
const size_t CST_MILESTONES_C_COUNT = COUNT_OF(CST_MILESTONES_C_MS);

/*
 * E (essai du 22/12/2026) : un jalon toutes les 30 s jusqu'à 5 min, car on
 * règle en tenant la molette et 3:30 doit être un arrêt ; puis les jalons de A.
 */
const int64_t CST_MILESTONES_E_MS[] = {
    30 * SECOND_MS, 60 * SECOND_MS,  90 * SECOND_MS,  120 * SECOND_MS,
    150 * SECOND_MS, 180 * SECOND_MS, 210 * SECOND_MS, 240 * SECOND_MS,
    270 * SECOND_MS, 300 * SECOND_MS, 8 * MINUTE_MS,  10 * MINUTE_MS,
    15 * MINUTE_MS, 20 * MINUTE_MS,  25 * MINUTE_MS,  30 * MINUTE_MS,
    40 * MINUTE_MS, 45 * MINUTE_MS,  60 * MINUTE_MS,  75 * MINUTE_MS,
    90 * MINUTE_MS, 120 * MINUTE_MS, 150 * MINUTE_MS, 180 * MINUTE_MS,
};
const size_t CST_MILESTONES_E_COUNT = COUNT_OF(CST_MILESTONES_E_MS);

/* F et G : E, avec chaque minute de 6 à 15 min (11 et 14 atteignables), puis C. */
const int64_t CST_MILESTONES_FG_MS[] = {
    30 * SECOND_MS, 60 * SECOND_MS,  90 * SECOND_MS,  120 * SECOND_MS,
    150 * SECOND_MS, 180 * SECOND_MS, 210 * SECOND_MS, 240 * SECOND_MS,
    270 * SECOND_MS, 300 * SECOND_MS,
    6 * MINUTE_MS,  7 * MINUTE_MS,  8 * MINUTE_MS,  9 * MINUTE_MS,
    10 * MINUTE_MS, 11 * MINUTE_MS, 12 * MINUTE_MS, 13 * MINUTE_MS,
    14 * MINUTE_MS, 15 * MINUTE_MS, 20 * MINUTE_MS, 25 * MINUTE_MS,
    30 * MINUTE_MS, 35 * MINUTE_MS, 40 * MINUTE_MS, 45 * MINUTE_MS,
    50 * MINUTE_MS, 55 * MINUTE_MS, 60 * MINUTE_MS, 75 * MINUTE_MS,
    90 * MINUTE_MS, 105 * MINUTE_MS, 120 * MINUTE_MS, 135 * MINUTE_MS,
    150 * MINUTE_MS, 165 * MINUTE_MS, 180 * MINUTE_MS,
};
const size_t CST_MILESTONES_FG_COUNT = COUNT_OF(CST_MILESTONES_FG_MS);

/*
 * D : pas ronds au maintien. Les répétitions suivent le rythme de l'écran
 * (environ une demi-seconde chacune) : 1 min après ~2 s, 5 min après ~5 s,
 * 15 min après ~11 s. À régler en essai.
 */
const cst_hold_floor_t CST_TRIAL_D_FLOORS[] = {
    {4, 1 * MINUTE_MS},
    {10, 5 * MINUTE_MS},
    {20, 15 * MINUTE_MS},
};
const size_t CST_TRIAL_D_FLOOR_COUNT = COUNT_OF(CST_TRIAL_D_FLOORS);

/* CST-04 : ×1 au début du maintien, puis ×2, puis ×6. */
const cst_acceleration_t CST_ACCELERATION[] = {
    {0, 1},
    {6, 2},
    {14, 6},
};
const size_t CST_ACCELERATION_COUNT = COUNT_OF(CST_ACCELERATION);

/* docs/EINK.md, section 10 : arrêt, 1, 2, 3, 5, 10, 15, 20, 30, 45, 60 min (PLG-02 : 1 h au plus). */
const int64_t CST_REMINDER_INTERVALS_MS[] = {
    0,
    1 * MINUTE_MS,
    2 * MINUTE_MS,
    3 * MINUTE_MS,
    5 * MINUTE_MS,
    10 * MINUTE_MS,
    15 * MINUTE_MS,
    20 * MINUTE_MS,
    30 * MINUTE_MS,
    45 * MINUTE_MS,
    60 * MINUTE_MS,
};
const size_t CST_REMINDER_INTERVAL_COUNT = COUNT_OF(CST_REMINDER_INTERVALS_MS);

/* CST-05 : rappel, trois bips (0,6 s). */
const cst_note_t CST_REMINDER_RING[] = {
    {2700, 120}, {0, 120}, {2700, 120}, {0, 120}, {2700, 120},
};
const size_t CST_REMINDER_RING_NOTE_COUNT = COUNT_OF(CST_REMINDER_RING);

/* CST-05 : fin, deux groupes de trois bips (1,44 s), pour la distinguer. */
const cst_note_t CST_END_RING[] = {
    {2700, 120}, {0, 80}, {2700, 120}, {0, 80}, {2700, 120}, {0, 400},
    {2700, 120}, {0, 80}, {2700, 120}, {0, 80}, {2700, 120},
};
const size_t CST_END_RING_NOTE_COUNT = COUNT_OF(CST_END_RING);
