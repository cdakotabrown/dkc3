/* Bananas, $B7E49C-$B7F28C. docs/world.md
 * They are no objects: a level has groups of them, each a small picture of up to 16 rows with one bit for each banana, 8 pixels apart. A Kong that touches one clears its bit; the banana
 * then flies to the counter in the upper left corner. */
#include "game.h"
#include "object.h"
#include "kernel.h"
#include "world.h"

/* ---- a group, 16 bytes each from $7E6780, in the order of the level's list: column by column, in a column from top to bottom. One more with x = $FFFF ends them ---- */
#define GROUP(g, n)      W16(0x6780 + (u16)(g) + (n))
#define GROUP_X(g)       GROUP(g, 0)
#define GROUP_Y(g)       GROUP(g, 2)
#define GROUP_SPAN(g)    GROUP(g, 4)    /* columns of bananas * 2 */
#define GROUP_WIDTH(g)   GROUP(g, 6)    /* pixels */
#define GROUP_KIND(g)    GROUP(g, 8)    /* 0006 which picture (GroupTile), 00F0 one bit, shown if it is in ShownKinds, 3000 priority */
#define GROUP_BITS(g)    GROUP(g, 10)   /* address in $7E: a word for each column of bananas, bit 15 = upper row */
#define GROUP_BACK(g)    GROUP(g, 12)   /* where to look in the column before, $FFFF = none */
#define GROUP_ON(g)      GROUP(g, 14)   /* where to look in the next column */
enum { GROUP_SIZE = 16, GROUPS_MOST = (0x7380 - 0x6780) / 16, GROUP_TALL = 0x167 /* rows of the screen and of the largest group, and a little */ };

/* ---- bananas on their way to the counter, up to 32: four lists of words from $7E9782; positions and speeds on the screen, 1/256 pixel ---- */
#define FLYING_LAST      W16(0x9780)   /* offset of the last one, $FFFE = none */
#define FLYING_X(i)      W16(0x9782 + (i))
#define FLYING_XSPEED(i) W16(0x97C2 + (i))
#define FLYING_Y(i)      W16(0x9802 + (i))
#define FLYING_YSPEED(i) W16(0x9842 + (i))
enum { FLYING_MOST = 0x40 };

#define BananaWorthLess1 W16(0x18EF)   /* decimal: 0 = one banana counts 1; $9998 would make it -1 */
#define Bananas          W16(0x05D3)    /* decimal */
#define CounterGoal      W16(0x18CD)    /* decimal: what has arrived (world_status.c shows it) */
#define CounterShown     W16(0x18CB)    /* decimal: follows it one by one (world_status.c) */
#define CounterTime      W16(0x18CF)    /* frames the counter is still on the screen */
#define GroupTile(k)     W16(0x18F7 + (k))      /* k = 0, 2, 4, 6: as in OAM: palette, first tile ($BB9A87) */
#define FirstGroup       W16(0x18F3)    /* where drawing begins: near the picture's upper left corner */
#define ShownKinds       W16(0x18F5)    /* $10 */
/* what collects them: left, top, width, height of three boxes; width 0 = none */
#define TAKER_LEFT(i)    W16(0x18FF + (i))
#define TAKER_TOP(i)     W16(0x1905 + (i))
#define TAKER_WIDTH(i)   W16(0x190B + (i))
#define TAKER_HEIGHT(i)  W16(0x1911 + (i))

/* scratch of the direct page; later code gets the last values, so they lie where the original has them */
#define T1A  W16(0x1A)
#define T1C  W16(0x1C)
#define T1E  W16(0x1E)
#define HighBitsAt   W8(0x20)           /* $60 + byte of OAM's high bits; $80 = the sprite table is full */
#define BitsAt       W16(0x21)          /* bank $7E in $23 */
#define T24  W16(0x24)
#define T26  W16(0x26)
#define T28  W16(0x28)
#define T2A  W16(0x2A)
#define T2C  W16(0x2C)
#define T2E  W16(0x2E)
#define T30  W16(0x30)
#define HighBits     W8(0x32)           /* two for each sprite, with a 1 behind them that falls out when the byte is full */
#define ColumnStart  W16(0x36)

/* tables in this bank */
enum {
    GROUP_FORMATS = 0xB7E747,           /* for each map format: mask of x, of y, routine that shifts y */
    BIT_WORDS = 0xB7E725,               /* [n] = 1 << (n - 1) */
    ROWS_BELOW_TOP = 0xB7EE87, ROWS_ABOVE_BOTTOM = 0xB7EEA9,        /* masks of the rows on the screen */
    ROWS_TO = 0xB7EEC9, ROWS_FROM = 0xB7EEE9,                       /* rows 0..n and n..15 */
    COLUMN_TILE = 0xB7EF0B, COLUMN_X = 0xB7EF4B,
    WITHOUT_FIRST = 0xB7EF8D,           /* a byte without its highest bit that is 1 */
    ROW_Y = 0xB7F08D, ROW_Y_LOW = 0xB7F18D,                         /* place of that bit: row * 8, for the upper and the lower byte */
};

static u16 add_decimal(u16 a, u16 b, bool carry)
{
    u16 r = 0;
    for (int d = 0; d < 16; d += 4) {
        int t = (a >> d & 15) + (b >> d & 15) + carry;
        if (t > 9) t += 6;
        carry = t > 15;
        r |= (t & 15) << d;
    }
    return r;
}
static u16 one_banana_more(u16 count) { u16 v = add_decimal(BananaWorthLess1, count, 1); return v & 0x8000 ? 0 : v; }

/* ---- a level begins, $B7E4B7 ------------------------------------------------------------------------------------------------------------ */
/* The bits of one group, column after column from the left. A column ends when a 1 falls out that was put in at the top: so the number of rows is given by where it starts. */
static void unpack_group(u32 from, u16 columns)
{
    u16 fresh = rom16(BIT_WORDS + (rom8(from) * 2 & 0x7F)), at = BitsAt;
    W16(0x34) = W16(0x32) = fresh;
    from++;
    T28 = columns;
    u16 left = 0; int have = 0;
    do {
        u16 column = fresh;
        for (bool full = false; !full; ) {
            if (have == 0) { left = rom16(from); from += 2; have = 16; }
            full = column & 1;
            column = column >> 1 | (left & 1) << 15;
            left >>= 1; have--;
        }
        W16(at) = column;
        T1A = left | 1 << have;         /* the original's reader, with its own mark behind the bits that are left */
        at += 2;
    } while (--T28);
    BitsAt = at;
}

/* $B7E62E: from every group a way back to the column before and on to the next one, so that the groups near the picture are found without looking at all */
static void link_columns(u16 end)
{
    T2C = end;
    for (;;) {
        T2A = T2C - GROUP_SIZE;
        u16 start = GROUP_BACK(T2C);                        /* for a column's first group: the start of the column before */
        if (start == 0) break;
        T2C = start;
        if (start == T2A) continue;                         /* a single group */
        T2E = start - GROUP_SIZE;
        T30 = GROUP_BACK(start);
        T1E = GROUP_Y(T2E);
        for (u16 g = T2A; g != T2C; ) {
            if (GROUP_Y(g) >= T1E) { GROUP_BACK(g) = T2E; g -= GROUP_SIZE; continue; }
            if (T2E == T30) { for (;; g -= GROUP_SIZE) { GROUP_BACK(g) = T2E; if (g == T2C) break; } break; }
            T2E -= GROUP_SIZE;
            T1E = GROUP_Y(T2E);
        }
    }
    for (int g = T2A; g >= 0; g -= GROUP_SIZE) GROUP_BACK(g) = 0xFFFF;

    T2C = 0;
    for (;;) {
        T2A = T2C + GROUP_SIZE;
        u16 start = GROUP_ON(T2C);
        if (start == 0) break;
        T2C = start;
        if (start == T2A) continue;
        T2E = start;
        T30 = GROUP_ON(start);
        T1E = GROUP_Y(start) + GROUP_TALL;
        for (u16 g = T2A; g < T2C; ) {
            if (GROUP_Y(g - GROUP_SIZE) < T1E) { GROUP_ON(g) = T2E; g += GROUP_SIZE; continue; }
            if ((u16)(T2E + GROUP_SIZE) >= T30) { for (; g < T2C; g += GROUP_SIZE) GROUP_ON(g) = T2E; break; }
            T2E += GROUP_SIZE;
            T2A = g;
            T1E = GROUP_Y(T2E) + GROUP_TALL;
        }
    }
}

/* $B7E4B7: the level's list at $ECD000 (4 bytes a group: kind and x, y, number of its picture) */
void place_bananas(void)
{
    enum { LIST = 0xECD000, KIND_BITS = 0xB7E72F, BITS_FIRST = 0x7380 };
    BananaWorthLess1 = 0;
    CounterGoal  = Bananas >= 0x109 ? 0x109 : Bananas;
    CounterShown = CounterGoal >= 0x99 ? 0x99 : CounterGoal;
    ShownKinds = 0x10;
    FirstGroup = 0;
    ColumnStart = 0;
    W16(0x38) = 0;                                          /* y of the group before */
    T2C = LIST >> 16;
    ASSUME(MapFormat <= 9);                                 /* the table has 10 entries */
    u32 format = GROUP_FORMATS + MapFormat * 6;
    T24 = rom16(format); T26 = rom16(format + 2); T1E = rom16(format + 4);
    int shift = 0xE788 - T1E;                               /* $B7E783-$B7E788: a row of lsr, entered where it fits */
    ASSUME(LevelNumber < 0x400);
    u16 first = rom16(LIST + 2 + LevelNumber * 2), pictures = rom16(LIST);       /* pictures: a table of offsets, and what they count from */
    T1C = (u16)(rom16(LIST + 4 + LevelNumber * 2) - first) >> 2;
    BitsAt = BITS_FIRST;
    u32 at = LIST + 2 + first;
    u16 g = 0;
    for (; !(--T1C & 0x8000); g += GROUP_SIZE, at += 4) {
        ASSUME(g < GROUPS_MOST * GROUP_SIZE);
        W16(0x3A) = rom16(at);
        W16(0x3C) = rom16(at + 2);
        W16(0x3E) = (rom8(at) & 3) * 2 | rom16(KIND_BITS + (rom8(at) >> 2 & 3) * 2);
        GROUP_KIND(g) = W16(0x3E) | (rom16(at + 1) & 0xC000) >> 2;
        GROUP_X(g) = (rom16(at) / 2 & T24) + 0x100;
        GROUP_Y(g) = (rom16(at + 1) >> shift & T26) + 0x100;
        GROUP_BITS(g) = BitsAt;
        T2A = rom16((LIST & 0xFF0000) | (u16)(pictures + rom8(at + 3) * 2)) + pictures;
        u32 picture = (LIST & 0xFF0000) | T2A;
        u16 columns = rom8(picture);
        GROUP_SPAN(g) = columns * 2;
        GROUP_WIDTH(g) = columns * 8;
        if ((u16)(GROUP_Y(g) - W16(0x38) - 1) & 0x8000) {   /* not below the one before: a new column */
            GROUP_BACK(g) = ColumnStart;
            GROUP_ON(ColumnStart) = g;
            ColumnStart = g;
        }
        W16(0x38) = GROUP_Y(g);
        unpack_group(picture + 1, columns);
    }
    T2C = g;
    GROUP_Y(g) = GROUP_BITS(g) = GROUP_ON(g) = 0;
    GROUP_X(g) = 0xFFFF;
    GROUP_BACK(g) = ColumnStart;
    GROUP_ON(ColumnStart) = g;
    if (g) link_columns(g);
    FLYING_LAST = 0xFFFE;
}
NATIVE(0xB7E4B7, place_bananas, RTL, 0) { place_bananas(); }

/* ---- each frame, $B7E4AB --------------------------------------------------------------------------------------------------------------------- */
static bool is_group(u16 g) { return g % GROUP_SIZE == 0 && g <= GROUPS_MOST * GROUP_SIZE; }
static bool is_sound(u16 g) { return is_group(g) && GROUP_WIDTH(g) == GROUP_SPAN(g) * 4 && GROUP_SPAN(g) <= 0x1FE; }     /* as place_bananas() makes them */
static bool goes_on(u16 g) { return GROUP_Y(g) >= GROUP_Y(g - GROUP_SIZE); }        /* g is in the same column as the group before it */

/* $B7E789: FirstGroup goes one step towards the place 7 pixels to the left of the picture and 144 lines above it: a column on or back if x is on the wrong side, else up or down in
 * the column. One step in a frame is enough. */
static void find_first_group(void)
{
    u16 left = CameraX - 0x107, top = CameraYLessOne - 0x8F;
    if (left & 0x8000) left = 0;
    if (top & 0x8000) top = 0;
    T2C = left; T2E = top;
    u16 g = FirstGroup;
    ASSUME(is_group(g));
    bool below = GROUP_Y(g) >= top;
    if (GROUP_X(g) < left) {
        u16 on = GROUP_ON(g);
        ASSUME(is_group(on));
        if (GROUP_X(on) < left) { FirstGroup = on; return; }
    } else {
        if (GROUP_X(g) == 0xFFFF) return;                   /* the end of the list */
        u16 back = GROUP_BACK(g);
        if (!(back & 0x8000)) {
            ASSUME(is_group(back));
            FirstGroup = back;
            if (GROUP_X(back) >= left) return;
            g = back;
        }
    }
    if (below) {                                            /* up */
        u16 up = g - GROUP_SIZE;
        if (!(up & 0x8000) && GROUP_Y(up) < GROUP_Y(g) && GROUP_Y(up) >= top) FirstGroup = up;
    } else {                                                /* down */
        u16 down = g + GROUP_SIZE;
        if (goes_on(down) && GROUP_Y(down) < top) FirstGroup = down;
    }
}
NATIVE(0xB7E789, find_first_group, RTL, 0) { find_first_group(); }

/* $B7EB08: the boxes that take bananas ($BCE535 and its like make them, area engine): width, height and place in the level */
static void add_taker(u16 *n, u16 box)
{
    u16 left = W16(box), top = W16(box + 2), right = W16(box + 4), bottom = W16(box + 6);
    if (right == 0) return;
    TAKER_WIDTH(*n) = right - left;
    TAKER_LEFT(*n) = left;
    TAKER_TOP(*n) = top;
    TAKER_HEIGHT(*n) = bottom - top;
    *n += 2;
}
static void find_takers(void)
{
    enum { ATTACKS = 0x4000 /* in OBJ_ANIM_FLAGS (probably): another box for the active Kong, and for the other one */,
           KONG_BOX = 0x1810, ATTACK_BOX = 0x1800, THIRD_BOX = 0x1848, OTHER_BOX = 0x1828, OTHER_ATTACK_BOX = 0x1818 };
    u16 n = 0;
    ASSUME(is_object(ActiveKong));
    TAKER_WIDTH(0) = TAKER_WIDTH(2) = TAKER_WIDTH(4) = 0;
    bool attacks = OBJ_ANIM_FLAGS(ActiveKong) & ATTACKS;
    add_taker(&n, attacks ? ATTACK_BOX : KONG_BOX);
    add_taker(&n, THIRD_BOX);
    add_taker(&n, attacks ? OTHER_ATTACK_BOX : OTHER_BOX);
}

/* a sprite of 16 x 16 pixels straight into the OAM buffer, through the WRAM port; false = the table is full.
 * Bug of the original: "full" ends only the group that is being drawn. Each further group in the picture writes one more sprite, over the high bits at $0400, and a byte of high bits
 * behind them at $0420. */
static bool put_sprite(u16 x, u8 y, u8 tile, u8 attributes)
{
    reg8(0x2180, (u8)x); reg8(0x2180, y); reg8(0x2180, tile); reg8(0x2180, attributes);
    u8 bits = x & 0x8000 ? HighBits >> 1 | 0x80 : HighBits >> 1;
    bool full = bits & 1;
    bits = bits >> 1 | 0x80;                                /* large */
    if (!full) { HighBits = bits; return true; }
    W8(0x03A0 + HighBitsAt) = bits;
    if (++HighBitsAt & 0x80) return false;
    HighBits = 0x80;
    return true;
}

/* $B7E981: the bananas of a group that are on the screen */
static void draw_group(u16 g)
{
    ASSUME(GROUP_BITS(g) >= 0x7380 && GROUP_BITS(g) + GROUP_SPAN(g) <= 0x9780);        /* place_bananas() puts them between the groups and the flying ones */
    T2A = (GROUP_KIND(g) & 0x3000) | GroupTile(GROUP_KIND(g) & 6);
    u16 y = T26 = GROUP_Y(g) - CameraY;
    if (GROUP_Y(g) < CameraY) T28 = rom16(ROWS_BELOW_TOP + ((u16)(y + 0x8F) >> 3) * 2);
    else T28 = rom16(ROWS_ABOVE_BOTTOM + (y < 0x60 ? 0 : (y - 0x60) >> 3) * 2);
    u16 x = T24 = GROUP_X(g) - CameraX;
    if (GROUP_X(g) < CameraX && x < 0xFFF1) {               /* begins to the left of the screen: the first columns are left out */
        T1A = (u16)(x + 0x0F + GROUP_WIDTH(g)) >> 3 << 1;   /* 2 * the columns to be drawn */
        u16 skipped = GROUP_SPAN(g) - T1A;
        BitsAt = GROUP_BITS(g) + skipped;
        T24 += skipped * 4;
    } else {
        T1A = (u16)(0x107 - x) >> 3 << 1;
        if (T1A >= GROUP_SPAN(g)) T1A = GROUP_SPAN(g);
        BitsAt = GROUP_BITS(g);
    }
    /* they turn: 8 pictures, two frames each; which one hangs on the place, too */
    u16 turn = (u16)(FrameCount * 2 + (FrameCount >> 15) + GROUP_X(g)) + GROUP_Y(g);
    T2A |= (u16)((turn >> 2) + BitsAt - GROUP_BITS(g)) & 0x0E;
    T26--;
    u8 column = (u8)T1A;
    while (!((column -= 2) & 0x80)) {                       /* from right to left */
        u16 rows = W16(BitsAt + column) & T28;
        for (int part = 0; part < 2; part++) {              /* the upper eight rows, the lower eight */
            u32 row_y = part == 0 ? ROW_Y : ROW_Y_LOW;
            for (u8 bits = part == 0 ? rows >> 8 : rows & 0xFF; bits; bits = rom8(WITHOUT_FIRST + bits)) {
                u8 down = rom8(row_y + bits);
                u8 tile = (((down >> 2) + rom8(COLUMN_TILE + column)) & 0x0E) + (u8)T2A;
                if (!put_sprite(T24 + rom16(COLUMN_X + column), (u8)(T26 + down + 1), tile & 0xEE, T2A >> 8)) { OamPos = 0x400; return; }
            }
        }
    }
}

/* one more flies to the counter, from this place on the screen; without a free place it is counted at once */
static u16 on_screen(u16 at, u16 camera, u16 last) { u16 v = at - camera; return at < camera ? 0 : v >= last ? last : v; }
static u16 speed_to_counter(u16 v) { return 0x40 - v * 8; }                 /* so that it is at 8 after 32 frames */
static bool is_flying_list(void) { return FLYING_LAST == 0xFFFE || (FLYING_LAST < FLYING_MOST && !(FLYING_LAST & 1)); }
static bool room_to_fly(void)
{
    ASSUME(is_flying_list());
    CounterTime = 60;
    if ((u16)(FLYING_LAST + 2) < FLYING_MOST) { FLYING_LAST += 2; return true; }
    CounterGoal = one_banana_more(CounterGoal);
    return false;
}
static void fly_from(u16 x, u16 y)      /* x, y in the level */
{
    u16 i = FLYING_LAST, v = on_screen(y, CameraY, 0xE0);
    FLYING_Y(i) = v << 8;
    FLYING_YSPEED(i) = speed_to_counter(v);
    v = on_screen(x, CameraX, 0xF0);
    FLYING_X(i) = v << 8;
    FLYING_XSPEED(i) = speed_to_counter(v);
}

/* $B28012: starts a sound effect */
static void queue_effect(u16 sound) { cpu.a = sound; original(0xB28012, RTL); }
enum { BANANA_SOUND = 0x070A, OBJECT_BANANA_SOUND = 0x070B };
/* $B7EC80 */
static void take_banana(u16 x, u16 y)
{
    queue_effect(BANANA_SOUND);
    Bananas = one_banana_more(Bananas);
    if (room_to_fly()) fly_from(x, y);
}

/* $B7ED26: a banana out of an object (a bunch gives its bananas one by one): it only flies, the objects count it themselves. shift: x in the low byte, y in the high one, signed */
void banana_from_object(u16 shift)
{
    T1A = shift;
    queue_effect(OBJECT_BANANA_SOUND);
    if (!room_to_fly()) return;
    u16 self = this_object();
    fly_from(OBJ_X(self) + (s8)(shift & 0xFF), OBJ_Y(self) + (s8)(shift >> 8));
}
NATIVE(0xB7ED26, banana_from_object, RTL, 0) { banana_from_object(cpu.x); }

/* $B7EDCE: the counter stays for two seconds at least */
void show_banana_counter(void) { if (CounterTime <= 0x78) CounterTime = 0x78; }
NATIVE(0xB7EDCE, show_banana_counter, RTL, Y) { show_banana_counter(); }

/* `lda $EEC9,x` (BD C9 EE) with an index that a box of any size gives: behind the table and behind the bank, in $B80000 and on, lies the main memory's lower part
 * (a box from $44E0 pixels high on), then from $B82000 addresses where nothing answers: there the original gets the operand's upper byte $EE from the bus (docs/runtime.md). */
static u16 rows_to(u16 pixels) { snes.open_bus = ROWS_TO >> 8 & 0xFF; return mem16(ROWS_TO + (pixels >> 3) * 2); }

/* $B7EB9A: a box takes the bananas of a group: first the columns, then the rows, 8 pixels each */
static void take_from_group(u16 g, u16 taker)
{
    u16 last = T1A, columns;                                /* offsets of columns: 2 each */
    /* A box is not always a Kong's or an animal's: with a picture that is none (replay an_kong37, world_draw.c) its size is anything, and the rows' masks are then
     * read behind their tables, as far as into bank $B8 and the addresses there where nothing answers ($B82000...): so through the bus, not from the ROM. */
    T24 = GROUP_X(g);
    u16 left = T1C = TAKER_LEFT(taker) - T24, right;
    if (TAKER_LEFT(taker) < GROUP_X(g) || left < 8) {
        right = left - 1 + TAKER_WIDTH(taker);
        if (right & 0x8000) return;
        columns = right >> 3 << 1;
        if (columns > last) columns = last;
        BitsAt = GROUP_BITS(g);
    } else {
        u16 first = (left - 8) >> 3 << 1;
        if (first > last) return;
        T24 += first * 4;
        right = --T1C + TAKER_WIDTH(taker);
        columns = right >> 3 << 1;
        if (columns > last) columns = last;
        columns -= first;
        BitsAt = GROUP_BITS(g) + first;
    }
    u16 top = T1E = TAKER_TOP(taker) - T26;
    if (top & 0x8000 || top < 8) {
        u16 bottom = top - 1 + TAKER_HEIGHT(taker);
        if (bottom & 0x8000) return;
        T28 = rows_to(bottom);
    } else {
        if (top - 8 >= 0x80) return;
        T28 = rom16(ROWS_FROM + ((top - 8) >> 3) * 2);
        T28 &= rows_to(top - 1 + TAKER_HEIGHT(taker));
    }
    /* The loop tests at its end, and taking a banana cuts the column's offset to a byte (the original's index registers go to 8 bits for it). Both show only with a
     * box whose right edge lies left of its left one (seen: invented, $1814): the count is then negative, one column far behind the group is looked at, and if a banana
     * is "taken" there the loop goes on from the offset's low byte. */
    u16 column = columns;
    do {
        u16 taken = W16(BitsAt + column) & T28;
        if (!taken) continue;
        W16(BitsAt + column) ^= taken;
        column &= 0xFF;
        u16 x = rom16(COLUMN_X + column) + T24;
        for (u8 bits = taken & 0xFF; bits; bits = rom8(WITHOUT_FIRST + bits)) take_banana(x, rom8(ROW_Y_LOW + bits) + T26);
        for (u8 bits = taken >> 8; bits; bits = rom8(WITHOUT_FIRST + bits))   take_banana(x, rom8(ROW_Y + bits) + T26);
    } while (!((column -= 2) & 0x8000));
}
/* $B7EB69 */
static void take_bananas(u16 g)
{
    T26 = GROUP_Y(g);
    T1A = GROUP_SPAN(g) - 2;
    if (TAKER_WIDTH(4)) take_from_group(g, 4);
    if (TAKER_WIDTH(2)) take_from_group(g, 2);
    if (TAKER_WIDTH(0)) take_from_group(g, 0);
}

/* $B7E8E0: all groups that touch the screen, from FirstGroup on, column by column */
static void draw_groups(void)
{
    T2C = CameraX + 0x100;
    T2E = CameraY + 0xE0;
    u16 above = T2E - GROUP_TALL;
    T30 = above & 0x8000 ? 0 : above;
    ASSUME(is_group(FirstGroup));
    for (u16 g = FirstGroup; GROUP_X(g) < T2C; ) {
        ASSUME(is_sound(g) && (GROUP_X(g) < 0x9000 || GROUP_X(g) == 0xFFFF) && CameraX < 0x8000 && CameraY < 0x8000);        /* no level is that large */
        u16 to_screen = GROUP_X(g) - T2C;                   /* negative; then + the width and the screen's: does it reach into the picture? */
        bool carry = to_screen + GROUP_WIDTH(g) > 0xFFFF, next_column;
        if ((u16)(to_screen + GROUP_WIDTH(g) + 0x10F + carry) & 0x8000) {
            next_column = GROUP_Y(g) >= GROUP_Y(g + GROUP_SIZE) || GROUP_Y(g) >= T2E;
            if (!next_column) g += GROUP_SIZE;
        } else if (GROUP_Y(g) >= T2E) next_column = true;
        else if (GROUP_Y(g) >= T30) {
            if (GROUP_KIND(g) & ShownKinds) { draw_group(g); take_bananas(g); }
            next_column = !goes_on(g + GROUP_SIZE);
            if (!next_column) g += GROUP_SIZE;
        } else {                                            /* above the picture: down to the first one that is not, wherever the ones between are */
            while (!(next_column = !goes_on(g + GROUP_SIZE)) && GROUP_Y(g += GROUP_SIZE) < T30) ASSUME(is_group(g));
        }
        if (next_column) g = GROUP_ON(g);
    }
}

/* $B7EDDA: the ones that fly; the ones that have arrived are counted, and the last of the list takes their place */
static void draw_flying(void)
{
    ASSUME(is_flying_list());
    for (u16 i = FLYING_LAST; !(i & 0x8000); i -= 2) {
        FLYING_X(i) += FLYING_XSPEED(i);
        FLYING_Y(i) += FLYING_YSPEED(i);
        bool rises = FLYING_YSPEED(i) & 0x8000, below = FLYING_Y(i) >= 0x0800;
        if (rises != below) {
            CounterGoal = one_banana_more(CounterGoal);
            u16 last = FLYING_LAST;
            FLYING_X(i) = FLYING_X(last); FLYING_XSPEED(i) = FLYING_XSPEED(last);
            FLYING_Y(i) = FLYING_Y(last); FLYING_YSPEED(i) = FLYING_YSPEED(last);
            FLYING_LAST = last - 2;
        } else if (!put_sprite(FLYING_X(i) >> 8, FLYING_Y(i) >> 8, (FrameCount & 0x0E) + (u8)GroupTile(0), GroupTile(0) >> 8 | 0x30)) { OamPos = 0x400; return; }
    }
}

/* $B7E864: behind the sprites that are there already */
static void draw_all_bananas(void)
{
    u16 at = OamPos;
    ASSUME(at >= OAM_BUFFER && at % 4 == 0);                /* all who write sprites start at $0200 and add 4 */
    if (at >= 0x400) return;
    reg16(0x2181, at);
    reg16(0x2183, 0);
    u8 sprite = W8(0x1A) = (u16)(at - 0x200) >> 2;
    HighBitsAt = 0x60 + (sprite >> 2);
    HighBits = (W8(0x03A0 + HighBitsAt) & rom8(0xB7E8D8 + (sprite & 3))) | rom8(0xB7E8DC + (sprite & 3));
    for (bool carry = true, out = false; !out; carry = out) {               /* the bits of the sprites there move up, the 1 that ends them behind them */
        for (int i = 0; i < 2; i++) { out = HighBits & 0x80; HighBits = HighBits << 1 | carry; carry = out; }
    }
    W8(0x23) = 0x7E;
    draw_groups();
    draw_flying();
    if (HighBitsAt & 0x80) return;
    u16 byte = (u16)(W16(0x20) - 0x60) & 0x1F, more = 4;
    u8 bits = HighBits;
    for (bool end = false; !end; bits >>= 2) { more--; end = bits & 2; }
    W8(0x0400 + byte) = bits;
    OamPos = 0x200 + byte * 16 + more * 4;
}
NATIVE(0xB7E864, draw_all_bananas, RTL, 0) { draw_all_bananas(); }

/* $B7E4AB: called by the levels' frame programs */
void update_bananas(void)
{
    find_first_group();
    find_takers();
    draw_all_bananas();
}
NATIVE(0xB7E4AB, update_bananas, RTL, 0) { update_bananas(); }
