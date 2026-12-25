/* Types 104 and 350: a line of text as one object: letters of 8 x 16 pixels, two in a sprite, with a movement and an effect on its colours ($B6EE51-$B6F185). docs/enemies.md
 * +4C the bank of the text, +5C the next tile while it is written, then the number of letters, +5E the text, +60 the effect. */
#include "enemies.h"

#define TextList      W16(0x0541)        /* end of the list of texts to draw: addresses of objects from TEXTS on */
enum { TEXTS = 0x1D93, TEXT_ADDRESSES = 0xA7BA, TEXTS_HERE = 0xA9DE, TEXT_LETTERS = 0xF42C, LETTER_SPACE = 0x06A0 };
enum { TEXT_WRITES = 1, TEXT_SHOWS = 2, TEXT_ENDS_EVEN = 3 };
#define OBJ_TEXT_BANK(o)  W8((o) + 0x4C)

/* tiles from bank $FC -> the sprites' tile `tile`, two in a row; false: no time left in this frame */
static bool queue_tiles(u16 tile) { cpu.a = tile; original(0xB78009, RTL); return !cpu.c; }
/* $B6F0F6: the next two tiles of a row; a row of tiles holds 8 letters, below it is their lower half */
static void next_letter(u16 o)
{
    OBJ_5C(o)++;
    if ((OBJ_5C(o) & 0x0F) == 0) OBJ_5C(o) += 0x10;
}
NATIVE(0xB6F0F6, next_letter, RTS, X) { next_letter(known_object(cpu.x)); }

static void letters_from_bank_fc(void) { W16(0x1C) = 0x0100; W16(0x1B) = 0xFC00; }       /* $1C the bank, $1D how many tiles */
static u16 letter_tile(u16 o) { return W16(0x3E) = (OBJ_5C(o) + OBJ_ATTR(o)) & 0x1FF; }
/* both halves; false: no time, the letter comes in the next frame */
static bool queue_space(u16 o)
{
    Tmp1A = LETTER_SPACE;
    return queue_tiles(letter_tile(o)) && queue_tiles(W16(0x3E) + 0x10);
}
static bool queue_letter(u16 o, u16 letter)
{
    Tmp1A = b6b(TEXT_LETTERS + letter) << 6;
    if (!queue_tiles(letter_tile(o))) return false;
    Tmp1A += 0x20;
    return queue_tiles(W16(0x3E) + 0x10);
}

/* ---- the effects ---- */
static void text_priority(u16 o, u16 priority) { OBJ_ATTR(o) = (OBJ_ATTR(o) & ~0x3000) | priority; }

/* a palette's number in a list of this bank: `lda $0000,y`. Where nothing answers (an invented place), the operand's upper byte is read, 0 */
static u16 palette_at(u16 at) { return word_after(0x00, 0xB60000 | at); }

/* $B6EF90: goes through the palettes of the list at +62 (-1 ends it), each for +66 frames */
static void text_cycles(u16 o)
{
    if (--OBJ_68(o) != 0) return;
    OBJ_68(o) = OBJ_66(o);
    u16 at = OBJ_64(o);
    if (minus(palette_at(at))) { at = OBJ_62(o); ASSUME(!minus(palette_at(at))); }
    OBJ_64(o) = at + 2;
    set_palette_of(o, palette_at(at));
}
/* $B6EFCB: +64 = brightness; from 256 on the palette as it is, and the effect is over. That one does not count PaletteAdded up: the next one takes its place in the queue */
static void text_brightness(u16 o, u16 brightness)
{
    OBJ_64(o) = brightness;
    reg8(0x4202, brightness);
    ASSUME(PaletteAdded < 16);
    if (brightness < 0x100) { queue_scaled_palette(o); return; }
    u16 at = 0x06FC + (u16)(PaletteAdded * 4);
    W16(at) = OBJ_66(o);
    W16(at + 2) = OBJ_68(o) | 0x00FD;
    text_priority(o, 0x3000);
    OBJ_60(o) = 0;
}
static void text_darker(u16 o)   { if (minus(OBJ_64(o) - OBJ_62(o))) remove_object(); else text_brightness(o, OBJ_64(o) - OBJ_62(o)); }      /* $B6EFC3 */
static void text_brighter(u16 o) { text_brightness(o, OBJ_64(o) + OBJ_62(o)); }                                                               /* $B6F071 */
static void text_fades(u16 o, u16 from) { palette_begins(o); OBJ_60(o)++; text_priority(o, 0x1000); OBJ_64(o) = from; }

/* the low byte of Y alone */
static void text_effect(u16 o)
{
    u8 y = OBJ_Y(o);
    switch (OBJ_60(o)) {
    case 0: return;
    case 1: text_cycles(o); return;
    case 2: text_fades(o, 0xFF);                            /* $B6EFAD */
        /* fall through */
    case 3: text_darker(o); return;
    case 4: text_fades(o, 0);                               /* $B6F05E */
        /* fall through */
    case 5: text_brighter(o); return;
    case 6: OBJ_60(o) = 0; set_palette_of(o, palette_at(OBJ_62(o))); return;                       /* $B6F07A */
    case 7: if (OBJ_6C(o) != 0 && OBJ_6C(o) < 8 && minus(OBJ_Y(o) - 0xF0)) OBJ_Y(o) += 4; return;      /* $B6F087: down and out at the end of its time */
    case 8: if ((u8)(y - 8) & 0x80) W8(o + 0x16) = y + 2; return;                                        /* $B6F09F: in from above */
    case 9: if ((u8)(y - 0xF0) & 0x80) remove_object(); else W8(o + 0x16) = y - 2; return;              /* $B6F0AF: up and out */
    default: ASSUME(!"an effect that the table does not have");
    }
}

/* $B6EF56 */
static void text_shows(u16 o)
{
    if (OBJ_6C(o) != 0 && --OBJ_6C(o) == 0) { remove_object(); return; }        /* its time */
    ASSUME(TextList >= TEXTS && TextList < TEXTS + 0x20);
    W16(TextList) = o;
    TextList += 2;
    text_effect(o);
    run_movement();
}
/* $B6EF41: all letters are there: +5C becomes their number (right up to 31 of them) */
static void text_is_written(u16 o)
{
    if (OBJ_5C(o) & 0xFFF0) OBJ_5C(o) -= 0x10;
    OBJ_STATE(o) = TEXT_SHOWS;
    text_shows(o);
}
/* $B6EE5C: an even number of letters */
static void text_ends_even(u16 o)
{
    letters_from_bank_fc();
    if (!queue_space(o)) return;
    next_letter(o);
    text_is_written(o);
}
static void text_writes(u16 o)                              /* $B6EEB4 */
{
    letters_from_bank_fc();
    for (;;) {
        u8 letter = mem8((u32)OBJ_TEXT_BANK(o) << 16 | OBJ_5E(o));
        if (letter == 0) break;
        if (!(letter < 0x21 ? queue_space(o) : queue_letter(o, letter - 0x21))) return;
        next_letter(o);
        OBJ_5E(o)++;
    }
    if (OBJ_5C(o) & 1) { OBJ_STATE(o) = TEXT_ENDS_EVEN; text_ends_even(o); } else text_is_written(o);
}
static void text(u16 o, u16 state)
{
    switch (state) {
    case 0:                                                 /* +5E: number of the text in the level's language; negative: what lies at $7EFFE0 */
        W16(o + 0x4C) = 0xB67E;
        OBJ_5C(o) = 0;
        OBJ_5E(o) = minus(OBJ_5E(o)) ? 0xFFE0 : W16(TEXT_ADDRESSES + OBJ_5E(o) * 2) + TEXTS_HERE;
        OBJ_STATE(o)++;
        /* fall through */
    case TEXT_WRITES:    text_writes(o); return;
    case TEXT_SHOWS:     text_shows(o); return;
    case TEXT_ENDS_EVEN: text_ends_even(o); return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6EE51, text, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    if (state == TEXT_WRITES) ASSUME(W16(o + 0x4C) == 0xB67E);      /* state 0 writes it, nobody else. The original pulls both bytes into the bank register, so the high one is the bank it goes on with */
    text(o, state);
}

/* $B6F108: draws the texts of the list, in the middle around their X, the last one first */
static void draw_texts(void)
{
    ASSUME(TextList >= TEXTS && TextList <= TEXTS + 0x20 && !((TextList - TEXTS) & 1));
    for (u16 entry = TextList - 2; entry >= TEXTS; entry -= 2) {
        u16 o = known_object(W16(entry)), tile = OBJ_ATTR(o), count = OBJ_5C(o) >> 1;
        ASSUME(count > 0 && count <= 64);
        W16(0x3E) = OBJ_5C(o) * 4;
        u16 place = swap_bytes((u16)(((OBJ_X(o) - W16(0x3E)) & 0xFF) << 8 | OBJ_Y(o)));       /* y and x as the sprite wants them */
        u16 at = OamPos;
        ASSUME(at >= 0x200 && at + count * 4 <= 0x400);
        for (; count != 0; count--, at += 4) {
            W16(at) = place;
            W16(at + 2) = tile;
            place += 0x10;
            tile += 2;
            if ((tile & 0x0F) == 0) tile += 0x10;
            W16(0x0400 + ((at & 0x1FF) >> 4)) |= b6w(0xF17E + ((at & 0x0F) >> 1));      /* large */
        }
        W16(0x3A) = 0;
        OamPos = at;
    }
    TextList = TEXTS;
}
NATIVE(0xB6F108, draw_texts, RTL, 0) { draw_texts(); }
