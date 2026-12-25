/* The file menu: three files, and below them copy, erase, stereo or mono, and the language. This file makes the screen and runs its frame;
 * what the buttons do is in c/menu_file_obj.c. docs/menu.md */
#include "menu.h"
#include "menu_screen.h"
#include "world.h"
#include "scene.h"
#include "engine.h"

static void kernel_8081C5(void)          { original(0x808258, RTL); }       /* not in C yet: registers for a new screen (probably) */
static void clear_vram(void)             { original(0x808282, RTL); }
static void new_game_variables(void)     { original(0x808411, RTL); }
static void run_objects(void)            { original(0xBB85C1, RTL); }
static void unpack_more_texts(void)      { original(0xB7802A, RTL); }       /* c/world_text.c has it, but not for others */
static void draw_texts(void)             { original(0xB6804B, RTL); }
static void hide_unused_sprites_far(void) { hide_unused_sprites(); }

void end_frame(void) { leave_to(0x808006); }
void next_mode(u16 routine, u8 bank) { cpu.a = routine; cpu.x = bank; leave_to(0x808003); }

/* $809437: what each of these screens begins with: picture off, memory and VRAM cleared, the sprites sent once */
void start_screen(void)
{
    W16(0x0052) = 0x8337;
    W16(0x0054) = 0x0080;
    W16(0x0080) = 0x1300;
    screen_off();
    kernel_8081C5();
    clear_for_new_screen();
    clear_vram();
    clear_memory(HDMA, 0x7E, 0x0660);
    clear_order_list();
    reg16(0x4302, OAM_BUFFER);
    reg16(0x4308, OAM_BUFFER);
    reg16(0x4305, 0x0220);
    reg16(0x4300, 0x0400);
    reg8(0x4304, 0);
    reg8(0x420B, 1);
}
NATIVE(0x809437, start_screen, RTS, 0) { start_screen(); }

/* $80957A: the menus' texts in the present language */
void unpack_menu_texts(void)
{
    ASSUME(Language < 3);                               /* 0-2 from the start of the game ($8082DB), 0 or 1 from the option, a byte from a file: the unpacker's tables have three entries */
    Tmp1E = 0;
    Tmp20 = 0xFFFF;
    unpack_more_texts();
}
NATIVE(0x80957A, unpack_menu_texts, RTS, 0) { unpack_menu_texts(); }

/* $809741: the fade runs; true when the picture has become dark */
bool fade_is_over(void)
{
    run_fade();
    return W16(0x04EC) == 0 && W16(0x04ED) == 0;
}
NATIVE(0x809741, fade_is_over, RTS, Z) { cpu.z = fade_is_over(); }

/* $80A3E9 */
void lock_pad(u16 frames)
{
    LockTime = frames;
    MenuFlags |= MENU_LOCKED;
}
/* A, Z: what `tsb` leaves; find_code() hands them on to its caller. X and Y are kept, and callers go on with them. */
NATIVE(0x80A3E9, lock_pad, RTS, A | X | Y | Z | C) { u16 was = MenuFlags; lock_pad(cpu.a); cpu.a = MENU_LOCKED; cpu.z = !(was & MENU_LOCKED); cpu.c = 0; }

/* $80A3D8: "no" */
void refuse(void)
{
    play_effect_if_free(0x0567);
    play_effect_if_free(0x0668);
    lock_pad(0x50);
}
NATIVE(0x80A3D8, refuse, RTS, A | Z | C) { u16 was = MenuFlags; refuse(); cpu.a = MENU_LOCKED; cpu.z = !(was & MENU_LOCKED); cpu.c = 0; }

/* ---- the rows' brightness: HDMA table of colour mathematics at $7EA15A, a word for each strip: headline, three files, lower row ---- */

/* $809DB7 */
void dim_row(u16 row)
{
    u16 x = (row + 1) * 2, value = 0xD530;
    if (x >= 8) { reg16(0x2126, 0); x = 10; value = 0x9508; }
    W16(HDMA + x) = value;
    cpu.x = x;
}
NATIVE(0x809DB7, dim_row, RTS, X | Y) { dim_row(cpu.a); }                 /* Y is kept */

/* $809DD0 */
void light_row(u16 row)
{
    u16 x = (row + 1) * 2;
    if (x >= 8) x = 10;
    W16(HDMA + x) = 0x0030;
}
NATIVE(0x809DD0, light_row, RTS, 0) { light_row(cpu.a); }

/* $809DE3 */
static void light_file_row(u16 row)
{
    W16(HDMA + (u16)((row + 1) * 2)) = 0x0030;
}
NATIVE(0x809DE3, light_file_row, RTS, 0) { light_file_row(cpu.a); }

/* $809DEE: the window that shows which word of the lower row the cursor is on (table $80C33E: left and right edge) */
void option_window(u16 option)
{
    u16 edges = mem16(0x80C33E + (u16)(option - 3));
    reg8(0x2126, edges & 0xFF);
    reg8(0x2127, edges >> 8);
    queue_effect(0x0565);
}
NATIVE(0x809DEE, option_window, RTS, 0) { option_window(cpu.a); }

/* ---- the headline ---- */

/* $809E1A: an object (spawn $208) that shows text `text`, which is copied to $7EFFE0 for it */
static void headline(u16 text)
{
    spawn_two_slots(0x0208);
    u16 o = NewObject;
    OBJ_5E(o) = 0xFFFF;
    OBJ_Y(o) = 0x00F0;
    OBJ_60(o) = 8;
    cpu.x = copy_text(text, 0xFFDF);
}
NATIVE(0x809E1A, headline, RTS, X) { headline(cpu.y); cpu.db = 0x80; }

/* $809E0F: the one that is shown is told to go, and another comes */
void new_headline(u16 text)
{
    lock_pad(0x10);
    u16 old = W16(0x1D93);                               /* the first text object of the frame: the headline */
    ASSUME(old < 0x1F00);
    OBJ_60(old)++;
    headline(text);
}
NATIVE(0x809E0F, new_headline, RTS, X) { new_headline(cpu.y); cpu.db = 0x80; }
NATIVE(0x809E09, headline_in_new_language, RTS, 0) { unpack_menu_texts(); new_headline(0x0C); cpu.db = 0x80; }

/* ---- the words of the lower row ---- */

/* $809FA3, $809FBF: the three lines under "copy" and under "erase" */
void copy_names(void)
{
    put_text_z(0x9FDB, 0x0602);
    put_text_z(0x9FE1, 0x0642);
    put_text_z(0x9FE7, 0x0682);
}
NATIVE(0x809FA3, copy_names, RTS, 0) { copy_names(); }
void erase_names(void)
{
    put_text_z(0x9FDB, 0x060E);
    put_text_z(0x9FE1, 0x064E);
    put_text_z(0x9FE7, 0x068E);
}
NATIVE(0x809FBF, erase_names, RTS, 0) { erase_names(); }

/* $809F92 */
static void option_names(void)
{
    TextAttr = 0x0C00;
    copy_names();
    TextAttr = 0x0C00;
    erase_names();
}
NATIVE(0x809F92, option_names, RTS, 0) { option_names(); }

/* $809709: back to choosing a file */
void reset_menu(void)
{
    OptionBits = (OptionBits & 0x0FFF) | 0x5000;
    option_names();
    CursorMax = 3;
    MenuTask = 0;
    Blink = 0;
    CopySource = 0xFFFF;
}
NATIVE(0x809709, reset_menu, RTS, A) { reset_menu(); cpu.a = Cursor; }

/* $809700 ($8096FD with row 3) */
void back_to_choosing(u16 row)
{
    dim_row(row);
    new_headline(0x0C);
    reset_menu();
}
NATIVE(0x809700, back_to_choosing, RTS, A) { back_to_choosing(cpu.a); cpu.a = Cursor; cpu.db = 0x80; }
NATIVE(0x8096FD, back_to_choosing_3, RTS, A) { back_to_choosing(3); cpu.a = Cursor; cpu.db = 0x80; }

/* $80A06F: `rows` rows of `width` tiles from the picture at $EA0694 + source to VRAM at Tmp1A, one below the other */
static void tile_rows(u16 width, u16 source, u16 rows)
{
    do {
        Tmp1C = width;
        do { reg16(0x2118, rom16(0xEA0694 + source)); source += 2; } while (--Tmp1C != 0);
        Tmp1A += 0x20;
        reg16(0x2116, Tmp1A);
    } while (--rows != 0);
}
NATIVE(0x80A06F, tile_rows, RTS, 0) { ASSUME(cpu.a >= 1 && cpu.a <= 0x20 && cpu.y >= 1 && cpu.y <= 0x10 && cpu.x < 0x2000); tile_rows(cpu.a, cpu.x, cpu.y); }    /* the table $80A02F: pieces of 3 rows, a few tiles wide */

/* $809FF8: in the vertical blank: each piece of the lower row whose bit is set in OptionBits is drawn (table $80A02F: VRAM address, width, where in the
 * picture). The options change by drawing other pieces. */
static void draw_options(void)
{
    Tmp1E = OptionBits;
    for (Check1 = 15; !(Check1 & 0x8000); Check1--) {
        bool wanted = Tmp1E & 1;
        Tmp1E >>= 1;
        if (!wanted) continue;
        u32 piece = 0x80A02F + Check1 * 4;
        reg16(0x2116, rom16(piece));
        Tmp1A = rom16(piece);
        tile_rows(rom8(piece + 2), rom8(piece + 3), 3);
    }
}
NATIVE(0x809FF8, draw_options, RTS, 0) { draw_options(); }

/* $80A166, $80A177: the two words of an option take turns: Tmp1A counts */
static u16 word_of(u32 table)
{
    u16 which = Tmp1A++ & 1;
    return rom16(table + which * 2);
}

/* $80A113: stereo or mono, and the language: each as four sprite texts, one above the other; the window shows one */
static void option_words(void)
{
    Tmp1A = StereoMono;
    for (u16 y = 0xBC70; y != 0xDC70; y += 0x0800) add_sprite_text(y, word_of(0x80A173));
    Tmp1A = Language;
    for (u16 y = 0xBCB0; y != 0xDCB0; y += 0x0800) add_sprite_text(y, word_of(0x80A184));
}
NATIVE(0x80A113, option_words, RTS, 0) { option_words(); }

/* ---- a file's rows in the tilemap ---- */

/* $809734, $809731 */
void point_to_file(u16 file)
{
    SavePtr = mem16(SLOT_TABLE + (u16)(file * 2));
    SavePtrBank = SRAM_BANK;
}
NATIVE(0x809734, point_to_file, RTS, X) { point_to_file(cpu.a); }             /* X is kept: the code that opens the code entry goes on with it */
NATIVE(0x809731, point_to_cursor_file, RTS, X) { point_to_file(Cursor); }

void row_of_cursor(void) { TextRow = mem16(0x80C328 + (u16)(Cursor * 2)); }
NATIVE(0x80A35A, row_of_cursor, RTS, 0) { row_of_cursor(); }
void next_row(void) { TextRow += 0x40; }
NATIVE(0x80A369, next_row, RTS, 0) { next_row(); }
NATIVE(0x80A366, next_row_twice, RTS, 0) { next_row(); next_row(); }

/* $80A188: three rows of the text for a file that is not used */
void empty_file_text(void)
{
    put_text_row(0xC36D, 0x94);
    next_row();
    put_text_row(0xC36D, 0x94);
    next_row();
    put_text_row(0xC36D, 0x94);
}
NATIVE(0x80A188, empty_file_text, RTS, 0) { empty_file_text(); }

/* $80A286: SavePtr goes on by `offset` to a name of five letters, which becomes the text at $1C97 */
static void name_from_file(u16 offset)
{
    SavePtr += offset;
    u32 name = 0xB00000 + SavePtr;
    W16(NAME_TEXT) = mem16(name);
    W16(NAME_TEXT + 2) = mem16(name + 2);
    W16(NAME_TEXT + 3) = mem16(name + 3) | 0x8000;
}
NATIVE(0x80A286, name_from_file, RTS, 0) { name_from_file(cpu.a); }

void put_name(void) { put_text_row(NAME_TEXT, 0x96); }
NATIVE(0x80A2A5, put_name, RTS, 0) { put_name(); }

/* $80A2BE: the per cent of the player's part at SavePtr */
static void put_percent(void)
{
    u16 percent = mem8(save_ptr() + PL_PERCENT);
    TextShift = TextRow;
    text_number(percent, 3, 0xA2);
    put_text_row(0xC369, 0xA8);
}
NATIVE(0x80A2BE, put_percent, RTS, 0) { put_percent(); }

/* $80A257, $80A26D: the picture of a file is moved by an HDMA table of scroll values (table $80C346: where the file's entries are): for one name, for two */
void arrows_one(void)
{
    cpu.y = Cursor;
    u16 x = mem8(0x80C346 + Cursor);
    cpu.x = x;
    W16(0xA1B0 + x) = 0xFFFA;
    W16(0xA1B5 + x) = 0xFFFA;
}
NATIVE(0x80A257, arrows_one, RTS, X | Y) { arrows_one(); }
void arrows_two(void)
{
    cpu.y = Cursor;
    u16 x = mem8(0x80C346 + Cursor);
    W16(0xA1B0 + x) = 0xFFF7;
    W16(0xA1B5 + x) = 0xFFFD;
}
NATIVE(0x80A26D, arrows_two, RTS, 0) { arrows_two(); }

/* $80A1AA: the cursor's file as text. A file whose mark or checksums are wrong is made empty in the battery memory, here. A used one also gets its
 * picture of the Kongs (spawn $24C), unless a code is being typed or the file was just erased. */
void show_file(void)
{
    row_of_cursor();
    TextAttr = 0x2400;
    if (!slot_is_valid()) put16(save_ptr(), 0);
    u32 file = save_ptr();
    FilePlayers = mem8(file + SAVE_PLAYERS);
    FileUsed = mem16(file);
    if (FileUsed == 0) { empty_file_text(); return; }
    if (!(MenuFlags & (MENU_ERASED | MENU_CODE))) {
        spawn(0x024C);
        TextAt = TILEMAP;
        u16 o = NewObject;
        OBJ_6A(o) = Cursor;
        OBJ_Y(o) = mem16(0x80C322 + (u16)(Cursor * 2));
        OBJ_5C(o) = FilePlayers;
    }
    if (FilePlayers == 0) {
        next_row();
        name_from_file(SAVE_PLAYER_1);
        put_name();
        put_percent();
        arrows_one();
        return;
    }
    name_from_file(SAVE_PLAYER_1);
    put_name();
    put_percent();
    next_row();
    next_row();
    if (FilePlayers != 2) {                     /* a team: the second name, and one per cent for both */
        name_from_file(5);
        put_name();
        put_text_row(0xC36B, 0x96);
        put_text_row(NAME_TEXT, 0x9A);
    } else {                                    /* by turns: the second player's part */
        name_from_file(SAVE_PLAYER_2 - SAVE_PLAYER_1);
        put_name();
        put_percent();
    }
    arrows_two();
}
NATIVE(0x80A1AA, show_file, RTS, 0) { show_file(); }

/* $809F4A: all three, each with the object that shows its number (spawn $262) */
static void show_all_files(void)
{
    text_to_tilemap();
    for (Cursor = 0; ; Cursor++) {
        point_to_file(Cursor);
        show_file();
        spawn_hidden(0x0262);
        OBJ_5C(NewObject) = Cursor;
        if (Cursor == 2) break;
    }
    option_names();
}
NATIVE(0x809F4A, show_all_files, RTS, 0) { show_all_files(); }

/* $80A324, $80A33F: a word of the panel; the tables hold the strings' addresses */
static void panel_word(u32 table, u16 *which, u16 *offset)
{
    put_text(rom16(table + *which), *offset);
    *offset += 0x40;
    *which += 2;
}

/* $80A2DE: the words in the panel of a new game depend on the two options (probably: so that the panel is in the language chosen) */
void panel_words(void)
{
    TextAt = TILEMAP;
    TextAttr = 0x0800;
    u16 which = StereoMono ? 2 : 0, offset = 0x061C;
    for (int i = 0; i < 3; i++) panel_word(0x80A352, &which, &offset);
    which = Language == 0 ? 0 : Language == 1 ? 2 : 4;
    offset = 0x062C;
    for (int i = 0; i < 3; i++) panel_word(0x80A337, &which, &offset);
    TextAttr = 0x2400;
}
NATIVE(0x80A2DE, panel_words, RTS, 0) { panel_words(); }

/* $80A3C3: the cursor's file is made empty; false (and "no") if it is empty already */
bool erase_file(void)
{
    point_to_file(Cursor);
    if (mem16(save_ptr()) == 0) { refuse(); return false; }
    put16(save_ptr(), 0);
    MenuFlags |= MENU_ERASED;
    return true;
}
NATIVE(0x80A3C3, erase_file, RTS, C) { cpu.c = erase_file(); }

/* $80A3F4: file CopySource is copied to the cursor's */
void copy_file(void)
{
    point_to_file(CopySource);
    Tmp1A = SavePtr;
    Tmp1C = SavePtrBank;
    point_to_file(Cursor);
    u32 from = (u32)(Tmp1C & 0xFF) << 16 | Tmp1A, to = save_ptr();
    ASSUME(CopySource < 3 && Cursor < 3);               /* both were the cursor on a file (states 8 and 9 of the menu) */
    for (int i = SAVE_SIZE - 1; i >= 0; i--) put8(to + i, mem8(from + i));
    show_file();
}
NATIVE(0x80A3F4, copy_file, RTS, 0) { copy_file(); }

/* ---- drawn each frame ---- */

/* $80A374: time of one player's part, `offset` further in the file, as sprites in the row `place`; the word at $80C378 blinks on the cursor's file */
static u16 draw_time(u16 offset, u16 place)
{
    TextShift = place;
    if (W16(0x0030) == 0) return place;
    SavePtr += offset;
    split_time_of_file();
    sprite_number(Check1, 2, 0xDD);
    sprite_number(Check2, 2, 0xC9);
    if (W16(0x002E) == Cursor && (FrameCount & 0x0020)) return 6;            /* what the number's two digits leave in Y */
    u16 attr = SpriteAttrA;
    SpriteAttrA = SpriteAttrB;
    sprite_text_z(0xC378, TextShift + 0xD5);
    SpriteAttrA = attr;
    return OamPos;
}
/* Y: what the routine happens to leave. Its caller would hand it on to a second call for a file with more than two kinds of players, which no file has. */
NATIVE(0x80A374, draw_time, RTS, Y) { cpu.y = draw_time(cpu.a, cpu.y); }

/* $80A0BB: a file's times: one in the middle of its strip, or two for a game by turns */
static void draw_file_times(u16 file, u16 place)
{
    W16(0x0030) = 0;
    W16(0x0032) = 0;
    SavePtr = file;
    W16(0x0034) = place;
    u32 at = save_ptr();
    W16(0x0032) = mem8(at + SAVE_PLAYERS);              /* $80A0D7 */
    W16(0x0030) = mem16(at);
    bool two = W16(0x0030) != 0 && W16(0x0032) == 2;
    ASSUME(W16(0x0030) == 0 || W16(0x0032) <= 2);       /* show_file() has made every file empty that is not 0-2 players */
    if (two) W16(0x0034) -= 0x0800;
    draw_time(SAVE_PLAYER_1, W16(0x0034));
    if (two) {                                          /* $80A0FA */
        W16(0x0034) += 0x1000;
        draw_time(SAVE_PLAYER_2 - SAVE_PLAYER_1, W16(0x0034));
    }
}
NATIVE(0x80A0BB, draw_file_times, RTS, 0)
{
    ASSUME(cpu.a >= 0x6000 && cpu.a <= 0x6800 - SAVE_SIZE);      /* a file of the battery memory: draw_times() gives the three addresses. Lower in bank $B0 are the registers, read as words by the original */
    draw_file_times(cpu.a, cpu.y);
}

/* $80A08F */
static void draw_times(void)
{
    text_to_tilemap();
    SavePtrBank = SRAM_BANK;
    W16(0x002E) = 0;
    draw_file_times(0x6062, 0x3800);
    W16(0x002E)++;
    draw_file_times(0x62EC, 0x6800);
    W16(0x002E)++;
    draw_file_times(0x6576, 0x9800);
}
NATIVE(0x80A08F, draw_times, RTS, 0) { draw_times(); cpu.db = 0x80; }

/* $80A608: five sprites under the name that is being typed (table $80A644: where, for each file) */
static void draw_name_line(void)
{
    ASSUME(OamPos >= OAM_BUFFER && OamPos + 20 <= OAM_BUFFER_END);
    Tmp1C = TwoPlayerMode ? NameCursorY : 0x0500;
    Tmp1A = mem16(0x80A644 + (u16)(Cursor * 2));
    for (int i = 0; i < 5; i++) {
        W16(OamPos) = Tmp1A + Tmp1C;
        W16(OamPos + 2) = 0x31FF;
        OamPos += 4;
        Tmp1A += 8;
    }
}
NATIVE(0x80A608, draw_name_line, RTS, 0) { draw_name_line(); }

/* ---- the screen ---- */

/* $809E3B: six HDMA channels and their tables at $7EA15A: colour mathematics for each strip, the window, scroll values. The scroll tables come from $80C290. */
static void start_hdma(void)
{
    static const struct { u16 mode, table; } channel[6] = { { 0x3100, 0xA15A }, { 0x3000, 0xA17A }, { 0x0D03, 0xA18A }, { 0x1103, 0xA1AE }, { 0x2C00, 0xA1E1 }, { 0x3200, 0xA1F2 } };
    for (int i = 0; i < 6; i++) {
        u16 r = 0x4310 + 0x10 * i;
        reg16(r, channel[i].mode);
        reg16(r + 2, channel[i].table);
        reg8(r + 4, 0x7E);
        reg8(r + 7, 0x7E);
    }
    W16(HDMA + 0) = 0xD528;
    W16(HDMA + 2) = 0xD530;
    W16(HDMA + 4) = 0xD530;
    W16(HDMA + 6) = 0xD530;
    W16(HDMA + 8) = 0xD50C;
    W16(HDMA + 10) = 0x9508;
    W16(HDMA + 12) = 0xD501;
    W16(HDMA + 14) = 0x0000;
    W16(0xA17A) = 0x007F;
    W16(0xA17C) = 0x0045;
    W16(0xA17E) = 0x2008;
    W16(0xA180) = 0x0001;
    W16(0xA182) = 0x0000;
    for (int i = 0; i < 0x8A; i += 2) W16(0xA18A + i) = rom16(0x80C290 + i);
    DmaAndHdma = 0x7E01;
}
NATIVE(0x809E3B, start_hdma, RTS, 0) { start_hdma(); }

/* $809489: the mode that makes the file menu */
static void file_menu_begins(void)
{
    start_screen();
    bool song_plays = GameFlags2 & 0x0020;
    GameFlags2 &= ~0x0020;
    if (!song_plays) play_song(0x22);
    W8(0x0432) = SRAM8(SRAM_STEREO) == 1 ? 1 : 0;
    new_game_variables();
    W16(0x00B4) = (take_palette(0x0F) | 0x3000) + 0x01C0;
    W16(0x06D8) = 1;
    load_tiles(0x21);
    load_registers(0x1F);
    upload_font();
    load_palette(0x2F, 0, 0x20);
    unpack_menu_texts();
    start_hdma();
    light_row(SaveSlot);
    SpriteTextEnd = SPRITE_TEXTS;
    clear_memory(TILEMAP, 0x7E, 0x0800);
    headline(0x0C);
    OptionBits = 0x5820;
    spawn_hidden(0x024E);                               /* the object that reads the buttons: c/menu_file_obj.c */
    W16(0x0740) = 1;
    W16(0x0742) = 1;
    SpriteAttrA = take_palette(0xC6) | 0x1000;
    SpriteAttrB = take_palette(0xC7) | 0x3000;
    show_all_files();
    option_words();
    W16(0x0740) = 0;
    W16(0x0742) = 0;
    Cursor = SaveSlot;
    reset_menu();
    lock_pad(0x20);
    PlayersTurn = 0;
    send_palette();
    send_palette();
    send_palette();
    send_palette();
    set_brightness(0x0200);
    next_mode(0x9586, 0x80);
}
NATIVE(0x809489, file_menu_begins, LEAVE, A | X) { cpu.db = 0x80; file_menu_begins(); }

/* what follows the menu when the picture has gone dark */
static void leave_menu(void)
{
    GameFlags &= ~0x0001;
    u16 flags = MenuFlags;
    if (flags & MENU_TO_MUSIC) {                        /* the code for it was typed */
        MenuFlags &= ~MENU_TO_MUSIC;
        W16(0x06A3) &= ~0x0002;
        W16(0x00BA) = 1;
        next_mode(0xB593, 0x80);
    } else if (flags & MENU_TO_TITLE) {                 /* nobody pressed anything for a minute */
        MenuFlags &= ~MENU_TO_TITLE;
        W16(0x00BA) = 0;
        W16(0x06A3) &= ~0x0002;
        next_mode(0x84D6, 0xB2);
    } else if (flags & MENU_TO_TOTALS) {                /* left on a used file: what it has collected */
        MenuFlags &= ~MENU_TO_TOTALS;
        SaveSlot = Cursor;
        read_slot();
        PlayersTurn = 0;
        TwoPlayerMode = W16(SAVE_COPY + SAVE_PLAYERS) & 3;
        unpack_game();
        swap_players();
        unpack_game();
        swap_players();
        next_mode(0xAE3E, 0x80);
    } else if (flags & MENU_TO_MAP) {                   /* a new game: it is saved at once */
        save_both_players();
        go_to_map();
    } else {                                            /* a used file */
        read_slot();
        start_game();
    }
}

/* $809586: the menu's frame */
static void file_menu_frame(void)
{
    reg16(0x420B, DmaAndHdma);
    send_uploads();
    send_palette();
    reg16(0x2116, 0x7C00);                              /* the tilemap buffer goes to VRAM, all but its last 256 bytes */
    reg16(0x4302, TILEMAP);
    reg16(0x4308, TILEMAP);
    reg16(0x4305, 0x0700);
    reg16(0x4300, 0x1801);
    reg8(0x4304, 0x7E);
    reg8(0x420B, 1);
    draw_options();
    reg8(0x2100, Brightness);
    W16(0x1560) = 0;
    W16(0x155E) = 0;
    next_random();
    if (!(MenuFlags & MENU_LOCKED)) read_pads();
    if (!(MenuFlags & (MENU_BUSY | MENU_CODE))) {
        if (PadHeld) W16(0x00F4) = 0;
        if (W16(0x00F4) >= 0x0E10) { leave_fading(); MenuFlags |= MENU_TO_TITLE; }
    }
    begin_sprites();
    run_objects();
    if (Blink != 0) {
        bool blinks = (Blink & 0x8000) || --Blink != 0;
        if (blinks && (FrameCount & 0x0008)) dim_row(Cursor); else light_file_row(Cursor);
    }
    draw_texts();
    draw_all_objects();
    draw_times();
    if ((MenuFlags & MENU_NAME) && NamePos < 5) draw_name_line();
    if (!(MenuFlags & MENU_PANEL)) draw_sprite_texts();
    hide_unused_sprites_far();
    if (!fade_is_over()) {
        if (LockTime != 0 && --LockTime == 0) MenuFlags &= ~MENU_LOCKED;
        end_frame();
        return;
    }
    leave_menu();
}
NATIVE(0x809586, file_menu_frame, LEAVE, 0) { ASSUME(objects_have_their_routines()); file_menu_frame(); }       /* A and X count only where it ends in next_mode(): whole plays compare that (tools/playcheck.py) */
