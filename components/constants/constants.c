/* Valeurs des tables de constantes (GEN-06). Voir constants.h. */
#include "constants.h"

#define COUNT_OF(t) (sizeof(t) / sizeof((t)[0]))

/* CST-03 : 5 s jusqu'à 1 min, 30 s de 1 à 5 min, 1 min au-delà (REG-02). */
const cst_tier_t CST_TOTAL_TIERS[] = {
    {0, 5 * SECOND_MS},
    {1 * MINUTE_MS, 30 * SECOND_MS},
    {5 * MINUTE_MS, 1 * MINUTE_MS},
};
const size_t CST_TOTAL_TIER_COUNT = COUNT_OF(CST_TOTAL_TIERS);

/*
 * CST-13 : un jalon toutes les 30 s jusqu'à 5 min, chaque minute jusqu'à
 * 15 min, toutes les 5 min jusqu'à 1 h, toutes les 15 min jusqu'à 3 h, puis
 * toutes les 30 min (REG-08). Chaque seuil est un multiple des deux pas qui
 * l'entourent.
 */
const cst_tier_t CST_TOTAL_MILESTONES[] = {
    {0, 30 * SECOND_MS},
    {5 * MINUTE_MS, 1 * MINUTE_MS},
    {15 * MINUTE_MS, 5 * MINUTE_MS},
    {1 * HOUR_MS, 15 * MINUTE_MS},
    {3 * HOUR_MS, 30 * MINUTE_MS},
};
const size_t CST_TOTAL_MILESTONE_COUNT = COUNT_OF(CST_TOTAL_MILESTONES);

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
