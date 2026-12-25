/* Draws a line of the picture as the chip does it, dot by dot in effect, in as few pieces as the game allows.
 *
 * On line L three things go on at once, and each looks at the registers and memories as they are at that moment:
 *   dots   0-255   the sprites of line L+1 are looked up in OAM, two dots for each (at most 32 are kept)
 *   dots   0-263   the tiles of line L are fetched, eight dots for a column of all layers, 33 columns
 *   dots  22-277   the 256 pixels are put together: layers, windows, colour maths, brightness
 *   dots 270-339   the tiles of the sprites found are fetched, two dots each (at most 34)
 * Nothing is computed until a register is about to change, or the line is over: then all of it is brought up to that dot. Most lines are one
 * piece, since HDMA writes at dot 278. Only when the game computes during the picture, or starts it late, is a line drawn in several.
 *
 * The places and the order of the fetches, the sprite limits and the arithmetic were taken from the behaviour of Mesen2, which is what the
 * pictures are compared with (tools/check_video.py). Not modelled: interlace, overscan ($2133 bits 0-2: the game never sets them). */
#include <stdio.h>
#include <string.h>
#include "snes.h"
#include "video.h"
#include "video_beam.h"

#define R(n) snes.ppureg[n]
#define INLINE static inline __attribute__((always_inline))

enum { MATHS = 0x80, PRIO = 0x0F };             /* a main pixel's flags: takes part in colour maths; priority, 0 = backdrop */

typedef struct { uint16_t entry, vscroll, plane[4]; } Tile;     /* map entry; the vertical scroll it was fetched with; bit planes in pairs */

static struct {
    int line;                                   /* -1: none yet */
    int lookup, fetch, x, sprite_dot;           /* what comes next: dot of the look-up, dot of the tiles, pixel, dot of the sprite tiles */
    uint16_t offset_h, offset_v;                /* offset-per-tile (modes 2, 4, 6) */
    Tile tile[4][33];
    int first, found_n, left, column;           /* sprites: where the look-up began; how many found; how many still to fetch; tiles left of this one */
    uint8_t found[32];
    int have_tile, tile_x, tile_flip;           /* the sprite tile between its two fetches */
    uint8_t tile_pal, tile_prio;
    uint16_t tile_addr;
    uint8_t obj_color[2][256], obj_prio[2][256];        /* [now]: this line's sprites, colour 0-127, 0 = none; [!now]: the next line's */
    int now;
    uint16_t main[256], sub[256];               /* the two screens' colours */
    uint8_t flags[256], sub_prio[256];
    uint8_t mosaic_color[4], mosaic_pal[4], mosaic_prio[4];
    int16_t m7h, m7v;                           /* mode 7's scroll is read once per line */
} B = {.line = -1};
void *const video_state = &B;
const size_t video_state_size = sizeof B;

int ppu_mosaic_counter;                         /* lines left in the present mosaic block (savestate.c keeps it) */
int video_on;
static VideoPicture pic = {.w = 256};
uint32_t *ppu_fb;                               /* the way before video.h: 256 x 224, or NULL */

/* ---- tables ------------------------------------------------------------------------------------------ */
static uint64_t spread[2][256];                 /* a plane's byte as eight pixels of 0/1, first pixel in the lowest byte; [1]: mirrored */
static uint8_t level[16][32];                   /* 5 bits at a brightness -> 8 bits */
static void tables(void)
{
    for (int v = 0; v < 256; v++) for (int i = 0; i < 8; i++) {
        spread[0][v] |= (uint64_t)(v >> (7 - i) & 1) << (8 * i);
        spread[1][v] |= (uint64_t)(v >> i & 1) << (8 * i);
    }
    for (int b = 0; b < 16; b++) for (int v = 0; v < 32; v++) { int t = v * b / 15; level[b][v] = (uint8_t)(t << 3 | t >> 2); }
}

INLINE uint16_t vram16(unsigned word) { word &= 0x7FFF; return (uint16_t)(snes.vram[word * 2] | snes.vram[word * 2 + 1] << 8); }
INLINE uint16_t color16(unsigned i) { return (uint16_t)(snes.cgram[i * 2] | snes.cgram[i * 2 + 1] << 8); }

/* ---- sprites ------------------------------------------------------------------------------------------ */
static const uint8_t OBJ_W[8][2] = {{8,16},{8,32},{8,64},{16,32},{16,64},{32,64},{16,32},{16,32}};
static const uint8_t OBJ_H[8][2] = {{8,16},{8,32},{8,64},{16,32},{16,64},{32,64},{32,64},{32,32}};

typedef struct { int x, y, w, h; } Obj;
INLINE Obj obj_at(int i)
{
    uint8_t high = snes.oam[0x200 + (i >> 2)] >> ((i & 3) * 2);
    int size = R(0x01) >> 5, large = high >> 1 & 1;
    return (Obj){snes.oam[i * 4] - (high & 1 ? 256 : 0), snes.oam[i * 4 + 1], OBJ_W[size][large], OBJ_H[size][large]};
}

static void look_up_sprites(int from, int to)
{
    if (from == 0) {
        B.found_n = 0;
        B.first = R(0x03) & 0x80 ? snes.oam_addr >> 2 & 127 : 0;        /* $2103 bit 7: the addressed sprite is the first, and in front */
    }
    if (R(0x00) & 0x80) return;                                         /* blank: those whose turn it is are missed */
    for (int n = from >> 1; n * 2 + 1 <= to; n++) {
        int i = (B.first + n) & 127;
        if ((uint8_t)(B.line - snes.oam[i * 4 + 1]) >= 64) continue;    /* no sprite is higher */
        Obj o = obj_at(i);
        if ((uint8_t)(B.line - o.y) >= o.h) continue;
        if (o.x != -256 && o.x + o.w <= 0) continue;                    /* x = -256 is not seen but counts */
        if (B.found_n < 32) B.found[B.found_n++] = (uint8_t)i;
        else if (video_stats_on) video_stats_sprites(33, 1, 0);
    }
}

/* The last one found comes first; later tiles cover earlier ones, so a lower sprite number is in front, whatever its priority says: that is
 * compared with the layers only afterwards. After 34 tiles the line is over, and the lowest numbers lose theirs. Tiles beside the screen
 * are not fetched. */
static void next_sprite_tile(void)
{
    const uint8_t *raw = &snes.oam[B.found[B.left - 1] * 4];
    Obj o = obj_at(B.found[B.left - 1]);
    int columns = o.w / 8;
    if (B.column < 0) B.column = o.x <= -8 && o.x != -256 ? columns + o.x / 8 : columns;
    B.column--;
    uint8_t attr = raw[3];
    int row = B.line - o.y, k = columns - 1 - B.column;                 /* k: which tile from the left */
    if (attr & 0x80) row = row < o.w ? o.w - 1 - row : o.w * 3 - 1 - row;       /* a tall sprite is mirrored in halves */
    unsigned tile = ((raw[2] >> 4) + (row >> 3)) << 4 & 0xF0;
    tile |= (raw[2] + (attr & 0x40 ? B.column : k)) & 15;
    unsigned base = (R(0x01) & 7u) << 13, second = (attr & 1) ? ((R(0x01) >> 3 & 3u) + 1) << 12 : 0;
    B.tile_addr = (uint16_t)((base + (tile << 4) + second + (row & 7)) & 0x7FFF);
    B.tile_x = o.x + k * 8;
    B.tile_flip = attr >> 6 & 1;
    B.tile_pal = attr >> 1 & 7;
    B.tile_prio = attr >> 4 & 3;
    B.have_tile = 1;
    if (B.column == 0 || (o.x == -256 ? 0 : o.x) + k * 8 + 8 >= 256) { B.left--; B.column = -1; }
}

static void put_sprite_tile(void)
{
    uint16_t lo = vram16(B.tile_addr), hi = vram16(B.tile_addr + 8u);
    const uint64_t *s = spread[B.tile_flip];
    uint64_t px = s[lo & 255] | s[lo >> 8] << 1 | s[hi & 255] << 2 | s[hi >> 8] << 3;
    uint8_t *color = B.obj_color[!B.now], *prio = B.obj_prio[!B.now];
    for (int x = B.tile_x; px; px >>= 8, x++)
        if ((px & 255) && x >= 0 && x < 256) { color[x] = (uint8_t)(B.tile_pal << 4 | (px & 15)); prio[x] = B.tile_prio; }
}

static void fetch_sprites(int from, int to)     /* dots since 270 */
{
    if (from == 0) {
        memset(B.obj_color[!B.now], 0, 256);
        B.left = B.found_n;
        B.column = -1;
        B.have_tile = 0;
    }
    for (int d = from | 1; d <= to && (B.left || B.have_tile); d += 2) {
        if (B.have_tile && !(R(0x00) & 0x80)) put_sprite_tile();
        B.have_tile = 0;
        if (B.left && d < 69) next_sprite_tile();
        else if (B.left && video_stats_on && d >= 69) video_stats_sprites(0, 0, 1);
    }
}

/* ---- the tiles of the layers --------------------------------------------------------------------------- */
/* For each mode and layer: bits per pixel; at which of a column's eight dots the map is read and at which the first pair of planes (the others
 * follow it); and the priorities of its tiles, without and with the map's priority bit. */
typedef struct { uint8_t bpp, map, chr, lo, hi; } LayerMode;
static const LayerMode LAYER[8][4] = {
    {{2, 3, 7, 8, 11}, {2, 2, 6, 7, 10}, {2, 1, 5, 2, 5}, {2, 0, 4, 1, 4}},
    {{4, 2, 6, 6, 9}, {4, 1, 4, 5, 8}, {2, 0, 3, 1, 3}},
    {{4, 1, 6, 3, 7}, {4, 0, 4, 1, 5}},
    {{8, 1, 4, 3, 7}, {4, 0, 2, 1, 5}},
    {{8, 1, 4, 3, 7}, {2, 0, 3, 1, 5}},
    {{4, 1, 4, 3, 7}, {2, 0, 2, 1, 5}},
    {{4, 1, 4, 1, 5}},
    {{0}},
};
static const uint8_t OBJ_PRIO[8][4] = {{3, 6, 9, 12}, {2, 4, 7, 10}, {2, 4, 6, 8}, {2, 4, 6, 8}, {2, 4, 6, 8}, {2, 4, 6, 8}, {2, 3, 4, 6}, {2, 4, 6, 7}};

INLINE int is_hires(void) { int m = R(0x05) & 7; return m == 5 || m == 6; }
INLINE unsigned mosaic_size(void) { return (R(0x06) >> 4) + 1u; }
INLINE uint16_t layer_line(int l)               /* in a mosaic: the block's first line */
{
    return (uint16_t)(R(0x06) >> l & 1 ? B.line - (int)mosaic_size() + ppu_mosaic_counter : B.line);
}

static uint16_t offset_entry(int column, int second)    /* offset-per-tile: layer 3's map holds scroll values */
{
    uint8_t sc = R(0x09);
    unsigned x = (unsigned)(column + (snes.hofs[2] >> 3)) & (sc & 1 ? 63 : 31), y = snes.vofs[2] >> 3 & (sc & 2 ? 63 : 31);
    unsigned at = x + (y << 5);
    if (second) at = (at + 32) & (sc & 2 ? 0x7FF : 0x3FF);
    return vram16(((sc & 0x7Cu) << 8) + at);
}

INLINE void fetch_map(int l, int c, int mode)
{
    uint16_t hs = snes.hofs[l], vs = snes.vofs[l];
    if (B.offset_h | B.offset_v) {
        uint16_t bit = l ? 0x4000 : 0x2000, h = B.offset_h, v = B.offset_v;
        int wide = is_hires();
        if (mode == 4) { if (h & 0x8000) { v = h; h = 0; } else v = 0; }
        if (h & bit) hs = wide ? (uint16_t)(((hs << 1 & 7) | (h & 0x3F8)) >> 1) : (uint16_t)((hs & 7) | (h & 0x3F8));
        if (v & bit) vs = v & 0x3FF;
    }
    uint8_t sc = R(0x07 + l);
    int large = R(0x05) >> (4 + l) & 1;
    unsigned row = (uint16_t)(layer_line(l) + vs) >> (large ? 4 : 3), col = (unsigned)c + (hs >> 3);
    if (large && !is_hires()) col >>= 1;
    unsigned at = ((sc & 0x7Cu) << 8) + ((row & 31) << 5) + (col & 31);
    if (sc & 1) at += (col & 32) << 5;
    if (sc & 2) at += (row & 32) << (sc & 1 ? 6 : 5);
    B.tile[l][c].entry = vram16(at);
    B.tile[l][c].vscroll = vs;
}

INLINE void fetch_planes(int l, int c, int bpp, int from, int to)     /* pairs of planes; in hi-res the second half are the next tile's */
{
    Tile *t = &B.tile[l][c];
    int large = R(0x05) >> (4 + l) & 1, wide = is_hires(), vflip = t->entry >> 15, hflip = t->entry >> 14 & 1;
    unsigned y = (uint16_t)(layer_line(l) + t->vscroll), chr = (R(0x0B + (l >> 1)) >> (l & 1 ? 4 : 0) & 7u) << 12, tile = t->entry & 0x3FF;
    if (large && (int)(y >> 3 & 1) != vflip) tile += 16;
    unsigned fine = vflip ? 7 - (y & 7) : y & 7;
    for (int p = from; p <= to; p++) {
        int second = wide ? p >= bpp / 2 : large ? ((c << 3) + snes.hofs[l]) >> 3 & 1 : 0;
        unsigned n = (tile + ((wide || large) && second != hflip)) & 0x3FF;
        int pair = wide && p >= bpp / 2 ? p - bpp / 2 : p;
        t->plane[p] = vram16(chr + n * 4 * (unsigned)bpp + fine + ((unsigned)pair << 3));
    }
}

static void fetch_tiles(int from, int to)
{
    if (R(0x00) & 0x80) return;                                         /* what is in the latches stays */
    int mode = R(0x05) & 7, shown = R(0x2C) | R(0x2D);
    if (from == 0) B.offset_h = B.offset_v = 0;
    if (mode == 7) return;
    if (mode == 2 || mode == 4 || mode == 6) {                          /* the scroll read in one column is for the next */
        for (int d = from; d <= to; d++) {
            int c = d >> 3, k = d & 7;
            for (int l = 0; l < 2; l++) {
                const LayerMode *m = &LAYER[mode][l];
                int pairs = m->bpp / 2 * (mode == 6 ? 2 : 1);
                if (!m->bpp) continue;
                if (k == m->map) fetch_map(l, c, mode);
                if (k >= m->chr && k < m->chr + pairs) fetch_planes(l, c, m->bpp, k - m->chr, k - m->chr);
            }
            if (k == 2) B.offset_h = offset_entry(c, 0);
            if (k == 3 && mode != 4) B.offset_v = offset_entry(c, 1);
        }
        return;
    }
    for (int l = 0; l < 4; l++) {
        const LayerMode *m = &LAYER[mode][l];
        if (!m->bpp) break;
        if (!(shown >> l & 1) && from == 0 && to == 263) continue;      /* not on the screen for the whole line */
        int pairs = m->bpp / 2 * (mode == 5 ? 2 : 1);
        for (int c = from >> 3; c <= to >> 3; c++) {
            int a = from - c * 8, b = to - c * 8;                       /* this piece's dots within the column */
            if (a <= m->map && m->map <= b) fetch_map(l, c, mode);
            int p = a - m->chr, q = b - m->chr;
            if (p < 0) p = 0;
            if (q >= pairs) q = pairs - 1;
            if (p <= q) fetch_planes(l, c, m->bpp, p, q);
        }
    }
}

/* ---- windows --------------------------------------------------------------------------------------------- */
/* Is each pixel inside layer k's window (0-3 the layers, 4 sprites, 5 colour)? Kept until a register changes. */
static const uint8_t *window(int k)
{
    static uint8_t mask[6][256];
    static uint32_t made[6];                                            /* from these values; never 0 */
    static const uint8_t none[256];
    uint8_t sel = R(0x23 + (k >> 1)) >> ((k & 1) * 4) & 15;
    if (!(sel & 0x0A)) return none;
    uint8_t logic = k < 4 ? R(0x2A) >> (k * 2) & 3 : R(0x2B) >> ((k - 4) * 2) & 3;
    static uint8_t edge[6][4];
    uint32_t key = 0x100u | (uint32_t)sel << 4 | logic;
    if (made[k] == key && !memcmp(edge[k], &R(0x26), 4)) return mask[k];
    made[k] = key;
    memcpy(edge[k], &R(0x26), 4);
    uint8_t w[2][256];
    for (int i = 0; i < 2; i++) {
        int l = R(0x26 + i * 2), r = R(0x27 + i * 2), inv = sel >> (i * 2) & 1;
        memset(w[i], inv, 256);
        if (l <= r) memset(w[i] + l, !inv, (size_t)(r - l + 1));
    }
    if ((sel & 0x0A) != 0x0A) memcpy(mask[k], w[sel & 2 ? 0 : 1], 256);
    else for (int x = 0; x < 256; x++) {
        uint8_t a = w[0][x], b = w[1][x];
        mask[k][x] = logic == 0 ? a | b : logic == 1 ? a & b : logic == 2 ? a ^ b : !(a ^ b);
    }
    return mask[k];
}

/* ---- the layers on the two screens ------------------------------------------------------------------------ */
typedef struct { int main, sub; const uint8_t *hide_main, *hide_sub; } Where;     /* on which screens, and hidden where */
static Where where(int k, int need_sub)
{
    static const uint8_t none[256];
    Where w = {R(0x2C) >> k & 1, (R(0x2D) >> k & 1) && need_sub, none, none};
    if (w.main && (R(0x2E) >> k & 1)) w.hide_main = window(k);
    if (w.sub && (R(0x2F) >> k & 1)) w.hide_sub = window(k);
    return w;
}
INLINE void put_main(const Where *w, int x, uint16_t color, int prio, int maths)
{
    if (w->main && (B.flags[x] & PRIO) < prio && !w->hide_main[x]) { B.main[x] = color; B.flags[x] = (uint8_t)(prio | maths); }
}
INLINE void put_sub(const Where *w, int x, uint16_t color, int prio)
{
    if (w->sub && B.sub_prio[x] < prio && !w->hide_sub[x]) { B.sub[x] = color; B.sub_prio[x] = (uint8_t)prio; }
}

static void draw_sprites(int from, int to, const uint8_t prio[4], int need_sub)
{
    Where w = where(4, need_sub);
    if (!w.main && !w.sub) return;
    const uint8_t *color = B.obj_color[B.now], *pr = B.obj_prio[B.now];
    int maths = R(0x31) & 0x10 ? MATHS : 0;
    for (int x = from; x <= to; x++) {
        if (!color[x]) continue;
        uint16_t c = color16(128u + color[x]);
        put_main(&w, x, c, prio[pr[x]], color[x] >= 64 ? maths : 0);    /* only palettes 4-7 take part in colour maths */
        put_sub(&w, x, c, prio[pr[x]]);
    }
}

INLINE uint16_t direct_color(int c, int pal)    /* $2130 bit 0, 8-bit layers: the pixel is the colour */
{
    return (uint16_t)((c & 7) << 2 | (pal & 1) << 1 | (c & 0x38) << 4 | (pal & 2) << 5 | (c & 0xC0) << 7 | (pal & 4) << 10);
}
INLINE uint16_t tile_color(int bpp, int base, int pal, int c, int direct)
{
    if (bpp == 8) return direct ? direct_color(c, pal) : color16((unsigned)c);
    return color16((unsigned)(base + (pal << bpp) + c));
}
INLINE uint64_t pixels(const uint16_t *plane, int pairs, int flip)
{
    const uint64_t *s = spread[flip];
    uint64_t v = s[plane[0] & 255] | s[plane[0] >> 8] << 1;
    if (pairs > 1) v |= s[plane[1] & 255] << 2 | s[plane[1] >> 8] << 3;
    if (pairs > 2) v |= s[plane[2] & 255] << 4 | s[plane[2] >> 8] << 5 | s[plane[3] & 255] << 6 | s[plane[3] >> 8] << 7;
    return v;
}

INLINE void layer_pixels(int l, int from, int to, int bpp, const LayerMode *m, int base, int wide, int mosaic, const Where *w)
{
    int fine = snes.hofs[l] & 7, maths = R(0x31) >> l & 1 ? MATHS : 0, direct = R(0x30) & 1;
    int size = (int)mosaic_size(), count = mosaic ? from % size : 0;
    for (int c = (from + fine) >> 3; c <= (to + fine) >> 3; c++) {
        const Tile *t = &B.tile[l][c];
        int flip = t->entry >> 14 & 1, pal = t->entry >> 10 & 7, prio = t->entry & 0x2000 ? m->hi : m->lo;
        uint64_t px = pixels(t->plane, bpp / 2, flip), px2 = wide ? pixels(t->plane + bpp / 2, bpp / 2, flip) : 0;
        if (!mosaic && !(px | px2)) continue;
        int x0 = c * 8 - fine, a = x0 < from ? from - x0 : 0, b = x0 + 7 > to ? to - x0 : 7;
        for (int i = a; i <= b; i++) {
            int x = x0 + i, color, left = 0;                            /* hi-res: two pixels, the left one goes to the sub screen */
            if (wide) {
                uint64_t half = i < 4 ? px : px2;
                left = (int)(half >> ((i & 3) * 16) & 255);
                color = (int)(half >> ((i & 3) * 16 + 8) & 255);
            } else color = (int)(px >> (i * 8) & 255);
            int p = pal, pr = prio;
            if (mosaic) {
                if (count == 0) {
                    if (wide) color = left;
                    B.mosaic_color[l] = (uint8_t)color; B.mosaic_pal[l] = (uint8_t)pal; B.mosaic_prio[l] = (uint8_t)prio;
                } else {
                    color = B.mosaic_color[l]; p = B.mosaic_pal[l]; pr = B.mosaic_prio[l];
                    left = color;
                }
                if (++count == size) count = 0;
            }
            if (color) {
                uint16_t rgb = tile_color(bpp, base, p, color, direct);
                put_main(w, x, rgb, pr, maths);
                if (!wide) put_sub(w, x, rgb, pr);
            }
            if (wide && left) put_sub(w, x, tile_color(bpp, base, p, left, direct), pr);
        }
    }
}

static void draw_layer(int l, int from, int to, int mode, int need_sub)
{
    LayerMode m = LAYER[mode][l];
    Where w = where(l, need_sub);
    if (!w.main && !w.sub) return;
    if (mode == 1 && l == 2 && (R(0x05) & 8)) m.hi = 11;                /* layer 3 in front of everything */
    int wide = mode >= 5, mosaic = (R(0x06) >> l & 1) && (mosaic_size() > 1 || wide), base = mode == 0 ? l * 32 : 0;
    if (mosaic || wide) layer_pixels(l, from, to, m.bpp, &m, base, wide, mosaic, &w);
    else if (m.bpp == 2) layer_pixels(l, from, to, 2, &m, base, 0, 0, &w);
    else if (m.bpp == 4) layer_pixels(l, from, to, 4, &m, 0, 0, 0, &w);
    else layer_pixels(l, from, to, 8, &m, 0, 0, 0, &w);
}

/* Mode 7: one layer, a map of 128 x 128 tiles, turned and stretched. $2133 bit 6 makes a second one of it, whose pixels carry a priority bit. */
static int clip10(int v) { return v & 0x2000 ? v | ~0x3FF : v & 0x3FF; }
static void draw_mode7(int l, int from, int to, int need_sub)
{
    Where w = where(l, need_sub);
    if (from == 0) { B.m7h = snes.m7hofs; B.m7v = snes.m7vofs; }
    if (!w.main && !w.sub) return;
    int sel = R(0x1A), a = snes.m7[0], b = snes.m7[1], c = snes.m7[2], d = snes.m7[3], cx = snes.m7[4], cy = snes.m7[5];
    int size = (int)mosaic_size(), mosaic = (R(0x06) >> l & 1) && size > 1, count = mosaic ? from % size : 0;
    int y = sel & 2 ? 255 - B.line : B.line;
    if (mosaic) y = (uint16_t)(y - size + ppu_mosaic_counter);
    int h = clip10(B.m7h - cx), v = clip10(B.m7v - cy);
    int px = (a * h & ~63) + (b * y & ~63) + (b * v & ~63) + cx * 256;
    int py = (c * h & ~63) + (d * y & ~63) + (d * v & ~63) + cy * 256;
    if (sel & 1) { px += a * to; py += c * to; a = (int16_t)-a; c = (int16_t)-c; }
    px += a * from; py += c * from;
    int maths = R(0x31) >> l & 1 ? MATHS : 0;
    for (int x = from; x <= to; x++, px += a, py += c) {
        int sx = px >> 8, sy = py >> 8, tile;
        if (!(sel & 0x80)) { sx &= 0x3FF; sy &= 0x3FF; }
        if ((sx | sy) & ~0x3FF) {                                       /* outside the map: tile 0, or nothing */
            if (!(sel & 0x40)) continue;
            tile = 0;
        } else tile = snes.vram[((sy & 0x3F8) << 4 | sx >> 3) * 2];
        int color = snes.vram[(tile << 6 | (sy & 7) << 3 | (sx & 7)) * 2 + 1], prio = 3;
        if (l) { prio = color & 0x80 ? 5 : 1; color &= 0x7F; }
        if (mosaic) {
            if (count == 0) { B.mosaic_color[l] = (uint8_t)color; B.mosaic_prio[l] = (uint8_t)prio; }
            else { color = B.mosaic_color[l]; prio = B.mosaic_prio[l]; }
            if (++count == size) count = 0;
        }
        if (!color) continue;
        uint16_t rgb = R(0x30) & 1 ? direct_color(color, 0) : color16((unsigned)color);
        put_main(&w, x, rgb, prio, maths);
        put_sub(&w, x, rgb, prio);
    }
}

/* ---- colour maths ------------------------------------------------------------------------------------------ */
INLINE uint16_t add(uint16_t a, uint16_t b, int half)
{
    unsigned r = (a & 31u) + (b & 31u), g = (a >> 5 & 31u) + (b >> 5 & 31u), l = (a >> 10 & 31u) + (b >> 10 & 31u);
    r >>= half; g >>= half; l >>= half;
    return (uint16_t)((r > 31 ? 31 : r) | (g > 31 ? 31 : g) << 5 | (l > 31 ? 31 : l) << 10);
}
INLINE uint16_t subtract(uint16_t a, uint16_t b, int half)
{
    int r = (a & 31) - (b & 31), g = (a >> 5 & 31) - (b >> 5 & 31), l = (a >> 10 & 31) - (b >> 10 & 31);
    return (uint16_t)((r < 0 ? 0 : r >> half) | (g < 0 ? 0 : g >> half) << 5 | (l < 0 ? 0 : l >> half) << 10);
}

/* one pixel: made black where the colour window says so, then the other screen's pixel (or the fixed colour) added or subtracted. Where the
 * sub screen is empty the fixed colour takes its place, and nothing is halved. */
INLINE uint16_t maths(uint16_t c, uint16_t other, int flags, int sub_there, int inside, uint8_t sel, uint8_t op, uint16_t fixed)
{
    int half = op >> 6 & 1;
    int black = sel >> 6, off = sel >> 4 & 3;                           /* 0 never, 1 outside the window, 2 inside, 3 always */
    if (black == 3) c = 0;                                              /* halving stays on in this case only */
    else if (black && inside == (black == 2)) { c = 0; half = 0; }
    if (!(flags & MATHS) || off == 3 || (off && inside == (off == 2))) return c;
    if (!(sel & 2)) other = fixed;
    else if (!sub_there) { other = fixed; half = 0; }
    return op & 0x80 ? subtract(c, other, half) : add(c, other, half);
}

static void color_maths(int from, int to, int hires)
{
    uint8_t sel = R(0x30), op = R(0x31);
    uint16_t fixed = (uint16_t)(snes.fixed_r | snes.fixed_g << 5 | snes.fixed_b << 10);
    if (!(sel >> 6) && (!(op & 0x3F) || (sel & 0x30) == 0x30)) return;  /* never black, never maths */
    const uint8_t *in = window(5);
    if (!hires) {
        for (int x = from; x <= to; x++) B.main[x] = maths(B.main[x], B.sub[x], B.flags[x], B.sub_prio[x], in[x], sel, op, fixed);
        return;
    }
    for (int x = from; x <= to; x++) {                                  /* a sub pixel is combined with the main pixel before it, already changed */
        uint16_t sub = B.sub[x];
        int p = x ? x - 1 : 0;
        B.sub[x] = maths(sub, x ? B.main[p] : 0, B.flags[p], B.sub_prio[p], in[x], sel, op, fixed);
        B.main[x] = maths(B.main[x], sub, B.flags[x], B.sub_prio[x], in[x], sel, op, fixed);
    }
}

/* ---- into the picture ---------------------------------------------------------------------------------------- */
INLINE uint32_t rgb32(uint16_t c, const uint8_t *lv) { return 0xFF000000u | (uint32_t)lv[c & 31] << 16 | (uint32_t)lv[c >> 5 & 31] << 8 | lv[c >> 10 & 31]; }

static void widen(uint32_t *row, int n) { for (int x = n - 1; x >= 0; x--) row[x * 2] = row[x * 2 + 1] = row[x]; }

static void draw_pixels(int from, int to)
{
    int mode = R(0x05) & 7, hires = mode == 5 || mode == 6 || (R(0x33) & 8), y = B.line - 1;
    uint32_t *row = pic.px[y];
    if (R(0x00) & 0x80) {
        memset(B.main + from, 0, (size_t)(to - from + 1) * 2);
        memset(B.sub + from, 0, (size_t)(to - from + 1) * 2);
    } else {
        int need_sub = hires || (R(0x30) & 2);
        draw_sprites(from, to, OBJ_PRIO[mode], need_sub);
        if (mode == 7) {
            draw_mode7(0, from, to, need_sub);
            if (R(0x33) & 0x40) draw_mode7(1, from, to, need_sub);
        } else for (int l = 0; l < 4 && LAYER[mode][l].bpp; l++) draw_layer(l, from, to, mode, need_sub);
        uint16_t back = color16(0);
        uint8_t backflags = R(0x31) & 0x20 ? MATHS : 0;
        for (int x = from; x <= to; x++) if (!(B.flags[x] & PRIO)) { B.main[x] = back; B.flags[x] = backflags; }
        if (need_sub) for (int x = from; x <= to; x++) if (!B.sub_prio[x]) B.sub[x] = back;
    }
    color_maths(from, to, hires);
    const uint8_t *lv = level[R(0x00) & 15];
    if (hires && pic.w == 256) {                                        /* the first hi-res line of the picture */
        pic.w = 512;
        for (int i = 0; i < y; i++) widen(pic.px[i], 256);
        widen(row, from);
    }
    if (pic.w == 256) for (int x = from; x <= to; x++) row[x] = rgb32(B.main[x], lv);
    else if (hires) for (int x = from; x <= to; x++) { row[x * 2] = rgb32(B.sub[x], lv); row[x * 2 + 1] = rgb32(B.main[x], lv); }
    else for (int x = from; x <= to; x++) row[x * 2] = row[x * 2 + 1] = rgb32(B.main[x], lv);
    pic.hires[y] |= hires != 0;
}

/* ---- the beam ---------------------------------------------------------------------------------------------- */
static void run_to(int dot)
{
    if (B.lookup <= 255 && B.lookup <= dot) {
        int to = dot < 255 ? dot : 255;
        look_up_sprites(B.lookup, to);
        B.lookup = to + 1;
    }
    if (B.line > 0) {
        if (B.fetch <= 263 && B.fetch <= dot) {
            int to = dot < 263 ? dot : 263;
            fetch_tiles(B.fetch, to);
            B.fetch = to + 1;
        }
        if (B.x <= 255 && dot > 22) {
            int to = dot - 22 < 255 ? dot - 22 : 255;
            if (B.x <= to) draw_pixels(B.x, to);
            B.x = to + 1;
            if (to == 255 && video_stats_on) video_stats_line(B.line);
        }
    }
    if (dot >= 270 && B.sprite_dot <= 69) {
        int to = dot - 270 < 69 ? dot - 270 : 69;
        if (B.sprite_dot <= to) fetch_sprites(B.sprite_dot, to);
        B.sprite_dot = to + 1;
    }
}

INLINE int over(void) { return B.line < 0 || B.sprite_dot > 69; }

int beam_dot(uint64_t clock)
{
    if (B.line != snes.line || clock < snes.line_start) return 340;
    uint64_t h = clock - snes.line_start;                               /* two dots are 6 clocks long, the others 4 */
    return h > 1363 ? 340 : (int)(h <= 1292 ? h : h <= 1310 ? h - 2 : h - 4) >> 2;
}

void beam_finish(void)
{
    if (over()) return;
    run_to(340);
    if (ppu_fb && B.line > 0) {
        uint32_t *out = ppu_fb + (B.line - 1) * 256, *in = pic.px[B.line - 1];
        for (int x = 0; x < 256; x++) out[x] = pic.w == 256 ? in[x] : in[x * 2 + 1];
    }
}

void beam_catch_up(uint64_t clock)
{
    if (over()) return;
    int dot = beam_dot(clock);
    if (dot >= 340) beam_finish(); else run_to(dot);
}

void beam_line(int line)
{
    static int ready;
    if (!ready) { ready = 1; tables(); }
    beam_finish();
    int wanted = video_on || ppu_fb;
    if (line == 1) {
        ppu_mosaic_counter = R(0x06) & 15 ? (int)mosaic_size() + 1 : 0;
        pic.w = 256;
        memset(pic.hires, 0, sizeof pic.hires);
    }
    if (line && ppu_mosaic_counter && !--ppu_mosaic_counter && (R(0x06) & 15)) ppu_mosaic_counter = (int)mosaic_size();
    if (!wanted) { B.line = -1; return; }
    if (B.line != line - 1) memset(B.obj_color, 0, sizeof B.obj_color); /* pictures were just switched on, or a state was loaded */
    B.line = line;
    B.now = !B.now;
    B.lookup = B.fetch = B.x = B.sprite_dot = 0;
    memset(B.flags, 0, sizeof B.flags);
    memset(B.sub_prio, 0, sizeof B.sub_prio);
    if (line == VIDEO_H_LINES && ppu_fb && !video_on) beam_finish();    /* the old way: nobody calls video_picture() before looking at it */
}

void beam_mosaic_write(uint8_t v)               /* switched on inside a picture: a block begins here */
{
    if (!(R(0x06) & 15) && (v & 15)) ppu_mosaic_counter = (v >> 4) + 2;
}

const VideoPicture *video_picture(void)
{
    beam_finish();
    return &pic;
}

int video_write_ppm(const char *path)
{
    const VideoPicture *p = video_picture();
    FILE *f = fopen(path, "wb");
    if (!f) return 0;
    static uint8_t out[VIDEO_H_LINES * VIDEO_PITCH * 3];
    uint8_t *o = out;
    for (int y = 0; y < VIDEO_H_LINES; y++) for (int x = 0; x < p->w; x++) {
        uint32_t c = p->px[y][x];
        *o++ = c >> 16 & 255; *o++ = c >> 8 & 255; *o++ = c & 255;
    }
    fprintf(f, "P6 %d %d 255\n", p->w, VIDEO_H_LINES);
    int ok = fwrite(out, 1, (size_t)(o - out), f) == (size_t)(o - out);
    return fclose(f) == 0 && ok;
}
