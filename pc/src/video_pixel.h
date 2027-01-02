/* Small parts of the picture chip that both renderers use: pc/src/video_beam.c (the console's 256 pixels) and pc/src/video_wide.c (what lies beside them). */
#ifndef VIDEO_PIXEL_H
#define VIDEO_PIXEL_H
#include <stdint.h>
#include "snes.h"

extern uint64_t pixel_spread[2][256];           /* video_beam.c, "tables" */
extern uint8_t pixel_level[16][32];
const uint8_t *beam_window(int k);              /* for each of the 256 pixels: inside layer k's window? 0-3 the layers, 4 sprites, 5 colour */

#define R(n) snes.ppureg[n]
#define INLINE static inline __attribute__((always_inline))

enum { MATHS = 0x80, PRIO = 0x0F };             /* a main pixel's flags: takes part in colour maths; priority, 0 = backdrop */

INLINE uint16_t vram16(unsigned word) { word &= 0x7FFF; return (uint16_t)(snes.vram[word * 2] | snes.vram[word * 2 + 1] << 8); }
INLINE uint16_t color16(unsigned i) { return (uint16_t)(snes.cgram[i * 2] | snes.cgram[i * 2 + 1] << 8); }

static const uint8_t OBJ_W[8][2] = {{8,16},{8,32},{8,64},{16,32},{16,64},{32,64},{16,32},{16,32}};
static const uint8_t OBJ_H[8][2] = {{8,16},{8,32},{8,64},{16,32},{16,64},{32,64},{32,64},{32,32}};

typedef struct { int x, y, w, h; } Obj;
INLINE Obj obj_at(int i)
{
    uint8_t high = snes.oam[0x200 + (i >> 2)] >> ((i & 3) * 2);
    int size = R(0x01) >> 5, large = high >> 1 & 1;
    return (Obj){snes.oam[i * 4] - (high & 1 ? 256 : 0), snes.oam[i * 4 + 1], OBJ_W[size][large], OBJ_H[size][large]};
}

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
    const uint64_t *s = pixel_spread[flip];
    uint64_t v = s[plane[0] & 255] | s[plane[0] >> 8] << 1;
    if (pairs > 1) v |= s[plane[1] & 255] << 2 | s[plane[1] >> 8] << 3;
    if (pairs > 2) v |= s[plane[2] & 255] << 4 | s[plane[2] >> 8] << 5 | s[plane[3] & 255] << 6 | s[plane[3] >> 8] << 7;
    return v;
}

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

INLINE uint32_t rgb32(uint16_t c, const uint8_t *lv) { return 0xFF000000u | (uint32_t)lv[c & 31] << 16 | (uint32_t)lv[c >> 5 & 31] << 8 | lv[c >> 10 & 31]; }
#endif
