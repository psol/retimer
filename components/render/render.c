/*
 * Construction de l'image à afficher. Voir render.h.
 *
 * Les chiffres sont dessinés en segments (afficheur à 7 segments), à la
 * taille voulue, sans police ; les libellés utilisent la petite police 5 × 7.
 */
#include "render.h"

#include <stdio.h>
#include <string.h>

#include "constants.h"
#include "font.h"

/* ---- Primitives --------------------------------------------------------- */

/*
 * Le dessin se fait toujours en « bit à 1 = noir », alertes inversées
 * comprises ; finish() met ensuite le tampon au format demandé par les
 * options (polarité de l'écran, négatif), en une passe sur le tampon. Le
 * pilote n'a plus rien à convertir.
 */
static void plot(render_image_t *im, int x, int y, bool black)
{
    if (x < 0 || y < 0 || x >= RENDER_WIDTH || y >= RENDER_HEIGHT) {
        return;
    }
    uint8_t *o = &im->bytes[y * RENDER_BYTES_PER_ROW + x / 8];
    uint8_t bit = (uint8_t)(0x80u >> (x % 8));
    if (black) {
        *o |= bit;
    } else {
        *o &= (uint8_t)~bit;
    }
}

/* Écran blanc, en « bit à 1 = noir » le temps du dessin. */
static void clear(render_image_t *im)
{
    memset(im->bytes, 0, sizeof im->bytes);
    im->one_is_black = true;
}

/*
 * Met l'image finie au format des options. Les deux réglages s'annulent :
 * un négatif en « bit à 1 = blanc » a les mêmes octets que l'image en
 * « bit à 1 = noir ». one_is_black garde la couleur affichée d'un bit à 1.
 */
static void finish(render_image_t *im, const render_options_t *options)
{
    bool one_is_white =
        options != NULL && options->polarity == RENDER_ONE_IS_WHITE;
    bool negative = options != NULL && options->negative;
    if (one_is_white != negative) {
        for (size_t i = 0; i < sizeof im->bytes; i++) {
            im->bytes[i] ^= 0xFF;
        }
    }
    im->one_is_black = !one_is_white;
}

bool render_pixel(const render_image_t *im, int x, int y)
{
    if (x < 0 || y < 0 || x >= RENDER_WIDTH || y >= RENDER_HEIGHT) {
        return false;
    }
    bool one = (im->bytes[y * RENDER_BYTES_PER_ROW + x / 8] &
                (0x80u >> (x % 8))) != 0;
    return one == im->one_is_black;
}

static void rectangle(render_image_t *im, int x, int y, int l, int h)
{
    for (int j = y; j < y + h; j++) {
        for (int i = x; i < x + l; i++) {
            plot(im, i, j, true);
        }
    }
}

/* Inverse noir et blanc entre les lignes y0 et y1 incluses (alertes). */
static void invert_rows(render_image_t *im, int y0, int y1)
{
    for (int y = y0; y <= y1; y++) {
        for (int i = 0; i < RENDER_BYTES_PER_ROW; i++) {
            im->bytes[y * RENDER_BYTES_PER_ROW + i] ^= 0xFF;
        }
    }
}

/* ---- Chiffres à segments ------------------------------------------------ */

/*
 * Segments : a (haut), b (haut droite), c (bas droite), d (bas),
 * e (bas gauche), f (haut gauche), g (milieu).
 */
enum { SA = 1, SB = 2, SC = 4, SD = 8, SE = 16, SF = 32, SG = 64 };

static const uint8_t SEGMENTS[10] = {
    SA | SB | SC | SD | SE | SF,      /* 0 */
    SB | SC,                          /* 1 */
    SA | SB | SG | SE | SD,           /* 2 */
    SA | SB | SG | SC | SD,           /* 3 */
    SF | SG | SB | SC,                /* 4 */
    SA | SF | SG | SC | SD,           /* 5 */
    SA | SF | SG | SE | SC | SD,      /* 6 */
    SA | SB | SC,                     /* 7 */
    SA | SB | SC | SD | SE | SF | SG, /* 8 */
    SA | SB | SC | SD | SF | SG,      /* 9 */
};

typedef struct {
    int width;     /* d'un chiffre */
    int height;    /* d'un chiffre */
    int thickness; /* d'un segment */
    int space;     /* entre deux caractères */
    int colon; /* largeur du « : » */
} digit_size_t;

/* Segment horizontal à bouts biseautés, de x à x + l - 1, centré sur yc. */
static void segment_h(render_image_t *im, int x, int yc, int l, int e)
{
    int half = e / 2;
    for (int dy = -half; dy <= half; dy++) {
        int inset = dy < 0 ? -dy : dy;
        for (int i = x + inset; i < x + l - inset; i++) {
            plot(im, i, yc + dy, true);
        }
    }
}

/* Segment vertical à bouts biseautés, de y à y + h - 1, centré sur xc. */
static void segment_v(render_image_t *im, int xc, int y, int h, int e)
{
    int half = e / 2;
    for (int dx = -half; dx <= half; dx++) {
        int inset = dx < 0 ? -dx : dx;
        for (int j = y + inset; j < y + h - inset; j++) {
            plot(im, xc + dx, j, true);
        }
    }
}

static void digit(render_image_t *im, int x, int y, uint8_t segs,
                  const digit_size_t *t)
{
    int e = t->thickness;
    int half = e / 2;
    int l = t->width;
    int h = t->height;
    int gap = 1; /* écart entre segments voisins */
    int top = y + half;
    int middle = y + h / 2;
    int bottom = y + h - 1 - half;
    int left = x + half;
    int right = x + l - 1 - half;

    if (segs & SA) {
        segment_h(im, left + gap, top, right - left - 2 * gap + 1, e);
    }
    if (segs & SG) {
        segment_h(im, left + gap, middle, right - left - 2 * gap + 1, e);
    }
    if (segs & SD) {
        segment_h(im, left + gap, bottom, right - left - 2 * gap + 1, e);
    }
    if (segs & SF) {
        segment_v(im, left, top + gap, middle - top - 2 * gap + 1, e);
    }
    if (segs & SB) {
        segment_v(im, right, top + gap, middle - top - 2 * gap + 1, e);
    }
    if (segs & SE) {
        segment_v(im, left, middle + gap, bottom - middle - 2 * gap + 1, e);
    }
    if (segs & SC) {
        segment_v(im, right, middle + gap, bottom - middle - 2 * gap + 1, e);
    }
}

static int char_width(char c, const digit_size_t *t)
{
    return c == ':' ? t->colon : t->width;
}

static int digits_text_width(const char *text,
                             const digit_size_t *t)
{
    int l = 0;
    for (const char *p = text; *p; p++) {
        if (p != text) {
            l += t->space;
        }
        l += char_width(*p, t);
    }
    return l;
}

/* « > » : deux traits obliques qui se rejoignent au milieu de la hauteur. */
static void greater_than(render_image_t *im, int x, int y,
                         const digit_size_t *t)
{
    int top = y + t->height / 5;
    int bottom = y + t->height - 1 - t->height / 5;
    int middle = (top + bottom) / 2;
    int run = t->width - t->thickness;
    for (int yy = top; yy <= bottom; yy++) {
        int d = yy <= middle ? yy - top : bottom - yy;
        rectangle(im, x + d * run / (middle - top), yy, t->thickness, 1);
    }
}

/*
 * Dessine « 12:34 », « 1:05:00 », « 12:3- », « 12:-- » ou « >10:00 » ; x est
 * le bord gauche.
 */
static void digits_text(render_image_t *im, int x, int y, const char *text,
                        const digit_size_t *t)
{
    for (const char *p = text; *p; p++) {
        char c = *p;
        if (c >= '0' && c <= '9') {
            digit(im, x, y, SEGMENTS[c - '0'], t);
        } else if (c == '-') {
            digit(im, x, y, SG, t);
        } else if (c == '>') {
            greater_than(im, x, y, t);
        } else if (c == ':') {
            int side = t->thickness;
            int cx = x + (t->colon - side) / 2;
            rectangle(im, cx, y + t->height * 3 / 10 - side / 2, side, side);
            rectangle(im, cx, y + t->height * 7 / 10 - side / 2, side, side);
        }
        x += char_width(c, t) + t->space;
    }
}

/* Plus grande taille, parmi la liste, qui tient dans la largeur donnée. */
static const digit_size_t *size_for(const char *text,
                                    const digit_size_t *sizes,
                                    int count, int max_width)
{
    for (int i = 0; i < count; i++) {
        if (digits_text_width(text, &sizes[i]) <= max_width) {
            return &sizes[i];
        }
    }
    return &sizes[count - 1];
}

/* Tailles de la minuterie globale, de la plus grande à la plus petite. */
static const digit_size_t TOTAL_SIZES[] = {
    {34, 66, 8, 6, 12},
    {26, 54, 7, 5, 11},
    {20, 46, 6, 4, 9},
};

/* Tailles de la minuterie rappel. */
static const digit_size_t REMINDER_SIZES[] = {
    {21, 44, 6, 4, 10},
    {13, 34, 4, 3, 7},
};

#define SIZE_COUNT(t) ((int)(sizeof(t) / sizeof((t)[0])))

/* ---- Texte -------------------------------------------------------------- */

/* Décode un caractère UTF-8 ; avance *p. */
static uint32_t utf8_next(const char **p)
{
    const unsigned char *s = (const unsigned char *)*p;
    uint32_t c = s[0];
    if (c < 0x80) {
        *p += 1;
        return c;
    }
    if ((c & 0xE0) == 0xC0 && s[1] != 0) {
        *p += 2;
        return ((c & 0x1F) << 6) | (s[1] & 0x3F);
    }
    *p += 1;
    return '?';
}

static int utf8_length(const char *text)
{
    int n = 0;
    const char *p = text;
    while (*p) {
        utf8_next(&p);
        n++;
    }
    return n;
}

/* Largeur d'un texte en police 5 × 7 à l'échelle donnée. */
static int text_width(const char *text, int scale)
{
    int n = utf8_length(text);
    return n > 0 ? (n * (FONT_WIDTH + 1) - 1) * scale : 0;
}

/*
 * Écrit un texte ; y est le haut des majuscules (les accents débordent de
 * 2 lignes au-dessus).
 */
static void text(render_image_t *im, int x, int y, const char *t, int scale)
{
    const char *p = t;
    while (*p) {
        const uint8_t *g = font_glyph(utf8_next(&p));
        if (g != NULL) {
            for (int row = 0; row < FONT_HEIGHT; row++) {
                for (int col = 0; col < FONT_WIDTH; col++) {
                    if (g[row] & (0x10u >> col)) {
                        rectangle(im, x + col * scale,
                                  y + (row - 2) * scale, scale,
                                  scale);
                    }
                }
            }
        }
        x += (FONT_WIDTH + 1) * scale;
    }
}

static void text_centered(render_image_t *im, int y, const char *t, int scale)
{
    text(im, (RENDER_WIDTH - text_width(t, scale)) / 2, y, t, scale);
}

/* ---- Format des durées -------------------------------------------------- */

void render_format_duration(int64_t duration_ms, ktimer_level_t level,
                            char *out)
{
    if (duration_ms < 0) {
        duration_ms = 0;
    }
    if (duration_ms > CST_TOTAL_MAX_MS) {
        duration_ms = CST_TOTAL_MAX_MS;
    }
    /* La valeur précise, la seule arrondie (INK-03). */
    int seconds = (int)((duration_ms + SECOND_MS - 1) / SECOND_MS);
    int h = (seconds / 3600) % 100;
    int m = (seconds / 60) % 60;
    int s = seconds % 60;
    /* INK-03 : un tiret remplace un chiffre masqué, sans arrondi. */
    char tail[3];
    switch (level) {
    case LEVEL_MINUTES:
        tail[0] = '-';
        tail[1] = '-';
        break;
    case LEVEL_TENS:
        tail[0] = (char)('0' + s / 10);
        tail[1] = '-';
        break;
    case LEVEL_PRECISE:
    default:
        tail[0] = (char)('0' + s / 10);
        tail[1] = (char)('0' + s % 10);
        break;
    }
    tail[2] = '\0';
    if (h > 0) {
        snprintf(out, 10, "%d:%02d:%s", h, m, tail);
    } else {
        snprintf(out, 10, "%02d:%s", m, tail);
    }
}

/* ---- Écrans ------------------------------------------------------------- */

#define MARGIN 6
#define REMINDER_ZONE_Y (RENDER_SEPARATOR_Y + 2)

/*
 * CMD-08 : icône de batterie en haut à droite, dans la bande libre (INK-52),
 * à la hauteur de la jauge (y = 6 à 17) : contour 24 × 12 et borne, de
 * x = 168 à 193. Seul le remplissage varie, sans chiffre (INK-53) : trois
 * segments pour « pleine », deux pour 66 %, un pour 33 %, aucun sous 10 %
 * (batterie faible, ERR-07).
 */
#define BATTERY_X (RENDER_WIDTH - MARGIN - 26)
#define BATTERY_Y RENDER_GAUGE_Y

static void battery_indicator(render_image_t *im, battery_level_t level)
{
    int segments;
    switch (level) {
    case BATTERY_FULL:
        segments = 3;
        break;
    case BATTERY_66:
        segments = 2;
        break;
    case BATTERY_33:
        segments = 1;
        break;
    case BATTERY_LOW:
        segments = 0;
        break;
    case BATTERY_UNKNOWN:
    default:
        return;
    }
    int x = BATTERY_X;
    int y = BATTERY_Y;
    rectangle(im, x, y, 24, 2);
    rectangle(im, x, y + 10, 24, 2);
    rectangle(im, x, y, 2, 12);
    rectangle(im, x + 22, y, 2, 12);
    rectangle(im, x + 24, y + 3, 2, 6);
    /* Segments de 4 × 4, séparés de 2 points, dans l'intérieur 20 × 8. */
    for (int i = 0; i < segments; i++) {
        rectangle(im, x + 4 + 6 * i, y + 4, 4, 4);
    }
}

/*
 * DEM-02 : jauge de démarrage (docs/EINK.md, INK-32 à INK-37), dans la
 * moitié gauche de la bande libre (INK-52). Dessin retenu (EINK.md, section
 * 7, « Décision d'implémentation », variante B) : une ligne qui figure la
 * jauge vide, et des crans séparés posés au-dessus. Le cran i occupe
 * [x0 + i (L + e) / n, x0 + (i + 1) (L + e) / n - e[ : le dernier finit au
 * bout de la ligne, quel que soit le nombre de crans.
 */
static void start_gauge(render_image_t *im, int filled, int steps)
{
    rectangle(im, RENDER_GAUGE_X, RENDER_GAUGE_LINE_Y, RENDER_GAUGE_LENGTH,
              RENDER_GAUGE_LINE_THICKNESS);
    if (steps <= 0) {
        return;
    }
    int pitch_total = RENDER_GAUGE_LENGTH + RENDER_GAUGE_STEP_GAP;
    for (int i = 0; i < filled && i < steps; i++) {
        int left = RENDER_GAUGE_X + i * pitch_total / steps;
        int right = RENDER_GAUGE_X + (i + 1) * pitch_total / steps -
                    RENDER_GAUGE_STEP_GAP;
        rectangle(im, left, RENDER_GAUGE_Y, right - left,
                  RENDER_GAUGE_STEP_HEIGHT);
    }
}

/*
 * Zone de la globale, sans libellé (INK-50) : la taille et la place suffisent.
 * Elle commence sous la bande libre (INK-52) ; les chiffres gardent la place
 * qu'ils avaient sous l'ancien libellé « TOTAL ».
 */
static void total_zone(render_image_t *im, const ktimer_view_t *view)
{
    char t[10];
    render_format_duration(view->total_ms, view->total_level, t);
    const digit_size_t *size = size_for(
        t, TOTAL_SIZES, SIZE_COUNT(TOTAL_SIZES),
        RENDER_WIDTH - 2 * MARGIN);
    int l = digits_text_width(t, size);
    int zone_top = RENDER_BAND_HEIGHT;
    int y = zone_top + (RENDER_SEPARATOR_Y - zone_top - size->height) / 2;
    digits_text(im, (RENDER_WIDTH - l) / 2, y, t, size);
}

/*
 * INK-68 : croissant de lune plein (symbole de sommeil d'IEEE 1621,
 * U+23FE), à la place du libellé « RAPPEL » ou de la cloche : un disque de
 * 36 points de diamètre dont on retire un disque décalé vers le haut et la
 * droite, centré sur cx et cy.
 */
static void moon(render_image_t *im, int cx, int cy)
{
    const int r = 18;       /* rayon du disque */
    const int cut_r = 15;   /* rayon du disque retiré */
    const int cut_dx = 10;  /* décalage du disque retiré */
    const int cut_dy = -5;
    for (int dy = -r; dy <= r; dy++) {
        for (int dx = -r; dx <= r; dx++) {
            int ex = dx - cut_dx;
            int ey = dy - cut_dy;
            if (dx * dx + dy * dy <= r * r &&
                ex * ex + ey * ey > cut_r * cut_r) {
                plot(im, cx + dx, cy + dy, true);
            }
        }
    }
}

/*
 * Zone du rappel : libellé à gauche, centré verticalement ; valeur à droite,
 * dans la place qui reste.
 */
static void reminder_zone(render_image_t *im, const ktimer_view_t *view)
{
    int top = REMINDER_ZONE_Y;
    int height = RENDER_HEIGHT - top;
    int middle = top + height / 2;
    int value_left = MARGIN + text_width("RAPPEL", 2) + 8;
    if (view->state == STATE_SLEEP) {
        /* INK-68 : en VEILLE, la lune prend la place du libellé. */
        moon(im, MARGIN + (value_left - 8 - MARGIN) / 2, middle);
    } else {
        text(im, MARGIN, middle - 7, "RAPPEL", 2);
    }
    int available_width = RENDER_WIDTH - MARGIN - value_left;
    switch (view->reminder) {
    case REMINDER_OFF:
    case REMINDER_SET:
    case REMINDER_RUNNING:
    case REMINDER_ALERT: {
        /*
         * Rappel désactivé (intervalle nul) ou épuisé (ECH-07 : plus
         * d'échéance avant la fin) : « 00:00 ». « ARRÊT » laissait croire
         * qu'un bouton arrête la minuterie, « APRÈS LA FIN » déroutait
         * (essai du 23 novembre 2026).
         */
        bool none = view->reminder == REMINDER_OFF;
        char t[10];
        /* INK-06 : kitchen_timer ne donne un niveau qu'au rappel qui décompte. */
        render_format_duration(none ? 0 : view->reminder_ms,
                               view->reminder_level, t);
        const digit_size_t *size =
            size_for(t, REMINDER_SIZES, SIZE_COUNT(REMINDER_SIZES),
                     available_width);
        int l = digits_text_width(t, size);
        digits_text(im, RENDER_WIDTH - MARGIN - l,
                    middle - size->height / 2, t, size);
        return;
    }
    }
}

/*
 * INK-66 : cloche (IEC 60417-5013, « Bell ») à la place du libellé « RAPPEL » :
 * bouton, dôme, jupe évasée, bord et battant, sur 40 × 42 points, centrée
 * horizontalement sur cx et verticalement sur cy.
 */
static void bell(render_image_t *im, int cx, int cy)
{
    int top = cy - 21;
    /* Bouton. */
    for (int dy = -3; dy <= 3; dy++) {
        for (int dx = -3; dx <= 3; dx++) {
            if (dx * dx + dy * dy <= 10) {
                plot(im, cx + dx, top + 3 + dy, true);
            }
        }
    }
    /* Dôme : demi-ellipse de 14 de demi-largeur sur 20 de haut. */
    int base = top + 24;
    for (int y = top + 4; y <= base; y++) {
        int dy = base - y;
        for (int dx = -14; dx <= 14; dx++) {
            if (dx * dx * 400 + dy * dy * 196 <= 14 * 14 * 400) {
                plot(im, cx + dx, y, true);
            }
        }
    }
    /* Jupe évasée, puis bord. */
    for (int y = base + 1; y <= base + 7; y++) {
        int half = 14 + (y - base) / 2;
        rectangle(im, cx - half, y, 2 * half + 1, 1);
    }
    rectangle(im, cx - 19, base + 8, 39, 2);
    /* Battant. */
    for (int dy = -4; dy <= 4; dy++) {
        for (int dx = -4; dx <= 4; dx++) {
            if (dx * dx + dy * dy <= 17) {
                plot(im, cx + dx, base + 14 + dy, true);
            }
        }
    }
}

/*
 * ETA-09, INK-66, INK-67 : la globale à « 00:00 », une cloche à la place du
 * libellé du rappel et le chronomètre de dépassement à la place de sa valeur ;
 * « >10:00 » une fois CST-10 écoulé. L'inversion de tout l'écran vient de
 * render_draw (INK-41).
 */
static void overrun_screen(render_image_t *im, const ktimer_view_t *view)
{
    total_zone(im, view);
    rectangle(im, 0, RENDER_SEPARATOR_Y, RENDER_WIDTH, 2);
    int top = REMINDER_ZONE_Y;
    int middle = top + (RENDER_HEIGHT - top) / 2;
    int value_left = MARGIN + text_width("RAPPEL", 2) + 8; /* comme le rappel */
    /* INK-68 : en VEILLE, la lune prend la place de la cloche. */
    if (view->state == STATE_SLEEP) {
        moon(im, MARGIN + (value_left - 8 - MARGIN) / 2, middle);
    } else {
        bell(im, MARGIN + (value_left - 8 - MARGIN) / 2, middle);
    }

    char t[12];
    if (view->overrun_expired) {
        char digits[10];
        render_format_duration(CST_END_GIVE_UP_DELAY_MS, LEVEL_PRECISE,
                               digits);
        snprintf(t, sizeof t, ">%s", digits);
    } else {
        render_format_duration(view->overrun_ms, view->overrun_level, t);
    }
    const digit_size_t *size =
        size_for(t, REMINDER_SIZES, SIZE_COUNT(REMINDER_SIZES),
                 RENDER_WIDTH - MARGIN - value_left);
    int l = digits_text_width(t, size);
    digits_text(im, RENDER_WIDTH - MARGIN - l, middle - size->height / 2, t,
                size);
}

/*
 * INK-69 : symbole IEC 60417-5009 (« Standby ») : un anneau ouvert en haut,
 * traversé par un trait vertical, de 44 points de diamètre, centré sur cx et
 * cy.
 */
static void standby_symbol(render_image_t *im, int cx, int cy)
{
    const int outer = 22;
    const int inner = 16;
    const int half_gap = 5; /* demi-largeur de l'ouverture, en haut */
    for (int dy = -outer; dy <= outer; dy++) {
        for (int dx = -outer; dx <= outer; dx++) {
            int d2 = dx * dx + dy * dy;
            bool in_ring = d2 <= outer * outer && d2 >= inner * inner;
            /* L'ouverture : le secteur du haut, dans l'axe du trait. */
            bool in_gap = dy < 0 && dx >= -half_gap - 2 && dx <= half_gap + 2 &&
                          -dy * 2 > -dx * 3 && -dy * 2 > dx * 3;
            if (in_ring && !in_gap) {
                plot(im, cx + dx, cy + dy, true);
            }
        }
    }
    rectangle(im, cx - 2, cy - outer - 2, 5, outer + 2); /* le trait */
}

/* Carré de la distance du point (px, py) au segment (ax, ay)-(bx, by). */
static long segment_distance2(int px, int py, int ax, int ay, int bx, int by)
{
    long dx = bx - ax, dy = by - ay;
    long len2 = dx * dx + dy * dy;
    long t = (px - ax) * dx + (py - ay) * dy; /* projection, fois len2 */
    long qx, qy; /* le point du segment le plus proche, fois len2 */
    if (t <= 0) {
        qx = (long)ax * len2;
        qy = (long)ay * len2;
    } else if (t >= len2) {
        qx = (long)bx * len2;
        qy = (long)by * len2;
    } else {
        qx = (long)ax * len2 + t * dx;
        qy = (long)ay * len2 + t * dy;
    }
    double ex = (double)((long)px * len2 - qx) / (double)len2;
    double ey = (double)((long)py * len2 - qy) / (double)len2;
    return (long)(ex * ex + ey * ey + 0.5);
}

/*
 * INK-69 : flèche pleine, large, pointée vers la droite, vers le bouton marche
 * (à droite de l'écran, à hauteur de la zone du rappel) : tige épaisse à queue
 * en encoche, grande pointe, angles arrondis. Elle s'arrête avant le bord de
 * l'écran. Forme : un polygone « noyau » épaissi de ROUND points (distance au
 * polygone au plus ROUND), ce qui arrondit les angles saillants. De x0 à
 * x1, centrée verticalement sur cy.
 */
static void arrow_right(render_image_t *im, int x0, int x1, int cy)
{
    enum { ROUND = 2, HEAD = 36, SHAFT = 10, WING = 23, NOTCH = 12 };
    const int pts[][2] = { /* noyau : le contour moins ROUND */
        {x0 + ROUND, cy - SHAFT},          {x1 - HEAD + ROUND, cy - SHAFT},
        {x1 - HEAD + ROUND, cy - WING},    {x1 - 4, cy},
        {x1 - HEAD + ROUND, cy + WING},    {x1 - HEAD + ROUND, cy + SHAFT},
        {x0 + ROUND, cy + SHAFT},          {x0 + ROUND + NOTCH, cy},
    };
    const int n = (int)(sizeof pts / sizeof pts[0]);
    for (int y = cy - WING - ROUND; y <= cy + WING + ROUND; y++) {
        for (int x = x0; x <= x1; x++) {
            /* Dans le polygone (règle pair-impair) ? */
            bool inside = false;
            long best = 1L << 30;
            for (int i = 0, j = n - 1; i < n; j = i++) {
                int ax = pts[j][0], ay = pts[j][1];
                int bx = pts[i][0], by = pts[i][1];
                if ((ay > y) != (by > y) &&
                    (double)x < ax + (double)(y - ay) * (bx - ax) / (by - ay)) {
                    inside = !inside;
                }
                long d = segment_distance2(x, y, ax, ay, bx, by);
                if (d < best) {
                    best = d;
                }
            }
            if (inside || best <= ROUND * ROUND) {
                plot(im, x, y, true);
            }
        }
    }
}

/*
 * INK-69 : écran d'arrêt. « 00:00 » dans la zone de la globale, ni jauge ni
 * batterie ; dans la zone du rappel, le symbole de veille et une flèche vers
 * le bouton marche.
 */
static void off_screen(render_image_t *im)
{
    ktimer_view_t zero;
    memset(&zero, 0, sizeof zero);
    zero.total_level = LEVEL_PRECISE;
    total_zone(im, &zero);
    rectangle(im, 0, RENDER_SEPARATOR_Y, RENDER_WIDTH, 2);
    int top = REMINDER_ZONE_Y;
    int middle = top + (RENDER_HEIGHT - top) / 2;
    standby_symbol(im, MARGIN + 24, middle);
    arrow_right(im, MARGIN + 24 + 22 + 12, RENDER_WIDTH - 1 - 12, middle);
}

void render_message(render_image_t *im, const char *line1,
                    const char *line2, const render_options_t *options)
{
    clear(im);
    if (line1 != NULL) {
        text_centered(im, 60, line1, 4);
    }
    if (line2 != NULL) {
        text_centered(im, 120, line2, 2);
    }
    finish(im, options);
}

bool render_is_inverted(const ktimer_view_t *view)
{
    return view->alert_inverted && (view->end_alert || view->reminder_alert);
}

void render_draw(render_image_t *im, const ktimer_view_t *view,
                 const render_options_t *options)
{
    clear(im);

    switch (view->state) {
    case STATE_SLEEP:
        /* INK-68 : le dernier affichage reste, plus la lune. */
        if (view->overrun_shown) {
            overrun_screen(im, view); /* ETA-28 */
            break;
        }
        total_zone(im, view);
        rectangle(im, 0, RENDER_SEPARATOR_Y, RENDER_WIDTH, 2);
        reminder_zone(im, view);
        break;

    case STATE_OVERRUN:
        overrun_screen(im, view);
        break;

    case STATE_OFF:
        off_screen(im);
        finish(im, options); /* INK-70 : pas de batterie à l'arrêt */
        return;

    case STATE_ZERO:
    case STATE_SETTING:
    case STATE_STARTING:
    case STATE_LINKED_SETTING:
    case STATE_LINKED_STARTING:
    case STATE_COUNTDOWN_PRECISE:
    case STATE_COUNTDOWN:
    case STATE_REMINDER:
    case STATE_REMINDER_PRECISE:
        if (view->gauge_shown) {
            start_gauge(im, view->gauge_filled, view->gauge_steps);
        }
        total_zone(im, view);
        rectangle(im, 0, RENDER_SEPARATOR_Y, RENDER_WIDTH, 2);
        reminder_zone(im, view);
        break;

    case STATE_COUNT:
        break;
    }

    /* CMD-08, INK-70 : toujours, figée en VEILLE (dernière valeur mesurée). */
    if (options != NULL) {
        battery_indicator(im, options->battery);
    }

    /* Alertes à l'écran (docs/EINK.md, INK-41) : zone du rappel ou écran entier. */
    if (view->end_alert && view->alert_inverted) {
        invert_rows(im, 0, RENDER_HEIGHT - 1);
    } else if (view->reminder_alert && view->alert_inverted) {
        invert_rows(im, REMINDER_ZONE_Y, RENDER_HEIGHT - 1);
    }

    finish(im, options);
}
