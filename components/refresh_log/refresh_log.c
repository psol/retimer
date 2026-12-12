/*
 * Journal des rafraîchissements de 24 h (refresh_log.h). Sans matériel.
 */
#include "refresh_log.h"

#include <stdio.h>
#include <string.h>

void refresh_log_add(refresh_log_t *log, const refresh_entry_t *entry)
{
    refresh_entry_t *slot = &log->entries[log->next % CST_REFRESH_LOG_ENTRIES];
    *slot = *entry;
    slot->seq = log->next;
    log->next++;
}

size_t refresh_log_count(const refresh_log_t *log)
{
    return log->next < CST_REFRESH_LOG_ENTRIES ? log->next
                                               : CST_REFRESH_LOG_ENTRIES;
}

const refresh_entry_t *refresh_log_at(const refresh_log_t *log, size_t i)
{
    size_t count = refresh_log_count(log);
    if (i >= count) {
        return NULL;
    }
    uint32_t first = log->next - (uint32_t)count;
    return &log->entries[(first + i) % CST_REFRESH_LOG_ENTRIES];
}

static const char *kind_name(uint8_t kind)
{
    switch (kind) {
    case REFRESH_ARMED: return "alarme armée";
    case REFRESH_DONE: return "réveil par l'alarme, complet fait";
    case REFRESH_LOW_BATTERY: return "réveil par l'alarme, batterie faible";
    case REFRESH_ARM_FAILED: return "ANOMALIE armement impossible";
    case REFRESH_STRAY_ALARM: return "ANOMALIE alarme sans motif";
    case REFRESH_MISSED_ALARM: return "ANOMALIE alarme manquée";
    case REFRESH_NOT_ARMED_LOW_BATTERY:
        return "extinction sans alarme, batterie faible";
    default: return "inconnu";
    }
}

void refresh_log_format(const refresh_entry_t *e, char *out, size_t size)
{
    snprintf(out, size, "%lu : 20%02u-%02u-%02u %02u:%02u:%02u %s%s%s %u mV",
             (unsigned long)e->seq, e->year, e->month, e->day, e->hour,
             e->minute, e->second, kind_name(e->kind),
             (e->flags & REFRESH_FLAG_TIME_SET) ? " (heure réglée)" : "",
             (e->flags & REFRESH_FLAG_AF) ? " (AF levé)" : "",
             e->battery_mv);
}

void refresh_log_record(const refresh_store_t *store, refresh_kind_t kind,
                        const rtc_status_t *at, uint8_t flags,
                        uint16_t battery_mv)
{
    if (store == NULL) {
        return;
    }
    static refresh_log_t log; /* 800 octets : hors de la pile */
    if (!store->load_log(store->ctx, &log)) {
        memset(&log, 0, sizeof log);
    }
    refresh_entry_t e;
    memset(&e, 0, sizeof e);
    if (at != NULL) {
        e.year = at->year;
        e.month = at->month;
        e.day = at->day;
        e.hour = at->hour;
        e.minute = at->minute;
        e.second = at->second;
    }
    e.kind = (uint8_t)kind;
    e.flags = flags;
    e.battery_mv = battery_mv;
    refresh_log_add(&log, &e);
    store->save_log(store->ctx, &log);
}
