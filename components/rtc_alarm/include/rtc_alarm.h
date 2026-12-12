/*
 * Alarme quotidienne de la BM8563, pour le complet toutes les 24 h
 * (INK-22). Sans dépendance au matériel : le bus I²C est injecté
 * (`rtc_bus_t`), ce qui permet de tester sur l'hôte avec une BM8563 simulée
 * (test/host/test_rtc_alarm.c). La solution est décrite dans
 * docs/coreink.md, section 4, « Complet de 24 h ».
 *
 * Règle d'or (essai F2) : tant que le drapeau d'alarme AF est levé, INT
 * reste à 0 et la carte ne s'éteint pas. On n'éteint donc jamais avec AF
 * levé et AIE à 1 ; chaque fonction vérifie par relecture.
 */
#ifndef RTC_ALARM_H
#define RTC_ALARM_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* BM8563 (adresse 0x51), famille PCF8563. */
#define RTC_REG_CTRL2 0x01   /* bit 3 AF, bit 1 AIE */
#define RTC_REG_SECONDS 0x02 /* bit 7 VL : heure non fiable ; puis minute,
                              * heure, jour, jour de semaine, mois, année */
#define RTC_REG_ALARM 0x09   /* minute, heure, jour, jour de semaine ;
                              * bit 7 AE à 1 : champ ignoré */
#define RTC_CTRL2_AF 0x08
#define RTC_CTRL2_AIE 0x02
#define RTC_AE 0x80
#define RTC_VL 0x80

typedef struct {
    void *ctx;
    /* Lecture et écriture de `len` registres consécutifs à partir de `reg`. */
    bool (*read)(void *ctx, uint8_t reg, uint8_t *buf, size_t len);
    bool (*write)(void *ctx, uint8_t reg, const uint8_t *buf, size_t len);
    /* Niveau de la broche INT (GPIO 19) : vrai si haut. NULL : non vérifié. */
    bool (*int_high)(void *ctx);
} rtc_bus_t;

typedef struct {
    uint8_t year; /* 0 à 99 */
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    bool time_invalid;   /* bit VL : batterie retirée ou vidée */
    bool alarm_flag;     /* AF levé */
    bool alarm_enabled;  /* AIE à 1 */
} rtc_status_t;

typedef enum {
    RTC_ARM_OK,       /* alarme armée et vérifiée */
    RTC_ARM_TIME_SET, /* idem, après avoir réglé une heure (VL était levé) */
    RTC_ARM_FAILED,   /* échec après 3 essais : alarme désarmée */
} rtc_arm_result_t;

/* Lit l'état : drapeaux et heure. Faux si la lecture I²C échoue. */
bool rtc_alarm_read(const rtc_bus_t *bus, rtc_status_t *status);

/*
 * Désarme : les quatre champs d'alarme à AE, AIE à 0, AF effacé ; relit et
 * vérifie (AF à 0, INT haut). Trois essais. Faux si la vérification échoue.
 */
bool rtc_alarm_disarm(const rtc_bus_t *bus);

/*
 * Heure et minute de l'alarme quotidienne armée à l'heure donnée pour qu'elle
 * se déclenche (INT bas, sans aucun son) `period_min` minutes plus tard. Une période multiple de 24 h
 * donnerait la minute même de l'armement, dont on ne sait pas si l'alarme
 * revient aussitôt ou 24 h plus tard : on prend alors la minute précédente
 * (24 h moins une minute plus tard).
 */
void rtc_alarm_target(uint8_t hour, uint8_t minute, int period_min,
                      uint8_t *target_hour, uint8_t *target_minute);

/*
 * Arme l'alarme quotidienne `period_min` minutes plus tard, par relecture :
 * AF à 0, AIE à 1, champs écrits, INT haut. Règle une heure arbitraire si VL
 * est levé (seule compte l'heure relative à la BM8563). Trois essais, puis
 * désarmement. `at`, s'il n'est pas NULL, reçoit l'heure lue à l'armement.
 */
rtc_arm_result_t rtc_alarm_arm(const rtc_bus_t *bus, int period_min,
                               rtc_status_t *at);

/*
 * Que faire à un réveil par l'alarme (INK-22), selon la tension de la
 * batterie : sous CST_BATTERY_10_MV, ni rafraîchissement ni réarmement, pour
 * ne pas décharger complètement la batterie. 0 mV (mesure impossible) ne
 * bloque pas.
 */
typedef struct {
    bool refresh;
    bool rearm;
} rtc_wake_plan_t;

rtc_wake_plan_t rtc_alarm_wake_plan(uint32_t battery_mv);

#endif /* RTC_ALARM_H */
