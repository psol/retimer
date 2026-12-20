/*
 * Choix partiel ou complet de l'écran e-ink (eink_refresh.h). Sans
 * dépendance au matériel.
 */
#include "eink_refresh.h"

#include "constants.h"

void eink_refresh_init(eink_refresh_t *r)
{
    r->screen_known = false;
    r->was_inverted = false;
    r->was_idle = true;
    r->was_dimmed = false;
    r->partials = 0;
    r->partials_before_full = CST_DISPLAY_PARTIALS_BEFORE_FULL;
}

eink_update_t eink_refresh_choose(eink_refresh_t *r, const eink_frame_t *frame)
{
    bool leaving_idle = r->was_idle && !frame->idle;
    bool full = !r->screen_known                    /* INK-20 : démarrage, réveil */
                || leaving_idle                     /* INK-20 : sortie de la Veille */
                || frame->inverted != r->was_inverted /* INK-21 */
                || (r->was_dimmed && !frame->dimmed)  /* INK-78 */
                || (frame->changed && r->partials >= r->partials_before_full);
    r->was_inverted = frame->inverted;
    r->was_idle = frame->idle;
    r->was_dimmed = frame->dimmed;

    if (full) {
        r->screen_known = true;
        r->partials = 0;
        return EINK_FULL;
    }
    if (!frame->changed) {
        return EINK_NONE;
    }
    r->partials++;
    return EINK_PARTIAL;
}
