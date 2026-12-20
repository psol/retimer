/*
 * Construction de l'image à afficher (CMD-05) : temps restants à leur
 * niveau d'affichage (docs/EINK.md, INK-01 à INK-05), alertes
 * inversées, jauge du démarrage imminent (DEM-02, INK-32), cloche et
 * chronomètre du dépassement (INK-67), lune de la Veille (INK-68), écran
 * d'arrêt (INK-69), indicateur de batterie (CMD-08, INK-53).
 *
 * L'image est un tampon 1 bit, dessiné directement au format attendu par
 * l'écran (polarité des points, négatif), donné par les options : le pilote
 * l'envoie tel quel. `render` ne connaît pas le contrôleur ; c'est `main` qui
 * lui passe la polarité déclarée par le pilote.
 *
 * Disposition (docs/EINK.md, INK-50) : la minuterie globale en grand, en
 * haut, à côté de la molette, sans libellé ; la minuterie rappel plus petite,
 * en bas, à côté du bouton, après une barre horizontale. En haut, une bande
 * libre (INK-52).
 */
#ifndef RENDER_H
#define RENDER_H

#include <stdbool.h>
#include <stdint.h>

#include "kitchen_timer.h"

#define RENDER_WIDTH 200
#define RENDER_HEIGHT 200
#define RENDER_BYTES_PER_ROW ((RENDER_WIDTH + 7) / 8)
#define RENDER_SIZE (RENDER_BYTES_PER_ROW * RENDER_HEIGHT)

/* Ligne de séparation entre la zone globale et la zone rappel. */
#define RENDER_SEPARATOR_Y 128

/*
 * Bande libre en haut de l'écran (docs/EINK.md, INK-52), de la ligne 0 à
 * RENDER_BAND_HEIGHT - 1 : la globale n'a pas de libellé (INK-50). À gauche,
 * la place de la jauge de démarrage (INK-32) ; à droite,
 * l'indicateur de batterie (INK-53), à la même hauteur. Rien d'autre n'y
 * est dessiné.
 */
#define RENDER_BAND_HEIGHT 26
#define RENDER_BAND_MIDDLE (RENDER_WIDTH / 2) /* jauge à gauche, batterie à droite */

/*
 * Jauge de démarrage (INK-32 à INK-34, INK-36), dessin retenu dans docs/EINK.md,
 * section 7 (variante B) : ligne de 90 × 2 px (x = 6 à 95, y = 16 et 17) ;
 * crans de 9 px de haut (y = 6 à 14), séparés de 4 px, 1 px au-dessus de la
 * ligne. Même hauteur que l'icône de pile (y = 6 à 17).
 */
#define RENDER_GAUGE_X 6
#define RENDER_GAUGE_Y 6
#define RENDER_GAUGE_LENGTH 90
#define RENDER_GAUGE_STEP_HEIGHT 9
#define RENDER_GAUGE_STEP_GAP 4
#define RENDER_GAUGE_LINE_Y 16
#define RENDER_GAUGE_LINE_THICKNESS 2

/* Polarité des points dans le tampon. */
typedef enum {
    RENDER_ONE_IS_BLACK = 0, /* bit à 1 = point noir (par défaut, PBM) */
    RENDER_ONE_IS_WHITE,     /* bit à 1 = point blanc */
} render_polarity_t;

/*
 * Image 1 bit, ligne par ligne, bit de poids fort à gauche, au format choisi
 * par les options de rendu. Le format est gardé avec l'image pour que
 * render_pixel lise toujours la couleur affichée.
 */
typedef struct {
    /*
     * Aligné sur 4 octets : le pilote envoie le tampon tel quel par DMA, et
     * le pilote SPI d'ESP-IDF recopie un tampon non aligné.
     */
    _Alignas(4) uint8_t bytes[RENDER_SIZE];
    bool one_is_black; /* bit à 1 = noir dans bytes (rempli par render) */
} render_image_t;

/*
 * Niveau montré par l'indicateur de batterie (CMD-08, docs/EINK.md, INK-53).
 * Le CoreInk ne lit que la tension : pas de niveau « en charge » ni
 * « chargée ».
 */
typedef enum {
    BATTERY_UNKNOWN = 0, /* mesure impossible : pas d'icône */
    BATTERY_LOW,         /* moins de 10 % : icône vide (ERR-07) */
    BATTERY_33,          /* un tiers */
    BATTERY_66,          /* deux tiers */
    BATTERY_FULL,        /* pleine */
} battery_level_t;

typedef struct {
    battery_level_t battery; /* CMD-08 ; jamais affiché en Veille */
    /* Format du tampon, déclaré par le pilote de l'écran. */
    render_polarity_t polarity;
    /*
     * Négatif : noir et blanc échangés sur tout l'écran. Sert au
     * rafraîchissement complet (négatif, puis image ; docs/EINK.md, INK-18).
     */
    bool negative;
    /*
     * Firmware d'essai à profils : lettre du profil de réglage, dessinée dans
     * la bande du haut entre la jauge et la batterie ; 0 : rien (version
     * normale).
     */
    char trial_letter;
} render_options_t;

/*
 * Dessine l'écran correspondant à la vue. options peut être NULL : rendu
 * par défaut (bit à 1 = noir, sans négatif ni indicateur de batterie). À l'arrêt
 * (STATE_OFF), l'écran est celui d'INK-69, sans batterie.
 */
void render_draw(render_image_t *image, const ktimer_view_t *view,
                 const render_options_t *options);

/*
 * Écran de message : deux lignes centrées, en grand puis en moyen (écran
 * d'extinction, application de diagnostic). Une ligne peut être NULL.
 * Des options, seuls la polarité et le négatif servent ; NULL : par défaut.
 */
void render_message(render_image_t *image, const char *line1,
                    const char *line2, const render_options_t *options);

/*
 * Lecture d'un point (tests, pilotes) : vrai si le point est noir à l'écran,
 * quel que soit le format du tampon.
 */
bool render_pixel(const render_image_t *image, int x, int y);

/*
 * Vrai si render_draw dessine cette vue en alerte inversée, noir et blanc
 * échangés (INK-41) : le pilote de l'écran e-ink en tient compte pour ses
 * rafraîchissements complets (INK-21).
 */
bool render_is_inverted(const ktimer_view_t *view);

/*
 * Texte d'une durée tel qu'il est affiché au niveau donné (docs/EINK.md,
 * INK-01, INK-03) : précis « 12:34 », « 1:05:00 » ; dizaine « 12:3- »,
 * « 1:05:2- » ; minute « 12:-- », « 1:05:-- ». La valeur précise est
 * arrondie à la seconde supérieure (« 00:01 » reste affiché jusqu'à
 * l'échéance) ; les tirets masquent ses chiffres, sans autre arrondi.
 * Le tampon doit faire au moins 10 caractères.
 */
void render_format_duration(int64_t duration_ms, ktimer_level_t level,
                            char *text);

#endif /* RENDER_H */
