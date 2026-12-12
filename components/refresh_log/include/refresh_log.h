/*
 * Journal des rafraîchissements de 24 h (INK-23) et motif d'extinction.
 * Sans dépendance au matériel : le stockage est injecté (`refresh_store_t`,
 * réalisé en flash par refresh_store_nvs.h) pour tester sur l'hôte
 * (test/host/test_refresh_log.c).
 *
 * Le journal est un tampon circulaire de CST_REFRESH_LOG_ENTRIES entrées ;
 * la plus ancienne est écrasée. On y note les armements à l'extinction, les
 * réveils par l'alarme et les anomalies ; pas les complets d'alerte (INK-21).
 */
#ifndef REFRESH_LOG_H
#define REFRESH_LOG_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "constants.h"
#include "rtc_alarm.h"

typedef enum {
    REFRESH_ARMED,             /* alarme armée à l'extinction */
    REFRESH_DONE,              /* réveil par l'alarme, complet fait */
    REFRESH_LOW_BATTERY,       /* réveil par l'alarme, batterie faible : rien */
    REFRESH_ARM_FAILED,        /* armement impossible : pas d'alarme */
    REFRESH_STRAY_ALARM,       /* AF levé sans motif d'extinction */
    REFRESH_MISSED_ALARM,      /* AF levé, motif présent, mais allumage voulu */
    REFRESH_NOT_ARMED_LOW_BATTERY, /* extinction sans alarme : batterie faible */
    REFRESH_KIND_COUNT
} refresh_kind_t;

/* Drapeaux d'une entrée. */
#define REFRESH_FLAG_TIME_SET 0x01 /* VL levé : heure arbitraire réglée */
#define REFRESH_FLAG_AF 0x02       /* AF levé à la lecture */

typedef struct {
    uint32_t seq; /* numéro de séquence, à partir de 0 */
    uint8_t year, month, day, hour, minute, second; /* date de la BM8563 */
    uint8_t kind;  /* refresh_kind_t */
    uint8_t flags;
    uint16_t battery_mv;
} refresh_entry_t;

typedef struct {
    uint32_t next; /* nombre d'entrées écrites depuis l'origine */
    refresh_entry_t entries[CST_REFRESH_LOG_ENTRIES];
} refresh_log_t;

/* Stockage hors tension : journal et motif « éteinte pour rafraîchissement ». */
typedef struct {
    void *ctx;
    bool (*load_log)(void *ctx, refresh_log_t *log);
    void (*save_log)(void *ctx, const refresh_log_t *log);
    bool (*get_motive)(void *ctx);
    void (*set_motive)(void *ctx, bool value);
} refresh_store_t;

/* Ajoute une entrée (la plus ancienne est écrasée une fois le tampon plein). */
void refresh_log_add(refresh_log_t *log, const refresh_entry_t *entry);

/* Nombre d'entrées gardées, et la i-ème en partant de la plus ancienne. */
size_t refresh_log_count(const refresh_log_t *log);
const refresh_entry_t *refresh_log_at(const refresh_log_t *log, size_t i);

/* « 17 : 2026-12-12 21:30:05 réveil par l'alarme 4012 mV » pour la console. */
void refresh_log_format(const refresh_entry_t *entry, char *out, size_t size);

/*
 * Note un événement : lit le journal, ajoute l'entrée datée par `at` (heure
 * lue sur la BM8563, NULL si inconnue), l'écrit. `store` NULL : rien.
 */
void refresh_log_record(const refresh_store_t *store, refresh_kind_t kind,
                        const rtc_status_t *at, uint8_t flags,
                        uint16_t battery_mv);

#endif /* REFRESH_LOG_H */
