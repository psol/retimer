/*
 * Logique de la minuterie : états (ETA), démarrage (DEM), échéances (ECH),
 * modifications en cours de décompte (MOD), acquittements (ACQ) et erreurs
 * (ERR) de SPEC.md.
 *
 * Le module ne lit ni horloge ni bouton : chaque fonction reçoit l'instant
 * présent (en millisecondes, horloge monotone) et rend les signaux à émettre.
 * Toutes les fonctions qui reçoivent « maintenant » traitent d'abord les
 * échéances passées. L'état tient dans une structure simple, copiable en
 * mémoire RTC pendant la veille profonde.
 */
#ifndef KITCHEN_TIMER_H
#define KITCHEN_TIMER_H

#include <stdbool.h>
#include <stdint.h>

#define KTIMER_NEVER INT64_MAX

/* ETA-01 à ETA-05. */
typedef enum {
    STATE_IDLE = 0,
    STATE_SETTING,
    STATE_STARTING,
    STATE_RUNNING,
    STATE_FINISHED,
} ktimer_state_t;

/* Signaux à émettre, combinables. */
enum {
    SIGNAL_NONE = 0,
    SIGNAL_REMINDER_RING = 1u << 0, /* ECH-01 */
    SIGNAL_END_RING = 1u << 1,      /* ECH-02 */
};

typedef struct {
    ktimer_state_t state;
    /* Réglage, Démarrage : valeur réglée de la globale. */
    int64_t total_ms;
    /* Décompte : instant de l'échéance de la globale. */
    int64_t end_ms;
    /* Intervalle de la minuterie rappel ; 0 = arrêt. */
    int64_t interval_ms;
    /* Décompte : instant de la prochaine échéance de rappel. */
    int64_t reminder_ms;
    bool reminder_alert;
    bool end_alert;
    /* Instant de début de l'alerte en cours (motifs d'alerte). */
    int64_t alert_start_ms;
    /*
     * Réglage : fin du délai d'inactivité (CST-02).
     * Démarrage : fin du délai de démarrage (CST-01).
     * Terminé : fin du délai d'abandon de l'alerte de fin (CST-10).
     */
    int64_t limit_ms;
    /* Démarrage : instant de la dernière action (remplissage de la jauge). */
    int64_t last_action_ms;
    /*
     * Décompte : les deux minuteries restent en précis jusqu'à cet instant,
     * au départ (INK-10) et après un réglage (CST_FULL_DISPLAY_AFTER_ADJUST_MS).
     */
    int64_t full_until_ms;
} ktimer_t;

/*
 * Niveau d'affichage d'une minuterie (docs/EINK.md, INK-01) : combien de
 * chiffres de la valeur précise on montre. Hors Décompte, et pour un rappel
 * sans temps restant à montrer, le niveau est toujours précis (INK-06).
 */
typedef enum {
    LEVEL_PRECISE = 0, /* « 01:43 » */
    LEVEL_TENS,        /* « 05:2- » */
    LEVEL_MINUTES,     /* « 32:-- » */
} ktimer_level_t;

/* Ce que la minuterie rappel montre à l'écran. */
typedef enum {
    REMINDER_OFF = 0, /* intervalle nul */
    REMINDER_SET,     /* hors décompte : intervalle réglé */
    REMINDER_RUNNING, /* décompte : temps restant avant l'échéance */
    REMINDER_ALERT,   /* échéance non acquittée (ECH-01, ECH-06) */
    REMINDER_SPENT,   /* prochaine échéance après la fin (ECH-07) */
} ktimer_reminder_t;

/* État à afficher, calculé pour un instant donné. */
typedef struct {
    ktimer_state_t state;
    /* Réglage, Démarrage : valeur réglée ; Décompte : temps restant ; 0 sinon. */
    int64_t total_ms;
    ktimer_reminder_t reminder;
    /* REMINDER_SET : intervalle ; REMINDER_RUNNING : temps restant. */
    int64_t reminder_ms;
    bool reminder_alert;
    bool end_alert;
    /* Phase d'un motif d'alerte clignotant (CST-06) : zone inversée ou non. */
    bool alert_inverted;
    /*
     * DEM-02 : jauge de démarrage (docs/EINK.md, INK-32 à INK-38), montrée
     * seulement en Démarrage imminent, donc jamais avec la globale à zéro
     * (INK-38). gauge_steps : nombre de crans de la jauge pleine (délai en
     * secondes - 1, INK-33) ; gauge_filled : crans remplis, un par seconde
     * écoulée depuis la dernière action (INK-35).
     */
    bool gauge_shown;
    int gauge_filled;
    int gauge_steps;
    /*
     * INK-01, INK-04 : niveau de chaque minuterie, chacune selon son temps
     * restant ; le rappel n'est jamais moins précis que la globale.
     */
    ktimer_level_t total_level;
    ktimer_level_t reminder_level;
    /* CST-06 : instant d'un éclat de la LED, en complément d'une alerte. */
    bool led_flash;
} ktimer_view_t;

/* État initial : Veille. ERR-08 : c'est aussi l'état après une coupure. */
void ktimer_init(ktimer_t *m);

/* Traite les échéances jusqu'à maintenant. Rend les signaux à émettre. */
uint32_t ktimer_advance(ktimer_t *m, int64_t now);

/*
 * Nouvelle valeur de la minuterie globale, calculée par l'appelant à partir
 * de ktimer_view().total_ms (REG-01). 0 arrête tout (ACQ-01).
 */
uint32_t ktimer_set_total(ktimer_t *m, int64_t now,
                          int64_t new_total_ms);

/*
 * Pendant le décompte, met les deux minuteries en précis pour
 * CST_FULL_DISPLAY_AFTER_ADJUST_MS, sans rien régler (révélation). Sur le
 * CoreInk, le premier cran donné sur un affichage partiel ne fait que
 * montrer les secondes.
 */
void ktimer_reveal(ktimer_t *m, int64_t now);

/* Nouvel intervalle de la minuterie rappel ; 0 la désactive (ACQ-02). */
uint32_t ktimer_set_reminder(ktimer_t *m, int64_t now,
                             int64_t new_interval_ms);

/* Bouton d'acquittement (ACQ-04, ACQ-05). */
uint32_t ktimer_acknowledge(ktimer_t *m, int64_t now);

/* État à afficher à l'instant donné (ne modifie pas la minuterie). */
void ktimer_view(const ktimer_t *m, int64_t now,
                 ktimer_view_t *view);

/*
 * Instant du prochain réveil nécessaire (GEN-05, INK-17) : échéance, délai,
 * cran de la jauge de démarrage (INK-36), changement du texte affiché ou du
 * niveau de l'une des deux minuteries, fin de la précision temporaire, phase
 * d'un motif. KTIMER_NEVER en Veille.
 */
int64_t ktimer_next_wakeup(const ktimer_t *m, int64_t now);

/*
 * INK-05 : niveau d'une minuterie à qui il reste remaining_ms, d'après ses
 * deux seuils (précis ↔ dizaine, dizaine ↔ minute), comparés à la valeur
 * précise (arrondie à la seconde supérieure) : précis jusqu'au premier seuil
 * inclus, minute à partir du second inclus, dizaine entre les deux. Le
 * second seuil doit être un nombre entier de minutes.
 */
ktimer_level_t ktimer_level(int64_t remaining_ms, int64_t tens_above_ms,
                            int64_t minutes_above_ms);

#endif /* KITCHEN_TIMER_H */
