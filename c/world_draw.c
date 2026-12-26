/* The sprites of the picture, $B78000-$B79C09: from the sorted list of objects to the table for the picture chip, and the tiles they need. docs/world_pictures.md
 *
 * A picture (address from the table at $BC8000):
 *   +0 how many sprites of 16 x 16   +1 how many of 8 x 8   +2 their first tile   +3 a second lot of 8 x 8   +4 its first tile   (from the object's own first tile)
 *   only pictures that bring tiles along: +5 tiles to load   +6 where the second part of them goes   +7 low 4 bits: how many that are
 *   only pictures in two parts: +8 to +$D the second part: number of 16 x 16, first tile, number of 8 x 8, tile, second lot, tile
 *   then x, y (bytes) for each sprite, then the tiles.
 * The picture's middle is about at x = $80, y = $80 of these bytes. */
#include "game.h"
#include "kernel.h"
#include "object.h"
#include "world.h"

enum { OAM_END = 0x0400, HIDDEN_FROM = 0xF0, HFLIP = 0x4000, VFLIP = 0x8000 };
#define FirstAttr    W16(0x1A)                  /* first tile and attributes of the object */
#define NextAttr     W16(0x1C)                  /* of the next sprite */
#define PictureHead  0x1E                       /* the 8 bytes at the start of a picture; the counts run down to -1 */
#define PictureAt    W16(0x28)
#define PictureBank  W16(0x2A)
#define HighBitsAt   W16(0x86)                  /* in the table of high bits (x bit 8, size: 2 bits for each sprite) at $0400 */
#define HighMask     W8(0x26)                   /* the 2 bits of the next sprite there */
#define ListIndex    W16(0x6E)                  /* place in ORDER_LIST, times 2 */
enum { LARGE = 0x1E, SMALL = 0x1F, SMALL_TILE = 0x20, SMALL2 = 0x21, SMALL2_TILE = 0x22, TILES = 0x23, SECOND_AT = 0x24, SECOND_TILES = 0x25 };     /* the head */

/* the block before the Kongs and all objects */
static bool is_drawable(u16 object) { return object == OBJECTS_FIRST - OBJECT_SIZE || is_object(object); }
/* the list always holds the same 29, only their order changes */
static u16 listed_object(u16 at) { ASSUME(is_drawable(W16(at))); return W16(at); }

/* ---- pictures ------------------------------------------------------------------------------------------------ */

/* numbers from $8000 on: a table in $7F, made when the level was loaded ($BBBAAE); its place is the last word of that bank */
static u32 picture_entry(u16 picture) { return picture & 0x8000 ? 0x7F0000 | (u16)((picture & 0x7FFF) + W16(0x1FFFE)) : PICTURES + picture; }
static void picture_address(u16 picture)
{
    PictureBank = mem16(picture_entry(picture) + 2);
    PictureAt = mem16(picture_entry(picture));
}

static void find_picture(u16 picture)
{
    picture_address(picture);
    W16(0x2C) = PictureAt + 1;                  /* a pointer to the y bytes */
    W16(0x2E) = PictureBank;
}

static u8 picture_byte(u16 offset) { return mem8(((u32)W8(0x2A) << 16 | PictureAt) + offset); }

/* Is there room for `count` more? No, too, when the last one is taken and none is wanted. */
static bool room_for(u8 count) { return (u8)(OamPos / 4 + count) & 0x80; }
static u16 room_sum(u8 count) { return (OamPos / 4 & 0xFF00) | (u8)(OamPos / 4 + count); }      /* what the original has in A then */

/* What the drawing needs of a number. It is an offset into a table and nothing more, and the game does draw numbers that are no picture's:
 * - In the ending with the cast an object of type $318 is animated without ever having got an animation (docs/objects.md, "Checked by") and wants picture $0100. That is
 *   no multiple of 5: the "entry" is the last four bytes of entry $FF and the first one of entry $104, and they name $4AC002. Banks $40-$7D show the same ROM as $C0-$FD,
 *   so this is $CAC002, the inside of some other data, where five zero bytes happen to say "no sprites": nothing is drawn (replays end_cast, end_again).
 * - A Kong can want a picture of a set ($8078...) in a level whose set is not loaded (replay an_kong37). The table's place, the last word of bank $7F, is 0 then, the
 *   entry is read from the map at $7F0078 and says $000000 or $00A000: the "picture" is the direct page, or code.
 * So every number counts. Two things are not written in C and are excluded here, with their reasons. */
static bool is_rom(u32 at) { u8 bank = at >> 16; return bank >= 0xC0 || (bank >= 0x40 && bank <= 0x7D) || (at & 0x8000 && bank != 0x7E && bank != 0x7F); }
/* the place in the table as the original has it in X when it asks "does the picture bring tiles?": for a set that is not the number */
static u16 table_index(u16 picture) { return picture & 0x8000 ? (u16)((picture & 0x7FFF) + W16(0x1FFFE)) : picture; }
static void assume_picture(u16 picture, bool two_parts, bool plain)
{
    if (picture == 0 || picture == 0x8000) return;              /* nothing to draw */
    u32 at = mem8(picture_entry(picture) + 2) << 16 | mem16(picture_entry(picture));
    /* 1. A picture in low memory is read while the drawing changes it. The game has that on the plain way: $000000 (also what the 220 empty entries of the ROM's table,
     *    $0681 to $0B27, would give), $0D009A (the direct page seen through bank $0D), $000C00 (the objects), all in an_kong37, some with sprites drawn. draw_sprites()
     *    keeps to the original's order of reading and writing for it. The other ways of drawing are not written so.
     *    Not possible in C at all: a picture where nothing answers (banks $00-$3F and $80-$BF, $2000-$7FFF). What a read gives there depends on the instruction that reads. */
    bool low = (at >> 16 == 0x7E || at >> 16 < 0x40 || (at >> 16 >= 0x80 && at >> 16 < 0xC0)) && (at & 0xFFFF) < 0x1A00;     /* and all its sprites below $2000 */
    ASSUME(is_rom(at) || at >> 16 == 0x7F || (plain && low));
    /*    And the stack page: a picture whose sprites reach into $0100-$01FF reads the original's own return addresses there (seen: invented, at $2E0037 and $300030 with
     *    128 and 105 sprites: the three bytes at $01F8 and on differed). The C has no return addresses. A count above $80 draws nothing (the loop counts down to minus). */
    if (!is_rom(at) && at >> 16 != 0x7F && (at & 0xFFFF) < 0x0200 && room_for(mem8(at) + mem8(at + 1) + mem8(at + 3))) {    /* without room nothing is read */
        u32 drawn = 0;
        for (int i = 0; i < 4; i += i ? 2 : 1) drawn += mem8(at + i) <= 0x80 ? mem8(at + i) : 0;       /* +0, +1, +3 */
        ASSUME((at & 0xFFFF) + (table_index(picture) < FIRST_WITH_TILES ? 5 : 8) + 2 * drawn <= 0x0100);
    }
    /* 2. A picture whose head and sprites run over the end of its bank: the original has one pointer for the x bytes and one, a byte further, for the y bytes, and each
     *    wraps around in the bank by itself. No picture of the tables does that; invented numbers do (seen with $7FF8 and $7FD0, whose "entries" say $xxFFFF). */
    u32 sprites = mem8(at) + mem8(at + 1) + mem8(at + 3), first = table_index(picture) < FIRST_WITH_TILES ? 5 : 8;
    if (two_parts) { sprites += mem8(at + 8) + mem8(at + 10) + mem8(at + 12); first = 0x0E; }
    ASSUME((at & 0xFFFF) + first + 2 * sprites <= 0xFFFF);
}

/* The time in vblank that a picture's tiles need: 32 bytes a tile and 50 for the start. False: not left. */
static bool take_upload_time(u16 picture)
{
    picture_address(picture);
    /* `lda [$28],y` and `adc [$28],y`: the last byte on the bus before the data is the pointer's bank byte from $2A. The number $8000 (none, of a set) has an entry like
     * any other, and without a set it can say an address where nothing answers: that byte is read then (map_frame, $1561:00/0D) */
    u32 at = (u32)W8(0x2A) << 16 | PictureAt;
    u8 tiles = word_after(W8(0x2A), at + 5) + word_after(W8(0x2A), at + 7);         /* oddity: the upper half of +7 is counted, too */
    u16 cost = tiles * 32 + 50 + UploadUsed;
    if (cost >= UploadLimit) return false;
    UploadUsed = cost;
    return true;
}

/* Five ways of drawing (OBJ_VISIBLE $8004, 5, 6, 8, 9) put something together themselves and leave OBJ_FRAME to other uses: $8004 has the numbers of its lists there (seen: $0001 to
 * $0701, type $0198 on the map), $8006 just something that is not 0 (seen: $0001, type $015C in level 132). The original looks for a picture and counts its time all the same. */
static bool has_picture(u16 object)
{
    u16 way = OBJ_VISIBLE(object);
    return !(way & 0x8000) || way & 0x4000 || !(0x0370 >> (way & 15) & 1);
}

/* What can be shown of the picture that the object wants: a new one that brings tiles only if there is time to send them, else the one whose tiles are there. */
static u16 choose_picture(u16 object)
{
    u16 picture = OBJ_FRAME(object);
    u16 way = OBJ_VISIBLE(object);
    bool is_picture = has_picture(object), two_parts = (way & 0xC000) == 0x8000 && 0x0084 >> (way & 15) & 1, plain = !(way & 0x8000) || (!(way & 0x4000) && (way & 15) < 2);
    if (is_picture) assume_picture(picture, two_parts, plain);
    if (picture != OBJ_FRAME_SENT(object) && picture >= FIRST_WITH_TILES && !take_upload_time(picture)) {
        picture = OBJ_FRAME_SHOWN(object);
        if (is_picture) assume_picture(picture, two_parts, plain);
    }
    return OBJ_FRAME_SENT(object) = picture;
}

/* ---- sprites ------------------------------------------------------------------------------------------------ */

typedef enum { SHORT_HEAD, WITH_TILES, FIRST_PART } HeadKind;

/* the original loads words; of a short head the last one is already the first x. The result is the place of the first sprite. */
static u16 load_head(HeadKind kind)
{
    for (int i = 0; i < (kind == WITH_TILES ? 8 : 6); i += 2) {     /* word after word: a picture in the direct page may be this very head (seen: invented, at $1D) */
        u16 word = picture_byte(i) | picture_byte(i + 1) << 8;
        W16(PictureHead + i) = word;
    }
    return kind == SHORT_HEAD ? 5 : kind == WITH_TILES ? 8 : 0x0E;
}

static void load_second_head(void)
{
    NextAttr = FirstAttr + picture_byte(9);
    W8(LARGE) = picture_byte(8);
    for (int i = 0; i < 4; i++) W8(SMALL + i) = picture_byte(0x0A + i);
    W8(SECOND_AT) = picture_byte(6);
    W8(SECOND_TILES) = picture_byte(7);
}

static u8 high_shift(u16 oam) { return oam / 4 % 4 * 2; }
static void find_high_bits(u16 oam) { W8(0x86) = oam / 4 / 4 & 0x1F; }

static u16 byte_at(u16 offset, bool mirrored) { return picture_byte(offset) ^ (mirrored ? 0xFF : 0); }

/* the 2 bits of a large sprite: x bit 8 and the size. mask: 3 at its place, moves on. */
static void set_large_bits(u16 x)
{
    W8(HighBitsAt) |= x >= 0x100 ? HighMask : HighMask & 0xAA;              /* left of the picture, too */
    if (HighMask & 0x80) { W8(0x86)++; HighMask = 3; }
    else HighMask <<= 2;
}

/* The three loops below do everything in the original's order and in its memory: the count runs down in the head itself, the y byte is read and written before the x byte,
 * and the place in the table (*oam, the original's X) reaches OamPos only when the picture is done. For a picture in the ROM that is all the same. But the game also draws
 * "pictures" that lie in the direct page (replay an_kong37: a Kong wants a picture of a set, $8078, in a level whose set is not loaded; the table's place is then 0, the
 * entry is read from the map at $7F0078 and says $000000), and then the sprites' bytes are these very variables while they change. */
static u16 draw_large_sprites(u16 at, u16 flips, u16 *oam)
{
    ASSUME(HighBitsAt >> 8 == 4 && *oam % 4 == 0 && *oam >= OAM_BUFFER && *oam <= OAM_END);
    find_high_bits(*oam);
    HighMask = 3 << high_shift(*oam);
    for (;; at += 2) {
        if (--W8(LARGE) & 0x80) break;          /* so a count above $80 draws nothing */
        ASSUME(NextAttr < 0xFFE0);              /* not every attribute bit at once: the original's sum would carry over */
        u16 y = byte_at(at + 1, flips & VFLIP) + SpriteY;
        if (y < HIDDEN_FROM) {
            W16(*oam + 1) = y - 0x10;           /* a word; its upper half is written over below */
            u16 x = byte_at(at, flips & HFLIP) + SpriteX;
            W8(*oam) = x;
            set_large_bits(x);
            W16(*oam + 2) = NextAttr;
            *oam += 4;
        }
        NextAttr += 2;                          /* the next pair of tiles, or the row after the next one */
        if (NextAttr & 0x10) NextAttr += 0x10;
    }
    return at;
}

/* for sprites of 8 x 8: bit 8 of x of the sprite at `oam` */
static void set_x_bit(u16 oam)
{
    W16(0x84) = oam;                            /* scratch */
    find_high_bits(oam);
    W8(HighBitsAt) |= 1 << high_shift(oam);
}

static u16 draw_small_sprites(u16 at, u16 flips, u16 count_at, u16 *oam)
{
    for (;; at += 2, NextAttr++) {
        if (--W8(count_at) & 0x80) break;
        u16 y = byte_at(at + 1, flips & VFLIP) + SpriteY;
        if (y >= HIDDEN_FROM) continue;
        W16(*oam + 1) = y - 0x10;
        u16 x = byte_at(at, flips & HFLIP) + SpriteX;
        W8(*oam) = x;
        if (x & 0x100) set_x_bit(*oam);
        W16(*oam + 2) = NextAttr;
        *oam += 4;
    }
    return at;
}

/* $B79254-$B799F9: the sprites of a head that is loaded, at SpriteX, SpriteY. *at = place of the first one, comes back as the place behind the last one, where the tiles
 * are. False: not enough room for all of them, and nothing is drawn. */
static bool draw_sprites(u16 *at, u16 flips)
{
    ASSUME(OamPos % 4 == 0 && OamPos >= OAM_BUFFER && OamPos <= OAM_END);
    if (!room_for(W8(LARGE) + W8(SMALL) + W8(SMALL2))) return false;
    u16 oam = OamPos;
    *at = draw_large_sprites(*at, flips, &oam);
    if (flips & HFLIP) SpriteX += 8;            /* a small sprite's other side is 8 pixels nearer */
    if (flips & VFLIP) SpriteY += 8;
    NextAttr = FirstAttr + W8(SMALL_TILE);
    *at = draw_small_sprites(*at, flips, SMALL, &oam);
    NextAttr = FirstAttr + W8(SMALL2_TILE);
    *at = draw_small_sprites(*at, flips, SMALL2, &oam);
    OamPos = oam;
    return true;
}

/* ---- tiles ------------------------------------------------------------------------------------------------ */

static u16 new_upload(u16 size, u16 vram, u16 source, u16 bank)
{
    ASSUME(UploadQueueUsed < 0x100);            /* full at $70; one more picture still goes behind that */
    u16 entry = UPLOAD_QUEUE + UploadQueueUsed;
    W16(entry) = size;
    W16(entry + 2) = vram;
    W16(entry + 4) = source;
    W16(entry + 6) = bank;
    W16(entry + 8 + 6) = 0;                     /* the end */
    UploadQueueUsed += 8;
    return entry;
}
/* no more in this frame */
static void close_queue_if_full(u16 used) { if (used >= UPLOAD_QUEUE_FULL) UploadUsed = UploadLimit; }

/* the tiles of a picture, behind its sprites at offset `at`, in one or two pieces */
static void queue_tiles(u16 at)
{
    u16 vram = (FirstAttr & 0x1FF) * 16, size = W8(TILES) * 32, second_size = (W8(SECOND_TILES) & 15) * 32;
    u16 source = PictureAt + at, bank = PictureBank | 0xFF00;
    new_upload(size, vram, source, bank);
    if (second_size) new_upload(second_size, vram + W8(SECOND_AT) * 16, source + size, bank);
}

/* $B78036, $B78041: a block for VRAM in the next vblank; false: no time left. The source is in Tmp1A and the low byte of Tmp1C. */
static bool queue_block(u16 vram, u16 size, bool one_more)
{
    u32 cost = size + 50 + one_more;
    cost = (u16)cost + UploadUsed + (cost >> 16);
    ASSUME(UploadQueueUsed < 0x100);            /* full at $70 */
    u16 entry = UPLOAD_QUEUE + UploadQueueUsed;
    W16(entry + 2) = vram;
    W16(entry) = size;
    if ((u16)cost >= UploadLimit) return false;
    UploadUsed = cost;
    new_upload(size, vram, Tmp1A, (Tmp1C & 0x00FF) | 0x8000);
    close_queue_if_full(UploadQueueUsed);
    return true;
}
/* tile = number in the sprites' part of VRAM; the number of tiles is in the high byte of Tmp1C */
bool queue_tiles_for_sprites(u16 tile) { return queue_block(tile * 16, (Tmp1C >> 8) * 32, false); }
NATIVE(0xB78041, queue_tiles_for_sprites, RTL, X | Y | C) { cpu.c = !queue_tiles_for_sprites(cpu.a); }
/* the size in bytes is in the word at $1D */
NATIVE(0xB78036, queue_block, RTL, X | Y | C) { cpu.c = !queue_block(cpu.a, W16(0x1D), cpu.c); }       /* the carry of the caller is added to the time */

/* ---- single objects ---------------------------------------------------------------------------------------- */

/* $B78258, $B7841F: like draw_sprites, but looks for room before each of the three lots, and an upside down picture is not adjusted between them.
 * Only the low byte of the tile number is added up. *a: what the original leaves in A, see draw_object. */
static u16 draw_sprites_by_lots(u16 at, u16 flips, u16 *a)
{
    static const u16 lots[2][2] = { { SMALL, SMALL_TILE }, { SMALL2, SMALL2_TILE } };
    ASSUME(OamPos % 4 == 0 && OamPos >= OAM_BUFFER && OamPos <= OAM_END);   /* 4 bytes a sprite */
    ASSUME(W8(LARGE) < 0x80 && W8(SMALL) < 0x80 && W8(SMALL2) < 0x80);      /* there are 128 sprites */
    *a = room_sum(W8(LARGE));
    if (!room_for(W8(LARGE))) return at;
    u16 oam = OamPos;                           /* not looked at: whether this one keeps the place in X as draw_sprites does */
    at = draw_large_sprites(at, flips, &oam); OamPos = oam;
    for (int i = 0; i < 2; i++) {
        u8 count = W8(lots[i][0]);
        *a = room_sum(count);
        if (!room_for(count)) return at;
        W8(0x1C) = W8(lots[i][1]) + W8(0x1A);
        *a = (*a & 0xFF00) | W8(0x1C);
        at = draw_small_sprites(at, flips, lots[i][0], &oam); OamPos = oam;
        if (count) {                            /* the last sprite: its attributes, or its y if it is hidden */
            u16 y = byte_at(at - 1, flips & VFLIP) + SpriteY;
            *a = y < HIDDEN_FROM ? NextAttr - 1 : y;
        }
    }
    return at;
}

/* $B78133: one object's picture at SpriteX, SpriteY. It is never mirrored, and upside down only without tiles of its own.
 * The result is what the original leaves in A, another thing on each way out: the map reads it by mistake ($B4B24C compares it with 8 and 3 when nobody stands at $1C97). */
static u16 draw_object(u16 object)
{
    ASSUME(is_drawable(object));
    AskingObject = object;
    FirstAttr = NextAttr = OBJ_ATTR(object);
    HighBitsAt = 0x0400 | (OamPos >> 4 & 0x0F);
    u16 picture = OBJ_FRAME(object);
    assume_picture(picture, false, false);
    u16 a = HighBitsAt;
    if (!picture) return a;
    if (picture < FIRST_WITH_TILES) {
        OBJ_FRAME_SENT(object) = picture;
        find_picture(picture);
        u16 flips = OBJ_ATTR(object) & VFLIP;
        if (flips) SpriteY -= 8;
        draw_sprites_by_lots(load_head(SHORT_HEAD), flips, &a);
        return a;
    }
    picture = choose_picture(object);
    if ((picture & 0x7FFF) == 0) return 0;
    find_picture(picture);
    u16 at = draw_sprites_by_lots(load_head(WITH_TILES), 0, &a);
    if (OBJ_FRAME(object) == OBJ_FRAME_SHOWN(object)) return OBJ_FRAME(object);
    /* Bugs of the original: when the table is full, `at` is not the end, and wrong tiles are loaded; and when there was no time (choose_picture), the tiles of the
     * old picture are sent once more and count as the new one. */
    OBJ_FRAME_SHOWN(object) = OBJ_FRAME(object);
    u16 used = UploadQueueUsed;
    queue_tiles(at);
    close_queue_if_full(used);                  /* looks at the place before the new entry: one more fits in than elsewhere */
    if (used >= UPLOAD_QUEUE_FULL) return UploadLimit;
    return W8(SECOND_TILES) & 15 ? PictureBank | 0xFF00 : UploadQueueUsed;
}

/* $B7808D: at a place of the screen in 1/16 pixels, + $1000 */
static u16 draw_on_screen(u16 object, u16 x16, u16 y16)
{
    SpriteY = y16 / 16 - 0x170;
    SpriteX = x16 / 16 - 0x180;
    return draw_object(object);
}
void draw_sprite_at(u16 object, u16 x16, u16 y16) { draw_on_screen(object, x16, y16); }
NATIVE(0xB7808D, draw_sprite_at, RTL, A) { cpu.a = draw_on_screen(cpu.y, cpu.x, cpu.a); }

/* $B780B8: a place of the level on the screen, or false if it is outside. *packed is what the original has in A. */
static bool find_place(u16 x, u16 y, u16 *packed)
{
    u16 at = y - 0x80 - CameraY + 0x90;
    *packed = at;
    if (at >= 0x130) return false;
    SpriteY = at - 0x80;
    at = x - CameraX + 0x30;
    *packed = at;
    if (at >= 0x160) return false;
    SpriteX = at - 0xB0;
    *packed = (SpriteX & 0xFF) | SpriteY << 8;
    return true;
}
bool place_on_screen(u16 x, u16 y) { u16 a; return find_place(x, y, &a); }
NATIVE(0xB780B8, place_on_screen, RTL, A | X | Y | C) { cpu.c = !find_place(cpu.x, cpu.a, &cpu.a); }

/* $B780AA: at a place in the level */
static u16 draw_in_level(u16 object, u16 x, u16 y)
{
    u16 a;
    return find_place(x, y, &a) ? draw_object(object) : a;
}
void draw_object_at(u16 object, u16 x, u16 y) { draw_in_level(object, x, y); }
NATIVE(0xB780AA, draw_object_at, RTL, A) { cpu.a = draw_in_level(cpu.y, cpu.x, cpu.a); }

/* $B780EB: for callers that write their own sprites of 8 x 8: x (low byte) and y (high byte) from the place that place_on_screen found; false: outside.
 * *position = both bytes for the table; bit 8 of x is set there already. */
bool sprite_position(u16 offsets, u16 *position)
{
    W16(0x1A) = offsets;
    u16 y = (offsets >> 8) + SpriteY;
    *position = y;
    if (y >= HIDDEN_FROM) return false;
    W16(0x1D) = y - 0x10;
    u16 x = (offsets & 0xFF) + SpriteX;
    W8(0x1C) = x;
    ASSUME(HighBitsAt >> 8 == 4 && OamPos % 4 == 0 && OamPos >= OAM_BUFFER && OamPos < OAM_END);
    if (x & 0x100) set_x_bit(OamPos);
    *position = Tmp1C;
    return true;
}
NATIVE(0xB780EB, sprite_position, RTL, A | X | Y | C) { cpu.c = !sprite_position(cpu.a, &cpu.a); cpu.x = OamPos; }

/* ---- the frame's picture ------------------------------------------------------------------------------------ */

/* Is x, y (level) near enough? Oddity: the place is one pixel further left than x - camera, because of a carry; an object whose x was shifted (mode 1) to the
 * left is the exception, there the sum leaves a carry. */
static bool place_in_level(u16 x, u16 y, bool carry)
{
    y -= 0x80;
    SpriteY = y - CameraY;
    if ((u16)(SpriteY + 0x90 + (y >= CameraY)) >= 0x130) return false;
    SpriteX = x - CameraX - !carry;
    return (u16)(SpriteX + 0x30) < 0x160;
}
static bool place_object(u16 object) { return place_in_level(OBJ_X(object), OBJ_Y(object), false); }

/* where the picture's corner is, for the way it is flipped */
static void go_to_corner(u16 flips)
{
    SpriteX -= flips & HFLIP ? 0x8F : 0x80;
    SpriteY += flips & VFLIP ? 0x01 : 0x10;
}

/* how the original goes on after an object */
typedef enum { DRAWN, DRAWN_WITH_TILES, NO_ROOM } Result;

/* $B78936: the usual way */
static Result draw_plain(u16 object, u16 picture, u16 *at)
{
    u16 flips = FirstAttr = NextAttr = OBJ_ATTR(object);
    go_to_corner(flips);
    bool brings_tiles = table_index(picture) >= FIRST_WITH_TILES;   /* oddity: a set whose table lies below $0673 (none does; no table at all is 0) is drawn without tiles */
    *at = load_head(brings_tiles ? WITH_TILES : SHORT_HEAD);
    if (!draw_sprites(at, flips)) return NO_ROOM;
    return brings_tiles ? DRAWN_WITH_TILES : DRAWN;
}

/* $B78A47 (OBJ_VISIBLE $8002), $B78E5A ($8007): a picture in two parts; the second one takes its palette or its priority from OBJ_VISIBLE.
 * Bug of the original: $8007 means the priority, but does so only if the picture is not flipped at all; else it is the palette there, too. */
static Result draw_two_parts(u16 object, u16 second_bits, u16 *at)
{
    if (!place_object(object)) return DRAWN;
    u16 flips = FirstAttr = NextAttr = OBJ_ATTR(object);
    go_to_corner(flips);
    *at = load_head(FIRST_PART);
    if (!draw_sprites(at, flips)) return NO_ROOM;
    if (flips & HFLIP) SpriteX -= 8;
    if (flips & VFLIP) SpriteY -= 8;
    W16(0x84) = *at;
    if (flips & (HFLIP | VFLIP)) second_bits = ATTR_PALETTE;
    FirstAttr = (FirstAttr & ~second_bits) | (OBJ_VISIBLE(object) & second_bits);
    load_second_head();
    return draw_sprites(at, flips) ? DRAWN_WITH_TILES : NO_ROOM;
}

/* A rope that hangs beside the picture: pieces one above the other, from the lowest up to the screen's upper edge, `count` at most.
 * $B799FA with pieces of 8 pixels, $B79A6F with 16; there the last one, at the top, can be shifted. */
#define RopeX        W8(0x3E)                   /* from the picture's corner */
#define RopeY        W8(0x3F)                   /* lower end */
#define RopeCount    W8(0x40)
#define TopShift     W8(0x38)
static void draw_rope(int size)
{
    u16 below_edge = RopeY + SpriteY;
    if (below_edge == 0 || below_edge & 0x8000) return;
    u8 pieces = (u16)(below_edge + size - 1) / size;
    if (pieces < RopeCount) RopeCount = pieces;
    do {
        if (OamPos >= OAM_END) break;
        RopeY -= size;
        u16 y = RopeY + W8(0x8A);
        if (y > 0xFF && !(SpriteY & 0x8000)) continue;                      /* below the screen */
        y &= 0xFF;
        if (y >= HIDDEN_FROM) continue;
        u8 top = y - 0x10;
        if (size == 16 && RopeCount == 1) top += TopShift;
        W8(OamPos + 1) = top;
        u16 x = RopeX + SpriteX;
        W8(OamPos) = x;
        W16(0x84) = size == 16 || x >= 0x100 ? OamPos : W16(0x84);          /* scratch */
        if (size == 16 || x >= 0x100) {
            find_high_bits(OamPos);
            W8(HighBitsAt) |= (size == 16 ? 2 : 0) << high_shift(OamPos) | (x >= 0x100) << high_shift(OamPos);
        }
        W16(OamPos + 2) = NextAttr;
        OamPos += 4;
    } while (--RopeCount);
}

/* $B78B52 (OBJ_VISIBLE $8003), $B79026 ($800A): the picture and a rope on each side of it: +$58 place of the first one, +$68 count and tile, +$6A and +$6C the second one, which is mirrored */
static Result draw_with_ropes(u16 object, int size, u16 *at)
{
    if (!place_object(object)) return DRAWN;
    FirstAttr = NextAttr = OBJ_ATTR(object);
    go_to_corner(0);
    *at = load_head(WITH_TILES);
    if (!draw_sprites(at, 0)) return NO_ROOM;
    W16(0x3E) = OBJ_58(object);
    W16(0x40) = OBJ_68(object);
    NextAttr = FirstAttr + (OBJ_68(object) >> 8);
    if (size == 16) W16(0x38) = 0;
    draw_rope(size);
    W16(0x3E) = OBJ_6A(object);
    W16(0x40) = OBJ_6C(object);
    NextAttr = (FirstAttr + (OBJ_6C(object) >> 8)) ^ HFLIP;
    if (size == 16) W16(0x38) = OBJ_62(object);
    draw_rope(size);
    return DRAWN_WITH_TILES;
}

/* ---- things made of single sprites ---- */

/* $B787E3: the sprite at `at` is a large one */
static void make_large(u16 at) { W8(0x0400 + (at >> 4 & 0x1F)) |= 2 << (at >> 2 & 3) * 2; }

/* the next sprite, 16 x 16; nobody looks whether there is room */
static void add_large_sprite(u16 position, u16 attr)
{
    ASSUME(OamPos % 4 == 0 && OamPos >= OAM_BUFFER && OamPos <= OAM_END);
    W16(OamPos) = position;
    W16(OamPos + 2) = attr;
    make_large(OamPos);
    OamPos += 4;
}
static u16 position_of(u16 object) { return W8(object + 0x12) | W8(object + 0x16) << 8; }

/* $B78C66: a list in bank $B7: count, then x, y, tile (bytes) for each sprite of 8 x 8; at the object, OBJ_5C higher.
 * Two oddities: behind a sprite that is off the screen the next one is a pixel lower; and one that takes the last place in the table does not count as taken. */
static void draw_tile_list(u16 object, u16 list)
{
    u16 attr = W16(0x2A), tile_shift = PictureAt;
    W16(0x24) = rom8(0xB70000 | list);
    if (!place_in_level(OBJ_X(object), OBJ_Y(object) - OBJ_5C(object), false)) return;
    go_to_corner(0);
    ASSUME(W16(0x24) != 0 && OamPos % 4 == 0 && OamPos >= OAM_BUFFER && OamPos < OAM_END);
    bool carry = false;
    for (u16 p = list; W16(0x24) != 0; p += 3, W16(0x24)--) {
        u16 y = rom8(0xB70000 | (u16)(p + 2)) + SpriteY + carry;
        carry = y >= HIDDEN_FROM;
        if (carry) continue;
        W8(OamPos + 1) = y - 0x10;
        u16 x = rom8(0xB70000 | (u16)(p + 1)) + SpriteX;
        W8(OamPos) = x;
        if (x & 0x100) set_x_bit(OamPos);
        W16(OamPos + 2) = (rom8(0xB70000 | (u16)(p + 3)) | attr) + tile_shift;
        if (OamPos + 4 >= OAM_END) return;
        OamPos += 4;
    }
}

/* $B78BD0 (OBJ_VISIBLE $8004): something put together from three lists; which ones is in the bits of OBJ_FRAME, which is no picture here */
static void draw_composed(u16 object)
{
    enum { FRAME_LISTS = 0xB79C3B, OVERLAYS = 0x9C0B, TOPS_LIT = 0x9C13, TOPS = 0x9C23, TOPS_OTHER = 0x9C2B };
    u16 parts = OBJ_FRAME(object);
    W16(0x2A) = OBJ_5E(object);
    W16(0x34) = parts;
    PictureAt = 0;
    draw_tile_list(object, FRAME_LISTS + 4 * OBJ_5C(object));

    W16(0x2A) = OBJ_5E(object);
    PictureAt = 0;
    if (parts & 0x20) draw_tile_list(object, rom16(0xB70000 | (OVERLAYS + 2 * (parts >> 8 & 3))));

    W16(0x2A) = OBJ_5E(object);
    PictureAt = 0;
    u16 table = TOPS_OTHER + 2 * (parts >> 8 & 7);
    if (!(parts & 2)) W16(0x2A) = OBJ_60(object);
    else {
        if (parts & 0x40) PictureAt = 0x24;
        table = (parts & 0x1C) == 0x1C ? TOPS_LIT + 2 * (parts >> 8 & 7) : TOPS + 2 * (parts >> 8 & 3);
    }
    draw_tile_list(object, rom16(0xB70000 | table));
}

/* $B78D1E (OBJ_VISIBLE $8005): the row of up to four things that were won in a level or are carried from bear to bear (bits as in $0605), from right to left, and the four empty places
 * under it, at the object $18E7. Of the two things $2002 only the first is shown as itself, and only when $0605 has both. */
#define RowThing(i)      W16(0x0609 + 2 * (i))      /* the same as PrizeRow in c/enemies_item.c */
#define RowObject        W16(0x18E7)
static void draw_row_of_things(void)
{
    u16 object = RowObject;
    W16(0x1E) = 0x50;
    W16(0x2E) = 0;
    for (int i = 0; i < 4 && RowThing(i) != 0; i++, W16(0x1E) -= 0x14) {
        u16 wanted = RowThing(i);
        ASSUME(is_drawable(object));
        W16(0x1A) = W16(0x20) = wanted;
        if (wanted & 0x2002 && W16(0x2E) != 0) continue;
        if (wanted & 0x2002 && (W16(0x0605) & 0x2002) == 0x2002) {
            W16(0x2E)++;
            W16(0x1C) = 0x20;
            W16(0x3E) = 1;
        } else {
            int bit = 0;
            while (!(wanted >> bit & 1)) bit++;
            W16(0x1C) = 2 * bit;
            W16(0x3E) = bit + 1;
            W16(0x1A) = (u32)wanted >> (bit + 1);
        }
        u16 position = (u8)(W8(object + 0x12) - W8(0x1E)) | W8(object + 0x16) << 8;
        add_large_sprite(position, W16(0x1C) + (wanted & 0x28 ? OBJ_4E(object) : OBJ_4C(object)));
    }
    ASSUME(is_drawable(object));
    W16(0x1E) = 0xFFEC;
    for (W16(0x1A) = 3; !(W16(0x1A) & 0x8000); W16(0x1A)--, W16(0x1E) -= 0x14)
        add_large_sprite((u8)(W8(object + 0x12) + W8(0x1E)) | W8(object + 0x16) << 8, OBJ_4E(object) + 0x26);
}

/* $B78DFC (OBJ_VISIBLE $8006): a column of large sprites, OBJ_5E high, the first with one tile and the others with the next one; small ones where it ends. */
#define ColumnRest   W16(0x3E)                  /* bit 15: it goes on below the screen */
#define ColumnEnd    W16(0x40)
static void write_column_sprite(u16 y, u16 x, u16 attr)
{
    W8(OamPos + 1) = y;
    W8(OamPos) = x;
    set_large_bits(x);
    W16(OamPos + 2) = attr;
    OamPos += 4;
}
static void draw_column(u16 object)
{
    enum { SCREEN_END = 0xE8 };
    ColumnRest = OBJ_5E(object) + 8 - OBJ_60(object);
    SpriteX = OBJ_X(object) - CameraX;
    if ((u16)(SpriteX + 0x10) >= 0x120) return;
    SpriteY = OBJ_Y(object) - CameraY;
    bool starts_below_edge = OBJ_Y(object) >= CameraY;
    if (starts_below_edge && SpriteY >= SCREEN_END) return;
    u32 end = SpriteY + OBJ_5E(object) + 1;
    if (!starts_below_edge && end <= 0xFFFF) return;
    ColumnEnd = end;
    if (ColumnEnd >= SCREEN_END) {
        ColumnRest = ColumnRest >> 1 | 0x8000;
        ColumnEnd = SCREEN_END;
    }

    /* $B79B0E */
    ASSUME(HighBitsAt >> 8 == 4 && OamPos % 4 == 0 && OamPos >= OAM_BUFFER && OamPos < OAM_END);
    FirstAttr = OBJ_ATTR(object);
    NextAttr = FirstAttr + 2;
    find_high_bits(OamPos);
    HighMask = 3 << high_shift(OamPos);
    u16 y = SpriteY;
    W16(OamPos + 1) = y;
    if (!((y + 0x10) & 0x8000)) {
        SpriteY = y + 0x10;
        write_column_sprite(y, SpriteX - 8, FirstAttr);
        y = SpriteY;
    } else y = (y + 0x10) | 0xFFF0;
    for (;;) {
        W16(OamPos + 1) = y;
        SpriteY = y + 0x10;
        if (SpriteY >= ColumnEnd) {
            if ((u16)(SpriteY - 8) >= ColumnEnd) break;
            SpriteY -= 8;
            W16(0x26) &= ~0xAA;                 /* a small one */
            if (!(ColumnRest & 0x8000)) { NextAttr += 2; SpriteX -= 2; }
        }
        write_column_sprite(y, SpriteX, NextAttr);
        y = SpriteY;
    }
}

/* $B78F65 (OBJ_VISIBLE $8008): some sprites with the same tile around the object; OBJ_68 picks how many and where, table $B78FA6 */
static void draw_ring(u16 object)
{
    enum { COUNTS = 0xB78FA6, POSITIONS = 0xB78FA5, TILE = 0x01EE };
    u16 which = W16(0x1E) = OBJ_68(object);
    W16(0x1A) = position_of(object);
    W16(0x1C) = rom8(COUNTS + which);
    ASSUME(which < 0x20 && W16(0x1C) != 0);
    for (; W16(0x1C) != 0; W16(0x1C)--) add_large_sprite(rom16(POSITIONS + (u16)(2 * W16(0x1C) + which)) + W16(0x1A), TILE);
}

/* $B78FBE (OBJ_VISIBLE $8009): 16 sprites in a circle (table $B79006), each with a bit in OBJ_5C */
static void draw_circle(u16 object)
{
    enum { POSITIONS = 0xB79006 };
    W16(0x1A) = position_of(object);
    u16 shown = OBJ_5C(object);
    W16(0x1C) = OBJ_ATTR(object);
    for (int i = 15; i >= 0; i--, shown >>= 1)
        if (shown & 1) add_large_sprite(rom16(POSITIONS + 2 * i) + W16(0x1A), 2 * i + (i >= 8 ? 0x10 : 0) + W16(0x1C));
    W16(0x1E) = 0;
}

/* $B789C4: OBJ_VISIBLE with bit 15: the low 4 bits pick the way, table $B789CF */
static Result draw_special(u16 object, u16 picture, u16 *at)
{
    switch (OBJ_VISIBLE(object) & 15) {
    case 0:                                                 /* its place is on the screen */
        SpriteX = OBJ_X(object);
        SpriteY = OBJ_Y(object) - 0x80;
        return draw_plain(object, picture, at);
    case 1: {                                               /* shifted by two signed bytes at +$58 */
        u32 x = OBJ_X(object) + (u16)(s8)W8(object + 0x58);
        if (!place_in_level(x, OBJ_Y(object) + (s8)W8(object + 0x59), x > 0xFFFF)) return DRAWN;
        return draw_plain(object, picture, at);
    }
    case 2:  return draw_two_parts(object, ATTR_PALETTE, at);
    case 3:  return draw_with_ropes(object, 8, at);
    case 4:  draw_composed(object); return DRAWN;
    case 5:  draw_row_of_things(); return DRAWN;
    case 6:  draw_column(object); return DRAWN;
    case 7:  return draw_two_parts(object, ATTR_PRIORITY, at);
    case 8:  draw_ring(object); *at = OamPos; return DRAWN_WITH_TILES;       /* the picture has no tiles to send, else `at` would be wrong */
    case 9:  draw_circle(object); *at = OamPos; return DRAWN_WITH_TILES;
    case 10: return draw_with_ropes(object, 16, at);
    }
    ASSUME(!"OBJ_VISIBLE & 15 is 0 to 10: the table ends there");
    return DRAWN;
}

/* $B78857: all objects of ORDER_LIST. It ends early when the table is full, or has no room for the next picture. */
void draw_all_objects(void)
{
    HighBitsAt = 0x0400 + (OamPos >> 4 & 0x1F);
    cpu.db = 0x80;
    for (ListIndex = 0; ListIndex < ORDER_COUNT * 2; ListIndex += 2) {
        if (OamPos == OAM_END) return;
        u16 object = listed_object(ORDER_LIST + ListIndex);
        if (!OBJ_TYPE(object)) continue;
        u16 picture = choose_picture(object);
        if ((picture & 0x7FFF) == 0) continue;
        find_picture(picture);
        u16 at;
        Result result;
        if (!(OBJ_VISIBLE(object) & 0x8000)) result = place_object(object) ? draw_plain(object, picture, &at) : DRAWN;
        else if (OBJ_VISIBLE(object) & 0x4000) { OBJ_FRAME_SENT(object) = OBJ_FRAME_SHOWN(object); continue; }
        else result = draw_special(object, picture, &at);
        if (result == NO_ROOM) return;
        if (result == DRAWN_WITH_TILES && OBJ_FRAME_SENT(object) != OBJ_FRAME_SHOWN(object)) {
            OBJ_FRAME_SHOWN(object) = OBJ_FRAME_SENT(object);
            queue_tiles(at);
            close_queue_if_full(UploadQueueUsed);
            W16(0x84) = W8(SECOND_TILES) & 15 ? W8(SECOND_AT) * 16 : W8(TILES) * 32;     /* scratch */
        }
    }
}
NATIVE(0xB78857, draw_all_objects, RTL, 0) { draw_all_objects(); }

/* $B79BCC: once forwards and once backwards through the list, neighbours in the wrong order change places. Not a full sort: a change of OBJ_ORDER
 * takes some frames to be seen everywhere. After an exchange the original goes on with the wrong one of the two orders. */
void sort_objects(void)
{
    enum { LAST = ORDER_LIST + 2 * (ORDER_COUNT - 1) };
    u16 last = OBJ_ORDER(listed_object(ORDER_LIST));
    for (u16 p = ORDER_LIST + 2; p <= LAST; p += 2) {
        u16 object = listed_object(p), order = OBJ_ORDER(object);
        if (order > last) { W16(p) = W16(p - 2); W16(p - 2) = object; }
        last = order;
    }
    for (u16 p = LAST - 2; p >= ORDER_LIST; p -= 2) {
        u16 object = listed_object(p), order = OBJ_ORDER(object);
        if (order < last) { W16(p) = W16(p + 2); W16(p + 2) = object; }
        last = order;
    }
    W16(0x84) = last;
}
NATIVE(0xB79BCC, sort_objects, RTL, 0) { sort_objects(); }

/* ---- the frame ------------------------------------------------------------------------------------ */

/* $B78626: one list of words, and behind it, for some screens, a panel of 6 rows of 7 sprites */
static void draw_word_list(u16 list)
{
    enum { WORDS = 0xB78697, PANEL_ATTR = 0x0FE8 };
    for (u32 p = WORDS + list; rom16(p) != 0xFFFF; p += 4) add_large_sprite(rom16(p), rom16(p + 2));
    u16 screen = W16(0x05E3);
    if (screen != 0x24 && screen != 0x28 && (screen < 0x18 || screen >= 0x1E)) return;
    W16(0x1A) = 0x3848;
    for (W16(0x1E) = 6; W16(0x1E) != 0; W16(0x1E)--) {
        for (W16(0x1C) = 7; W16(0x1C) != 0; W16(0x1C)--, W16(0x1A) += 0x10) add_large_sprite(W16(0x1A), PANEL_ATTR);
        W16(0x1A) = (W16(0x1A) & 0xFF00) + 0x1048;
    }
}

/* $B785FC: the words on the screen that stands still (GameFlags2 & 2000), from a table of sprites.
 * Oddity of the original: level $0F has two lists, and the first one is a call of the whole rest, so with one of the panel's screens the panel would be drawn twice
 * (not seen in play; found with an invented screen number in the replay end_cast). */
static void draw_words(void)
{
    enum { WORDS_2 = 0xDE, WORDS_3 = 0x6A, WORDS_4 = 0xA4 };
    if (!(GameFlags2 & 0x2000)) return;
    cpu.db = 0xB7;
    if (LevelNumber == 0x0F) { draw_word_list(WORDS_3); draw_word_list(WORDS_4); }
    else draw_word_list(LevelNumber == 0x11 ? WORDS_2 : 0);
}

/* $B6804B ($B6F108), area enemies: sprites that come before all others (probably) */
static void draw_front_sprites(void) { original(0xB6804B, RTL); }

/* $B7880F: a new picture: the list is sorted, the table of sprites is empty */
void begin_sprites(void)
{
    sort_objects();
    OamPos = OAM_BUFFER;
    for (u16 i = OAM_END; i < OAM_END + 0x20; i += 2) W16(i) = 0;
    cpu.db = 0xB7;
}
NATIVE(0xB7880F, begin_sprites, RTL, 0) { begin_sprites(); }

/* $B785BA: all sprites of a level's frame */
void draw_level_sprites(void)
{
    begin_sprites();
    draw_front_sprites();
    draw_status(1);
    draw_all_objects();
    draw_words();
    update_bananas();
}
NATIVE(0xB785BA, draw_level_sprites, RTL, 0) { draw_level_sprites(); }

/* $B78845: the same after begin_sprites, without bananas and the words behind the counters */
void draw_screen_sprites(void)
{
    cpu.db = 0xB7;
    draw_front_sprites();
    draw_words();
    draw_status(1);
    draw_all_objects();
}
NATIVE(0xB78845, draw_screen_sprites, RTL, 0) { draw_screen_sprites(); }
NATIVE(0xB7883E, draw_objects_only, RTL, 0) { draw_all_objects(); }

/* $B7A8E9, $B7A8F0: two questions about the level for other banks */
NATIVE(0xB7A8E9, is_bonus_level, RTL, A | X | Y | Z | N) { set_nz(cpu.a = LevelKind); cpu.z = !(cpu.a & 2); }
NATIVE(0xB7A8F0, has_level_flag_1000, RTL, A | X | Y | Z | N) { set_nz(cpu.a = LevelFlags2); cpu.z = !(cpu.a & 0x1000); }

/* ---- two that nothing calls ($B78030 and $B78024 jump to them) ---- */
/* $B7A88F: one small sprite, tile in +5C, 128 pixels above the object at $1C87 */
static void draw_sign_above(void)
{
    u16 o = W16(0x1C87), at = OamPos;
    /* nothing calls it, so nobody knows what $1C87 would hold: an object probably. What the C needs is less: a place in low memory, which every data bank
     * shows (the original reads it through the caller's), above the scratch that is written here */
    ASSUME(o >= 0x0100 && o < 0x1F00 && at >= OAM_BUFFER && at < OAM_END);
    W16(at + 2) = OBJ_5C(o);
    u16 y = Tmp1A = OBJ_Y(o) - 0x80 - CameraY;
    bool below = (u16)(OBJ_Y(o) - 0x80) >= CameraY;             /* the original forgets a clc */
    if ((u16)(y + 0x90 + below) >= 0x0130 || (u16)(y + 0x8F) >= 0x00F0) return;
    Tmp1A = y + 0x7F;
    u16 x = W16(0x1D) = OBJ_X(o) - CameraX;
    if ((u16)(x + 0x30) >= 0x0160) return;
    W8(0x1B) = x - 4;
    W16(at) = Tmp1A << 8 | Tmp1A >> 8;
    OamPos = at + 4;
}
NATIVE(0xB7A88F, draw_sign_above, RTL, 0) { draw_sign_above(); }
/* $B787DF: the same as mark_left_of_screen() or mark_large(), with the table at $B787FF */
static void mark_sprite(u16 y) { ASSUME(cpu.db == 0xB7);      /* the table is read in the bank at hand */
    W16(0x0400 + (y >> 4 & 0x1F)) |= rom16(0xB787FF + (y & 0x0C)); }
NATIVE(0xB787DF, mark_sprite, RTL, X | Y) { mark_sprite(cpu.y); }
