/*
 * Signal sonore (CMD-06) : sonnerie sur le buzzer. La LED n'est pas utilisée
 * (INK-40) : `signals_init` ne fait que l'éteindre.
 */
#ifndef SIGNALS_H
#define SIGNALS_H

#include <stdbool.h>
#include <stddef.h>

#include "constants.h"

void signals_init(void);

/* Joue un motif de sonnerie (CST-05). Bloque pendant sa durée (1 à 2 s). */
void signals_ring(const cst_note_t *notes, size_t count);

#endif /* SIGNALS_H */
