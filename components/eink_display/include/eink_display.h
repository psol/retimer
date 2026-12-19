/*
 * Pilote de l'écran e-ink 200 × 200 du CoreInk (docs/coreink.md, section 2).
 *
 * Reçoit une image 1 bit déjà au format du contrôleur (bit de poids fort à
 * gauche, 25 octets par ligne, polarité EINK_ONE_IS_WHITE) et l'envoie telle
 * quelle, en mise à jour partielle ou en rafraîchissement complet selon
 * l'ordre reçu. Le choix (compteur de partiels, complet au réveil et aux
 * alertes) est fait par eink_refresh.h, testé sur l'hôte (INK-20, INK-21).
 * Au calme, le contrôleur dort pompes de charge éteintes (eink_rest ;
 * eink_controller.h, testé sur l'hôte).
 *
 * Seul l'écran GDEW0154M09 (contrôleur JD79653A) des CoreInk fabriqués
 * avant fin 2024 est géré : c'est celui de la carte de Benoît.
 */
#ifndef EINK_DISPLAY_H
#define EINK_DISPLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "eink_controller.h" /* EINK_WIDTH, EINK_HEIGHT, EINK_SIZE */
#include "eink_refresh.h"
#include "eink_wait.h"

/*
 * Polarité des points attendue par le contrôleur : sur le JD79653A, un bit à
 * 1 est un point blanc. `main` la transmet aux options de `render`.
 */
#define EINK_ONE_IS_WHITE true

/*
 * Initialise le bus ; le contrôleur de l'écran n'est réinitialisé qu'à la
 * première mise à jour (un réveil sans rien à redessiner le laisse dormir).
 * À appeler une fois par démarrage. known_image : l'image que l'écran montre déjà
 * (réveil de veille profonde, l'image e-ink est restée), qui sert d'ancienne
 * image à la mise à jour suivante ; sinon NULL, et l'appelant doit demander
 * un complet. config : l'attente de BUSY (eink_config_t), que `main` branche
 * sur la veille légère de `power` ; NULL : attente simple.
 */
bool eink_init(const uint8_t *known_image, const eink_config_t *config);

/*
 * Affiche l'image par la mise à jour demandée (eink_refresh_choose ;
 * EINK_NONE ne fait rien) ; les pompes de charge restent allumées.
 * negative : le négatif de l'image, au même format, obligatoire pour
 * EINK_FULL (complet en deux temps : négatif, puis image ; docs/EINK.md,
 * INK-18) et ignoré sinon.
 */
void eink_show(const uint8_t *image, const uint8_t *negative,
               eink_update_t kind);

/*
 * Éteint les pompes de charge du contrôleur (repos entre deux mises à jour,
 * registres conservés). eink_show les rallume, au prix de 130 à 180 ms
 * (essai C2) : `main` n'appelle eink_rest qu'au calme
 * (controller_display_rest).
 */
void eink_rest(void);

/* Vrai si les pompes de charge sont allumées (rien à faire sinon). */
bool eink_powered(void);

/*
 * Met le contrôleur en sommeil profond, avant la veille profonde de l'ESP32
 * ou l'extinction ; l'image reste affichée.
 */
void eink_sleep(void);

#endif /* EINK_DISPLAY_H */
