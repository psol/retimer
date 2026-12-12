/*
 * BM8563 simulée pour les tests sur l'hôte (test_rtc_alarm.c,
 * test_refresh_sequence.c). Elle reproduit ce que les essais F1 et F2 ont
 * observé : à la minute de l'alarme, AF se lève ; tant qu'il est levé avec
 * AIE à 1, INT reste bas (et la carte ne s'éteindrait pas).
 */
#ifndef BM8563_SIM_H
#define BM8563_SIM_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "rtc_alarm.h"

typedef struct {
    uint8_t reg[16];
    int write_failures;  /* nombre d'écritures à refuser */
    int read_failures;   /* nombre de lectures à refuser */
    bool stuck_flag;     /* AF reste levé malgré l'effacement (défaut simulé) */
    bool stuck_vl;       /* VL reste levé malgré le réglage de l'heure */
    bool no_int;         /* int_high absent */
} sim_t;

static inline uint8_t bcd(int v) { return (uint8_t)(((v / 10) << 4) | (v % 10)); }
static inline int unbcd(uint8_t v) { return (v >> 4) * 10 + (v & 0x0f); }

static inline bool sim_read(void *ctx, uint8_t reg, uint8_t *buf, size_t len)
{
    sim_t *s = ctx;
    if (s->read_failures > 0) {
        s->read_failures--;
        return false;
    }
    memcpy(buf, &s->reg[reg], len);
    return true;
}

static inline bool sim_write(void *ctx, uint8_t reg, const uint8_t *buf, size_t len)
{
    sim_t *s = ctx;
    if (s->write_failures > 0) {
        s->write_failures--;
        return false;
    }
    memcpy(&s->reg[reg], buf, len);
    if (reg <= RTC_REG_CTRL2 && reg + len > RTC_REG_CTRL2 && s->stuck_flag) {
        s->reg[RTC_REG_CTRL2] |= RTC_CTRL2_AF; /* AF ne s'efface pas */
    }
    if (reg == RTC_REG_SECONDS) {
        /* Écrire les secondes efface VL, sauf défaut simulé. */
        if (s->stuck_vl) {
            s->reg[RTC_REG_SECONDS] |= RTC_VL;
        } else {
            s->reg[RTC_REG_SECONDS] &= 0x7f;
        }
    }
    return true;
}

static inline bool sim_int_high(void *ctx)
{
    sim_t *s = ctx;
    /* INT est bas tant que AF est levé et l'interruption autorisée (F2). */
    return !((s->reg[RTC_REG_CTRL2] & RTC_CTRL2_AF) &&
             (s->reg[RTC_REG_CTRL2] & RTC_CTRL2_AIE));
}

static inline rtc_bus_t bus_of(sim_t *s)
{
    rtc_bus_t b = {s, sim_read, sim_write, s->no_int ? NULL : sim_int_high};
    return b;
}

static inline void sim_set_time(sim_t *s, int hour, int minute, int second)
{
    s->reg[RTC_REG_SECONDS] = bcd(second);
    s->reg[3] = bcd(minute);
    s->reg[4] = bcd(hour);
    s->reg[5] = 0x12;
    s->reg[7] = 0x12;
    s->reg[6] = 0x05;
    s->reg[8] = 0x26;
}

static inline void sim_init(sim_t *s, int hour, int minute)
{
    memset(s, 0, sizeof *s);
    sim_set_time(s, hour, minute, 10);
    memset(&s->reg[RTC_REG_ALARM], RTC_AE, 4);
}

/* Une minute passe : l'heure avance, l'alarme (si autorisée) lève AF. */
static inline void sim_tick_minute(sim_t *s)
{
    int minute = unbcd(s->reg[3] & 0x7f) + 1;
    int hour = unbcd(s->reg[4] & 0x3f);
    if (minute == 60) {
        minute = 0;
        hour = (hour + 1) % 24;
    }
    s->reg[3] = bcd(minute);
    s->reg[4] = bcd(hour);
    bool minute_match = !(s->reg[RTC_REG_ALARM] & RTC_AE) &&
                        unbcd(s->reg[RTC_REG_ALARM]) == minute;
    bool hour_match = !(s->reg[RTC_REG_ALARM + 1] & RTC_AE) &&
                      unbcd(s->reg[RTC_REG_ALARM + 1]) == hour;
    bool fields_ok = (s->reg[RTC_REG_ALARM] & RTC_AE) == 0 &&
                     (s->reg[RTC_REG_ALARM + 1] & RTC_AE) == 0;
    if (fields_ok && minute_match && hour_match) {
        s->reg[RTC_REG_CTRL2] |= RTC_CTRL2_AF; /* même AIE à 0 : AF se lève */
    }
}

#endif /* BM8563_SIM_H */
