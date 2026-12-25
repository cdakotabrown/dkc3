/* Unpacking, pictures and colours for the picture chip: $BB8000-$BB8083, $BB8615-$BB8EFC, $BBBAAE-$BBBE26. docs/world_pictures.md */
#include "game.h"
#include "world.h"

/* ---- unpacking ------------------------------------------------------------------------------------------ */

/* $BB8A3F: the high nibble of every byte, and its low nibble as a high one. The original's way to shift by four. */
static void build_nibble_tables(void)
{
    for (int i = 0; i < 0x100; i++) {
        W8(0x2100 + i) = i << 4;
        W8(0x2000 + i) = i >> 4;
    }
}
NATIVE(0xBB8A3F, build_nibble_tables, RTL, A | X | Y) { build_nibble_tables(); }

/* The packed data is a row of nibbles, the high one of a byte first. A byte or a longer number may begin in the middle of a byte. */
typedef struct {
    u32 source; u16 at;
    bool half;                                          /* the low nibble of `last` is still to be read */
    u8 last, previous;                                  /* bytes fetched */
} Nibbles;
static u8 nibble(Nibbles *n)
{
    n->half = !n->half;
    if (!n->half) return n->last & 15;
    n->previous = n->last;
    n->last = mem8(n->source + n->at++);
    return n->last >> 4;
}
static u8 byte(Nibbles *n) { u8 high = nibble(n); return high << 4 | nibble(n); }

/* Nobody reads the original's scratch bytes afterwards; they are kept equal because the comparison is of all memory. The original has two routines for each
 * command, one for a command in the high nibble of a byte and one for the low nibble (odd). */
static void keep_scratch(u8 command, bool odd, u8 count, u16 distance, const Nibbles *n)
{
    u16 bit = 1 << command;
    if (bit & (odd ? 0x1639 : 0x0006)) W8(0x2A) = n->last;          /* odd: 0 3 4 5 9 A C, even: 1 2 */
    if (odd && command == 0xB) W8(0x2A) = n->previous;
    if (odd ? bit & 0x8001 : command == 0xB) W8(0x2E) = n->last;
    if (odd ? bit & 0x0408 : command == 2) W8(0x2E) = n->previous;
    if (odd ? command == 3 || (command == 0 && count) : bit & 6) W8(0x26) = n->previous << 4;
    if (command == 9 || command == 0xA) W8(0x26) = distance;
    if (command == 0xB || command == 0xC) W16(0x28) = distance;
}

/* $BB8639. The block: a byte that is not looked at, then the four bytes and the word (offset 5) for commands 4-8, 16 words (offset 7) for command F, the nibbles from offset $27. */
static u16 unpack_to(u16 source, u16 bank, u16 target, u16 target_bank)
{
    u32 block = (u32)(bank & 0xFF) << 16 | source;
    ASSUME((bank & 0xFF) >= 0xC0);                      /* always from ROM, in its full banks */
    ASSUME((target_bank & 0xFF) == 0x7F || ((target_bank & 0xFF) == 0x7E && target >= 0x2200));       /* to RAM, not over its own scratch and tables */
    u32 to = (target_bank & 1) << 16;
    Nibbles in = { block, 0x27, false, 0, 0 };
    u16 out = target;
    u32 length = 0;
#define OUT(a) W8(to + (u16)(a))
    W16(0x1C) = source; W16(0x1E) = bank; W16(0x20) = target; W16(0x22) = target_bank;
    W16(0x1A) = 0xFFFF;                                 /* the original can send the result to VRAM ($58) instead: never asked for */
    W16(0x2E) = 0x2100; W16(0x30) = W16(0x2C) = 0x007E; W16(0x2A) = 0x2000;
    W16(0x36) = 0x8001; W16(0x32) = 0x8040; W16(0x24) = W16(0x26) = 0;
    W8(0x3A) = mem8(block + 1); W8(0x3B) = mem8(block + 2);
    W8(0x3E) = mem8(block + 3); W8(0x3F) = mem8(block + 4);
    W16(0x3C) = mem16(block + 5);

    for (;;) {
        bool odd = in.half;
        u8 command = nibble(&in), count = 0;
        u16 distance = 0, word;
        if (odd) W8(0x32) = command * 4 + 0x3F;         /* the low byte of the address the original jumps to */
        else W8(0x36) = command * 4, W8(0x2E) = in.last;
        length += (u16)(out - (u16)(target + length));
        ASSUME(target + length <= 0x10000);             /* the result fits into the bank */
        ASSUME(command != 0xD || out >= 1);
        ASSUME(command != 0xE || out >= 2);             /* there is something to repeat */
        switch (command) {
        case 0x0:                                       /* 0 n: n bytes as they are; n = 0: the end */
            count = nibble(&in);
            if (!count) { keep_scratch(0, odd, 0, 0, &in); return out - target; }
            for (int i = count; i > 0; i--) OUT(out++) = byte(&in);
            break;
        case 0x2: OUT(out++) = byte(&in);               /* 2: two bytes as they are; 1: one */ /* fall through */
        case 0x1: OUT(out++) = byte(&in); break;
        case 0x3: case 0x4: case 0x5: {                 /* n+3 times the same byte: the next one of the data, or one of two from the head */
            count = nibble(&in) + 3;
            u8 value = command == 3 ? byte(&in) : W8(command == 4 ? 0x3A : 0x3B);
            for (int i = count; i > 0; i--) OUT(out++) = value;
            break;
        }
        case 0x7: OUT(out++) = W8(0x3E); break;         /* 7, 8: a byte from the head */
        case 0x8: OUT(out++) = W8(0x3F); break;
        case 0x6: case 0x9: case 0xE: case 0xF:         /* a word: from the head, from n+2 back, the last one again, from the table */
            if (command == 9) distance = nibble(&in) + 2;
            ASSUME(command != 9 || distance <= (u16)(out - target));    /* what is repeated is there */
            word = command == 6 ? W16(0x3C) : command == 0xF ? mem16(block + 7 + nibble(&in) * 2)
                 : W16(to + (u16)(out - (command == 9 ? distance : 2)));
            W16(to + out) = word;
            out += 2;
            break;
        case 0xA: case 0xB: case 0xC: {                 /* n+3 bytes from before: a near, a middle and a far distance */
            count = nibble(&in) + 3;
            u16 from;
            if (command == 0xA) { distance = byte(&in); from = out - count - distance; }
            else if (command == 0xB) { distance = nibble(&in) << 8; distance |= byte(&in); distance += 0x103; from = out - distance; }
            else { distance = byte(&in) << 8; distance |= byte(&in); from = out - distance; }
            ASSUME(from >= target && from < out);
            for (int i = count; i > 0; i--) OUT(out++) = OUT(from++);
            break;
        }
        case 0xD: OUT(out) = OUT(out - 1); out++; break; /* the last byte again */
        }
        keep_scratch(command, odd, count, distance, &in);
    }
#undef OUT
}
/* $BB8632, $BB862F: to bank $7F; $BB861E: to $7E; $BB8615: to the place in $0452 (24 bits). The result is the length. */
u16 unpack(u16 source, u16 bank, u16 target) { build_nibble_tables(); return unpack_to(source, bank, target, 0x007F); }
/* this one relies on tables that are there already: load_picture_set() has made them */
static bool nibble_tables_are_built(void)
{
    for (int i = 0; i < 0x100; i++) if (W8(0x2100 + i) != (u8)(i << 4) || W8(0x2000 + i) != i >> 4) return false;
    return true;
}
static u16 unpack_to_place(u16 source, u16 bank) { ASSUME(nibble_tables_are_built()); return unpack_to(source, bank, W16(0x0452), W16(0x0454)); }
NATIVE(0xBB8632, unpack, RTL, X) { cpu.x = unpack(cpu.x, cpu.y, cpu.a); }
NATIVE(0xBB862F, unpack_to_buffer, RTL, X) { cpu.x = unpack(cpu.x, cpu.y, 0); }
NATIVE(0xBB861E, unpack_to_7E, RTL, X | Y) { build_nibble_tables(); cpu.x = unpack_to(cpu.x, cpu.y, cpu.a, 0x007E); }
NATIVE(0xBB8615, unpack_to_place, RTL, X | Y) { cpu.x = unpack_to_place(cpu.x, cpu.y); }

/* ---- unpacking a map of tiles, $BB8A6F ---------------------------------------------------------------------
 * A word for a tile is made in passes, each over the whole map, that add some of its bits: first bits 13-15 for all of it from the first byte, then bit 13, 14 and 15 where they
 * change, the palette, the number. Everything after the first three bytes is one stream of bits, the highest bit of a byte first. */
#define StreamAt     W16(0x24)          /* 24 bits, bank in $26 */
#define StreamBank   W8(0x26)
#define StreamFlags  W16(0x28)
#define BitPosition  W16(0x3E)
#define BitPositionHigh W16(0x40)

/* $BB8C76. Bug of the original: the upper word of the position is not used rightly, so a stream of more than 8 KiB would go on at its beginning. */
static u16 stream_bits(u16 number)
{
    u16 at = BitPosition;
    W16(0x1C) = number;
    W16(0x1E) = 0x8CA5 + (at & 6) + number;     /* the original jumps into a row of lsr */
    u8 first = mem8(((u32)StreamBank << 16 | StreamAt) + ((u16)(at + (BitPositionHigh >> 2)) >> 3));
    u8 second = mem8(((u32)StreamBank << 16 | StreamAt) + ((u16)(at + (BitPositionHigh >> 2)) >> 3) + 1);
    if (at + number > 0xFFFF) BitPositionHigh++;
    BitPosition += number;
    return (first << 8 | second) >> (16 - (at & 6) - number) & ((1 << number) - 1);
}

#define MAP_WORD(at) W16(0x10000 + (u16)(at))
static u16 add_bits(u16 at, u16 bits, int count) { for (; count > 0; count--, at += 2) MAP_WORD(at) |= bits; return at; }

/* One field of the word: a value for one tile, or (highest bit of the command) for 1 to 2^count_bits - 1 of them; 0 of them = the end of the pass */
static void add_field(int value_bits, int shift, int count_bits)
{
    u16 at = 0, run = 1 << value_bits;
    for (;;) {
        u16 command = stream_bits(value_bits + 1), bits = (command & (run - 1)) << shift;
        if (!(command & run)) { at = add_bits(at, bits, 1); continue; }
        W16(0x22) = bits;
        u16 count = stream_bits(count_bits);
        if (count == 0) return;
        at = add_bits(at, bits, count);
    }
}

/* $BB8BDD: the tile's number: 12 bits: 00 one tile, 01 a run of the same, 10 a run that counts up, 11 one that counts down */
static void add_tile_numbers(void)
{
    u16 at = 0;
    for (;;) {
        u16 high = W16(0x20) = stream_bits(4) << 8, command = stream_bits(8) | high, number = command & 0x03FF;
        if (!(command & 0x0C00)) { at = add_bits(at, number, 1); continue; }
        W16(0x22) = number;
        u16 count = stream_bits(command & 0x0800 ? 4 : 6);
        if (!(command & 0x0800)) {
            if (count == 0) return;
            at = add_bits(at, number, count);
            continue;
        }
        ASSUME(count != 0);                     /* 0 would be 65536 here */
        for (; count > 0; count--) { at = add_bits(at, W16(0x22), 1); if (command & 0x0400) W16(0x22)--; else W16(0x22)++; }
    }
}

/* Bug of the original: only the first pass begins at `target`, all others at $7F0000. All callers say 0. */
void unpack_tile_map(u16 source, u16 bank, u16 target)
{
    StreamAt = source;
    W16(0x26) = bank;
    BitPosition = BitPositionHigh = 0;
    u32 block = (u32)StreamBank << 16 | source;
    StreamFlags = mem16(block);
    u16 count = mem16(block + 1);
    ASSUME(StreamBank >= 0xC0 && count != 0 && target % 2 == 0);
    StreamAt += 3;
    for (u16 i = 0; i < count; i++) MAP_WORD(target + 2 * i) = (StreamFlags & 0xE0) << 8;
    if (StreamFlags & 1) add_field(1, 13, 6);
    if (StreamFlags & 2) add_field(1, 14, 6);
    if (StreamFlags & 4) add_field(1, 15, 6);
    add_field(3, 10, 4);
    add_tile_numbers();
}
NATIVE(0xBB8A6F, unpack_tile_map_far, RTL, 0) { unpack_tile_map(cpu.a, cpu.y, cpu.x); }
NATIVE(0xBB8A73, unpack_tile_map, RTS, 0) { unpack_tile_map(cpu.a, cpu.y, cpu.x); }

/* ---- for the picture chip ---------------------------------------------------------------------------------- */

/* $BB9B42: before memory and VRAM are filled: no HDMA, no interrupts, picture off */
void screen_off(void)
{
    reg8(0x420C, 0);
    reg8(0x4200, 1);
    reg8(0x2100, 0x8F);
    W16(0x04E4) = 0;                                    /* HDMA channels of the scene (probably) */
}
NATIVE(0xBB9B42, screen_off, RTL, 0) { screen_off(); }

/* $BB8CC4: a set of values for the picture registers. In the list a word is the register; with bit 15 two bytes for it and the next one follow,
 * without it one byte; 0 ends the list. */
void load_registers(u16 set)
{
    const u32 table = 0xFD294E;
    ASSUME(set < 0x80);                                 /* the original doubles the number in 8 bits */
    u32 at = table + rom16(table + set * 2);
    for (u16 word; (word = rom16(at)) != 0; ) {
        u16 reg = word & 0x7FFF;
        at += 2;
        if (word & 0x8000) {
            W16(0x3A) = reg;
            bus_write(reg++, rom8(at++));
        } else W16(0x3A) = (reg & 0xFF) | (u8)(reg >> 8 << 1) << 8;         /* bit 15 was tested by shifting the high byte */
        bus_write(reg, rom8(at++));
    }
}
NATIVE(0xBB8CC4, load_registers, RTL, 0) { load_registers(cpu.a); }

/* $BB8CF6: a set of blocks for VRAM. Records of 7 bytes: bank (0 = end; its upper two bits pick the way it is packed: 0 unpack, 1 unpack_tile_map), address, VRAM address
 * (bit 15: the block is packed), size. All blocks go through $7F0000. */
void load_tiles(u16 set)
{
    const u32 table = 0xFD1B03;
    for (u32 r = table + rom16(table + (u16)(set * 2)); rom8(r) != 0; r += 7) {
        u8 bank = rom8(r) | 0xC0, way = rom8(r) >> 6;
        u16 source = rom16(r + 1), vram = rom16(r + 3), size = rom16(r + 5);
        if (vram & 0x8000) {
            ASSUME(way < 2);                            /* the table has two more entries, but they go on with the wrong width of A */
            if (way == 0) unpack(source, bank, 0); else unpack_tile_map(source, bank, 0);
            reg8(0x2116, vram);
            reg8(0x2117, vram >> 8 & 0x7F);
            reg8(0x4304, 0x7F);
            reg16(0x4302, 0);
        } else {
            W8(0x44) = bank;
            reg8(0x4304, 0x7F);
            reg16(0x4302, 0);
            W16(0x42) = source;
            reg16(0x2116, vram);
            s16 i = (size + 1) & 0xFFFE;                /* from the end down; copies one word more than there is */
            do {
                W16(0x10000 + (u16)i) = mem16(((u32)bank << 16 | source) + (u16)i);
                i -= 2;
            } while (i >= 0);
        }
        reg8(0x4305, size);
        reg8(0x4306, size >> 8);
        reg8(0x4301, 0x18);
        reg8(0x4300, 1);
        reg8(0x420B, 1);
    }
}
NATIVE(0xBB8CF6, load_tiles, RTL, 0) { load_tiles(cpu.a); }

/* ---- colours: 15 bits, blue green red ---------------------------------------------------------------------- */
#define Mix1         W16(0x22)
#define Mix2         W16(0x24)
#define Mixed        W16(0x26)
#define Weight1      W8(0x3E)           /* of 32 */
#define Weight2      W8(0x40)

/* $BBBD39: one of the three parts, with the console's multiplier */
static u16 mix_part(u8 a, u8 b)
{
    reg8(0x4202, a & 0x1F);
    reg8(0x4203, Weight1);
    u16 product = regr8(0x4216); product |= regr8(0x4217) << 8;
    W16(0x3A) = product;
    reg8(0x4202, Weight2);
    reg8(0x4203, b & 0x1F);
    u16 other = regr8(0x4216); other |= regr8(0x4217) << 8;
    u16 sum = (u16)(product + other) >> 5;
    return sum < 0x1F ? sum : 0x1F;
}
/* $BBBD04 */
static u16 mix_colors(void)
{
    Mixed = mix_part(Mix1, Mix2);
    Mixed |= mix_part(Mix1 >> 5, Mix2 >> 5) << 5;
    Mixed |= mix_part(Mix1 >> 10, Mix2 >> 10) << 10;
    return Mixed;
}
NATIVE(0xBBBD04, mix_colors, RTS, A | Y) { cpu.a = mix_colors(); }

/* How bright a colour is: red + green + blue, 0 to 93. Bug of the original: for blue it takes the bits one place too low, so green's highest bit counts as blue's lowest, and blue's
 * highest one is lost. */
static u16 brightness_of(u16 color)
{
    W16(0x3A) = color;
    W16(0x3C) = (color & 0x1F) + (color >> 5 & 0x1F);
    return W16(0x3C) + (color >> 9 & 0x1F);
}
enum { GREYS = 0xFD41C7, TINTS = 0xFD41D7 /* the same table 8 colours further on */, CHANGED_COLORS = 0x2D80 };

/* $BB8E6E, $BB8EAB: the colours of a palette as they are for LevelFlags & 4000 (greys) and 0008 (a quarter of a tint), at $7E2D80. What is sent to the chip here are the
 * colours as they were. */
static void make_grey_palette(u16 source, u16 groups)
{
    ASSUME(groups != 0 && groups < 0x40);
    W16(0x1C) = source; W16(0x40) = CHANGED_COLORS;
    for (W16(0x1A) = groups * 4; W16(0x1A) != 0; W16(0x1A)--, W16(0x1C) += 2, W16(0x40) += 2)
        W16(W16(0x40)) = rom16(GREYS + 2 * brightness_of(rom16(0xFD0000 | W16(0x1C))));
    cpu.db = 0x8E;                                      /* it takes back only one of the two bytes it has pushed */
}
static void make_tinted_palette(u16 source, u16 groups)
{
    ASSUME(groups != 0 && groups < 0x40);
    W16(0x20) = source; W16(0x2E) = CHANGED_COLORS;
    for (W16(0x30) = groups * 4; W16(0x30) != 0; W16(0x30)--, W16(0x20) += 2, W16(0x2E) += 2) {
        Mix1 = rom16(0xFD0000 | W16(0x20));
        Mix2 = rom16(TINTS + 2 * brightness_of(Mix1));
        W16(0x3E) = 0x18; W16(0x40) = 0x08;
        W16(W16(0x2E)) = mix_colors();
    }
    cpu.db = 0x8E;
}

/* $BB8DFE: groups * 4 colours from bank $FD to CGRAM */
void load_palette_from(u16 source, u16 first_color, u16 groups)
{
    if (LevelFlags & 0x4000) make_grey_palette(source, groups);
    else if (LevelFlags & 0x0008) make_tinted_palette(source, groups);
    reg16(0x4302, source);
    reg16(0x4305, groups * 8);
    reg16(0x4300, 0x2200);
    reg8(0x4304, 0xFD);
    reg8(0x2121, first_color);
    reg8(0x420B, 1);
}
NATIVE(0xBB8DFE, load_palette_from, RTL, Y) { load_palette_from(cpu.a, cpu.y, cpu.x); }

/* $BB8DE8, $BB8DF4: ... by number, from two tables of addresses */
static void load_listed_palette(u32 table, u16 palette, u16 first_color, u16 groups)
{
    Tmp1A = groups;
    load_palette_from(rom16(table + (u16)(palette * 2)), first_color, groups);
}
void load_palette(u16 palette, u16 first_color, u16 groups)   { load_listed_palette(0xFD54E9, palette, first_color, groups); }
void load_palette_2(u16 palette, u16 first_color, u16 groups) { load_listed_palette(0xFD3201, palette, first_color, groups); }
NATIVE(0xBB8DE8, load_palette, RTL, Y) { load_palette(cpu.a, cpu.y, cpu.x); }
NATIVE(0xBB8DF4, load_palette_2, RTL, 0) { load_palette_2(cpu.a, cpu.y, cpu.x); }

/* ---- the second set of sprite colours in $7E3180: for levels where all of them look different ---- */
enum { SPRITE_COLORS = 0x3180, SPRITE_COLORS_SIZE = 0xDAC, SPRITE_COLORS_ROM = 0xFD341B, WHITE = 0x7FFF, DULL_WHITE = 0x6318 };
static u16 sprite_color(u16 i) { return rom16(SPRITE_COLORS_ROM + i); }

/* $BBBCBA: dark: a little of the colour and more of its tint */
static void make_tinted_sprites(void)
{
    for (int i = SPRITE_COLORS_SIZE - 2; i >= 0; i -= 2) {
        Mix1 = sprite_color(i);
        Mix2 = rom16(TINTS + 2 * brightness_of(Mix1));
        W16(0x3E) = 0x0E; W16(0x40) = 0x12;
        W16(SPRITE_COLORS + i) = mix_colors();
    }
}
/* $BBBD77, $BBBD8A: half as bright; what was white in the first palettes is brighter than that */
static void make_dark_sprites(void)
{
    for (int i = 0; i < SPRITE_COLORS_SIZE; i += 2) W16(SPRITE_COLORS + i) = sprite_color(i) >> 1 & 0x3DEF;
    for (int i = 0; i <= 0x454; i += 2) if (sprite_color(i) == WHITE) W16(SPRITE_COLORS + i) = DULL_WHITE;
}
/* $BBBDA3: inverted, with 5/4 of the contrast */
static u16 more_contrast(u16 inverted, u16 mask)
{
    u16 part = W16(0x1E) = inverted & mask;
    u16 less = mask >> 2 & mask;                        /* a quarter of the largest value */
    u16 v = (part >> 2) + part - less;
    return v & 0x8000 ? 0 : v & mask;
}
static void make_inverted_sprites(void)
{
    for (int i = SPRITE_COLORS_SIZE - 2; i >= 0; i -= 2) {
        u16 color = W16(0x1A) = sprite_color(i) ^ 0x7FFF;
        W16(0x1C) = more_contrast(color, 0x001F);
        W16(0x1C) |= more_contrast(color, 0x03E0);
        W16(SPRITE_COLORS + i) = more_contrast(color, 0x7C00) | W16(0x1C);
    }
}
/* $BBBE00: more red; the highest bit of red stays as it is */
static void make_reddish_sprites(void)
{
    for (int i = SPRITE_COLORS_SIZE - 2; i >= 0; i -= 2) {
        u16 color = W16(0x1A) = sprite_color(i), red = (color & 0x0F) + 6;
        W16(SPRITE_COLORS + i) = (color & ~0x0F) | (red < 0x0F ? red : 0x0F);
    }
}
/* $BBBC73 */
void make_sprite_colors(void)
{
    if (LevelFlags & 0x4000) make_tinted_sprites();
    else if (LevelFlags & 0x2000) make_dark_sprites();
    else if (LevelFlags & 0x1000) make_inverted_sprites();
    else if (LevelFlags & 0x8000 && W16(0x05E5) == 8) make_reddish_sprites();
    else return;
    cpu.db = 0xBC;                                      /* it pushes $BC7E and takes back $7E and $BC as banks */
}
NATIVE(0xBBBC73, make_sprite_colors, RTL, 0) { make_sprite_colors(); }

/* ---- pictures that are unpacked when a level begins, $BBBAAE ------------------------------------------------ */
#define SetEntry     W16(0x0450)        /* of the table in $7F, 5 bytes each like the ones of PICTURES: address, 2 bytes for the hit box (probably) */
#define SetTarget    W16(0x0452)        /* 24 bits: where the next picture goes */
enum { FIRST_PACKED_IN_ROWS = 0x0678, FIRST_IN_TWO_PARTS = 0x0AB5 };

/* $BBBBFB: bytes of the picture at SetTarget: head, 2 for each sprite, 32 for each tile */
static u16 picture_size(bool two_parts)
{
    u32 at = (u32)W8(0x0454) << 16 | SetTarget;
    u16 large = mem8(at), small = mem8(at + 1) + mem8(at + 3);
    if (two_parts) { large += mem8(at + 8); small += mem8(at + 0x0A) + mem8(at + 0x0C); }
    ASSUME(4 * large + small < 0x100);                  /* the original adds in 8 bits */
    W16(0x3E) = large + small;
    u16 size = (4 * large + small) * 32 + 2 * (large + small) + (two_parts ? 0x0E : 8);
    if (!two_parts) W16(0x045E) = size;
    return size;
}

static void add_set_entry(u16 hit_box)
{
    u16 entry = W16(0x1FFFE) + SetEntry;
    W16(0x10000 + entry) = SetTarget;
    W16(0x10000 + (u16)(entry + 1)) = W16(0x0453);
    W16(0x10000 + (u16)(entry + 3)) = hit_box;
    SetEntry += 5;
}

/* A set (list in bank $B9, table of them at $B9B775): place of the table in $7F (goes to $7FFFFE, picture_address() looks there), then where the first picture goes. Then commands:
 *   1-$7F  so many pictures from this number on (word)     $FE  the next ones go to another place     $FF  so many numbers are left out     0, $80-$FD  the end */
void load_picture_set(u16 set)
{
    const u32 bank = 0xB90000, sets = 0xB9B775;
    if ((u16)(set * 2) == 0) return;
    build_nibble_tables();
    u16 y = rom16(sets + (u16)(set * 2));
    ASSUME(set < 0x40 && y >= 0x8000);                  /* a list of the table */
    u16 table = W16(0x1FFFE) = rom16(bank | y);
    SetTarget = rom16((bank | y) + 2);
    W16(0x0453) = rom16((bank | y) + 3);
    W16(0x10000 + table) = SetTarget;
    W16(0x10000 + (u16)(table + 1)) = W16(0x0453);
    W16(0x0456) = rom16((bank | y) + 5);
    SetEntry = 5;
    y += 7;
    for (;;) {
        W16(0x42) = y;
        u8 command = rom8(bank | y);
        if (command == 0 || (command >= 0x80 && command < 0xFE)) break;
        if (command == 0xFE) {
            SetTarget = rom16((bank | y) + 1);
            W16(0x0453) = rom16((bank | y) + 2);
            W16(0x0456) = rom16((bank | y) + 4);
            y += 6;
            continue;
        }
        if (command == 0xFF) {
            Tmp1A = rom8((bank | y) + 1);
            SetEntry += 5 * Tmp1A;
            y += 2;
            continue;
        }
        u16 picture = rom16((bank | y) + 1);
        if (picture < FIRST_PACKED_IN_ROWS) {           /* each packed on its own */
            for (W16(0x44) = command; W16(0x44) != 0; W16(0x44)--, picture += 5) {
                u32 p = PICTURES + picture;
                W16(0x46) = rom16(p + 3);
                u16 length = unpack_to_place(rom16(p), rom16(p + 2));
                add_set_entry(W16(0x46));
                SetTarget += length;
            }
        } else {                                        /* all of them packed as one */
            bool two_parts = picture >= FIRST_IN_TWO_PARTS;
            unpack_to_place(rom16(PICTURES + picture), rom16(PICTURES + picture + 2));
            W16(0x3A) = W16(0x3A) >> 1 | two_parts << 15;
            W16(0x42) = picture;
            for (W16(0x44) = command; W16(0x44) != 0; W16(0x44)--) {
                add_set_entry(rom16(PICTURES + W16(0x42) + 3));
                W16(0x42) += 5;
                SetTarget += picture_size(two_parts);
            }
        }
        y += 3;
    }
    cpu.db = 0x80;
}
NATIVE(0xBBBAAE, load_picture_set, RTL, 0) { load_picture_set(cpu.a); }
