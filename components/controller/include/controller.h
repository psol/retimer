/*
 * Commande de la minuterie : transmet les événements de saisie à
 * `kitchen_timer` (la machine à états), et prend les petites décisions de `main` qui
 * ne dépendent pas du matériel (sonnerie, batterie faible, prochain réveil).
 * Le choix partiel ou complet de l'écran e-ink n'est pas ici : il dépend de
 * l'écran (eink_refresh.h, composant eink_display).
 *
 * Sorti de `main` pour être testé sur l'hôte (test/host/test_controller.c) :
 * `main` ne garde que le branchement des pilotes.
 */
#ifndef CONTROLLER_H
#define CONTROLLER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "constants.h"
#include "input.h"
#include "kitchen_timer.h"
#include "render.h"

/*
 * Mémoire de la commande entre deux événements (RAM ordinaire). La révélation
 * n'y est plus : c'est un état de la machine (DÉCOMPTE PRÉCIS, INK-73).
 */
typedef struct {
    /* Instant pour lequel l'image affichée a été calculée (controller_shown). */
    int64_t shown_ms;
    /* INK-62 : un réglage a eu lieu depuis la dernière image dessinée. */
    bool set_since_shown;
    bool gauge_lag; /* jauge en retard d'une seconde (INK-62) */
    /* Instant de la dernière action de l'utilisateur, si input_seen. */
    int64_t input_ms;
    bool input_seen;
    /* INK-74 : sonnerie de rappel différée d'une seconde (controller_defer_ring). */
    uint32_t ring_pending;
    int64_t ring_at_ms;
    /* Profil H du firmware d'essai : le dernier geste de molette descendait. */
    bool last_turn_down;
} controller_t;

typedef struct {
    uint32_t signals;       /* SIGNAL_* rendus par la minuterie */
    ktimer_state_t before;  /* état de la machine avant l'événement */
    ktimer_state_t after;   /* et après */
} controller_result_t;

void controller_init(controller_t *c);

/*
 * Transmet un événement de saisie à la machine (INK-60) : la commande n'a
 * pas de logique d'état propre.
 */
controller_result_t controller_apply(controller_t *c, ktimer_t *m,
                                     const input_event_t *ev, int64_t now);

/*
 * Firmware d'essai à profils (RETIMER_TRIAL_PROFILES, docs/PLAN.md, étape 4) :
 * P, à ZÉRO, passe au profil de réglage suivant (A à H, puis A) au lieu
 * de recharger le dernier programme. `profile` est le numéro du profil en
 * vigueur, gardé par l'appelant (il survit à la veille profonde). Rend vrai
 * si l'événement est consommé : il ne va pas à la machine. Le profil choisi est
 * aussitôt donné à `adjust`. À tout autre moment, ou pour un autre
 * événement, rend faux sans rien changer.
 */
bool controller_trial_profile(controller_t *c, const ktimer_t *m,
                              const input_event_t *ev, int64_t now,
                              uint8_t *profile);

/*
 * INK-68 : la carte vient de sortir de la veille profonde par le bouton
 * `wake_button` (masque INPUT_MASK de power_wake_button). La molette haut et
 * le bouton R valent G+ et R, que la table de la VEILLE traduit en réveil
 * seul, vers ZÉRO, sans rien régler. Rend faux, sans toucher à la machine,
 * si aucun bouton ne réveille (masque nul ou autre bouton). L'appelant
 * ignore ensuite ce bouton jusqu'à son relâchement (`input_ignore_until_release`),
 * pour que le même appui ne règle rien.
 */
bool controller_wake(controller_t *c, ktimer_t *m, uint32_t wake_button,
                     int64_t now, controller_result_t *result);

/*
 * INK-62 : un appui bref peut commencer et finir pendant une mise à jour de
 * l'écran (environ 0,3 s) ; les deux événements sont alors traités ensemble,
 * et l'image montrerait la nouvelle valeur avec la jauge, sans que la jauge
 * ait jamais disparu. Si un réglage a eu lieu depuis la dernière image,
 * retire la jauge de `view` : la valeur est dessinée seule, et la jauge
 * revient avec son premier cran, au réveil déjà prévu une seconde après le
 * relâchement. Aucun dessin en plus (consommation). À appeler une fois par
 * image, avant le rendu.
 */
void controller_mask_gauge(controller_t *c, ktimer_view_t *view);

/*
 * DEM-07, ERR-09 : stockage du dernier programme, derrière une interface
 * courte (NVS sur le CoreInk, mémoire simulée dans les tests sur l'hôte).
 * `load` rend faux sans programme mémorisé.
 */
typedef struct {
    void *ctx;
    bool (*load)(void *ctx, int64_t *total_ms, int64_t *interval_ms);
    void (*save)(void *ctx, int64_t total_ms, int64_t interval_ms);
} program_store_t;

/* Au démarrage à froid, après ktimer_power_on : relit le dernier programme. */
void controller_load_program(ktimer_t *m, const program_store_t *store);

/*
 * Écrit le dernier programme si la minuterie vient de le changer
 * (SIGNAL_PROGRAM_CHANGED : premier départ d'un décompte, pas une reprise).
 */
void controller_save_program(const ktimer_t *m, uint32_t signals,
                             const program_store_t *store);

/*
 * Sonnerie à jouer pour les signaux reçus (la fin l'emporte sur le rappel),
 * ou NULL. `count` reçoit le nombre de notes.
 */
const cst_note_t *controller_ring(uint32_t signals, size_t *count);

/*
 * CMD-08, INK-53 : niveau de l'indicateur de batterie pour la tension
 * mesurée, sachant le niveau affiché jusque-là (`previous`). Un niveau
 * descend dès que la tension passe sous son seuil ; il ne remonte qu'au-dessus
 * du seuil plus CST_BATTERY_HYSTERESIS_MV. 0 mV veut dire « mesure
 * impossible » : BATTERY_UNKNOWN, pas d'icône. BATTERY_LOW vaut batterie
 * faible (ERR-07, CST-09).
 */
battery_level_t controller_battery_level(battery_level_t previous,
                                         uint32_t battery_mv);

/*
 * Note l'instant `shown_ms` pour lequel l'image affichée a été calculée
 * (ktimer_view, puis render), à appeler après chaque affichage.
 */
void controller_shown(controller_t *c, int64_t shown_ms);

/*
 * INK-74 : la sonnerie de rappel suit le dessin complet de l'écran d'alerte
 * (650 à 780 ms) : ensemble, plus d'une seconde, et la seconde suivante est
 * en retard ou sautée. On la décale donc d'une seconde : au passage de
 * l'échéance, on ne dessine que l'alerte ; la sonnerie part au passage
 * suivant (une seconde plus tard, sur la grille des secondes), avant le
 * dessin partiel. Aucune dépendance au rappel lui-même (qui peut être à
 * zéro), seulement à l'instant de l'alerte. Retire de `signals` la sonnerie
 * de rappel et la garde en attente ; la sonnerie de fin n'est pas décalée
 * (le chronomètre démarre alors). Rend les signaux à traiter tout de suite.
 */
uint32_t controller_defer_ring(controller_t *c, uint32_t signals, int64_t now);

/*
 * Sonnerie en attente, si son heure est venue (sinon SIGNAL_NONE) ; elle est
 * alors retirée de l'attente. Un geste de l'utilisateur annule la sonnerie en
 * attente (controller_apply).
 */
uint32_t controller_due_ring(controller_t *c, int64_t now);

/*
 * INK-74 : après un affichage (ou une sonnerie, qui bloque la boucle plus
 * d'une seconde), le prochain changement d'affichage peut être déjà passé et
 * le suivant tomber moins d'une seconde plus tard : redessiner deux fois de
 * suite pour deux valeurs distantes de moins d'une seconde coûterait deux
 * mises à jour. On saute alors la première : `shown_ms` devient `now`, et le
 * prochain dessin montre la valeur la plus récente, au plus une seconde plus
 * tard. Un retard d'au plus CST_COALESCE_LATE_MS n'est pas sauté (la
 * sonnerie de rappel, 0,6 s, affiche chaque seconde). À appeler quand aucune saisie n'attend (sinon elle est traitée tout
 * de suite). Rend vrai si le dessin de rattrapage est sauté. Un changement
 * isolé (fin du temps précis, essai J2) n'est jamais sauté.
 */
bool controller_coalesce(controller_t *c, const ktimer_t *m, int64_t now);

/*
 * Prochain réveil (GEN-05, INK-16) : le plus proche de la minuterie et de la
 * saisie. Les changements d'affichage sont comptés depuis l'image affichée,
 * pas depuis l'heure présente : un changement survenu pendant la mise à
 * jour de l'écran (environ 330 ms) n'est pas sauté. Le résultat peut donc
 * être déjà passé : il faut alors redessiner tout de suite. Essai J2 du
 * 29 novembre 2026 : la fin de la rémanence du réglage tombait pendant la
 * dernière mise à jour en précis, et l'écran restait figé sur « 35:45 »
 * jusqu'au changement de minute suivant.
 */
int64_t controller_next_wakeup(const controller_t *c, const ktimer_t *m,
                               int64_t input_wakeup);

/* Comment attendre le prochain réveil (controller_wait). */
typedef enum {
    WAIT_AWAKE, /* réveil trop proche : attendre éveillé */
    WAIT_LIGHT_SLEEP, /* veille légère : toutes les commandes réveillent */
    WAIT_DEEP_SLEEP,  /* veille profonde : écran figé, mémoire RTC seule */
} controller_wait_t;

/*
 * Choisit l'attente jusqu'à `wakeup` (controller_next_wakeup) : éveillé si
 * le réveil tombe dans moins de CST_MIN_SLEEP_MS (ou est déjà passé) ;
 * sinon veille profonde en VEILLE seulement (INK-68, ETA-08 : l'écran garde
 * la lune sans consommer, la minuterie de l'ESP32 réveille pour l'arrêt,
 * ETA-29), veille légère dans tous les autres états, pour que toutes les
 * commandes réveillent (P, molette bas et appui compris, docs/coreink.md,
 * section 4). À l'arrêt (ARRÊT), `main` éteint la carte avant d'attendre.
 */
controller_wait_t controller_wait(ktimer_state_t state, int64_t now,
                                  int64_t wakeup);

/*
 * Repos de l'écran (INK-77, GEN-05 ; docs/coreink.md, section 6, piste 2), simple
 * délai d'inactivité (l'état des pompes n'est suivi que par le pilote) : les
 * pompes de charge du contrôleur, allumées par une mise à jour, restent
 * allumées tant que l'utilisateur manipule (le rallumage retarde chaque
 * mise à jour) et s'éteignent CST_DISPLAY_REST_DELAY_MS après la dernière
 * action (controller_apply, controller_wake), ou tout de suite s'il n'y en
 * a pas eu. display_on : pompes allumées (eink_powered). Rend vrai s'il faut
 * les éteindre maintenant ; sinon, si elles sont allumées, avance au besoin
 * *wakeup à l'instant où il faudra les éteindre.
 */
bool controller_display_rest(const controller_t *c, bool display_on,
                             int64_t now, int64_t *wakeup);

#endif /* CONTROLLER_H */
