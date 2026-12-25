/* Text and shapes for the menu, after umihara-kawase/pc/ui_draw.c (same author). Characters (ui_font.c) are drawn at exactly the size
 * needed and kept in one texture. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "ui_api.h"

int ui_w = 1, ui_h = 1;
float ui_unit = 1;
static SDL_Renderer *to;

enum { ATLAS = 1024, CACHE = 1024 };                  /* FONT_DISC: a filled circle instead of a character */
typedef struct { uint16_t code, size, x, y, w, h; int16_t left, top; } Cached;
static SDL_Texture *atlas;
static Cached cache[CACHE];
static int cached, shelf_x, shelf_y, shelf_h;

void ui_draw_reset(void) {
    if (atlas) SDL_DestroyTexture(atlas);
    atlas = NULL;
    memset(cache, 0, sizeof cache);
    cached = shelf_x = shelf_y = shelf_h = 0;
}
void ui_begin(SDL_Renderer *r) {
    to = r;
    SDL_GetRendererOutputSize(to, &ui_w, &ui_h);
    if (ui_w < 1) ui_w = 1;
    if (ui_h < 1) ui_h = 1;
    ui_unit = fminf(ui_w / 640.0f, ui_h / 540.0f);
    if (ui_unit < 0.72f) ui_unit = 0.72f;             /* below this, scroll rather than shrink */
}

/* ---- a pen's strokes: how much of each pixel is within half the pen's width of one of them ---- */
static float to_stroke(const Stroke *s, float x, float y) {
    float dx = s->x1 - s->x0, dy = s->y1 - s->y0, long2 = dx * dx + dy * dy;
    float t = long2 > 0 ? ((x - s->x0) * dx + (y - s->y0) * dy) / long2 : 0;
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return hypotf(x - s->x0 - t * dx, y - s->y0 - t * dy);
}

static bool glyph_known(unsigned code) { Stroke s[FONT_STROKES]; float a; return font_glyph(code, s, &a) >= 0; }
static const Cached *glyph(unsigned code, int size) {
    unsigned slot = (code * 31 + size * 1009) % CACHE;
    while (cache[slot].size && (cache[slot].code != code || cache[slot].size != size)) slot = (slot + 1) % CACHE;
    if (cache[slot].size) return &cache[slot];
    if (cached > CACHE * 3 / 4) { ui_draw_reset(); return glyph(code, size); }

    Stroke s[FONT_STROKES];
    float advance, scale = size / font_units, pen = fmaxf(font_pen * scale / 2, 0.55f);
    float x0 = 0, y0 = 0, x1 = size, y1 = size;
    int n = 0;
    if (code != FONT_DISC) {
        n = font_glyph(code, s, &advance);
        if (n < 0) n = font_glyph(0xFFFD, s, &advance);
        x0 = y0 = 1e9f; x1 = y1 = -1e9f;
        for (int i = 0; i < n; i++) {
            float *v = &s[i].x0;
            for (int k = 0; k < 4; k++) v[k] *= scale;
            x0 = fminf(x0, fminf(v[0], v[2]) - pen); x1 = fmaxf(x1, fmaxf(v[0], v[2]) + pen);
            y0 = fminf(y0, fminf(v[1], v[3]) - pen); y1 = fmaxf(y1, fmaxf(v[1], v[3]) + pen);
        }
        if (!n) x0 = y0 = x1 = y1 = 0;
    }
    int left = floorf(x0) - 1, top = ceilf(y1) + 1, w = (int)ceilf(x1) + 1 - left, h = top - (int)floorf(y0) + 1;
    if (w > ATLAS - 1 || h > ATLAS - 1) w = h = 1;
    if (shelf_x + w + 1 > ATLAS) { shelf_x = 0; shelf_y += shelf_h; shelf_h = 0; }
    if (shelf_y + h + 1 > ATLAS) { ui_draw_reset(); return glyph(code, size); }
    if (!atlas) {
        atlas = SDL_CreateTexture(to, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, ATLAS, ATLAS);
        SDL_SetTextureBlendMode(atlas, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(atlas, SDL_ScaleModeNearest);
    }
    uint32_t *pixels = malloc((size_t)w * h * 4);
    for (int y = 0; pixels && y < h; y++) {
        for (int x = 0; x < w; x++) {
            float px = left + x + 0.5f, py = top - y - 0.5f, a;
            if (code == FONT_DISC) a = size / 2.0f - hypotf(px - size / 2.0f, py - size / 2.0f) + 0.5f;
            else {
                float near = 1e9f;
                for (int i = 0; i < n; i++) near = fminf(near, to_stroke(&s[i], px, py));
                a = pen - near + 0.5f;
            }
            a = a < 0 ? 0 : a > 1 ? 1 : a;
            pixels[y * w + x] = (uint32_t)(a * 255 + 0.5f) << 24 | 0xFFFFFF;
        }
    }
    if (pixels) SDL_UpdateTexture(atlas, &(SDL_Rect){ shelf_x, shelf_y, w, h }, pixels, w * 4);
    free(pixels);
    cache[slot] = (Cached){ code, size, shelf_x, shelf_y, w, h, left, top };
    cached++;
    shelf_x += w + 1;
    if (h + 1 > shelf_h) shelf_h = h + 1;
    return &cache[slot];
}
static void tint(Colour c) { SDL_SetTextureColorMod(atlas, c >> 16, c >> 8, c); SDL_SetTextureAlphaMod(atlas, c >> 24); }

/* ---- shapes ---- */
void ui_fill(float x, float y, float w, float h, Colour c) {
    int x0 = lroundf(x), y0 = lroundf(y), x1 = lroundf(x + w), y1 = lroundf(y + h);
    if (x1 <= x0 || y1 <= y0) return;
    SDL_SetRenderDrawBlendMode(to, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(to, c >> 16, c >> 8, c, c >> 24);
    SDL_RenderFillRect(to, &(SDL_Rect){ x0, y0, x1 - x0, y1 - y0 });
}
void ui_round(float fx, float fy, float fw, float fh, float radius, Colour c) {
    int x = lroundf(fx), y = lroundf(fy), w = lroundf(fx + fw) - x, h = lroundf(fy + fh) - y, r = lroundf(radius);
    if (r > w / 2) r = w / 2;
    if (r > h / 2) r = h / 2;
    if (r < 1) { ui_fill(x, y, w, h, c); return; }
    const Cached *d = glyph(FONT_DISC, 2 * r);
    tint(c);
    for (int i = 0; i < 4; i++) {
        int right = i & 1, low = i >> 1;
        SDL_Rect from = { d->x - d->left + right * r, d->y + d->top - 2 * r + low * r, r, r };
        SDL_RenderCopy(to, atlas, &from, &(SDL_Rect){ right ? x + w - r : x, low ? y + h - r : y, r, r });
    }
    ui_fill(x + r, y, w - 2 * r, r, c);
    ui_fill(x, y + r, w, h - 2 * r, c);
    ui_fill(x + r, y + h - r, w - 2 * r, r, c);
}

/* ---- text ---- */
static unsigned next_code(const char **s) {
    const unsigned char *p = (const unsigned char *)*s;
    unsigned code = *p++;
    int more = code >= 0xF0 ? 3 : code >= 0xE0 ? 2 : code >= 0xC0 ? 1 : 0;
    if (more) code &= 0x3F >> more;
    while (more-- && (*p & 0xC0) == 0x80) code = code << 6 | (*p++ & 0x3F);
    *s = (const char *)p;
    return code >= 0xFFFE ? '?' : code;
}
bool ui_text_known(const char *s) { while (*s) if (!glyph_known(next_code(&s))) return false; return true; }
static float advance(unsigned code, float size) {
    static float known[256];                          /* most text is these; the others are measured each time */
    Stroke s[FONT_STROKES];
    float a;
    if (code < 256 && known[code] > 0) return known[code] * size / font_units;
    if (font_glyph(code, s, &a) < 0) font_glyph(0xFFFD, s, &a);
    if (code < 256) known[code] = a;
    return a * size / font_units;
}
static float width_of(const char *s, const char *end, float size) {
    float w = 0;
    while (*s && s < end) w += advance(next_code(&s), size);
    return w;
}
float ui_text_width(float size, const char *s) { return width_of(s, s + strlen(s), size); }

static void run(float x, float y, float size, Colour c, const char *s, const char *end) {
    int pixels = lroundf(size), base = lroundf(y + size * 1.08f);
    while (*s && s < end) {
        unsigned code = next_code(&s);
        const Cached *g = glyph(code, pixels);
        tint(c);
        if (g->w > 2) SDL_RenderCopy(to, atlas, &(SDL_Rect){ g->x, g->y, g->w, g->h }, &(SDL_Rect){ lroundf(x) + g->left, base - g->top, g->w, g->h });
        x += advance(code, size);
    }
}
void ui_text(float x, float y, float size, float width, int align, Colour c, const char *s) {
    float w = ui_text_width(size, s);
    const char *end = s + strlen(s);
    bool cut = width > 0 && w > width + 0.5f;
    if (cut) {
        float room = width - 3 * advance('.', size);
        const char *p = s;
        for (w = 0; *p; ) {
            const char *before = p;
            float a = advance(next_code(&p), size);
            if (w + a > room) { end = before; break; }
            w += a;
        }
        w += 3 * advance('.', size);
    }
    if (align == UI_CENTRE) x += (width - w) / 2;
    if (align == UI_RIGHT) x += width - w;
    run(x, y, size, c, s, end);
    static const char dots[] = "...";
    if (cut) run(x + w - 3 * advance('.', size), y, size, c, dots, dots + 3);
}
float ui_paragraph(float x, float y, float size, float width, Colour c, const char *s) {
    float top = y;
    while (*s) {
        const char *p = s, *fits = s;                 /* the last place where the line may end */
        while (*p && *p != '\n') {
            while (*p && *p != '\n' && *p != ' ') p++;
            if (width_of(s, p, size) <= width) fits = p;
            else break;
            while (*p == ' ') p++;
        }
        if (fits == s && *s != '\n') {                /* one word wider than the line, a path perhaps: after a slash, else anywhere */
            const char *slash = NULL;
            p = s;
            while (*p && *p != '\n' && *p != ' ') {
                const char *q = p;
                unsigned code = next_code(&q);
                if (p > s && width_of(s, q, size) > width) break;
                p = q;
                if ((code == '/' || code == '\\') && p - s > 8) slash = p;
            }
            fits = slash ? slash : p;
        }
        if (c) run(x, y, size, c, s, fits);
        y += size * 1.4f;
        s = fits;
        while (*s == ' ') s++;
        if (*s == '\n') s++;
    }
    return y - top;
}
