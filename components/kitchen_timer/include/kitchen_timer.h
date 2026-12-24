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

/*
 * États de la machine (docs/EINK.md, section 14). RÉGLAGE LIÉ et DÉMARRAGE
 * LIÉ s'affichent comme RÉGLAGE et DÉMARRAGE, mais leurs transitions
 * diffèrent (INK-63).
 */
typedef enum {
    STATE_ZERO = 0,        /* ZÉRO : 00:00 / 00:00 */
    STATE_SETTING,         /* RÉGLAGE : un bouton est tenu */
    STATE_STARTING,        /* DÉMARRAGE : relâché, jauge */
    STATE_LINKED_SETTING,  /* RÉGLAGE LIÉ */
    STATE_LINKED_STARTING, /* DÉMARRAGE LIÉ */
    STATE_COUNTDOWN_PRECISE, /* DÉCOMPTE PRÉCIS */
    STATE_COUNTDOWN,       /* DÉCOMPTE */
    STATE_REMINDER,        /* RAPPEL */
    STATE_REMINDER_PRECISE, /* RAPPEL PRÉCIS */
    STATE_OVERRUN,         /* DÉPASSEMENT : sonnerie de fin, chronomètre */
    STATE_SLEEP,           /* VEILLE : dernier affichage figé, lune (INK-68) */
    STATE_OFF,             /* ARRÊT : écran d'arrêt (INK-69), carte coupée */
    STATE_COUNT
} ktimer_state_t;

/*
 * Événements de la machine : les actions abstraites (G+, G−, R, M, P) et le
 * relâchement viennent de la saisie (INK-61) ; les échéances sont internes,
 * `ktimer_advance` les produit au fil du temps.
 */
typedef enum {
    KEV_TOTAL_UP = 0, /* G+ */
    KEV_TOTAL_DOWN,   /* G− */
    KEV_REMINDER,     /* R */
    KEV_PUSH,  /* M : appui sur la molette */
    KEV_PROGRAM,      /* P : dernier programme (DEM-07) */
    KEV_RELEASED,     /* plus aucun bouton enfoncé */
    KEV_INPUT_COUNT,
    /* Échéances internes. */
    KEV_LIMIT = KEV_INPUT_COUNT, /* fin du délai de l'état (limit_ms) */
    KEV_TOTAL_DUE,    /* échéance de la globale */
    KEV_REMINDER_DUE, /* échéance du rappel */
    KEV_PRECISE_END,  /* fin du temps précis */
    KEV_COUNT
} ktimer_event_t;

/* Signaux à émettre, combinables. */
enum {
    SIGNAL_NONE = 0,
    SIGNAL_REMINDER_RING = 1u << 0, /* ECH-01 */
    SIGNAL_END_RING = 1u << 1,      /* ECH-02 */
    /* DEM-07 : le dernier programme a changé, à écrire en flash (ERR-09). */
    SIGNAL_PROGRAM_CHANGED = 1u << 2,
};

/*
 * L'état de la machine : une structure simple, copiable en mémoire RTC
 * pendant la veille profonde (CLAUDE.md, « Points de conception »).
 */
typedef struct {
    ktimer_state_t state;
    /*
     * États de réglage : valeur réglée de la globale. Un réglage pendant un
     * décompte part du temps restant (REG-01).
     */
    int64_t total_ms;
    /* Intervalle de la minuterie rappel, réglé ; 0 = arrêt. */
    int64_t interval_ms;
    /* Décompte : instant de l'échéance de la globale. */
    int64_t end_ms;
    /* Décompte : instant de la prochaine échéance de rappel, ou JAMAIS. */
    int64_t reminder_ms;
    /*
     * Un décompte est suspendu par le réglage en cours (MOD-05) : le
     * relâchement, la jauge puis la reprise remplacent le départ.
     */
    bool suspended;
    /*
     * REG-09 : le dernier cran de molette qui a réglé la globale descendait ;
     * faux sans cran précédent. Donne le sens du saut de M.
     */
    bool turned_down;
    /*
     * Veille atteinte au bout du dépassement (CST-10) : le dernier affichage
     * reste, avec « >10:00 » (INK-67).
     */
    bool overrun_gave_up;
    /*
     * Instant de début de l'alerte en cours (motifs d'alerte) ; en
     * DÉPASSEMENT, instant de l'échéance de la globale : le chronomètre de
     * dépassement part de là (ECH-09).
     */
    int64_t alert_start_ms;
    /*
     * ZÉRO : fin du délai d'inactivité (CST-02).
     * DÉMARRAGE, DÉMARRAGE LIÉ : fin du délai de démarrage (CST-01).
     * DÉPASSEMENT : fin du délai du dépassement (CST-10).
     * VEILLE : fin du délai avant l'arrêt (CST-12, ETA-29).
     */
    int64_t limit_ms;
    /* Démarrage : instant du relâchement (remplissage de la jauge). */
    int64_t last_action_ms;
    /*
     * DÉCOMPTE PRÉCIS, RAPPEL PRÉCIS : fin du temps précis (INK-65) ; JAMAIS
     * tant que le bouton de la révélation est tenu (INK-61).
     */
    int64_t precise_until_ms;
    /*
     * DEM-07 : dernier programme, mémorisé au premier départ de chaque
     * décompte (pas à la reprise). Faux : aucun programme, P ramène à zéro.
     */
    bool program_valid;
    int64_t program_total_ms;
    int64_t program_interval_ms;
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
    /* Dépassement (ECH-09), y compris en Veille après CST-10 : tout l'écran inversé. */
    bool end_alert;
    /*
     * ECH-09, INK-67 : chronomètre de dépassement, à la place du rappel.
     * overrun_ms : temps écoulé depuis l'échéance, arrondi à la seconde
     * inférieure ; overrun_level : son niveau (INK-67) ; overrun_expired :
     * CST-10 est écoulé, le chronomètre indique « >10:00 ».
     */
    bool overrun_shown;
    bool overrun_expired;
    int64_t overrun_ms;
    ktimer_level_t overrun_level;
    /* CST-06, INK-41 : la zone d'alerte est inversée (alerte fixe, sans clignotement). */
    bool alert_inverted;
    /*
     * DEM-02 : jauge de démarrage (docs/EINK.md, INK-32 à INK-38), montrée
     * seulement en Démarrage imminent, donc jamais avec la globale à zéro
     * (INK-38). gauge_steps : nombre de crans de la jauge pleine (délai en
     * secondes - 1, INK-33) ; gauge_filled : crans remplis, un par seconde
     * écoulée depuis la dernière action (INK-62).
     */
    bool gauge_shown;
    /*
     * INK-75 : le bouton du rappel est sans effet (REG-07) : rappel à
     * l'arrêt et aucun intervalle réglable sous la globale. La zone du
     * rappel est alors grisée. Seulement en Réglage, Démarrage, Décompte.
     */
    bool reminder_unavailable;
    int gauge_filled;
    int gauge_steps;
    /*
     * INK-01, INK-04 : niveau de chaque minuterie, chacune selon son temps
     * restant ; le rappel n'est jamais moins précis que la globale.
     */
    ktimer_level_t total_level;
    ktimer_level_t reminder_level;
} ktimer_view_t;

/*
 * DEM-07, ERR-09 : fixe le dernier programme lu en flash au démarrage. Sans
 * programme, ne pas l'appeler (`total_ms` nul : aucun programme).
 */
void ktimer_set_program(ktimer_t *m, int64_t total_ms, int64_t interval_ms);

/* ZÉRO, sans délai d'inactivité (tests, reprise). Voir ktimer_power_on. */
void ktimer_init(ktimer_t *m);

/*
 * Mise sous tension ou coupure (ERR-09) : ZÉRO, dont le délai d'inactivité
 * (CST-02) court depuis maintenant.
 */
void ktimer_power_on(ktimer_t *m, int64_t now);

/*
 * Traite les échéances jusqu'à maintenant (INK-60 : chacune est une ligne de
 * la table des transitions). Rend les signaux à émettre.
 */
uint32_t ktimer_advance(ktimer_t *m, int64_t now);

/*
 * Applique une action de la saisie (KEV_TOTAL_UP … KEV_RELEASED) à l'instant
 * donné, après les échéances passées. `long_press` : appui long sur la
 * molette (REG-08), faux pour l'appui court. Un état sans ligne pour l'événement
 * l'ignore (INK-60). Rend les signaux à émettre.
 */
uint32_t ktimer_event(ktimer_t *m, int64_t now, ktimer_event_t event,
                      bool long_press);

/* État à afficher à l'instant donné (ne modifie pas la minuterie). */
void ktimer_view(const ktimer_t *m, int64_t now,
                 ktimer_view_t *view);

/*
 * Instant du prochain réveil nécessaire (GEN-05, INK-16) : échéance, délai,
 * cran de la jauge de démarrage (INK-36), changement du texte affiché ou du
 * niveau de l'une des deux minuteries, fin de la précision temporaire, phase
 * d'un motif. En Veille, l'arrêt (CST-12) ; KTIMER_NEVER à l'arrêt.
 */
int64_t ktimer_next_wakeup(const ktimer_t *m, int64_t now);

/*
 * INK-67 : niveau du chronomètre de dépassement pour le temps écoulé donné,
 * arrondi à la seconde inférieure : précis sous CST_OVERRUN_TENS_FROM_MS,
 * dizaine sous CST_OVERRUN_MINUTES_FROM_MS, minute ensuite.
 */
ktimer_level_t ktimer_overrun_level(int64_t elapsed_ms);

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
