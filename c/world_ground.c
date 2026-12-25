/* How high the ground is at a place of the level, $B7C766-$B7D4B0. docs/world.md
 * The map's word at the place gives a block of 32 x 32 pixels, BlockTerrain gives a shape for its left and one for its right half, and the shape gives the
 * height for each of its 16 columns of pixels. Some shapes also tell their underside (UndersideY). */
#include "game.h"
#include "object.h"
#include "world.h"

#define ShapeLimit     W16(0x001E)      /* scratch */
/* the borders between places in front of and behind something, and one limit for each part between them ($BB9FAF fills them, probably) */
#define PartEnd(i)     W16(0x18B7 + 2 * (i))
#define PartLimit(i)   W16(0x18C1 + 2 * (i))

enum {
    ROW = 32,                                               /* pixels: a block is 32 x 32 */
    FULL = 0x1F,                                            /* solid up to the block's upper edge: the block above decides */
    EMPTY = 0xFFFF,
    BASE = 0x6200,                                          /* height of the map's upper edge: $6300 - y of the level */
    SHAPES = 0xB7D07B, SHAPE_COUNT = 0x54,
    STEEPNESS = 0xB7CFD0,                                   /* a word for each shape */
    TWO_THIRDS = 0xB7D490,                                  /* 32 bytes: (2 * i + 4) / 3 */
    PLATFORM_FOR_ALL = 0x1000,                              /* OBJ_COLLIDES of a platform: carries everybody, not only the Kongs */
};

static bool less(u16 a, u16 b) { return (u16)(a - b) & 0x8000; }            /* cmp, bmi */
/* who asks: one of the objects, or the block $080A before them */
static bool is_asker(u16 object) { return object == OBJECTS_FIRST - OBJECT_SIZE || is_object(object); }

/* ---- the shapes, $B7D123-$B7D48F ----------------------------------------------------------------------------------------------------
 * x = column 0-15 of the half block. The result is the height in the block, 0-31; a negative one means: nothing here, look one block further down. */

/* the lower edge of a shape, `limit` pixels above the block's lower edge; nothing below it. */
static u16 with_underside(u16 limit, u16 steepness)
{
    ShapeLimit = limit;
    if ((((PointY - 1) & 31) ^ 31) < limit) return EMPTY;
    UndersideY = 0x102 + (u16)~(limit | GroundRow);
    UndersideKind = (GroundKind & GROUND_MIRRORED) | steepness;
    return FULL;
}

static u16 shape_height(u16 shape, u16 x)
{
    static const s8 two_in_three[] = { 28, 24, 20, 16, 12, 8, 4, 0, -4, -8 };              /* shapes $23 down to $1A */
    u16 below_top = (PointY - 1) & 31;                      /* of the asked place, pixels from the block's upper edge */

    if (shape >= 0x01 && shape <= 0x08) return 0x1F - 4 * (shape - 0x01);                   /* flat: 31, 27, 23 ... 3 */
    if (shape >= 0x09 && shape <= 0x10) return x / 4 + 4 * (shape - 0x09);                  /* 1 in 4, over 8 half blocks */
    if (shape >= 0x11 && shape <= 0x19) return x / 2 + 4 * (shape - 0x12);                  /* 1 in 2 */
    if (shape >= 0x1A && shape <= 0x23) return rom8(TWO_THIRDS + x) + two_in_three[0x23 - shape];    /* 2 in 3 */
    if (shape >= 0x24 && shape <= 0x2E) return x + 4 * (shape - 0x27);                      /* 1 in 1 */
    if (shape >= 0x2F && shape <= 0x35) return 2 * x + 8 * (shape - 0x32);                  /* 2 in 1 */
    if (shape >= 0x36 && shape <= 0x3A) return 4 * x + 16 * (shape - 0x39);                 /* 4 in 1 */

    switch (shape) {
    case 0x3B: { u16 h = 4 * x - 16; return less(h, 15) ? h : 15; }                         /* steep up to a flat top */
    case 0x3C: { u16 h = 4 * x - 16; return less(h, 15) ? 15 : h; }                         /* flat, then steep */
    case 0x49: { u16 h = 2 * x; return less(h, 15) ? h : 15; }
    case 0x4A: { u16 h = 2 * x; return less(h, 15) ? 15 : h; }
    case 0x3D: return FULL;
    case 0x3E: return 0x0F;
    /* a rope or a post at the edge, 4 pixels wide, beside or above something */
    case 0x3F: if (x < 4) GroundKind |= GROUND_ROPE | GROUND_ROPE_END; return 0x13;
    case 0x46: if (x < 4) { GroundKind |= GROUND_ROPE; return FULL; } return 0x13;
    case 0x41: if (x < 4) { GroundKind |= GROUND_ROPE; return FULL; } return EMPTY;
    case 0x42:                                              /* a rope across in the middle; where the two meet both bits are set */
        if (x >= 4) { GroundKind |= GROUND_ROPE_ACROSS; return 0x0F; }
        GroundKind |= GROUND_ROPE;
        if (below_top >= 12 && below_top < 16) GroundKind |= GROUND_ROPE_ACROSS;
        return FULL;
    case 0x43: if (x < 4 && below_top < 24) { GroundKind |= GROUND_ROPE; return FULL; } return EMPTY;
    case 0x44: if (x < 4 && below_top < 16) { GroundKind |= GROUND_ROPE; return FULL; } return EMPTY;
    case 0x45: if (x < 4 && below_top < 8)  { GroundKind |= GROUND_ROPE; return FULL; } return EMPTY;
    case 0x50: if (x < 4) { GroundKind |= GROUND_ROPE; return 0x0F; } return EMPTY;
    case 0x40: GroundKind |= GROUND_ROPE_ACROSS; return 0x0F;
    case 0x53: GroundKind |= GROUND_ROPE_ACROSS; return FULL;
    case 0x47: GroundKind |= GROUND_STICKY; return FULL;
    case 0x48: GroundKind |= GROUND_STICKY; return 0x0F;
    /* solid above, open below */
    case 0x4B: return with_underside(x, 3);
    case 0x4C: return with_underside(x + 16, 3);
    case 0x4E: return with_underside(4 * x, 6);
    case 0x4D:                                              /* the upper half */
        if (below_top >= 16) return EMPTY;
        UndersideY = 0x102 + (u16)~(16 | GroundRow);
        UndersideKind = 0;
        return FULL;
    case 0x52:                                              /* all of it */
        UndersideY = 0x102 + (u16)~GroundRow;
        UndersideKind = GroundKind & GROUND_MIRRORED;
        return FULL;
    case 0x4F: return x < 8 ? FULL : EMPTY;
    case 0x51: return x < 2 ? FULL : EMPTY;
    }
    return EMPTY;                                           /* shape 0 has a routine for it, but is not asked */
}

/* $B7CF68: height in one block of the map; `place` = bytes from the map's start. Sets GroundKind if the block has a shape.
 * Bug of the original: it means to leave out empty places (word 0), but a tyx between the lda and the beq makes it test `place`: the map's very first block is never
 * solid, and block 0 is looked up like any other. */
static u16 block_height(u16 place)
{
    ASSUME(MapBank == 0x7F && BlockTerrainBank >= 0xC0);    /* the map is unpacked to $7F0000 ($B3D8E1, $B3D917); the shapes stay in ROM ($B7F28D) */
    ASSUME(MapAddress + place < 0xFFFF);                    /* the map lies in this one bank */
    GroundX = PointBlockX;
    u16 word = GroundWord = mem16(((u32)MapBank << 16 | MapAddress) + place);
    if (place == 0) return EMPTY;
    if (word & 0x4000) GroundX = PointBlockX ^ 31;
    if ((word & 0x3FFF) >= BlockCount) return EMPTY;
    u32 terrain = ((u32)BlockTerrainBank << 16 | BlockTerrain) + (u16)((word & 0x3FFF) * 4) + (GroundX & 16 ? 2 : 0);
    u16 kind = mem16(terrain);
    if (kind & 0x8000) GroundX ^= 15;
    GroundKind = word & 0x4000 ? kind ^ 0x8000 : kind;
    u16 shape = kind & 0xFF;
    if (shape == 0) return EMPTY;
    ASSUME(shape < SHAPE_COUNT);                            /* the table of routines ends there */
    GroundShape = rom16(SHAPES + 2 * shape);
    u16 h = shape_height(shape, GroundX & 15);
    return less(h, FULL) ? h : FULL;
}

/* flat ground (shapes 0-8) that one can jump through from below */
static u16 with_platform(u16 kind) { return (u16)((kind & 0x7FFF) - GROUND_OPEN_BELOW) < 9 ? kind | GROUND_PLATFORM : kind; }

/* the end of all readers: the shape's number in GroundKind gives way to its steepness. GroundKindFirst keeps the number. h = height in the block. */
static void finish_kind(u16 h)
{
    u16 kind = GroundKind = with_platform(GroundKind);
    PointX = kind;
    GroundKind &= ~0x7F;
    u16 steep = rom16(STEEPNESS + 2 * (kind & 0x7F)) & 0x801F;
    if (!(steep & 0x8000)) GroundKind |= steep;
    else if (h != 0x0F) GroundKind |= steep & GROUND_STEEPNESS;             /* half of the shape is flat */
    GroundKindFirst = with_platform(GroundKindFirst);
}

/* object, y: what the original leaves in X and Y: X as it was, Y the height in the block, or the last place looked at */
typedef struct { u16 height, y, object; bool c; } Ground;            /* c: the carry flag it leaves */
static Ground found(u16 height, u16 base, u16 y) { return (Ground){ height + base, y, AskingObject, height + base > 0xFFFF }; }

/* The maps that lie row by row: $B7C942 (32 blocks in a row), $B7CB2B (80), $B7CC25 (96). ($B7CA37, 16 in a row, is in no table: dead.) */
static Ground ground_in_rows(u16 place, u16 row_bytes)
{
    u16 h = block_height(place);
    GroundKindFirst = GroundKind;
    if (h & 0x8000) {                                       /* nothing: up to two blocks further down, from their upper edges */
        PointY = 1;
        for (int more = 2; h & 0x8000; more--) {
            if (more == 0) { GroundKind = 0; return (Ground){ NO_GROUND, place, AskingObject, 1 }; }
            place += row_bytes;
            GroundRow -= ROW;
            h = block_height(place);
        }
    } else if (h == FULL) {                                 /* solid to the edge: the ground may go on in the block above */
        PointX = GroundKind;
        u16 above = block_height(place - row_bytes);
        if (!(above & 0x8000)) {
            u16 height = (above | ROW) + GroundRow;
            finish_kind(above);
            return found(height, BASE, above);
        }
        GroundKind = PointX;
    }
    finish_kind(h);
    return found(h | GroundRow, BASE, h);
}
static u16 start_in_rows(void)                              /* the offset in pixels of the row, from the map's start */
{
    PointBlockX = PointX & 31;
    GroundKind = 0;
    GroundRow = (u16)-(PointY - 0x100) & 0xFFE0;
    PointX = (PointX & 0xFFE0) >> 4;                        /* bytes from the row's start */
    return GroundRow ^ 0xFFE0;
}
static Ground ground_32_wide(void) { u16 row = start_in_rows(); return ground_in_rows(2 * row + PointX, 0x40); }
/* these two add with the carry of the first sum: above the map's first row the original reads one byte further on */
static Ground ground_80_wide(void)
{
    u16 row = ShapeLimit = start_in_rows();
    u32 sum = (u16)(4 * row) + row;
    return ground_in_rows((u16)sum + PointX + (sum >> 16), 0xA0);
}
static Ground ground_96_wide(void)
{
    u16 two = ShapeLimit = 2 * start_in_rows();
    u32 sum = (u16)(2 * two) + two;
    return ground_in_rows((u16)sum + PointX + (sum >> 16), 0xC0);
}

/* $B7CD1F: the maps that lie column by column, 16 blocks each; $B7CE43: 32 blocks each. Places above and below the map count as its first and last row.
 * Two bugs of the original in the one for 32: it takes every 16th block for the end of the column, so there it does not look further down or up; and solid up to the
 * map's upper edge gives $01FF, the height for 16 blocks. No level shows it as far as was looked. */
static Ground ground_in_columns(u16 blocks)
{
    u16 height_in_pixels = blocks * ROW, rows = height_in_pixels - ROW;
    PointBlockX = PointX & 31;
    GroundKind = 0;
    u16 y = PointY - 0x100;
    if (y & 0x8000) y = 0;
    if (y >= height_in_pixels) y = height_in_pixels - 1;
    GroundRow = (u16)-y & rows;
    PointX = (PointX & 0xFFE0) * (blocks / 16);
    u16 place = ((GroundRow ^ rows) >> 4) + PointX;
    u16 h = block_height(place), height;
    bool no_shape_carry = place != 0 && ((GroundWord & 0x3FFF) >= BlockCount || (GroundKind & 0xFF) != 0);
    GroundKindFirst = GroundKind;
    if (h & 0x8000) {
        PointY = 1;
        for (int more = 2; h & 0x8000; more--) {
            if (more) place += 2;
            if (more == 0 || !(place & 0x1E)) {             /* the column is at its end */
                bool c = more < 2 || no_shape_carry;
                GroundKind = 0;
                return (Ground){ NO_GROUND, place, AskingObject, c };
            }
            GroundRow -= ROW;
            h = block_height(place);
        }
        height = h | GroundRow;
    } else if (h == FULL) {
        if (!(place & 0x1E)) height = 0x1FF;
        else {
            PointX = GroundKind;
            u16 above = block_height(place - 2);
            if (above & 0x8000) { GroundKind = PointX; height = h | GroundRow; }
            else { h = above; height = (above | ROW) + GroundRow; }
        }
    } else height = h | GroundRow;
    finish_kind(h);
    if (UndersideY != 0) UndersideY += height_in_pixels;
    if (height == 0x1FF) height = 0x800;                    /* solid up to the map's upper edge: much higher, so that nobody walks over it */
    return found(height, BASE - height_in_pixels, h);
}

/* ---- levels with a ground of their own ---- */

/* $B7C81B: layout 20: above y = $0148 there are only two walls */
static Ground ground_between_walls(u16 object, u16 y)
{
    if (PointY >= 0x148) return ground_32_wide();
    GroundKind = GroundKindFirst = 0;
    if (PointX < 0x10) return (Ground){ 0x6301, y, object, 0 };
    if (PointX >= 0xF0) return (Ground){ 0x6301, y, object, 1 };
    return (Ground){ NO_GROUND, y, object, 0 };
}

/* a floor from inner_left to inner_right, a step beside it on both sides, and walls: layouts 13 and 19. c = the last comparison of the original */
static Ground room(u16 inner_left, u16 inner_right, u16 floor, u16 left, u16 right, u16 step, u16 wall, u16 object, u16 y)
{
    u16 x = PointX;
    u16 height = x >= inner_left && x < inner_right ? floor : x >= left && x < right ? step : wall;
    return (Ground){ height, y, object, height == wall && x >= right };
}
/* $B7C8AC: layout 13 */
static Ground ground_room_1(u16 object, u16 y)
{
    GroundKind = GroundKindFirst = 0;
    return room(0x46, 0x1BC, 0x612E, 0x28, 0x1D4, 0x6152, 0x6328, object, y);
}
/* $B7C8D2: layout 19: something hangs from above, open in the middle from $E0 to $120, with slopes on both sides of the opening */
static Ground ground_room_2(u16 object, u16 y)
{
    GroundKind = GroundKindFirst = UndersideKind = 0;
    u16 x = PointX, hangs = 0x120;
    if (x >= 0xE0 && x < 0x120) hangs = 0;
    else if (x >= 0xA0 && x < 0x160) {
        u16 along = x < 0xE0 ? x : -x;
        y = UndersideKind = x < 0xE0 ? 0x8002 : 0x0002;
        hangs = 0x120 + ((along & 0x3E) >> 2) + (along >> 1 & 1);
    }
    if (hangs >= PointY) {                                  /* inside of it */
        UndersideY = hangs + 1;
        GroundKindFirst = 1;
        return (Ground){ 0x6228, y, object, 1 };
    }
    UndersideY = 0;
    return room(0x38, 0x1C8, 0x6140, 0x28, 0x1D8, 0x6194, 0x62FF, object, y);
}

/* ---- asking ---------------------------------------------------------------------------------------------------------------------- */
enum { G32 = 0xC942, G80 = 0xCB2B, G96 = 0xCC25, GCOLUMNS = 0xCD1F, GCOLUMNS32 = 0xCE43, GWALLS = 0xC81B, GROOM1 = 0xC8AC, GROOM2 = 0xC8D2,
       GPLATFORMS = 0xC76D, GPRIORITY = 0xC840 };

/* the map alone. object, y: X and Y as the original has them on entry */
static Ground map_ground(u16 routine, u16 object, u16 y)
{
    switch (routine) {
    case G32:        return ground_32_wide();
    case G80:        return ground_80_wide();
    case G96:        return ground_96_wide();
    case GCOLUMNS:   return ground_in_columns(16);
    case GCOLUMNS32: return ground_in_columns(32);
    case GWALLS:     return ground_between_walls(object, y);
    case GROOM1:     return ground_room_1(object, y);
    case GROOM2:     return ground_room_2(object, y);
    }
    ASSUME(!"the ground's routine is one of the table $B7B01B");
    return (Ground){ NO_GROUND, y, object, 0 };
}

/* is the place in, or up to 79 pixels above, this platform, and does it carry the one who asks? */
static bool on_platform(u16 platform)
{
    if (platform == 0) return false;
    ASSUME(is_object(platform));
    u16 x = PointX + 0x100;
    if (x < OBJ_4C(platform) || x >= OBJ_4E(platform)) return false;
    if (PointY >= OBJ_52(platform) || (u16)(PointY + 0x4F) < OBJ_50(platform)) return false;
    return (OBJ_COLLIDES(platform) & PLATFORM_FOR_ALL) || AskingObject == ActiveKong || AskingObject == OtherKong || AskingObject == KongsVehicle;
}

/* $B7C76D: LevelFlags2 & 0040: up to two objects are ground, too.
 * Oddity: where the map's ground is above the platform, the height is given one pixel too high (a carry that is not set before sbc). */
static Ground ground_with_platforms(u16 y)
{
    u16 platform = on_platform(Platform1) ? Platform1 : on_platform(Platform2) ? Platform2 : 0;
    if (platform == 0) return map_ground(MapGroundRoutine, AskingObject, y);
    y = PointY;
    u16 top = OBJ_50(platform), bottom = OBJ_52(platform);
    u16 map = map_ground(MapGroundRoutine, AskingObject, y).height;
    bool map_below = map & 0x8000;                          /* the map leaves room under the platform */
    if (!map_below) {
        u16 map_y = 0x6300 - map;
        if (map_y < top) return (Ground){ map + 1, y, AskingObject, map_y > 0x6300 };
        map_below = (u16)(map_y + 0x10) < bottom;
    }
    if (map_below && y >= top) UndersideY = bottom;
    GroundKind = GroundKindFirst = 0;
    return (Ground){ 0x6300 - top, y, AskingObject, top >= 0x6300 };
}

/* $B7C840: LevelFlags & 0200: whether something is ground depends on the priority of the one who asks. Solid ground is for those of priority 2; for the other ones there is
 * none. Ground that is open below is for priority 3 anywhere, and for the others only in some parts of the way (PartEnd, PartLimit). Everything counts as open below. */
static Ground ground_by_priority(u16 object, u16 y)
{
    u16 x = PointX;
    Ground g = map_ground(MapGroundRoutine, object, y);
    g.y = x;
    g.c = 1;
    if (g.height & 0x8000) return g;
    ASSUME(is_asker(g.object));
    GroundKindFirst |= GROUND_OPEN_BELOW;
    u16 priority = OBJ_ATTR(g.object) & ATTR_PRIORITY;
    bool stands = true;
    if (!(GroundKind & GROUND_OPEN_BELOW)) {
        g.c = priority >= 0x2000;
        stands = priority == 0x2000;
    } else if (priority != 0x3000) {
        x += 0x100;
        if (x < PartEnd(0)) g.c = 0;
        else {
            int part = x < PartEnd(1) ? 0 : x < PartEnd(2) ? 1 : x < PartEnd(3) ? 2 : 3;
            stands = g.c = x >= PartLimit(part);
        }
    }
    if (!stands) g.height = NO_GROUND;
    return g;
}

static Ground ground(u16 routine, u16 object, u16 y)
{
    if (routine == GPLATFORMS) return ground_with_platforms(y);
    if (routine == GPRIORITY) return ground_by_priority(object, y);
    return map_ground(routine, object, y);
}

/* $B7C766: height of the ground at a place, from that place downwards (three blocks at most), or a little above it if the place is in
 * solid ground. $6300 - y; NO_GROUND = none. x, y in the level. GroundKind tells what it is. */
GroundAnswer ask_ground(u16 x, u16 y, u16 object, u16 y_register)
{
    PointY = y;
    PointX = x - 0x100;
    AskingObject = object;
    cpu.db = 0xB7;
    Ground g = ground(GroundRoutine, object, y_register);
    return (GroundAnswer){ g.height, g.y, g.c };
}
u16 ground_below(u16 x, u16 y, u16 object) { return ask_ground(x, y, object, 0).height; }

static void ask(u16 routine)
{
    ASSUME(is_asker(AskingObject));
    Ground g = ground(routine, cpu.x, cpu.y);
    cpu.a = g.height; cpu.x = g.object; cpu.y = g.y; cpu.c = g.c;
}
NATIVE(0xB7C766, ground_at_point, RTL, A | X | Y | C)       /* X stays */
{
    ASSUME(is_asker(cpu.x));
    GroundAnswer g = ask_ground(PointX + 0x100, PointY, cpu.x, cpu.y);
    cpu.a = g.height; cpu.y = g.y; cpu.c = g.c;
}
/* the same from the inside: entered through GroundRoutine and MapGroundRoutine */
NATIVE(0xB7C942, ground_32_wide, RTL, A | X | Y | C) { ask(G32); }
NATIVE(0xB7CB2B, ground_80_wide, RTL, A | X | Y | C) { ask(G80); }
NATIVE(0xB7CC25, ground_96_wide, RTL, A | X | Y | C) { ask(G96); }
NATIVE(0xB7CD1F, ground_in_columns_16, RTL, A | X | Y | C) { ask(GCOLUMNS); }
NATIVE(0xB7CE43, ground_in_columns_32, RTL, A | X | Y | C) { ask(GCOLUMNS32); }
NATIVE(0xB7C81B, ground_between_walls, RTL, A | X | Y | C) { ask(GWALLS); }
NATIVE(0xB7C8AC, ground_room_1, RTL, A | X | Y | C) { ask(GROOM1); }
NATIVE(0xB7C8D2, ground_room_2, RTL, A | X | Y | C) { ask(GROOM2); }
NATIVE(0xB7C76D, ground_with_platforms, RTL, A | X | Y | C) { ask(GPLATFORMS); }
NATIVE(0xB7C840, ground_by_priority, RTL, A | X | Y | C) { ask(GPRIORITY); }
