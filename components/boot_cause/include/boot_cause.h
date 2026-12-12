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
 *   traite l'échéance (CST-12 : l'Arrêt) ;
 * - alarme de la BM8563 (INK-22) : sur batterie, la carte éteinte est
 *   coupée ; l'alarme la rallume par un démarrage à froid, que seul le
 *   drapeau d'alarme distingue d'un allumage (docs/coreink.md, section 4).
 *   Le bouton marche tenu a la priorité : démarrage normal.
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
    BOOT_RTC_REFRESH, /* l'alarme a rallumé la carte éteinte : complet silencieux */
} boot_cause_t;

typedef struct {
    bool woke_from_deep_sleep; /* la carte sort d'une veille profonde */
    bool state_valid;          /* la signature de la mémoire RTC est bonne */
    ktimer_state_t saved_state; /* état de la machine en mémoire RTC */
    uint32_t wake_button;      /* masque INPUT_MASK du bouton de réveil, ou 0 */
    bool wake_timer;           /* réveillée par la minuterie de l'ESP32 */
    bool alarm_flag;           /* drapeau AF de la BM8563 levé au démarrage */
    bool off_for_refresh;      /* motif en flash : éteinte avec alarme armée */
    bool power_button_held;    /* bouton marche enfoncé au démarrage */
} boot_info_t;

/*
 * Décide la cause. L'état en mémoire RTC n'est repris que s'il est celui
 * d'une veille profonde (VEILLE ou ÉTEINT) : sinon la mémoire est sans
 * rapport avec ce réveil, et la carte repart de ZÉRO.
 */
boot_cause_t boot_decide(const boot_info_t *info);

#endif /* BOOT_CAUSE_H */
