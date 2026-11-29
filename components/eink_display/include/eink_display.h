/*
 * Pilote de l'écran e-ink 200 × 200 du CoreInk (docs/coreink.md, section 2).
 *
 * Reçoit une image 1 bit déjà au format du contrôleur (bit de poids fort à
 * gauche, 25 octets par ligne, polarité EINK_ONE_IS_WHITE) et l'envoie telle
 * quelle. Choisit entre mise à jour partielle et rafraîchissement complet
 * périodique contre les traces (CST_DISPLAY_PARTIALS_BEFORE_FULL).
 *
 * Seul l'écran GDEW0154M09 (contrôleur JD79653A) des CoreInk fabriqués
 * avant fin 2024 est géré : c'est celui de la carte de Benoît.
 */
#ifndef EINK_DISPLAY_H
#define EINK_DISPLAY_H

#include <stdbool.h>
#include <stdint.h>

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
 * (réveil de veille profonde, l'image e-ink est restée) ; sinon NULL, et le
 * prochain affichage sera complet.
 */
bool eink_init(const uint8_t *known_image);

/* Sorte de mise à jour retenue pour une image. */
typedef enum {
    EINK_NONE,    /* image identique à celle affichée : rien à faire */
    EINK_PARTIAL, /* mise à jour partielle */
    EINK_FULL,    /* rafraîchissement complet : le négatif est nécessaire */
} eink_update_t;

/*
 * Dit quelle mise à jour eink_show ferait pour cette image, sans rien
 * afficher ni rien changer. full : demande un rafraîchissement complet.
 * Permet de ne dessiner le négatif que lorsqu'il sert.
 */
eink_update_t eink_choose(const uint8_t *image, bool full);

/*
 * Affiche l'image, selon la mise à jour rendue par eink_choose pour la même
 * image. negative : le négatif de l'image, au même format, obligatoire pour
 * EINK_FULL (complet en deux temps : négatif, puis image ; docs/EINK.md,
 * INK-18) et ignoré sinon.
 */
void eink_show(const uint8_t *image, const uint8_t *negative,
               eink_update_t kind);

/* Met le contrôleur en veille ; l'image reste affichée. */
void eink_sleep(void);

#endif /* EINK_DISPLAY_H */
