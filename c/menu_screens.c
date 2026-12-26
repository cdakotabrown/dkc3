/* The other screens of this range: what a file has collected (left on a used file of the menu), the best times after the game's end,
 * the music test, and the cast of the ending. docs/menu.md */
#include "menu.h"
#include "menu_screen.h"
#include "world.h"
#include "scene.h"
#include "engine.h"
#include "screens.h"

static void kernel_8081C5(void)          { original(0x808258, RTL); }
static void clear_vram(void)             { original(0x808282, RTL); }
static void run_objects(void)            { original(0xBB85C1, RTL); }
static void draw_texts(void)             { original(0xB6804B, RTL); }

/* ModeRoutine and the frame routine at once: ends in the kernel's $80803C */
static void next_mode_and_frame(u16 mode, u16 frame_routine)
{
    ModeRoutine = mode;
    W16(0x0050) = 0x0080;
    cpu.a = frame_routine;
    leave_to(0x80803C);
}

/* the tilemap buffer goes to VRAM */
static void send_tilemap(u16 vram, u16 from, u16 size)
{
    reg16(0x2116, vram);
    reg16(0x4302, from);
    reg16(0x4308, from);
    reg16(0x4305, size);
    reg16(0x4300, 0x1801);
    reg8(0x4304, 0x7E);
    reg8(0x420B, 1);
}

/* what the frames of these screens begin with */
static void frame_uploads(void)
{
    send_uploads();
    send_palette();
    reg8(0x2100, Brightness);
    W16(0x1560) = 0;
    W16(0x155E) = 0;
}

static void large_font(void)
{
    W16(0x0046) = 0xF42C;                               /* $B6F42C: the tiles of the large letters */
    W16(0x0048) = 0x00B6;
    TextShift = 0;
    fill_tilemap(0x3EFF);
}

/* ================= what a file has collected ================= */

/* $80B054: a string whose last letter has bit 7 is added to the text in the buffer at $1CB4 */
static void add_to_buffer(u16 string)
{
    u16 at = TextBufferPos;
    u8 letter;
    while (!((letter = mem8(0x800000 | string)) & 0x80)) { W8((u16)(TEXT_BUFFER + at++)) = letter; string++; }
    W8((u16)(TEXT_BUFFER + at++)) = letter & 0x7F;
    TextBufferPos = at;
}
/* true: the string at `at` ends (bit 7) within `most` letters */
static bool string_ends(u32 at, int most)
{
    for (int i = 0; i < most; i++) if (mem8(at + i) & 0x80) return true;
    return false;
}
NATIVE(0x80B054, add_to_buffer, RTS, 0)
{
    /* a name of five letters, " & " and another, from 0; a name's last letter has bit 7 (name_to_player). The names are in low memory, " & " in the ROM: not among the registers */
    ASSUME(TextBufferPos < 0x14 && (cpu.x < 0x2000 || cpu.x >= 0x8000) && string_ends(0x800000 | cpu.x, 5));
    add_to_buffer(cpu.x);
}      /* a name of five letters, " & " and another, from 0 */

/* $80B076: the buffer as the headline, in the middle */
static void show_buffer(void)
{
    W16(TEXT_BUFFER - 1 + TextBufferPos) |= 0x0080;
    large_text(TEXT_BUFFER, ((0x20 - TextBufferPos) & 0x00FE) + 0x40);
}
NATIVE(0x80B076, show_buffer, RTS, 0) { ASSUME(TextBufferPos >= 1 && TextBufferPos < 0x14); show_buffer(); }

/* $80B098: one player's numbers, `shift` further down in the tilemap: time, per cent, the four kinds of coins and birds as large numbers, and the
 * objects that show his things (spawns of the table $80C31A, $264, $260, $25C), `shift` / 8 pixels lower */
static void show_totals(u16 shift)
{
    TextShift = shift;
    W16(0x0034) = shift >> 3;                           /* so many pixels lower */
    text_to_tilemap();
    Tmp1A = W16(0x0026) = PlayTime0;
    Tmp1C = W16(0x0028) = PlayTime1;
    split_time();
    large_number(Check2, 2, 0x0110);
    large_number(Check1, 2, 0x0116);
    large_number(count_percent(), 3, 0x011E);
    large_text(0xC647, 0x0114);
    large_text(0xC648, 0x0124);
    large_number(DkCoins, 2, 0x012E);
    large_number(BearCoins, 2, 0x01CE);
    large_number(BonusCoins, 2, 0x01DA);
    large_number(BirdsFound, 2, 0x01E6);
    for (int i = 3; i >= 0; i--) {
        spawn_no_slot(rom16(0x80C31A + i * 2));
        OBJ_Y(NewObject) += W16(0x0034);
        send_uploads();
        W16(0x1560) = 0;
        W16(0x155E) = 0;
    }
    spawn_hidden(0x0264);
    u16 o = NewObject;
    OBJ_X(o) = 0x00BD;
    OBJ_Y(o) = 0x0039 + W16(0x0034);
    OBJ_5E(o) = W16(0x0603);
    spawn_no_slot(0x0260);
    OBJ_Y(NewObject) += W16(0x0034);
    spawn_no_slot(0x025C);
    o = NewObject;
    W16(0x18E7) = o;
    OBJ_68(o) = W16(0x0605);
    OBJ_6A(o) = W16(0x0607);
    OBJ_X(o) = 0x00C8;
    OBJ_Y(o) = 0x005B + W16(0x0034);
    OBJ_STATE(o) = 0x0200;
}
NATIVE(0x80B098, show_totals, RTS, 0)
{
    show_totals(cpu.a);
}

/* scroll of the second layer: the lower half of the screen */
static void scroll_lower_half(u16 y)
{
    W16(0x1973) = y;
    reg8(0x2110, y & 0xFF);
    reg8(0x2110, y >> 8);
    reg8(0x2112, y & 0xFF);
    reg8(0x2112, y >> 8);
}

/* $80AF3E: the names as the headline; then the numbers: once, or for a game by turns both players' from the file, one above the other. The HDMA
 * table at $7EA15E/$7EA161 dims the half of the player whose turn it is not (probably). */
static void totals_text(void)
{
    large_font();
    LargeAttr = 0x2000;
    TextBufferPos = 0;
    if (TwoPlayerMode != 2) {
        add_to_buffer(PLAYER_NAME);
        if (TwoPlayerMode != 0) { add_to_buffer(0xC649); add_to_buffer(PLAYER_NAME + 5); }
        show_buffer();
        LargeAttr = 0x3800;
        show_totals(0);
        W16(0xA161) = 0x0102;
        scroll_lower_half(0xFFD3);
        return;
    }
    u16 turn = PlayersTurn;
    if (turn != 0) swap_players();
    add_to_buffer(PLAYER_NAME);
    add_to_buffer(0xC64C);
    swap_players();
    add_to_buffer(PLAYER_NAME);
    swap_players();
    if (turn != 0) swap_players();
    text_to_tilemap();
    show_buffer();

    LargeAttr = 0x3800;
    u16 flags2 = GameFlags2;
    turn = PlayersTurn;
    if (turn != 0) { W16(0xA161) = 0x0102; W16(0xA15E) = 0x4102; }
    store_player();                                     /* $8093AD: player 1 as the file has him */
    PlayersTurn = 0;
    read_slot();
    unpack_game();
    show_totals(0);
    PlayersTurn = 1;                                    /* $8093BA: and player 2 */
    read_slot();
    unpack_game();
    text_to_tilemap();
    show_totals(0x0300);
    PlayersTurn = turn;
    fetch_player();
    GameFlags2 = flags2;
    W16(0x1973) = 0xFFFF;
    if (!(GameFlags2 & 0x0020)) { W16(0xA161) = 0x0102; W16(0xA15E) = 0x0102; }
    DmaAndHdma = 0x0201;
    cpu.db = 0x80;                                      /* read_slot() leaves it so */
}
NATIVE(0x80AF3E, totals_text, RTS, 0) { totals_text(); }

/* $80AE3E: the mode that makes the screen. From the game (GameFlags2 $20, probably: the map's menu) the game is saved first. */
static void totals_begin(void)
{
    start_screen();
    W16(0x00B4) = (take_palette(0xCF) | 0x3000) + 0x01C0;
    load_tiles(0x2A);
    load_registers(0x28);
    reg16(0x2123, 0);
    load_palette(0x2E, 0, 0x20);
    clear_memory(TILEMAP, 0x7E, 0x0800);
    reg16(0x4310, 0x3001);
    reg16(0x4312, 0xA15A);
    reg8(0x4314, 0x7E);
    reg8(0x4317, 0x7E);
    reg16(0x4320, 0x2C01);
    reg16(0x4322, 0xA164);
    reg8(0x4324, 0x7E);
    reg8(0x4327, 0x7E);
    DmaAndHdma = 0x0601;
    W16(0xA15A) = 0x0020;                               /* colour mathematics: 32 lines, 96, 96 */
    W16(0xA15B) = 0x0102;
    W16(0xA15D) = 0x0060;
    W16(0xA15E) = 0x0102;
    W16(0xA160) = 0x0060;
    W16(0xA161) = 0x4102;
    W16(0xA163) = 0x0000;
    W16(0xA16D) = 0x0000;
    W16(0xA164) = 0x0050;                               /* the layers: 80 lines, 80, 80 */
    W16(0xA167) = 0x0050;
    W16(0xA16A) = 0x0050;
    W16(0xA165) = 0x1605;
    W16(0xA168) = 0x1605;
    W16(0xA16B) = 0x1201;
    if (GameFlags2 & 0x0020) save_game();
    W16(0x06DA) = 1;
    totals_text();
    send_palette();
    send_palette();
    send_palette();
    send_palette();
    set_brightness(0x0200);
    GameFlags &= ~0x0001;
    next_mode(0xB1ED, 0x80);
}
NATIVE(0x80AE3E, totals_begin, LEAVE, A | X) { totals_begin(); }

/* $80B1ED: its frame. B, A, Start or Right ends it: back to the menu, or to the map when it came from the game. */
static void totals_frame(void)
{
    reg16(0x420B, DmaAndHdma);
    send_tilemap(0x7400, TILEMAP, 0x0800);
    frame_uploads();
    if (!(W16(0x04EC) & 0xFF00)) {
        read_pads();
        if (PadNew & (PAD_B | PAD_START | PAD_RIGHT | PAD_A)) leave_fading();
    }
    begin_sprites();
    run_objects();
    draw_all_objects();
    hide_unused_sprites();
    if (!fade_is_over()) { end_frame(); return; }
    if (!(GameFlags2 & 0x0020)) {
        queue_effect(0x0500);
        GameFlags2 |= 0x0020;                           /* the menu's song goes on */
        next_mode(0x9489, 0x80);
    } else {
        ScreenNumber = 0;
        next_mode(0x8000, 0xB4);
    }
}
NATIVE(0x80B1ED, totals_frame, LEAVE, 0) { ASSUME(objects_have_their_routines()); totals_frame(); }       /* A, X: see file_menu_frame */

/* ================= the stars behind the best times and the music test ================= */

/* $80B926: HDMA channels 4-6 with the fixed tables at $80C20E and $80C215 */
static void stars_hdma(void)
{
    reg16(0x4340, 0x0F42);
    reg16(0x4342, 0xC20E);
    reg8(0x4344, 0x80);
    reg8(0x4347, 0x7E);
    reg16(0x4360, 0x1042);
    reg16(0x4362, 0xC20E);
    reg8(0x4364, 0x80);
    reg8(0x4367, 0x7E);
    reg16(0x4350, 0x2601);
    reg16(0x4352, 0xC215);
    reg8(0x4354, 0x80);
    reg8(0x4357, 0x80);
}
NATIVE(0x80B926, stars_hdma, RTS, 0) { stars_hdma(); }

/* $80B96B: 128 words at $7EA15A (scroll values for the lines, probably) are halved towards 0 */
static void calm_lines(void)
{
    for (int i = 0; i < 0x80; i++) {
        u16 v = (u16)((s16)W16(HDMA + 2 * i) >> 1);
        W16(HDMA + 2 * i) = v == 0xFFFF ? 0 : v;
    }
}
NATIVE(0x80B96B, calm_lines, RTS, 0) { calm_lines(); }

/* $80B98B: and set to random numbers, with a sound */
static void shake_lines(void)
{
    for (int i = 0; i < 0x80; i++) W16(HDMA + 2 * i) = next_random();
    Blink = 2;
    queue_effect(0x0665);
}
NATIVE(0x80B98B, shake_lines, RTS, 0) { shake_lines(); }

/* $80B9AC: a wave runs down the lines */
static void wave_line(void)
{
    u16 x = Blink + 2;
    if (x < 0x00FF) Blink = x;
    W16(0xA15C + x) += 2;                               /* in bank $7E, and on into $7F */
    W16(0xA15A + x)--;
}
NATIVE(0x80B9AC, wave_line, RTS, 0) { wave_line(); }

/* $80BC90: HDMA channel 7, a window whose table at $7EA45A is filled with the pair 1, 0 */
static void window_hdma(void)
{
    reg16(0x4370, 0x2641);
    reg16(0x4372, 0xA25A);
    reg8(0x4374, 0x7E);
    reg8(0x4377, 0x7E);
    W16(0xA25A) = 0x00FF;
    W16(0xA25D) = 0x00FF;
    W16(0xA25B) = 0xA47A;
    W16(0xA25E) = 0xA578;
    W16(0xA260) = 0x0000;
    W16(0xA45A) = 0x0001;
    for (int i = 0; i < 0x1E1; i++) W8(0xA45C + i) = W8(0xA45A + i);
}
NATIVE(0x80BC90, window_hdma, RTS, 0) { window_hdma(); cpu.db = 0x7E; }       /* the block move leaves its bank in DB, and the routine does not put it back */

/* ================= the best times ================= */

/* $80BB90: a name of the table in memory (last letter with bit 7) goes into the text buffer */
static void name_to_buffer(u16 *from, u16 *to)
{
    u8 letter;
    do {
        letter = W8((u16)(0xA8DF + *from));
        W16((u16)(TEXT_BUFFER + *to)) = letter & 0x7F;
        (*to)++;
        (*from)++;
    } while (!(letter & 0x80));
}

/* $80BAD6: line `rank` (4 = the first) of the table: number, name or both names, time, per cent */
static void times_line(u16 rank)
{
    ListPos = rank;
    for (int i = 0x12; i >= 0; i--) W16(TEXT_BUFFER + i) = 0;
    W16(TEXT_BUFFER) = rank + 0x31;
    W16(TEXT_BUFFER + 1) = 0x202E;
    u16 to = 3, from = ListLine = rank << 4;
    ASSUME(rank < TIME_COUNT);
    if (W8(TIMES_COPY + from) == 1) {                   /* a team */
        name_to_buffer(&from, &to);
        W16(TEXT_BUFFER + to) = 0x5D20;
        to += 3;
    }
    name_to_buffer(&from, &to);
    W16(TEXT_BUFFER + 0x0E) |= 0x8000;
    large_text(TEXT_BUFFER, 4);
    Tmp1A = W16(0x0026) = W16(TIMES_COPY + TIME_TIME + ListLine);
    Tmp1C = W16(0x0028) = W16(TIMES_COPY + TIME_TIME + 2 + ListLine);
    split_time();
    large_number(Check2, 2, 0x26);
    large_number(Check1, 2, 0x2C);
    large_number(W8(TIMES_COPY + TIME_PERCENT + ListLine), 3, 0x34);
    large_text(0xC648, 0x3A);
    large_text(0xC647, 0x2A);
    TextShift -= 0x00C0;
}
/* how many of the next `most` bytes at `at` end a string (bit 7) */
static int ends_within(u32 at, int most)
{
    int n = 0;
    for (int i = 0; i < most; i++) if (mem8(at + i) & 0x80) n++;
    return n;
}
NATIVE(0x80BAD6, times_line, RTS, X)
{
    /* a record's ten bytes hold one name (the cartridge's own have up to ten letters) or, for a team, two of five: record_time() and default_times() make them */
    ASSUME(cpu.x < TIME_COUNT && ends_within(0x7E0000 + TIMES_COPY + TIME_NAME + cpu.x * 16, 10) >= (W8(TIMES_COPY + cpu.x * 16) == 1 ? 2 : 1));
    times_line(cpu.x);
    cpu.x = ListPos;
}

static void music_test_begins(void);

/* $80B9CD: the screen of the best times: headline (text $1E), a line that depends on the per cent (table $80C37A: the limits; text $20 and one
 * of those from $22 on), the five records; the one just made (TimesRank) in another colour. With 104 per cent or more two objects (spawns $370, $362) come. */
static void times_screen(void)
{
    large_font();
    LargeAttr = 0x2000;
    reg16(0x212C, 0x0211);
    large_text_number(0x1E, centre_text(0x1E, 0x0080));
    load_times();
    W16(0x15EC) = copy_text(0x20, 0xFFDF);
    u16 percent = W16(0x1D35) = count_percent();
    u16 text = 0x20, i = 0;
    do text += 2; while ((u8)percent < rom8(0x80C37A + i++));
    if (W16(0x06A1) & 0x001A) text = 0x38;
    u16 end = copy_text(text, W16(0x15EC) - 1);
    if (TwoPlayerMode == 1) W16(end) = 0x0053;
    TextAt = centre_text_at(0xFFE0, 0xF600);
    large_text_at(0xFFE0);
    LargeAttr = 0x3400;
    TextShift = 0x04C0;
    TextBufferPos = 0;
    for (int rank = 4; rank >= 0; rank--) {
        LargeAttr = --TimesRank == 0 ? 0x3800 : 0x3400;
        times_line(rank);
    }
    TimesRank = 0;
    send_tilemap(0x7400, TILEMAP, 0x0800);
    if (W16(0x1D35) >= 0x68) {
        spawn(0x0370);
        u16 first = NewObject;
        spawn(0x0362);
        OBJ_5C(NewObject) = first;
    }
    set_brightness(0x0200);
    W16(0x00F4) = 0;
    FrameRoutine = NextFrameRoutine = 0x8370;
    next_mode(0xB605, 0x80);
}

/* $80B593: the mode behind the game's end ($BA = 0 or 2: the best times) and behind the code for the music test ($BA = 1) */
static void times_begin(void)
{
    start_screen();
    play_song(0x18);
    W16(0x00B4) = (take_palette(0x0F) | 0x3000) + 0x01C0;
    load_tiles(0x2A);
    load_registers(0x28);
    reg16(0x212C, 0x1201);
    reg16(0x2130, 0x0102);
    load_palette(0x2E, 0, 0x20);
    clear_memory(TILEMAP, 0x7E, 0x0800);
    stars_hdma();
    DmaAndHdma = 0x7001;
    shake_lines();
    unpack_menu_texts();
    GameFlags &= ~0x0001;
    ASSUME(W16(0x00BA) < 3);                            /* 1 from the menu, 0 or 2 from the game's end ($80805A): the table has three entries */
    if (W16(0x00BA) == 1) music_test_begins(); else times_screen();
}
NATIVE(0x80B593, times_begin, LEAVE, A | X) { cpu.db = 0x80; times_begin(); }

/* $80B605: the frame of the best times. B, A or Start: a window closes over the picture ($1D39 counts down from $90; with 104 per cent it waits for
 * the two objects), the screen fades, and the game begins again with the logos. Only a game by turns goes on: the file is loaded again and the other
 * player goes to the map. Without a button the background's lines shake now and then, and the song starts again after $0A00 frames. */
#define TimesEnd W16(0x1D39)
static void times_frame(void)
{
    reg16(0x420B, DmaAndHdma);
    send_uploads();
    send_palette();
    if (TimesEnd == 0x8F) {                             /* the frame after the button: the window is on, the scrolls are set back */
        reg16(0x212E, 0x1717);
        reg16(0x2123, 0x3333);
        reg16(0x2124, 0x3333);
        reg8(0x210D, 0);
        reg8(0x210D, 0);
        reg8(0x210F, 0);
        reg8(0x210F, 0);
        reg8(0x2110, 0);
        reg8(0x2110, 0);
        reg8(0x210E, 0xFF);
        reg8(0x210E, 0xFF);
    }
    reg8(0x2100, Brightness);
    W16(0x1560) = 0;
    W16(0x155E) = 0;
    if (!(W16(0x04EC) & 0xFF00) && TimesEnd == 0) {
        read_pads();
        if (PadNew & (PAD_B | PAD_START | PAD_A)) {
            window_hdma();
            TimesEnd = 0x90;
            DmaAndHdma = 0x8001;
            W16(0x00F4) = 0;
        }
    }
    cpu.db = 0x80;
    if (TimesEnd == 0) {
        calm_lines();
        if ((next_random() & 0x00FF) == 0) shake_lines();
        wave_line();
    } else if (TimesEnd >= 2) {
        u16 time = TimesEnd;
        if (time != 2) window_circle(time);             /* the window's table for a circle of this radius; the original tests the flag of the comparison with 2 */
        if (!(W16(0x1D35) >= 0x68 && time < 0x28 && W16(0x00F4) < 0x0140)) {
            TimesEnd--;
            if (time < 0x10) leave_fading();
        }
    }
    run_objects();
    begin_sprites();
    draw_texts();
    draw_all_objects();
    hide_unused_sprites();
    if (!fade_is_over()) {
        if (W16(0x00F4) >= 0x0A00) {
            change_song_part(0);
            W16(0x00F4) = 0;
        }
        end_frame();
        return;
    }
    if (TwoPlayerMode != 2) { leave_to(0x8082EC); return; }
    u16 beaten = W16(0x061D) & 0x4000;
    read_slot();                                        /* $8092EB */
    unpack_game();
    swap_players();
    W16(0x061D) |= beaten;
    go_to_map();
}
NATIVE(0x80B605, times_frame, LEAVE, 0) { ASSUME(objects_have_their_routines()); times_frame(); }

/* ================= the music test ================= */

/* $80B8A7: where a string (last letter with bit 7) begins so that it stands in the middle */
static u16 centre_of(u16 string)
{
    u16 n = 0;
    while (!(mem8(0x800000 | (u16)(string + n++)) & 0x80)) ;
    Tmp1A = n;
    return (0x20 - n) & 0x00FE;
}
NATIVE(0x80B8A7, centre_of, RTS, X | Y)
{
    ASSUME(cpu.x >= 0x8000);                            /* the titles are in the ROM (table $80C385) */
    cpu.y = centre_of(cpu.x);
}

/* $80B8C3: rows 8-31 of the tilemap are emptied */
static void clear_list(void)
{
    for (int i = 0; i < 0x600; i++) W16(0xF200 + 2 * i) = 0x3EFF;
}
NATIVE(0x80B8C3, clear_list, RTS, 0) { clear_list(); }

/* $80B8D6: five titles (table $80C385: string and song number for each), the third is the one that plays on B or A */
static void music_list(void)
{
    text_to_tilemap();
    ListLine = 0;
    LargeAttr = 0x3400;
    TextShift = 0x0200;
    clear_list();
    do {
        u16 title = mem16(0x80C385 + (u16)(ListLine * 4 + ListPos));
        large_text(title, centre_of(title));
        TextShift += 0x0080;
        ListLine++;
        LargeAttr = ListLine == 2 ? 0x3800 : 0x3400;
    } while (ListLine < 5);
}
NATIVE(0x80B8D6, music_list, RTS, 0) { ASSUME(ListPos < 0x8C && ListPos % 4 == 0); music_list(); }     /* the frame moves it by 4 within the table */

/* $80B7FD: the screen: eight objects (spawns $286, $284), tiles $36 whose tilemap in VRAM is moved up by $78 tiles, the list */
static void music_test_begins(void)
{
    large_font();
    send_tilemap(0x7400, TILEMAP, 0x0800);
    DmaAndHdma |= 0x0001;
    spawn_two_slots(0x0286);
    ListPos = 7;
    do {
        spawn_no_slot(0x0284);
        OBJ_5C(NewObject) = ListPos;
    } while (!(--ListPos & 0x8000));
    load_tiles(0x36);
    for (Tmp1A = 0x7440; Tmp1A < 0x75C0; Tmp1A++) {
        reg16(0x2116, Tmp1A);
        u16 tile = regr8(0x2139);
        tile |= regr8(0x213A) << 8;
        reg16(0x2116, Tmp1A);
        reg16(0x2118, tile + 0x0078);
    }
    load_palette(0x1E, 0, 4);
    ListPos = 0;
    music_list();
    set_brightness(0x0200);
    next_mode(0xB714, 0x80);
}

/* $80B714: its frame: up and down through the list, B or A plays, Start leaves */
static void music_test_frame(void)
{
    reg16(0x420B, DmaAndHdma);
    send_tilemap(0x75C0, 0xF200, 0x0380);
    frame_uploads();
    calm_lines();
    if ((next_random() & 0x01FF) == 0) Blink = 2;
    wave_line();
    if (!(W16(0x04EC) & 0xFF00)) {
        read_pads();
        if (PadNew & PAD_START) leave_fading();
        RepeatPad = PAD_UP | PAD_DOWN;
        auto_repeat();
        if (RepeatPad & PAD_DOWN) {
            if (ListPos + 4 < 0x8C) { ListPos += 4; music_list(); }
        } else if (RepeatPad & PAD_UP) {
            if (!((ListPos - 4) & 0x8000)) { ListPos -= 4; music_list(); }
        } else if (PadNew & (PAD_B | PAD_A)) {
            play_song_part(mem16(0x80C38F + ListPos));
        }
    }
    run_objects();
    begin_sprites();
    draw_all_objects();
    hide_unused_sprites();
    if (!fade_is_over()) { end_frame(); return; }
    cpu.x = ModeRoutine = 0x9489;                       /* back to the file menu */
    cpu.y = W16(0x0050) = 0x0080;
    cpu.a = 0x8370;
    leave_to(0x80803C);
}
NATIVE(0x80B714, music_test_frame, LEAVE, 0) { ASSUME(objects_have_their_routines()); music_test_frame(); }

/* ================= the cast of the ending ================= */

/* $80B2C8: the next of the list at $80C67B (8 bytes each: +0 a number - $39A to $BE, +2 a level, +3 the kind, +4 frames for $051D; negative = the end).
 * Kind 0: the level is played as a demonstration at once; else a screen with the name comes first. At the end the mode $80B33D, below. */
static void cast_next(void)
{
    GameFlags &= ~0x4001;
    W16(0x007E) = 0;
    TextList = 0x1D93;
    W16(0x053D) = 0x0040;
    u16 entry = ScreenNumber << 3;
    u16 time = tab16(0xC67F, entry);
    if (time & 0x8000) {
        cpu.x = ModeRoutine = 0xB33D;
        cpu.y = W16(0x0050) = 0x0080;
        FrameCount = 0;
        cpu.a = 0x8370;
        leave_to(0x80803C);
        return;
    }
    W16(0x051D) = time;
    LevelNumber = tab16(0xC67D, entry) & 0x00FF;
    W16(0x05B7) = 0;
    W16(0x00BE) = tab16(0xC67B, entry) - 0x039A;
    u16 kind = tab16(0xC67E, entry) & 0x00FF;
    if (kind == 0) { next_mode_and_frame(0x8493, 0x83CC); return; }
    W16(0x00BA) = kind;
    next_mode_and_frame(0xB378, 0x8370);
}
NATIVE(0x80B2C8, cast_next, LEAVE, A) { cpu.db = 0x80; cast_next(); }

/* $80B33D: the cast is over: for 64 frames; every sixteenth one of four bytes (table $80B35B) goes to the sound driver. Then the title, in its part 4. */
static void cast_is_over(void)
{
    u16 count = FrameCount;
    if (count & 0x0040) {
        W16(0x00BA) = 4;
        cpu.x = ModeRoutine = 0x84D6;
        cpu.y = W16(0x0050) = 0x00B2;
        cpu.a = 0x8370;
        leave_to(0x80803C);
        return;
    }
    if (!(count & 0x000F)) {
        send_to_apu(mem16(0x80B35B + ((count & 0x0030) >> 3)));     /* a word for the sound driver */
    }
    leave_to(0x808387);
}
NATIVE(0x80B33D, cast_is_over, LEAVE, 0) { cast_is_over(); }

/* $80B378: the screen before a member of the cast: the first time (GameFlags2 $1000 not yet set) the title of the cast with its song, later the
 * member's name (text $3A + 2 * (kind - 1)) */
static void cast_screen_begins(void)
{
    screen_off();
    kernel_8081C5();
    clear_vram();
    clear_for_new_screen();
    clear_order_list();
    reg16(0x4302, OAM_BUFFER);
    reg16(0x4308, OAM_BUFFER);
    reg16(0x4305, 0x0220);
    reg16(0x4300, 0x0400);
    reg8(0x4304, 0);
    reg8(0x420B, 1);
    GameFlags &= ~0x0001;
    W16(0x0080) = 0x1300;
    DmaAndHdma = 0x0001;
    W16(0x00B4) = (take_palette(0x0F) | 0x3000) + 0x01C0;
    bool begun = GameFlags2 & 0x1000;
    GameFlags2 |= 0x1000;
    if (!begun) {
        play_song(0x20);
        GameFlags |= 0x8000;
        ScreenNumber = 0;
        load_palette(0x4D, 0, 8);
        load_tiles(0x38);
        load_registers(0x31);
        reg8(0x210D, 0xFC);
        reg8(0x210D, 0xFF);
    } else {
        load_palette(0x4E, 0x10, 4);
        load_tiles(0x39);
        load_registers(0x31);
        unpack_menu_texts();
        spawn_two_slots(0x032A);
        copy_text((u16)((W16(0x00BA) - 1) * 2 + 0x3A), 0xFFDF);
        TextList = 0x1D93;
    }
    set_brightness(0x0200);
    next_mode(0xB45D, 0x80);
}
NATIVE(0x80B378, cast_screen_begins, LEAVE, A | X) { cpu.db = 0x80; cast_screen_begins(); }

/* $80B45D: its frame: 300 frames, then the level (kind $FF: the next of the list at once) */
static void cast_screen_frame(void)
{
    reg16(0x420B, DmaAndHdma);
    frame_uploads();
    run_objects();
    if (W16(0x00F4) >= 300) leave_fading();
    begin_sprites();
    draw_texts();
    hide_unused_sprites();
    if (!fade_is_over()) { end_frame(); return; }
    if (W16(0x00BA) != 0x00FF) { next_mode_and_frame(0x8493, 0x83CC); return; }
    ScreenNumber++;
    next_mode_and_frame(0xB2C8, 0x8362);
}
NATIVE(0x80B45D, cast_screen_frame, LEAVE, 0) { ASSUME(objects_have_their_routines()); cast_screen_frame(); }

/* ================= a game by turns is won ================= */

/* $80C114 (from $808084; set at $BBA3C5 when a level is left with the game beaten, in a game by turns only): a screen for the player whose
 * turn it is: his tiles, palette and text ($4A or $4C), an object (spawn $208) and song $2E */
static void winner_begins(void)
{
    start_screen();
    W16(0x00B4) = (take_palette(0x0F) | 0x3000) + 0x01C0;
    load_registers(0x34);
    load_tiles(PlayersTurn == 0 ? 0x3E : 0x3F);
    load_palette(PlayersTurn == 0 ? 0x82 : 0x83, 0, 0x20);
    unpack_menu_texts();
    TextList = 0x1D93;
    spawn_two_slots(0x0208);
    u16 o = NewObject;
    OBJ_60(o) = 0;
    OBJ_5E(o) = 0xFFFF;
    OBJ_Y(o) = 0x00B0;
    OBJ_X(o) = 0x0080;
    copy_text(PlayersTurn == 0 ? 0x4A : 0x4C, 0xFFDF);
    DmaAndHdma = 0x0001;
    GameFlags &= ~0x0001;
    set_brightness(0x0200);
    play_song(0x2E);
    next_mode(0xC1AA, 0x80);
}
NATIVE(0x80C114, winner_begins, LEAVE, A | X) { cpu.db = 0x80; winner_begins(); }

/* $80C1AA: its frame; B, A or Start: on to the cast */
static void winner_frame(void)
{
    reg16(0x420B, DmaAndHdma);
    frame_uploads();
    if (!(W16(0x04EC) & 0xFF00)) {
        read_pads();
        if (PadNew & (PAD_B | PAD_START | PAD_A)) leave_fading();
    }
    run_objects();
    TextList = 0x1D93;
    begin_sprites();
    draw_wavy_texts();
    hide_unused_sprites();
    if (!fade_is_over()) { end_frame(); return; }
    next_mode_and_frame(0xB2C8, 0x8362);
}
NATIVE(0x80C1AA, winner_frame, LEAVE, 0) { ASSUME(objects_have_their_routines()); winner_frame(); }
