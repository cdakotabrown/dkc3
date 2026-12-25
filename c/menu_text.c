/* Letters and numbers of the menus: as tiles in the buffer at $7EF000 (it goes to VRAM each frame), as sprites, and as the large letters
 * of two tiles. Times. docs/menu.md */
#include "menu.h"
#include "menu_screen.h"

/* a string of the menus lies in bank $80 or in low memory; the tiles are its letters minus $20 */
static inline u8 str8(u16 a) { return mem8(0x800000 | a); }
/* A string lies in the ROM or in low memory and ends there. Between them, from $2000 on, are the console's registers: what they answer depends on the clock
 * and on what was read before, and the original reads a word where the C reads a byte. An invented string without an end runs into them. */
#define IN_STACK(a) ((u16)(a) >= 0x0100 && (u16)(a) < 0x0200)
/* Nor in the stack page: there a string would hold the return addresses of the original's own calls, which the C does not make. */
#define IN_MEMORY(a) ASSUME(((u16)(a) < 0x2000 || (u16)(a) >= 0x8000) && !IN_STACK(a))
static inline u32 text_ptr(void) { return (u32)(TextBank & 0xFF) << 16 | TextAt; }
/* Tiles go to a buffer (text_to_tilemap(): $7EF000), never over the return addresses of the code that writes them: the stack page, and the pointer
 * at $04F5 through which an object's routine goes back to the loop (seen with an invented TextAt of $0020 in the name entry: the tile of the name's
 * row fell on $04F6, and the original went on at the address it made). */
static inline bool over_a_return(u32 at)
{
    u8 bank = at >> 16;
    u16 lo = at;
    if (bank != 0x7E && (bank & 0x7F) >= 0x40) return false;
    return IN_STACK(lo) || (lo >= 0x04F4 && lo <= 0x04F7);
}
static inline void tile_at(u16 offset, u16 tile)
{
    u32 at = text_ptr() + offset;
    ASSUME(!over_a_return(at));
    put16(at, tile);
}

/* $809FED */
void text_to_tilemap(void)
{
    TextBank = 0x007E;
    TextAt = TILEMAP;
}
NATIVE(0x809FED, text_to_tilemap, RTS, X) { text_to_tilemap(); }

/* $80A41D: a string whose last letter has bit 7 set, to the tilemap at `offset`, with the attributes in TextAttr. A letter 0 is tile 0.
 * Returns the offset behind it. */
u16 put_text(u16 string, u16 offset)
{
    u8 letter;
    do {
        IN_MEMORY(string);
        letter = str8(string);
        u16 tile = letter & 0x7F;
        if (tile) tile -= 0x20;
        tile_at(offset, tile | TextAttr);
        offset += 2;
        letter = str8(string++);                        /* read again: the tile may have been written over it */
    } while (!(letter & 0x80));
    cpu.x = string;
    return offset;
}
NATIVE(0x80A41D, put_text, RTS, X | Y) { cpu.y = put_text(cpu.x, cpu.y); }

/* $80A417: the same, in the rows of the file that TextRow points to */
u16 put_text_row(u16 string, u16 offset)
{
    return put_text(string, offset + TextRow);
}
NATIVE(0x80A417, put_text_row, RTS, X | Y) { cpu.y = put_text_row(cpu.x, cpu.y); }

/* $80A439: a string that ends with 0; its first letter is not looked at */
u16 put_text_z(u16 string, u16 offset)
{
    IN_MEMORY(string);
    u16 letter = str8(string);
    do {
        tile_at(offset, (u16)(letter - 0x20) | TextAttr);
        offset += 2;
        IN_MEMORY(string + 1);
        letter = str8(++string);
    } while (letter != 0);
    cpu.x = string;
    return offset;
}
NATIVE(0x80A439, put_text_z, RTS, X | Y) { cpu.y = put_text_z(cpu.x, cpu.y); }

/* $80A2AF: the name that is being typed */
NATIVE(0x80A2AF, put_typed_name, RTS, 0) { put_text_z(NAME_TEXT, 0x96 + TextRow); }

/* ---- words as sprites: a list of places (y in the upper byte, x in the lower) and strings at $1C41 ---- */

/* $80A453 */
void add_sprite_text(u16 place, u16 string)
{
    u16 at = SpriteTextEnd;
    ASSUME(at >= SPRITE_TEXTS && at <= SPRITE_TEXTS + 0x3C && at % 4 == 1);      /* the list has room for 16; 8 are added, once, when the menu is made */
    W16(at) = place;
    W16(at + 2) = string;
    SpriteTextEnd = at + 4;
}
NATIVE(0x80A453, add_sprite_text, RTS, 0) { add_sprite_text(cpu.a, cpu.x); }

/* $80A498: one letter as a sprite of 8 pixels at the place in Tmp1A, which moves on */
static u16 sprite_letter(u16 letter, u16 sprite)
{
    W16(sprite + 2) = (u16)(letter - 0x20) | SpriteAttrA;
    W16(sprite) = Tmp1A;
    Tmp1A += 8;
    return sprite + 4;
}
#define SPRITE_ROOM(n) ASSUME(OamPos >= OAM_BUFFER && OamPos + 4 * (n) <= OAM_BUFFER_END)     /* the frame starts at $0200; the menus draw a few dozen sprites */
NATIVE(0x80A498, sprite_letter, RTS, X | Y) { ASSUME(cpu.y >= OAM_BUFFER && cpu.y < OAM_BUFFER_END); cpu.y = sprite_letter(cpu.a, cpu.y); }

/* $80A465: all of the list; an entry in row $D4 is not drawn (probably: it has scrolled out of its window) */
void draw_sprite_texts(void)
{
    u16 sprite = OamPos;
    for (u16 entry = SPRITE_TEXTS; W16(entry) != 0; entry += 4) {
        ASSUME(entry < SPRITE_TEXTS + 0x40);
        Tmp1A = W16(entry);
        if ((Tmp1A & 0xFF00) == 0xD400) continue;
        u16 string = W16(entry + 2);
        u8 letter;
        do {
            ASSUME(sprite >= OAM_BUFFER && sprite < OAM_BUFFER_END);
            IN_MEMORY(string);
            sprite = sprite_letter(mem8(string) & 0x7F, sprite);
            letter = mem8(string++);                    /* read again, as the original does */
        } while (!(letter & 0x80));
    }
    OamPos = sprite;
}
NATIVE(0x80A465, draw_sprite_texts, RTS, 0) { draw_sprite_texts(); cpu.db = 0x80; }

/* $80A52C: a string that ends with 0, as sprites from `place` on. $20 is taken off twice: these strings are written $20 higher. */
void sprite_text_z(u16 string, u16 place)
{
    Tmp1A = place;
    u16 sprite = OamPos;
    IN_MEMORY(string);
    u16 letter = mem8(string);
    do {
        ASSUME(sprite >= OAM_BUFFER && sprite < OAM_BUFFER_END);
        sprite = sprite_letter(letter - 0x20, sprite);
        IN_MEMORY(string + 1);
        letter = mem8(++string);
    } while (letter != 0);
    OamPos = sprite;
}
NATIVE(0x80A52C, sprite_text_z, RTS, Y) { sprite_text_z(cpu.x, cpu.y); cpu.y = OamPos; }

/* $80A511: the same for a string whose last letter has bit 7 (nothing calls it, probably) */
static void sprite_text(u16 string, u16 place)
{
    Tmp1A = place;
    u16 sprite = OamPos;
    u8 letter;
    do {
        ASSUME(sprite >= OAM_BUFFER && sprite < OAM_BUFFER_END);
        IN_MEMORY(string);
        sprite = sprite_letter((mem8(string) & 0x7F) - 0x20, sprite);
        letter = mem8(string++);                        /* read again, as the original does */
    } while (!(letter & 0x80));
    OamPos = sprite;
}
NATIVE(0x80A511, sprite_text, RTS, 0) { sprite_text(cpu.x, cpu.y); }

/* ---- numbers ---- */

/* $80A65F: the last `count` digits of `value`, by the console's divider. The original leaves them on the stack for its caller, the last digit lowest;
 * here digit[0] is the first. `back` is the caller's return address, which the original keeps in $22 meanwhile. */
static void digits(u16 value, u16 count, u16 place, u16 back, u16 *digit)
{
    ASSUME(count >= 1 && count <= 5);
    Tmp1E = value;
    Tmp20 = count;
    W16(0x0022) = back;
    Tmp1C = place + TextShift;
    for (int i = count - 1; i >= 0; i--) {
        reg16(0x4204, value);
        reg8(0x4206, 10);
        digit[i] = value % 10;
        value /= 10;
    }
    Tmp20 = 0;
}

/* $80A4B2: a number as sprites (tiles $64-$6D) at `place` + TextShift */
void sprite_number(u16 value, u16 count, u16 place)
{
    u16 digit[5];
    digits(value, count, place, 0xA4B4, digit);
    for (int i = 0; i < count; i++) {
        SPRITE_ROOM(1);
        W16(OamPos + 2) = (digit[i] + 0x64) | SpriteAttrB;
        W16(OamPos) = Tmp1C;
        OamPos += 4;
        Tmp1C += 8;
    }
}
NATIVE(0x80A4B2, sprite_number, RTS, Y) { u16 count = cpu.x; sprite_number(cpu.a, count, cpu.y); cpu.y = 3 * count; }      /* Y counted the digits, and two more for each sprite */

/* $80A64A: a number as tiles ($10-$19) in the tilemap */
void text_number(u16 value, u16 count, u16 offset)
{
    u16 digit[5];
    digits(value, count, offset, 0xA64C, digit);
    u16 at = Tmp1C;                                     /* taken once: a tile written over $1C does not move the next one */
    for (int i = 0; i < count; i++) tile_at(at + 2 * i, (digit[i] + 0x10) | TextAttr);
}
NATIVE(0x80A64A, text_number, RTS, 0) { text_number(cpu.a, cpu.x, cpu.y); }

/* ---- large letters: two tiles, one above the other. The table at [$46] ($B6F42C) gives each letter's upper tile / 2 ---- */

/* $80A4F8: one letter at TextAt, which moves on; a negative one (a space) leaves a gap */
static void large_letter(s16 letter)
{
    if (letter >= 0) {
        u32 entry = ((u32)W8(0x48) << 16 | W16(0x46)) + (u16)letter;
        /* The table lies in the ROM (the callers set $B6F42C). Elsewhere the original's read is another one: it takes a word and uses its low byte, which
         * between $2000 and $7FFF is two reads of registers or of addresses where nothing answers, and in the stack page it finds its own return
         * addresses. Seen with an invented TextShift in show_totals(): the lower tile of a digit fell on $47/$48, and the next digits were read through
         * what it left there. */
        IN_MEMORY(entry);
        u16 tile = mem8(entry) * 2 | LargeAttr;
        tile_at(0, tile);
        tile_at(0x40, tile + 1);
    }
    TextAt += 2;
}
NATIVE(0x80A4F8, large_letter, RTS, X) { ASSUME(cpu.n == cpu.a >> 15); large_letter(cpu.a); }      /* all three callers come from an adc or sbc that left A */

/* $80A4DC: a number in large digits at `offset` + TextShift */
void large_number(u16 value, u16 count, u16 offset)
{
    u16 digit[5];
    digits(value, count, offset, 0xA4DE, digit);
    TextAt += Tmp1C;
    for (int i = 0; i < count; i++) large_letter(digit[i] + 0x0F);
    TextAt = TILEMAP;
}
NATIVE(0x80A4DC, large_number, RTS, 0) { large_number(cpu.a, cpu.x, cpu.y); }

static void large_one(u16 letter)
{
    if (letter == 0x5F) letter = 0x3E;
    large_letter(letter - 0x21);
}

/* $80A547: a string whose last letter has bit 7. The letter $5E makes the rest of it another colour. */
void large_text(u16 string, u16 offset)
{
    u16 attr = LargeAttr;
    TextAt += offset + TextShift;
    u8 letter;
    do {
        IN_MEMORY(string);
        large_one(mem8(string) & 0x7F);
        letter = mem8(string++);                        /* read again, as the original does */
        if (letter == 0x5E) LargeAttr = 0x3400;
    } while (!(letter & 0x80));
    LargeAttr = attr;
    TextAt = TILEMAP;
}
NATIVE(0x80A547, large_text, RTS, 0) { large_text(cpu.x, cpu.y); }

/* the texts of the present language, unpacked to $7EA9DE; a word for each at $7EA7BA says where */
static u16 text_address(u16 number) { return W16(0xA7BA + number) + 0xA9DE; }

/* $80A59E: a text in bank $7E that ends with 0 */
void large_text_at(u16 text)
{
    u16 letter = W8(text);
    do {
        large_one(letter);
        letter = W8(++text);
    } while (letter != 0);
    TextAt = TILEMAP;
}
NATIVE(0x80A59E, large_text_at, RTS, 0) { large_text_at(cpu.x); }

/* $80A58C: text `number` at `offset` + TextShift */
void large_text_number(u16 number, u16 offset)
{
    TextAt += offset + TextShift;
    large_text_at(text_address(number));
}
NATIVE(0x80A58C, large_text_number, RTS, 0) { large_text_number(cpu.x, cpu.y); }
NATIVE(0x80A588, large_text_number_far, RTL, 0) { large_text_number(cpu.x, cpu.y); }

/* $80A5CD: the length of a text */
static u16 text_length(u16 text)
{
    u16 n = 0;
    while (W8((u16)(text + n)) != 0) n++;
    Tmp1A = n;
    return n;
}
NATIVE(0x80A5CD, text_length, RTS, Y) { cpu.y = text_length(cpu.x); }
NATIVE(0x80A5C4, text_number_length, RTS, Y) { cpu.y = text_length(text_address(cpu.x)); }

/* $80A5F3, $80A5DE: the offset that puts a text into the middle of a row that starts at `row` */
u16 centre_text_at(u16 text, u16 row)
{
    Tmp1C = row;
    return ((0x20 - text_length(text)) & 0xFFFE) + row;
}
NATIVE(0x80A5F3, centre_text_at, RTS, X | Y) { cpu.y = centre_text_at(cpu.x, cpu.y); }
u16 centre_text(u16 number, u16 row)
{
    return centre_text_at(text_address(number), row);
}
NATIVE(0x80A5DE, centre_text, RTS, X | Y) { cpu.y = centre_text(cpu.x, cpu.y); }

/* $809F29: text `number` is copied to `to` + 1 in bank $7E, a word for each letter. Returns where its end (0) is. */
u16 copy_text(u16 number, u16 to)
{
    Tmp1A = to;
    u16 from = W16(0xA7BA + number) + 0xA9DD;
    u8 letter;
    do {
        letter = W8(++from);
        W16(++to) = letter;
    } while (letter != 0);
    return to;
}
NATIVE(0x809F29, copy_text, RTS, X) { cpu.x = copy_text(cpu.x, cpu.y); cpu.db = 0x80; }

/* $80B040: the whole tilemap, and a word more, gets one tile */
void fill_tilemap(u16 tile)
{
    text_to_tilemap();
    for (int i = 0; i <= 0x400; i++) W16(TILEMAP + 2 * i) = tile;
}
NATIVE(0x80B040, fill_tilemap, RTS, 0) { fill_tilemap(cpu.x); }

/* ---- the font: 100 letters of 2 bits per pixel in bank $FC become tiles of 4 ---- */

/* $80A7AA: to VRAM from address 0 on */
void upload_font(void)
{
    reg16(0x2116, 0);
    TextAt = 0x14A0;
    TextBank = 0x00FC;
    u32 from = 0xFC14A0;
    for (MenuCount = 100; MenuCount != 0; MenuCount--) {
        for (int i = 0; i < 8; i++, from += 2) reg16(0x2118, rom16(from));
        for (int i = 0; i < 8; i++) reg16(0x2118, 0);
    }
}
NATIVE(0x80A7AA, upload_font, RTS, 0) { upload_font(); }

/* $80BD0C: to the buffer at $7EF000 */
void font_to_buffer(void)
{
    TextAt = 0x14A0;
    TextBank = 0x00FC;
    W16(0x0046) = TILEMAP;
    W16(0x0048) = 0x007E;
    for (MenuCount = 100; MenuCount != 0; MenuCount--) {
        for (int i = 0; i < 8; i++) { W16(W16(0x0046)) = rom16(0xFC0000 | TextAt); TextAt += 2; W16(0x0046) += 2; }
        for (int i = 0; i < 8; i++) { W16(W16(0x0046)) = 0; W16(0x0046) += 2; }
    }
}
NATIVE(0x80BD0C, font_to_buffer, RTS, 0) { font_to_buffer(); }

/* ---- times ---- */

/* the console's divider: 16 bits by 8. By 0 it gives $FFFF and the dividend as the rest. */
static u16 divide(u16 value, u8 by, u16 *rest)
{
    reg16(0x4204, value);
    reg8(0x4206, by);
    if (by == 0) { *rest = value; return 0xFFFF; }
    *rest = value % by;
    return value / by;
}

/* $80A729: the 32 bits in Tmp1A/Tmp1C by the byte in Tmp1E, to Tmp20/$22: long division, a byte at a time */
static void divide_32(void)
{
    u8 by = W8(0x001E);
    u16 rest;
    W16(0x001F) = 0; W16(0x0021) = 0; W16(0x0023) = 0;
    W16(0x0022) = divide(Tmp1C, by, &rest);
    u16 q = divide((rest & 0xFF) << 8 | W8(0x001B), by, &rest);
    u32 sum = W16(0x0021) + q;
    W16(0x0021) = sum;
    W16(0x0023) += sum >> 16;
    q = divide((rest & 0xFF) << 8 | W8(0x001A), by, &rest);
    sum = Tmp20 + q;
    Tmp20 = sum;
    W16(0x0022) += sum >> 16;
}
NATIVE(0x80A729, divide_32, RTS, 0) { divide_32(); }

static void divide_by_60(void) { Tmp1E = 60; divide_32(); }

/* $80A6A9: frames (in Tmp1A/Tmp1C and again in $26/$28) to hours (Check2) and minutes (Check1). The hours are taken off again as hours * 27000 * 8
 * frames, on the multiplier of mode 7. */
void split_time(void)
{
    divide_by_60();
    Tmp1A = Tmp20; Tmp1C = W16(0x0022);
    divide_by_60();
    Tmp1A = Tmp20; Tmp1C = W16(0x0022);
    divide_by_60();
    Check2 = Tmp20;
    reg8(0x211C, Tmp20);
    reg8(0x211B, 0x78);
    reg8(0x211B, 0x69);
    u32 frames = (u32)((s32)0x6978 * (s8)Tmp20) & 0xFFFFFF;
    frames <<= 3;
    Tmp1A = frames;
    Tmp1C = frames >> 16;
    u32 rest = ((u32)W16(0x0028) << 16 | W16(0x0026)) - ((u32)Tmp1C << 16 | Tmp1A);
    Tmp1A = rest;
    Tmp1C = rest >> 16;
    divide_by_60();
    Tmp1A = Tmp20; Tmp1C = W16(0x0022);
    divide_by_60();
    Check1 = Tmp20;
}
NATIVE(0x80A6A9, split_time, RTS, C) { split_time(); cpu.c = 1; }

/* $80A697: the time of the player's part at SavePtr */
void split_time_of_file(void)
{
    u32 part = save_ptr();
    Tmp1A = W16(0x0026) = mem16(part + PL_TIME);
    Tmp1C = W16(0x0028) = mem16(part + PL_TIME + 2);
    split_time();
}
NATIVE(0x80A697, split_time_of_file, RTS, C) { split_time_of_file(); cpu.c = 1; }
