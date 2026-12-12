/*
 * Séquences du complet de 24 h (INK-22, INK-23), sorties de `main` pour être
 * testées sur l'hôte (test/host/test_refresh_sequence.c) : quoi armer, quoi
 * noter au journal, quel motif laisser en flash. Le bus de la BM8563 et le
 * stockage sont injectés ; `main` garde l'écran et l'extinction.
 * Solution : docs/coreink.md, section 4, « Complet de 24 h ».
 */
#ifndef REFRESH_SEQUENCE_H
#define REFRESH_SEQUENCE_H

#include <stdbool.h>
#include <stdint.h>

#include "refresh_log.h"
#include "rtc_alarm.h"

/*
 * Extinction (INK-22) : au-dessus de CST_BATTERY_10_MV (ou mesure
 * impossible, 0 mV), arme l'alarme `period_min` minutes plus tard et note
 * « armée » (ou « armement impossible ») ; dessous, désarme et note
 * « extinction sans alarme, batterie faible ». Écrit le motif « éteinte pour
 * rafraîchissement » seulement si l'alarme est armée. `bus` NULL (BM8563
 * injoignable) : rien d'armé, motif effacé. Rend vrai si l'alarme est armée.
 */
bool refresh_on_power_off(const rtc_bus_t *bus, const refresh_store_t *store,
                          uint32_t battery_mv, int period_min);

/*
 * Démarrage normal (tout sauf le réveil par l'alarme) : un drapeau AF levé
 * qui n'a pas servi est noté (« alarme manquée » si le motif était présent,
 * « alarme sans motif » sinon) ; l'alarme est désarmée et le motif effacé :
 * aucune alarme n'est armée pendant la Veille, un décompte ou une alerte
 * (F2). `status` : état lu au démarrage (NULL si la lecture a échoué). Rend
 * faux si le désarmement n'a pas pu être vérifié.
 */
bool refresh_on_normal_boot(const rtc_bus_t *bus, const refresh_store_t *store,
                            const rtc_status_t *status);

/*
 * Réveil par l'alarme, après le complet (ou sans lui, batterie faible) :
 * note « complet fait » ou « batterie faible » à l'heure du réveil `woke`,
 * puis réarme comme à l'extinction (refresh_on_power_off). Rend vrai si
 * l'alarme est réarmée.
 */
bool refresh_after_wake(const rtc_bus_t *bus, const refresh_store_t *store,
                        const rtc_status_t *woke, bool refreshed,
                        uint32_t battery_mv, int period_min);

#endif /* REFRESH_SEQUENCE_H */
