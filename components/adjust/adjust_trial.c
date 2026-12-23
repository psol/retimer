/*
 * Profils du firmware d'essai (adjust.h, docs/PLAN.md étape 4) : A, B, C, E
 * (jalons), D (pas ronds au maintien), F et G (jalons et bonus de 30 min). Les valeurs sont dans `constants`.
 */
#include "adjust.h"

#define TRIAL_PROFILE_COUNT 8

static adjust_profile_t profiles[TRIAL_PROFILE_COUNT];
static bool ready;

static adjust_profile_t base(void)
{
    adjust_profile_t p = *adjust_default_profile();
    p.tiers = CST_TRIAL_TIERS;
    p.tier_count = CST_TRIAL_TIER_COUNT;
    /* Sans le ×2 et le ×6 de CST-04 : ils faussaient les pas ronds du profil D. */
    p.acceleration = CST_TRIAL_NO_ACCELERATION;
    p.acceleration_count = CST_TRIAL_NO_ACCELERATION_COUNT;
    return p;
}

static void build(void)
{
    if (ready) {
        return;
    }
    profiles[0] = base();
    profiles[0].milestones = CST_MILESTONES_A_MS;
    profiles[0].milestone_count = CST_MILESTONES_A_COUNT;
    profiles[1] = base();
    profiles[1].milestones = CST_MILESTONES_B_MS;
    profiles[1].milestone_count = CST_MILESTONES_B_COUNT;
    profiles[2] = base();
    profiles[2].milestones = CST_MILESTONES_C_MS;
    profiles[2].milestone_count = CST_MILESTONES_C_COUNT;
    for (size_t i = 0; i < 3; i++) {
        profiles[i].milestone_tail_ms = CST_MILESTONE_TAIL_MS;
    }
    profiles[4] = base();
    profiles[4].milestones = CST_MILESTONES_E_MS;
    profiles[4].milestone_count = CST_MILESTONES_E_COUNT;
    profiles[4].milestone_tail_ms = CST_MILESTONE_TAIL_MS;
    /* F : P ajoute 30 min en réglage ; G : l'appui de la molette. */
    for (size_t i = 5; i < 7; i++) {
        profiles[i] = base();
        profiles[i].milestones = CST_MILESTONES_FG_MS;
        profiles[i].milestone_count = CST_MILESTONES_FG_COUNT;
        profiles[i].milestone_tail_ms = CST_MILESTONE_TAIL_MS;
        profiles[i].bonus_ms = CST_TRIAL_BONUS_MS;
    }
    profiles[5].bonus_button = ADJUST_BONUS_PROGRAM;
    profiles[6].bonus_button = ADJUST_BONUS_PUSH;
    /* H : G, avec le bonus dans le sens du dernier geste de molette. */
    profiles[7] = profiles[6];
    profiles[7].bonus_follows_direction = true;
    profiles[3] = base();
    profiles[3].hold_floors = CST_TRIAL_D_FLOORS;
    profiles[3].hold_floor_count = CST_TRIAL_D_FLOOR_COUNT;
    ready = true;
}

size_t adjust_trial_profile_count(void) { return TRIAL_PROFILE_COUNT; }

const adjust_profile_t *adjust_trial_profile(size_t index)
{
    build();
    return &profiles[index % TRIAL_PROFILE_COUNT];
}

char adjust_trial_profile_letter(size_t index)
{
    return (char)('A' + index % TRIAL_PROFILE_COUNT);
}
