/* Text of the map's screens: letters are tiles in a map in memory ($7EF000), each line is centred by its own scroll value (HDMA), and all lines slide in from the side. docs/map.md */
#include "map.h"

/* TextAt is a 24-bit pointer; its bank is always $7E here */
static void put_tile(u16 at, u16 tile) { ASSUME(TextBank == 0x7E && at >= 0x2000 && at != 0xFFFF); W16(at) = tile; }

/* $80806F: takes the lines away. Leaves X */
void erase_text(void) { original(0x80806F, RTL); }

void start_text(void) { TextBank = 0x7E; TextAt = TEXT_MAP; }
NATIVE(0xB4A6C0, start_text, RTS, X) { start_text(); }

void clear_text_part(u16 tile, u16 words) { fill(TEXT_MAP, words, tile); }
NATIVE(0xB4A6CE, clear_text_part, RTS, 0) { ASSUME(cpu.y != 0 && cpu.y <= 0x0800); clear_text_part(cpu.x, cpu.y); }
void clear_text(u16 tile) { start_text(); clear_text_part(tile, 0x0800); }
NATIVE(0xB4A6B6, clear_text, RTS, 0) { clear_text(cpu.x); }

/* $B4A498: a rectangle of one tile */
void fill_box(u16 tile, u16 columns, u16 rows)
{
    do {
        for (u16 i = 0; i < columns; i++, TextAt += 2) put_tile(TextAt, tile);
        Tmp1A = columns;
        TextAt += (0x20 - columns) * 2;
    } while (--rows != 0);
}
NATIVE(0xB4A498, fill_box, RTS, 0) { ASSUME(cpu.x != 0 && cpu.x <= 0x20 && cpu.y != 0 && cpu.y <= 0x20); fill_box(cpu.a, cpu.x, cpu.y); }

/* $B4A3DB: the lines' place in the map is emptied, and all of it goes to VRAM */
void begin_text_box(u16 tile)
{
    TextAt = 0xF580;
    fill_box(tile, 0x20, 7);
    W16(0xA19C) = 0xF010;
    W16(0xA196) = W16(0xA199) = 0;
    reg16(VMADDL, 0x7400);
    copy_to_vram(TEXT_MAP, 0x7E, 0x0800);
}
NATIVE(0xB4A3DB, begin_text_box, RTS, 0) { begin_text_box(cpu.x); }

/* ---- the lines ---- */

/* $B4A65E: lines from $7E:text on, $1A of them, to TextAt. $1E = the longest one. Returns the last byte read. */
static u16 draw_lines(u16 text, u16 line)
{
    enum { LINE_SCROLL = 0xA17E, SCROLL_PLACES = 0xB4A6AE /* 4 words: from the lowest line up */ };
    do {
        for (u8 c; text++, (c = W8(text)) != 0; TextAt += 2, Tmp1C++) put_tile(TextAt, (u16)(c - ' ') | Tmp20);
        line += TEXT_LINE;
        TextAt = line;
        if (Tmp1C >= Tmp1E) Tmp1E = Tmp1C;
        W16(LINE_SCROLL + rom16(SCROLL_PLACES + (u16)((4 - Tmp1A) * 2))) = -((0x20 - Tmp1C) * 4);        /* half of what is free: it stands in the middle */
        Tmp1C = 0;
    } while (--Tmp1A != 0);
    return text;
}
#define LINES_ARE_SANE() ASSUME(Tmp1A != 0 && Tmp1A <= 4)       /* a box has four lines */
NATIVE(0xB4A65E, draw_lines, RTS, 0) { LINES_ARE_SANE(); draw_lines(cpu.x, cpu.y); }
NATIVE(0xB4A656, draw_lines_far, RTL, 0) { LINES_ARE_SANE(); draw_lines(cpu.x, cpu.y); }

/* $B4A629: left and right side of the dark box behind them */
static void fit_box(void)
{
    u16 margin = 0x1D - Tmp1E;
    if ((s16)(margin - 3) < 0) margin = 2;
    u8 left = (margin + (margin & 1)) * 4 - 4;
    W8(0xA19C) = left;
    W8(0xA19D) = 0xFD - left;
}
NATIVE(0xB4A629, fit_box, RTS, 0) { fit_box(); }

/* $B4A5F6: a text: the number of its lines, then the lines, each ends with 0. Fewer than five lines stand in the middle */
static void draw_text(u16 text)
{
    Tmp1C = Tmp1E = 0;
    u16 lines = W8(text);
    W16(0x1D3F) = lines;
    Tmp1A = lines;
    W8(0xA163) = (lines + 1) * 8 - 2;                   /* the box's height */
    TextAt += (u8)(5 - lines) * TEXT_LINE + ((lines + 1) * 8 >> 10);
    draw_lines(text, TextAt);
    fit_box();
}
NATIVE(0xB4A5F6, draw_text, RTS, 0) { ASSUME(W8(cpu.x) != 0 && W8(cpu.x) <= 4); draw_text(cpu.x); }

/* $B4A0E7: XX becomes the name of the Kong that plays, or of both, NN the number of the choice. Quirk: what was put in counts as an end of a line, so that a text of n lines
 * is searched only until the n-th line or name. */
static void fill_in_names(u16 text)
{
    enum { NAMES = 0xB4A14A /* 3 of 5 letters: the one in front 0, 1, both */ };
    Tmp1A = W8(text);
    do {
        u16 pair;
        do pair = W16(++text); while ((pair & 0xFF) != 0 && pair != 0x4E4E && pair != 0x5858);
        if (pair == 0x4E4E) W16(text) = (Choice + 0x31) | 0x2E00;
        else if (pair == 0x5858) {
            u16 name = GameFlags & 0x4000 ? 10 : PlayerKind != 0 ? 0 : 5;
            for (int i = 0; i < 5; i++) W8(text + i) = rom8(NAMES + name + i);
        }
    } while (--Tmp1A != 0);
}
NATIVE(0xB4A0E7, fill_in_names, RTS, X) { ASSUME(W8(cpu.x) != 0 && W8(cpu.x) <= 8 && cpu.x >= 0x2000 && cpu.x < 0xF000); fill_in_names(cpu.x); }
NATIVE(0xB4A0DF, fill_in_names_far, RTL, X) { ASSUME(W8(cpu.x) != 0 && W8(cpu.x) <= 8 && cpu.x >= 0x2000 && cpu.x < 0xF000); fill_in_names(cpu.x); }

/* $B4A063: text: offset into the list of texts, animation: of the one who says it, 0 = nobody moves */
#define TalkAnimation W16(0x1C6B)
static void set_animation(u16 object, u16 animation)
{
    ASSUME(animation < 877);            /* ANIMATION_COUNT of c/engine_anim.c: behind the table at $F90100 the scripts begin, and a number from there runs one as a table's
                                           entry (seen: a forced call with $1412 in Y, "brk executed at $80FFB6"). the callers give animations of the one who speaks */
    CurObject = object; cpu.a = animation; original(0xB9A000, RTL);
}
void show_text(u16 text, u16 attributes, u16 animation)
{
    TalkAnimation = animation;
    Tmp20 = attributes;
    start_text();
    if (!(ScreenFlags & SCREEN_CHOICE)) darken_text();
    u16 at = W16(TEXT_LISTS + text) + TEXTS;
    TextAt += 0x0580;
    fill_in_names(at);
    draw_text(at);
    ScreenFlags |= SCREEN_NEW_TEXT;
    if (TalkAnimation != 0 && !(ScreenProgress & 0x1000)) set_animation(Speaker, TalkAnimation);
}
#define TEXT_IS_SANE(text) ASSUME((text) < 0x0224 && W8(W16(TEXT_LISTS + (text)) + TEXTS) != 0 && W8(W16(TEXT_LISTS + (text)) + TEXTS) <= 4 && W16(TEXT_LISTS + (text)) < 0x4000)     /* the lists end where the texts begin */
NATIVE(0xB4A063, show_text, RTS, 0) { TEXT_IS_SANE(cpu.x); show_text(cpu.x, cpu.a, cpu.y); }

/* $B4A7F8: a number up to mask that was not the last one. (mask 0 would never end) */
static u16 choose_text(u16 mask)
{
    W16(0x3E) = mask & 0xFF;
    u16 n;
    do n = next_random() & W16(0x3E); while (n == W16(0x0521));
    W16(0x0521) = n;
    return n;
}
NATIVE(0xB4A7F8, choose_text, RTS, A | X) { ASSUME(((cpu.a + 1) & cpu.a & 0xFF) == 0 && (cpu.a & 0xFF) != 0); cpu.a = choose_text(cpu.a); }

/* the lists: three screens have their own, the bears theirs at +0 of their record */
static bool texts_are_sane(void)
{
    if (ScreenTexts == 0xF979 || ScreenTexts == 0xF961 || ScreenTexts == 0xF946) return true;
    for (u16 bear = 0; bear < 13; bear++) if (ScreenTexts == rom16(0xB4F6AA + bear * 16)) return true;
    return false;
}
#define TEXTS_ARE_SANE(list) ASSUME(texts_are_sane() && (list) % 3 == 0 && (list) < 0x1B && rom16(B4(ScreenTexts + (list) + 1)) < 0x0224)

/* Entries of a screen's list: a byte, and the first text of a group (word). $B4A51D: one of them, by chance (the byte is a mask) */
void say_one_of(u16 list, u16 animation)
{
    TEXTS_ARE_SANE(list);
    TalkAnimation = animation;
    W16(0x1C69) = list;
    erase_text();
    /* The original reads the list through the data bank, which is this bank's. Not so behind a palette that was tinted (LevelFlags2, $0775, bits 3 and 14): $BB8E46 and $BB8E61
     * push $8E7E, pull $7E for their work and at the end pull the $8E: the bank stays $8E, the mask and the text then come from there (seen invented in make_cave: mask $7F
     * for $07). On the map $0775 was 0 where it was looked at ($0100 in level 37 and 0 on the map behind it: scenario sc_leave37), and in every real call of the tours the
     * bank here is $B4 (docs/map.md, Checked by). PALETTES_ARE_PLAIN() in map.h says it where the palettes are loaded. */
    ASSUME(cpu.db == 0xB4);
    u32 entry = B4(ScreenTexts + list);
    show_text(choose_text(rom8(entry)) * 2 + rom16(entry + 1), 0x2000, TalkAnimation);
}
NATIVE(0xB4A51D, say_one_of, RTS, 0) { say_one_of(cpu.a, cpu.y); }

/* $B4A545: one after the other (the byte is their number) */
bool say_next(u16 list, u16 animation)
{
    TEXTS_ARE_SANE(list);
    TalkAnimation = animation;
    /* The original reads the list through the data bank, which is this bank's. Not so behind a palette that was tinted (LevelFlags2, $0775, bits 3 and 14): $BB8E46 and $BB8E61
     * push $8E7E, pull $7E for their work and at the end pull the $8E: the bank stays $8E, the mask and the text then come from there (seen invented in make_cave: mask $7F
     * for $07). On the map $0775 was 0 where it was looked at ($0100 in level 37 and 0 on the map behind it: scenario sc_leave37), and in every real call of the tours the
     * bank here is $B4 (docs/map.md, Checked by). PALETTES_ARE_PLAIN() in map.h says it where the palettes are loaded. */
    ASSUME(cpu.db == 0xB4);
    u32 entry = B4(ScreenTexts + list);
    u16 text = rom16(entry + 1) + TalkCount * 2;
    if ((u8)TalkCount == rom8(entry)) {
        ScreenProgress |= 0x8000;
        TalkCount = 0;
        return true;
    }
    TalkCount++;
    erase_text();
    show_text(text, 0x2000, TalkAnimation);
    return false;
}
NATIVE(0xB4A545, say_next, RTS, A | C) { ASSUME(TalkCount < 0x20); cpu.c = say_next(cpu.a, cpu.y); cpu.a = cpu.c ? ScreenProgress : TalkCount; }

/* $B4A0AC, $B4A0C4: a number into a text, where it has "00" or "0" */
void set_digits(u16 text, u16 digits)
{
    Tmp1A = digits;
    u16 at = W16(TEXT_LISTS + text);
    do at++; while (W16(TEXTS + at) != 0x3030);
    W16(TEXTS + at) = digits;
}
NATIVE(0xB4A0AC, set_digits, RTS, 0) { ASSUME(cpu.x < 0x0224); set_digits(cpu.x, cpu.a); }
void set_digit(u16 text, u8 digit)
{
    u16 at = W16(TEXT_LISTS + text);
    do at++; while (W8(TEXTS + at) != 0x30);
    W8(TEXTS + at) = digit;
}
NATIVE(0xB4A0C4, set_digit, RTS, 0) { ASSUME(cpu.x < 0x0224); Tmp1A = cpu.a; set_digit(cpu.x, cpu.a); }

/* ---- a question: the lines are the answers ---- */
/* $B490F8: the screen's choices: +0 text, +2 last one, +3 texts with each one marked, +5 steps */
u16 choice_record(void)
{
    ASSUME(ScreenRecord >= 0xF6AA && ScreenRecord < 0xF77A && (ScreenRecord - 0xF6AA) % 16 == 0 && rom16(B4(ScreenRecord + 9)) != 0 && !(ChoiceTexts & 1) && ChoiceTexts <= 8);
    u16 record = rom16(B4(rom16(B4(ScreenRecord + 9)) + ChoiceTexts));
    ASSUME(record >= 0xFA25 && record < 0xFAC8);        /* a bear with one record has no second one */
    return record;
}
NATIVE(0xB490F8, choice_record, RTS, A | Y) { cpu.x = ScreenRecord; cpu.y = choice_record(); cpu.a = cpu.y; }

static void show_text_in_place(u16 text)        /* $B4A583: the lines that stand there keep their places */
{
    u16 line = W16(0xA17E), next = W16(0xA181);
    show_text(text, 0x3000, 0);
    W16(0xA181) = next;
    W16(0xA17E) = line;
}
NATIVE(0xB4A583, show_text_in_place, RTS, 0) { TEXT_IS_SANE(cpu.x); show_text_in_place(cpu.x); }

void highlight_choice(u16 choice)
{
    ASSUME(ScreenRecord == 0xF6AA + BearNumber * 16);
    if (BearNumber == 0 && ChoiceTexts == 0) {          /* the first bear's wares: another text when one has been bought (probably) */
        if (!(W16(0x0615) & 4) && choice == 0) choice = 3;
        if (!(W16(0x0615) & 8) && choice == 1) choice = 4;
    }
    Tmp1A = choice;
    u16 record = choice_record();
    LastChoice = rom8(B4(record + 2));
    u16 texts = rom16(B4(record + 3));
    Tmp1A <<= 1;
    show_text_in_place(texts + Tmp1A);
    DmaAndHdma = 0x3E03;
    ScreenFlags &= ~SCREEN_NEW_TEXT;
    W16(0xA160) = 0x1337;
}
NATIVE(0xB4A5A1, highlight_choice, RTS, 0) { highlight_choice(cpu.x); }

/* ---- sliding, light, uploads ---- */
void darken_text(void) { reg8(COLDATA, 0xE0); W16(0xA160) = (W16(0xA160) & 0xFF00) | 0x63; }
NATIVE(0xB4A812, darken_text, RTS, X) { darken_text(); }
void stop_text(void) { ScreenFlags |= SCREEN_TEXT_STAYS | SCREEN_NEW_TEXT; darken_text(); }
NATIVE(0xB4A80C, stop_text, RTS, 0) { stop_text(); }

/* $B4B00B: two points nearer in a frame; the box opens with it */
void slide_text(void)
{
    if (ScreenFlags & SCREEN_TEXT_STAYS) return;
    u16 slide = TextSlide + 2;
    if (!(slide & 0x8000)) return;
    TextSlide = slide;
    W16(0xA174) = -slide;
    Tmp1A = -slide + 0x35;
    W8(0xA160) = (0x26 - W8(0xA163) + Tmp1A) & 0x7F;
}
NATIVE(0xB4B00B, slide_text, RTS, Y) { slide_text(); }                      /* Y stays: cave_talk() */

/* $B4A82A: the lines go to VRAM only if DmaAndHdma has bit 1 */
void send_text(u16 vram)
{
    reg16(VMADDL, vram);
    reg16(DMA_SOURCE(0), 0xF5C0); reg16(HDMA_NOW(0), 0xF5C0);
    reg16(DMA_SIZE(0), 0x0100);
    reg16(DMA_MODE(0), 0x1801);
    reg8(DMA_BANK(0), 0x7E);
    reg8(MDMAEN, (DmaAndHdma & 2) >> 1);
}
NATIVE(0xB4A82A, send_text, RTS, 0) { send_text(cpu.x); }
NATIVE(0xB4A859, send_first_lines, RTS, 0) { dma_to_vram(0x7F20, TEXT_MAP, 0x7E, 0x80); }

/* $B4A8C6: prepares a DMA of the whole map and leaves the start to the next frame */
void start_text_upload(void)
{
    clear_text(0x2000);
    reg16(DMA_SOURCE(0), TEXT_MAP); reg16(HDMA_NOW(0), TEXT_MAP);
    reg16(DMA_SIZE(0), 0x0800);
    reg16(DMA_MODE(0), 0x1801);
    reg8(DMA_BANK(0), 0x7E);
    DmaAndHdma = 3;
}
NATIVE(0xB4A8C6, start_text_upload, RTS, 0) { start_text_upload(); }

/* $B4A7C9: channels from 1 on: list of mode and register, table, its bank, bank of the values; mode 0 ends it (so no channel can write to $2100 in mode 0 only) */
void set_channels(u16 list)
{
    for (int ch = 1; rom16(B4(list)) != 0; ch++, list += 6) {
        reg16(DMA_MODE(ch), rom16(B4(list)));
        reg16(DMA_SOURCE(ch), rom16(B4(list + 2)));
        reg8(DMA_BANK(ch), rom8(B4(list + 4)));
        reg8(HDMA_BANK(ch), rom8(B4(list + 5)));
    }
}
static bool channels_are_sane(u16 list)
{
    static const u16 known[] = { 0xDF48, 0xDF5C, 0xDF64, 0xDF78, 0xDF92, 0xDFA0, 0xDFCC, 0xDFE6, 0xF301, 0xF2CA, 0xF299, 0xF32D, 0xF358 };
    for (unsigned i = 0; i < sizeof known / sizeof *known; i++) if (list == known[i]) return true;
    return false;
}
NATIVE(0xB4A7C9, set_channels, RTS, 0) { ASSUME(channels_are_sane(cpu.x)); set_channels(cpu.x); }

/* $B4A89E: pieces from ROM one after the other to $7EA15A + at: list of address and number of bytes */
void lay_out(u16 lists, u16 at)
{
    Tmp1A = at;
    u16 from = rom16(B4(lists));        /* the first one is not tested: an empty list would copy from $0000 (none of the three is empty) */
    do {
        u8 n = rom8(B4(lists + 2));
        ASSUME(from >= 0x8000);         /* the lists only name ROM; an invented address inside of one reads it askew */
        do W8(0xA15A + at++) = rom8(B4(from++)); while (--n != 0);
        W8(0x1C) = 0;
        Tmp1A = at;
        lists += 3;
    } while ((from = rom16(B4(lists))) != 0);
}
NATIVE(0xB4A89E, lay_out, RTS, 0) { ASSUME(cpu.x >= 0xF200 && cpu.x < 0xF400); lay_out(cpu.x, Tmp1A); }
NATIVE(0xB4A883, lay_out_a, RTS, 0) { lay_out(0xF2BF, 0); }
NATIVE(0xB4A88C, lay_out_b, RTS, 0) { lay_out(0xF2F6, 0); }
NATIVE(0xB4A895, lay_out_c, RTS, 0) { lay_out(0xF34D, 0); }

/* ---- buttons ---- */
/* $B4B043: B while the text has come to rest and is not the first one: on with it */
bool skips_text(void)
{
    if (ScreenProgress & 0x8000 || !(PadNew & PAD_B) || (u16)(TextSlide + 2) & 0x8000) return false;
    ScreenWait = 1;
    return true;
}
NATIVE(0xB4B043, skips_text, RTS, C) { cpu.c = skips_text(); }

/* $B4B063: B or Start was down in the last 16 frames, and is not now */
#define ButtonTime W16(0x1C47)
bool button_let_go(u16 pads)
{
    if (pads & (PAD_B | PAD_START)) ButtonTime = FrameCount;
    else if ((u16)(FrameCount - ButtonTime) < 0x10) return true;
    else ButtonTime = FrameCount - 0x10;
    return false;
}
NATIVE(0xB4B063, button_let_go, RTS, C) { cpu.c = button_let_go(cpu.a); }

/* ---- the big letters of the shop's list ---- */
enum { BIG_LETTERS = 0xB6F42C /* tile of each letter from ! on */ };
static void put_big(u16 half) { u16 tile = half << 1 | BigLetterTiles; put_tile(TextAt, tile); put_tile(TextAt + TEXT_LINE, tile + 1); }
static void put_letter(u8 c) { if (c >= 0x21) put_big(rom8(BIG_LETTERS + c - 0x21)); TextAt += 2; }

/* $B4A6DC: strings with their places: column, row, letters; 1 = the next place, 0 = the end. ^x: tiles instead of letters; ^ and an address: a word from elsewhere, whose last
 * letter has bit 7, and that is the end */
static u8 big_text8(u16 at) { return at < 0x2000 ? W8(at) : rom8(B4(at)); }     /* some are put together in $1A.. */
void draw_big_text(u16 text)
{
    W16(0x46) = (u16)BIG_LETTERS;
    W16(0x48) = BIG_LETTERS >> 16;
    u16 origin = W16(0x1C67) = TextAt;
    for (;;) {
        W16(0x1C69) = big_text8(text) * 2;
        TextAt = big_text8(text + 1) * TEXT_LINE + W16(0x1C69) + origin;
        text += 2;
        u8 c;
        while ((c = big_text8(text++)) > 1 && c != '^') put_letter(c);
        if (c == '^') {
            W16(0x1C6B) = big_text8(text + 1) - '0';
            if (big_text8(text) != 'x') {
                W16(0x1C69) = 0;
                text = big_text8(text + 1) | big_text8(text + 2) << 8;
                do { c = big_text8(text++); if (c & 0x80) W16(0x1C69)++; put_letter(c & 0x7F); } while (W16(0x1C69) == 0);
                break;
            }
            text++;
            while ((c = big_text8(text++)) > 1) { put_big(c); TextAt += 2; }
        }
        if (c == 0) break;
    }
    TextAt = origin;
}
/* what is put together in $1A: a place in the box, ^ and the address of a boat's name */
static bool name_is_sane(void) { return W8(0x1A) < 0x20 && W8(0x1B) < 0x20 && W16(0x1C) == 0x635E && W16(0x1E) >= 0xF400; }
NATIVE(0xB4A6DC, draw_big_text, RTS, 0) { ASSUME(cpu.x >= 0xF400 || (cpu.x == 0x1A && name_is_sane())); draw_big_text(cpu.x); }

/* $B4A4B7: three pictures, one below the other, of 6 * 8 tiles each */
static void draw_strip(u16 tile)        /* $B4A501: four pieces of two tiles */
{
    Tmp1A = tile;
    for (int i = 0; i < 4; i++) {
        put_tile(TextAt, Tmp1A);
        put_tile(TextAt + TEXT_LINE, Tmp1A + 1);
        Tmp1A += 2;
        TextAt += 2 * TEXT_LINE;
    }
}
NATIVE(0xB4A501, draw_strip, RTS, 0) { draw_strip(Tmp1A); }
static void draw_frame(u16 at)          /* $B4A4D0 */
{
    Tmp1C = at;
    TextAt = at + 0x08; draw_strip(0x1DE8);
    TextAt = at + 0x0A; draw_strip(0x1DF0);
    TextAt = at + 0x22; draw_strip(0x1DF8);
}
NATIVE(0xB4A4D0, draw_frame, RTS, 0) { draw_frame(Tmp1C); }
void draw_frames(void) { draw_frame(0xF000); draw_frame(0xF200); draw_frame(0xF400); }
NATIVE(0xB4A4B7, draw_frames, RTS, 0) { draw_frames(); }

/* ---- sprites ---- */
/* $B4B67A: a list of sprites at places of the map: x and y (bytes), tile and attributes; a word 0 ends it */
void draw_marker(u16 list, u16 attributes)
{
    Tmp1A = attributes;
    u16 at = OamPos;
    for (; rom16(B4(list)) != 0; list += 4, at += 4) {
        ASSUME(at < 0x0400);
        W8(at) = rom8(B4(list)) - CameraX;
        W8(at + 1) = rom8(B4(list + 1)) - CameraY;
        W16(at + 2) = rom16(B4(list + 2)) | attributes;
    }
    OamPos = at;
}
NATIVE(0xB4B67A, draw_marker, RTS, 0) { ASSUME((cpu.x == 0xFC2B || cpu.x == 0xFCB1 || cpu.x == 0xFCB7) && OamPos >= 0x0200 && OamPos < 0x0380); draw_marker(cpu.x, cpu.y); }

void send_four_palettes(void) { for (int i = 0; i < 4; i++) send_palette(); }
NATIVE(0xB4810B, send_four_palettes, RTS, 0) { send_four_palettes(); }
