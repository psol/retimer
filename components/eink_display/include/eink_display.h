/*
 * Pilote de l'écran e-ink 200 × 200 du CoreInk (docs/coreink.md, section 2).
 *
 * Reçoit une image 1 bit déjà au format du contrôleur (bit de poids fort à
 * gauche, 25 octets par ligne, polarité EINK_ONE_IS_WHITE) et l'envoie telle
 * quelle, en mise à jour partielle ou en rafraîchissement complet selon
 * l'ordre reçu. Le choix (compteur de partiels, complet au réveil et aux
 * alertes) est fait par eink_refresh.h, testé sur l'hôte (INK-20, INK-21).
 *
 * Seul l'écran GDEW0154M09 (contrôleur JD79653A) des CoreInk fabriqués
 * avant fin 2024 est géré : c'est celui de la carte de Benoît.
 */
#ifndef EINK_DISPLAY_H
#define EINK_DISPLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "eink_refresh.h"
#include "eink_wait.h"

#define EINK_WIDTH 200
#define EINK_HEIGHT 200
#define EINK_SIZE (EINK_WIDTH / 8 * EINK_HEIGHT)

/*
 * Polarité des points attendue par le contrôleur : sur le JD79653A, un bit à
 * 1 est un point blanc. `main` la transmet aux options de `render`.
 */
#define EINK_ONE_IS_WHITE true

/*
 * Initialise le bus et l'écran. known_image : l'image que l'écran montre déjà
 * (réveil de veille profonde, l'image e-ink est restée), qui sert d'ancienne
 * image à la mise à jour suivante ; sinon NULL, et l'appelant doit demander
 * un complet. config : l'attente de BUSY (eink_config_t), que `main` branche
 * sur la veille légère de `power` ; NULL : attente simple.
 */
bool eink_init(const uint8_t *known_image, const eink_config_t *config);

/*
 * Affiche l'image par la mise à jour demandée (eink_refresh_choose ;
 * EINK_NONE ne fait rien). negative : le négatif de
 * l'image, au même format, obligatoire pour EINK_FULL (complet en deux
 * temps : négatif, puis image ; docs/EINK.md, INK-18) et ignoré sinon.
 */
void eink_show(const uint8_t *image, const uint8_t *negative,
               eink_update_t kind);

/* Met le contrôleur en veille ; l'image reste affichée. */
void eink_sleep(void);

#endif /* EINK_DISPLAY_H */
