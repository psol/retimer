/*
 * File des événements de saisie entre `input` et la boucle principale
 * (INK-76, docs/coreink.md, section 2). Sans matériel, testée sur l'hôte ;
 * `main` l'abrite derrière un verrou (la tâche de saisie y dépose, la boucle
 * principale y prélève).
 *
 * Elle règle la molette tenue sans que `input` connaisse l'écran :
 * - `input` signale une répétition à chaque lecture ; la file n'en garde
 *   qu'**une** en attente, les autres sont écartées : elle ne peut pas
 *   déborder, et plusieurs valeurs ne sont jamais appliquées d'un coup ;
 * - elle numérote les répétitions gardées 1, 2… (REG-03) : l'accélération
 *   compte les valeurs réellement appliquées, quelle que soit la cadence de
 *   `input` ;
 * - une répétition n'est livrée que `read_ms` après la fin du dernier
 *   dessin de l'écran (temps de lecture, CST_HOLD_READ_MS) ;
 * - appuis distincts et relâchements ne sont jamais écartés ni retardés ; un
 *   relâchement écarte la répétition en attente (elle n'a pas été
 *   appliquée ni dessinée : la valeur réglée est celle qui est affichée).
 */
#ifndef EVENT_QUEUE_H
#define EVENT_QUEUE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "input.h"

#define EVENT_QUEUE_CAPACITY 16

typedef struct {
    input_event_t items[EVENT_QUEUE_CAPACITY];
    size_t head;
    size_t count;
    uint32_t accepted_repeats; /* répétitions gardées depuis le dernier appui */
    int64_t read_ms;           /* temps de lecture */
    int64_t ready_ms;          /* instant dès lequel une répétition est livrée */
} event_queue_t;

/* read_ms : temps de lecture d'une valeur (profil, CST_HOLD_READ_MS). */
void event_queue_init(event_queue_t *q, int64_t read_ms);

/* Dépose un événement de `input` (répétition : ev.repeat > 0). */
void event_queue_push(event_queue_t *q, input_event_t ev);

/*
 * Retient les répétitions pendant le temps de lecture, à partir de maintenant :
 * la boucle principale l'appelle à la fin de chaque dessin de l'écran. La
 * file ne connaît pas l'écran, seulement ce délai.
 */
void event_queue_hold_repeats(event_queue_t *q, int64_t now);

/*
 * Prélève au plus max événements, dans l'ordre. Une répétition dont le temps
 * de lecture n'est pas écoulé reste en attente, avec ce qui la suit.
 */
size_t event_queue_pop(event_queue_t *q, int64_t now, input_event_t *out,
                       size_t max);

/* Vrai tant qu'un événement attend (livré ou retenu). */
bool event_queue_pending(const event_queue_t *q);

#endif /* EVENT_QUEUE_H */
