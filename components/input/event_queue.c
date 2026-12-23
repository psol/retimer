/* File des événements de saisie. Voir event_queue.h. */
#include "event_queue.h"

void event_queue_init(event_queue_t *q, int64_t read_ms)
{
    q->head = 0;
    q->count = 0;
    q->read_ms = read_ms;
    q->ready_ms = INT64_MIN / 2;
}

static input_event_t *at(event_queue_t *q, size_t i)
{
    return &q->items[(q->head + i) % EVENT_QUEUE_CAPACITY];
}

static bool long_press_pending(event_queue_t *q)
{
    for (size_t i = 0; i < q->count; i++) {
        if (at(q, i)->long_press) {
            return true;
        }
    }
    return false;
}

/* Écarte l'appui long en attente (au plus un). */
static void drop_pending_long_press(event_queue_t *q)
{
    for (size_t i = 0; i < q->count; i++) {
        if (at(q, i)->long_press) {
            for (size_t j = i + 1; j < q->count; j++) {
                *at(q, j - 1) = *at(q, j);
            }
            q->count--;
            return;
        }
    }
}

void event_queue_push(event_queue_t *q, input_event_t ev)
{
    if (ev.long_press) {
        if (long_press_pending(q) || q->count == EVENT_QUEUE_CAPACITY) {
            return; /* un seul appui long en attente */
        }
    } else {
        if (ev.type == EV_RELEASED) {
            drop_pending_long_press(q);
        }
        if (q->count == EVENT_QUEUE_CAPACITY) {
            return; /* file pleine : ne devrait pas arriver (file vidée à chaque tour) */
        }
    }
    *at(q, q->count) = ev;
    q->count++;
}

void event_queue_hold_long_press(event_queue_t *q, int64_t now)
{
    q->ready_ms = now + q->read_ms;
}

size_t event_queue_pop(event_queue_t *q, int64_t now, input_event_t *out,
                       size_t max)
{
    size_t n = 0;
    while (n < max && q->count > 0) {
        input_event_t *ev = at(q, 0);
        if (ev->long_press && now < q->ready_ms) {
            break; /* temps de lecture : l'appui long attend */
        }
        out[n++] = *ev;
        q->head = (q->head + 1) % EVENT_QUEUE_CAPACITY;
        q->count--;
    }
    return n;
}

bool event_queue_pending(const event_queue_t *q)
{
    return q->count > 0;
}
