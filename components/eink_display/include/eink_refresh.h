/*
 * Choix entre mise à jour partielle et rafraîchissement complet de l'écran
 * e-ink (docs/EINK.md, INK-20 et INK-21).
 *
 * Ces règles viennent de l'e-ink (rémanence de l'image), pas de la
 * minuterie : elles vivent donc avec le pilote, dans le composant
 * `eink_display`, mais dans ce fichier sans dépendance au matériel, pour être
 * testées sur l'hôte (test/host/test_eink_refresh.c). Même découpage que
 * `input` : `eink_refresh.c` sans matériel, `coreink/eink_display.c` pour le
 * contrôleur.
 */
#ifndef EINK_REFRESH_H
#define EINK_REFRESH_H

#include <stdbool.h>
#include <stdint.h>

/* Sorte de mise à jour de l'écran. */
typedef enum {
    EINK_NONE,    /* image identique à celle affichée : rien à faire */
    EINK_PARTIAL, /* mise à jour partielle */
    EINK_FULL,    /* rafraîchissement complet : le négatif est nécessaire */
} eink_update_t;

/* Ce qu'il faut savoir de la nouvelle image. */
typedef struct {
    bool changed;  /* elle diffère de l'image affichée */
    bool inverted; /* alerte inversée, noir et blanc échangés (INK-41) */
    bool idle;     /* écran de la Veille */
    bool dimmed;   /* zone du rappel grisée (INK-75) */
} eink_frame_t;

/*
 * Mémoire du choix (RAM ordinaire) : un réveil de la veille profonde la
 * remet à zéro (eink_refresh_init), et le premier affichage est complet.
 */
typedef struct {
    bool screen_known; /* faux jusqu'au premier complet */
    bool was_inverted; /* dernière image affichée en alerte inversée */
    bool was_idle;     /* dernière image affichée : la Veille */
    bool was_dimmed;   /* dernière image affichée : rappel grisé */
    uint32_t partials; /* partiels consécutifs depuis le dernier complet */
    /*
     * Borne des partiels consécutifs : CST_DISPLAY_PARTIALS_BEFORE_FULL,
     * mise par eink_refresh_init ; les tests la réduisent.
     */
    uint32_t partials_before_full;
} eink_refresh_t;

void eink_refresh_init(eink_refresh_t *r);

/*
 * Choisit la mise à jour pour la nouvelle image. Un complet est fait :
 * - au premier affichage après eink_refresh_init, c'est-à-dire au démarrage
 *   du programme, à l'allumage et au réveil de la veille profonde (INK-20) ;
 * - à la sortie de la Veille, même sans veille profonde (INK-20) ;
 * - à l'entrée et à la sortie d'une alerte inversée, sinon l'image
 *   précédente reste visible en blanc sur noir (INK-21, vérification B5 du
 *   23 novembre 2026) ;
 * - à la sortie du grisé de la zone du rappel : la trame laisse sinon une
 *   rémanence qui rend le texte noir peu lisible (INK-78) ;
 * - quand `partials_before_full` partiels se sont suivis (INK-20).
 * Un complet remet le compteur de partiels à zéro. La décision est retenue :
 * l'appelant doit faire la mise à jour rendue.
 */
eink_update_t eink_refresh_choose(eink_refresh_t *r, const eink_frame_t *frame);

#endif /* EINK_REFRESH_H */
