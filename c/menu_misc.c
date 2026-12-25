/* Text that is written letter by letter into sprite tiles (types $1E4 and $110), and small things that other areas call. docs/menu.md */
#include "menu.h"
#include "menu_screen.h"
#include "world.h"
#include "engine.h"

#define MENU_OBJECT ASSUME(cpu.y == CurObject && is_object(CurObject))       /* the loop ($BBB8CE) enters a type's routine with the object in Y */
static u16 state_index(int count)
{
    ASSUME(!(cpu.x & 1) && cpu.x < 2 * count);          /* the loop gives X = state * 2 */
    return cpu.x >> 1;
}
static void set_animation_of(u16 object, u16 number) { cpu.x = object; cpu.a = number; original(0xBB85A0, RTL); }      /* not looked at: area engine */
static void move_by_program_far(void) { original(0xB9E000, RTL); }

/* ================= type $1E4: a page of text: it makes a line object (spawn $360) for each of its lines, one after the other ================= */

#define PageLine(o)     OBJ_GROUND_Y(o)     /* the line object that is being shown, 0 = none */
#define PageNumber(o)   OBJ_5C(o)           /* which page (table $80BE77); 5 cannot be skipped */
#define PageLeft(o)     OBJ_5E(o)           /* lines still to come */
#define PageText(o)     OBJ_60(o)           /* number of the next line's text */
#define PageWait(o)     OBJ_64(o)           /* frames until the next line */
#define PageTimes(o)    OBJ_66(o)           /* where in the page's record the next line's two bytes are: animation and time / 2 */

/* state 0, $80BD56: only a text in the present language (three at $80BEDB) is copied to $7EFFE0 for an object (spawn $35A), and this one goes */
static void page_makes_note(void)
{
    TextList = 0x1D93;
    u16 from = Language == 0 ? 0 : Language == 1 ? 0x0C : 0x1C, to = 0;
    u16 letter = mem16(0x80BEDB + from);
    do {
        W16(0xFFE0 + to++) = letter;
        letter = mem8(0x80BEDB + ++from);
    } while (letter != 0);
    W16(0xFFE0 + to) = 0;
    if (spawn(0x035A)) remove_object();
}

/* state 1, $80BD97: the page's record: number of lines, first text, then two bytes for each line. Unless told otherwise (OBJ_MESSAGE) the texts
 * of set 1 are unpacked and the font is put into the buffer that the lines take their tiles from. */
static void page_begins(u16 o)
{
    PageLine(o) = 0;
    OBJ_STATE(o)++;
    u16 record = mem16(0x80BE77 + (u16)(PageNumber(o) * 2));
    PageTimes(o) = record + 3;
    PageLeft(o) = mem8(0x800000 | record);
    PageText(o) = mem16(0x800000 | (u16)(record + 1));
    if (OBJ_MESSAGE(o) == 0) {
        Tmp1E = 0;
        Tmp20 = 0;
        unpack_texts(1);
        font_to_buffer();
    }
    TextList = 0x1D93;
}

static void page_drops_line(u16 o)
{
    u16 line = PageLine(o);
    if (line != 0) { PageLine(o) = 0; remove_other_object(line); }
    W16(0x1D93) = 0;
    TextList = 0x1D93;
}

/* state 2, $80BDD1: B, A or Start ends the line that is shown (not on page 5, and not in its first frames) */
static void page_runs(u16 o)
{
    if (PageNumber(o) != 5 && PageWait(o) >= 0x20 && (PadNew & (PAD_B | PAD_START | PAD_A))) {
        PageWait(o) = 0x20;
        page_drops_line(o);
    }
    if (--PageWait(o) != 0) return;
    if (PageLeft(o) != 0) {
        if (!spawn_two_slots(0x0360)) { PageWait(o)++; return; }       /* no room: again in the next frame */
        o = CurObject;
        u16 line = NewObject;
        OBJ_4C(line) = o;
        PageLine(o) = line;
        OBJ_2C(line) = PageNumber(o);
        OBJ_5E(line) = PageText(o);
        PageText(o) += 2;
        Tmp1A = PageTimes(o);
        PageTimes(o) += 2;
        u16 times = mem16(0x800000 | Tmp1A);
        OBJ_6C(line) = (times >> 8) * 2;
        PageWait(o) = (times >> 8) * 2 + 0x10;
        W16(0x1D47) = times & 0x00FF;
        set_animation_of(line, (times & 0x00FF) + 0x00FA);
        o = CurObject;
        if (!(--PageLeft(o) & 0x8000)) return;
    }
    remove_object();
    page_drops_line(o);
}

/* $80BD4D */
static void text_page(u16 state)
{
    u16 o = CurObject;
    switch (state) {
    case 0: page_makes_note(); break;
    case 1: page_begins(o); break;
    case 2: page_runs(o); break;
    }
}
NATIVE(0x80BD4D, text_page, OBJ, 0) { MENU_OBJECT; text_page(state_index(3)); }

/* ================= type $110: a line of text as sprites ================= */

#define LineTile(o)     OBJ_5C(o)           /* how many of its tiles are written; a letter is 16 pixels high: tile n and n + 16 */
#define LineText(o)     OBJ_5E(o)           /* number of the text, then the address of the next letter in bank $7E */
#define LineText2(o)    OBJ_60(o)           /* the same for a second text, behind the first one's end, for the lower halves (0 = none) */
#define LineTime(o)     OBJ_6C(o)

/* $80C008: the tiles of a letter in the font's buffer, 32 bytes each: `letter` is its number in the upper byte */
static void letter_source(u16 letter)
{
    Tmp1A = (letter >> 3) + TILEMAP;
}
static u16 swapped(u16 v) { return (u16)(v << 8 | v >> 8); }

/* $80C048: the next tile; the row of the lower halves is skipped */
static void line_next_tile(u16 o)
{
    LineTile(o)++;
    if (!(LineTile(o) & 0x000F)) LineTile(o) += 0x10;
}
NATIVE(0x80C048, line_next_tile, RTS, X) { ASSUME(cpu.x < 0x1F00); line_next_tile(cpu.x); }

/* state 0, $80BF0E: where the text is. A text that begins with 1 has no second part. */
static void line_begins(u16 o)
{
    LineTile(o) = 0;
    u16 text = W16(0xA7BA + LineText(o)) + 0xA9DE;
    LineText(o) = text + 1;
    LineText2(o) = 0;
    W16(0x0026) = W8(text);
    if (W8(text) != 1) {
        do text++; while (W8(text) != 0);
        LineText2(o) = text + 1;
    }
    OBJ_STATE(o)++;
}

/* states 2 and 3 end here: an even number of tiles */
static void line_shows(u16 o);
static void line_is_written(u16 o)
{
    if (LineTile(o) & 0xFFF0) LineTile(o) -= 0x10;
    OBJ_STATE(o) = 2;
    line_shows(o);
}

/* state 3, $80C012: an empty tile (the font's first) makes the number of letters even */
static void line_pads(void)
{
    u16 o = CurObject;
    Tmp1C = 0x0100;
    W16(0x001B) = 0x7E00;
    Tmp1A = TILEMAP;
    Check1 = (LineTile(o) + OBJ_ATTR(o)) & 0x01FF;
    if (!queue_tiles_for_sprites(Check1)) return;
    if (!queue_tiles_for_sprites(Check1 + 0x10)) return;
    line_next_tile(o);
    line_is_written(o);
}

/* state 1, $80BF45: letters go into the object's tiles in VRAM as long as the frame has time for uploads: the upper tile from the first text, the
 * lower one from the second (or the font's first tile) */
static void line_writes(u16 o)
{
    Tmp1C = 0x0100;
    W16(0x001B) = 0x7E00;
    for (;;) {
        u16 lower = 0xFFFF;
        if (LineText2(o) != 0) lower = swapped(W8(LineText2(o)) - 0x20);
        W16(0x0024) = lower;
        u16 letter = W8(LineText(o));
        if (letter == 0) break;
        letter_source(swapped(letter - 0x20));
        Check1 = (LineTile(o) + OBJ_ATTR(o)) & 0x01FF;
        if (!queue_tiles_for_sprites(Check1)) return;
        letter_source((W16(0x0024) & 0x8000) ? 0 : W16(0x0024));
        if (!queue_tiles_for_sprites(Check1 + 0x10)) return;
        line_next_tile(o);
        LineText(o)++;
        if (LineText2(o) != 0) LineText2(o)++;
    }
    if (LineTile(o) & 1) { OBJ_STATE(o) = 3; line_pads(); }
    else line_is_written(o);
}

/* state 2, $80BFD2: it is in the list of texts to draw, and moves by its program until its time is over or a button ends it (not on page 5) */
static void line_shows(u16 o)
{
    ASSUME(TextList >= 0x1D93 && TextList < 0x1D93 + 0x20);      /* the list has room for 16; it is set back each frame */
    W16(TextList) = o;
    TextList += 2;
    bool skipped = OBJ_2C(o) != 5 && (PadNew & (PAD_B | PAD_START | PAD_A));
    if (!skipped && --LineTime(o) != 0) { move_by_program_far(); return; }
    ASSUME(is_object(OBJ_4C(o)));                       /* its page: page_runs() wrote it when it made this line */
    OBJ_GROUND_Y(OBJ_4C(o)) = 0;                         /* its page has no line any more */
    remove_object();
}

/* $80BF03 */
static void text_line(u16 state)
{
    u16 o = CurObject;
    switch (state) {
    case 0: line_begins(o); break;
    case 1: line_writes(o); break;
    case 2: line_shows(o); break;
    case 3: line_pads(); break;
    }
}
NATIVE(0x80BF03, text_line, OBJ, 0) { MENU_OBJECT; text_line(state_index(4)); }

/* ================= for other areas ================= */

/* $80BCDC: six rows of the tilemap buffer from $7EF580 on, every second one, are filled with tile $2000 */
static void clear_text_rows(void)
{
    TextBank = 0x007E;
    Tmp1C = cpu.x;
    TextAt = Tmp1A = 0xF580;
    for (int row = 0; row < 6; row++) {
        for (int i = 0; i < 0x20; i++) { W16(TextAt) = 0x2000; TextAt += 2; }
        TextAt = Tmp1A = Tmp1A + 0x40;
    }
}
NATIVE(0x80BCDC, clear_text_rows, RTL, X) { clear_text_rows(); }

/* $80C05A: the first 128 colours in CGRAM are changed in one of their three parts (red, green or blue; table $80C0A8: the masks), in one of four ways:
 * a quarter less, a half more, a quarter more, half. `how` is $1C5F: bits 2-3 the part, bits 0-1 the way. */
static u16 tint(u16 colour, u16 mask, int way)
{
    u16 part = colour & mask;
    if (way != 3) Tmp1C = part;
    switch (way) {
    case 0: return (u16)(part - (part >> 2)) & mask;
    case 1: part += part >> 1; break;
    case 2: part += part >> 2; break;
    default: return (part >> 1) & mask;
    }
    if (part >= mask) part = mask;
    return part & mask;
}
static void tint_palette(void)
{
    u16 how = W16(0x1C5F);
    Tmp1E = rom16(0x80C0A8 + ((how & 0x000C) >> 1));
    Tmp20 = ~Tmp1E;
    for (int i = 0; i < 0x80; i++) {
        reg8(0x2121, i);
        u16 colour = regr8(0x213B);
        colour |= regr8(0x213B) << 8;
        Tmp1A = colour;
        Tmp1C = tint(colour, Tmp1E, how & 3);
        u16 out = (Tmp1A & Tmp20) | Tmp1C;
        reg8(0x2121, i);
        reg8(0x2122, out & 0xFF);
        reg8(0x2122, out >> 8);
    }
}
NATIVE(0x80C05A, tint_palette, RTL, 0) { tint_palette(); }

/* $80C0F1, $80C104: the four words at $073C: those that are 0 become $FFFF, and back (probably: the places for palettes are taken so that nobody gets one) */
static void fill_073c(void)  { for (int i = 6; i >= 0; i -= 2) if (W16(0x073C + i) == 0) W16(0x073C + i) = 0xFFFF; }
static void empty_073c(void) { for (int i = 6; i >= 0; i -= 2) if (W16(0x073C + i) & 0x8000) W16(0x073C + i) = 0; }
NATIVE(0x80C0F1, fill_073c, RTL, 0) { fill_073c(); }
NATIVE(0x80C104, empty_073c, RTL, 0) { empty_073c(); }
