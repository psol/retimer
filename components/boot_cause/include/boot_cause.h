/*
 * Cause du démarrage (ETA-30, ERR-08, ERR-09, INK-69). Décidée avant la
 * machine à états, à partir de ce que le matériel sait de la mise sous
 * tension, pour que `main` n'ait pas à la deviner : la décision se teste sur
 * l'hôte (test/host/test_boot_cause.c).
 *
 * Cas :
 * - mise sous tension (Reset, coupure, USB, flashage) : ZÉRO, sans rien
 *   conserver que le dernier programme (ERR-08, ERR-09) ;
 * - bouton, depuis la Veille ou l'Arrêt : la machine reprend son état en
 *   mémoire RTC et le bouton lui est transmis (Veille : réveil seulement,
 *   INK-68 ; Arrêt : bouton marche, ETA-30) ; l'appui ne règle rien ;
 * - minuterie de l'ESP32, depuis la Veille : la machine reprend son état et
 *   traite l'échéance (CST-12 : l'Arrêt). Depuis l'Arrêt : réservé au
 *   réveil de la RTC (étape 8, INK-22), la carte se rééteint.
 */
#ifndef BOOT_CAUSE_H
#define BOOT_CAUSE_H

#include <stdbool.h>
#include <stdint.h>

#include "kitchen_timer.h"

typedef enum {
    BOOT_POWER_ON, /* ZÉRO : l'état en mémoire RTC n'est pas repris */
    BOOT_BUTTON,   /* l'état est repris, un bouton a réveillé la carte */
    BOOT_TIMER,    /* l'état est repris, la minuterie a réveillé la carte */
} boot_cause_t;

typedef struct {
    bool woke_from_deep_sleep; /* la carte sort d'une veille profonde */
    bool state_valid;          /* la signature de la mémoire RTC est bonne */
    ktimer_state_t saved_state; /* état de la machine en mémoire RTC */
    uint32_t wake_button;      /* masque INPUT_MASK du bouton de réveil, ou 0 */
    bool wake_timer;           /* réveillée par la minuterie de l'ESP32 */
} boot_info_t;

/*
 * Décide la cause. L'état en mémoire RTC n'est repris que s'il est celui
 * d'une veille profonde (VEILLE ou ÉTEINT) : sinon la mémoire est sans
 * rapport avec ce réveil, et la carte repart de ZÉRO.
 */
boot_cause_t boot_decide(const boot_info_t *info);

#endif /* BOOT_CAUSE_H */
