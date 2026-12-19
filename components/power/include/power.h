/*
 * Alimentation et mise en veille de l'ESP32 du CoreInk (GEN-05,
 * docs/coreink.md, sections 3 et 4) : maintien de l'alimentation, horloge
 * monotone conservée en veille profonde, veille légère ou profonde jusqu'au
 * prochain réveil, mesure de la batterie.
 */
#ifndef POWER_H
#define POWER_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
    /* Toutes les commandes réveillent ; RAM conservée. */
    POWER_LIGHT_SLEEP,
    /* Seuls la molette haut et le bouton du rappel réveillent ; seule la
     * mémoire RTC reste. */
    POWER_DEEP_SLEEP,
} power_mode_t;

/* Maintient l'alimentation (GPIO 12). À appeler en tout premier. */
void power_init(void);

/* Vrai si la carte sort de veille profonde (et non d'un allumage). */
bool power_woke_from_deep_sleep(void);

/*
 * Masque INPUT_MASK() du bouton qui a réveillé la carte de la veille
 * profonde, ou 0.
 */
uint32_t power_wake_button(void);

/* Vrai si la minuterie de l'ESP32 a réveillé la carte de la veille profonde. */
bool power_woke_by_timer(void);

/* Vrai si le bouton marche est enfoncé (démarrage : priorité sur l'alarme). */
bool power_button_held(void);

/* Horloge monotone en millisecondes, qui continue pendant la veille. */
int64_t power_now_ms(void);

/*
 * Dort jusqu'à wakeup_ms (INT64_MAX : pas de réveil programmé) ou jusqu'à
 * une action de l'utilisateur. En veille profonde, ne rend pas la main : la
 * carte redémarre.
 */
void power_sleep(int64_t wakeup_ms, power_mode_t mode);

/* Vrai si une commande est enfoncée (broches lues telles quelles). */
bool power_buttons_pressed(void);

/*
 * Dort une fois en veille légère, au plus timeout_ms : réveil quand la
 * broche prend le niveau (0 ou 1), au délai, ou par une commande (DEM-03).
 * La RAM est conservée : la fonction rend la main au même endroit. Ne décide
 * pas s'il faut dormir : l'appelant vérifie d'abord la broche et la saisie
 * (eink_wait.h, veille pendant une mise à jour de l'écran).
 */
void power_light_sleep(int pin, int level, uint32_t timeout_ms);

/* Tension de la batterie en millivolts (ERR-07). */
uint32_t power_battery_mv(void);

/*
 * Extinction (ETA-23, INK-69) : GPIO 12 à 0, sortie série libérée, puis veille
 * profonde réveillée par le bouton marche. Ne rend pas la main. À appeler
 * bouton relâché. Sur USB, la carte reste alimentée et dort jusqu'à l'appui.
 */
void power_off(void);

#endif /* POWER_H */
