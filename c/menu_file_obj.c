/* The file menu's objects: the one that reads the buttons (type $1A4), the name entry ($1A8), the panel of a new game and the pictures of the
 * used files ($330), the files' numbers ($1B0), the hand ($068). docs/menu.md */
#include "menu.h"
#include "menu_screen.h"
#include "engine.h"

static void new_game_variables(void)     { original(0x808411, RTL); }
#define MENU_OBJECT ASSUME(cpu.y == CurObject && is_object(CurObject))       /* the loop ($BBB8CE) enters a type's routine with the object in Y */
static u16 state_index(int count)
{
    ASSUME(!(cpu.x & 1) && cpu.x < 2 * count);          /* the loop gives X = state * 2; the states are set here, from the tables' range */
    return cpu.x >> 1;
}
static bool file_is_used(void) { return mem16(save_ptr()) != 0; }

/* ================= type $1A4: the menu itself ================= */

/* $809A43: the buttons that open the entry of a code, one after the other (table $809AA7, ends with 0); any other button starts it again.
 * When it is complete the name entry begins, for a code. Returns what it leaves in Y, which the caller goes on using (it is not the object any more). */
static u16 code_buttons(u16 y)
{
    u16 step = CodeStep, pad = Pad1New;
    if (pad == 0) return y;
    ASSUME(step <= 0x12 && !(step & 1));                /* counted here, within the table */
    if (pad != rom16(0x809AA7 + step)) { CodeStep = 0; return y; }
    CodeStep += 2;
    if (rom16(0x809AA9 + step) != 0) return y;
    CodeStep = 0;
    OBJ_STATE(CurObject) = 14;
    MenuFlags |= MENU_NAME;
    spawn_hidden(0x0250);
    TextAttr = 0x2400;
    new_headline(0x0E);
    MenuFlags |= MENU_CODE;
    point_to_file(Cursor);
    if (!file_is_used()) { TwoPlayerMode = 0; arrows_one(); return Cursor; }
    TwoPlayerMode = mem8(save_ptr() + SAVE_PLAYERS);
    return 5;
}

/* $809C9F, state 0: the cursor. Up and down through the files and to the lower row, left and right there; B, A or Start chooses: the next state
 * comes from the table $809DA7 by cursor and task. On the two options up and down turn the word. Left on a used file shows what it has. */
static void menu_chooses(u16 o)
{
    u16 y = o;
    if (MenuTask == 0 && Cursor < 3) y = code_buttons(y);
    MenuFlags &= ~MENU_BUSY;
    u16 pad = PadNew, cursor = Cursor;
    if (pad & PAD_UP) {
        if (cursor == 0) return;
        if ((s16)(cursor - 5) >= 0) { OBJ_STATE(y) = cursor; return; }
        dim_row(cursor);
        cursor--;
        if (cursor >= 3) cursor = 2;
        Cursor = cursor;
        light_row(cursor);
        queue_effect(0x0565);
        return;
    }
    if (pad & PAD_DOWN) {
        if ((s16)(cursor - 5) >= 0) { OBJ_STATE(y) = cursor + 7; return; }
        if (cursor >= CursorMax) {                      /* below the last file while one is asked for: copy or erase is given up */
            if (MenuTask == 0) return;
            OBJ_STATE(o) = 0;
            back_to_choosing(2);
            Cursor = 3;
            option_window(3);
            return;
        }
        dim_row(cursor);
        Cursor = ++cursor;
        if (cursor == 3) { option_window(3); return; }
        light_row(cursor);
        queue_effect(0x0565);
        return;
    }
    if (pad & (PAD_B | PAD_START | PAD_SELECT | PAD_A)) {
        if ((s16)(cursor - 5) < 0) { OBJ_STATE(y) = mem8(0x809DA7 + (u16)(cursor + MenuTask)); return; }
        pad = cursor;                                   /* quirk: on the two options the original goes on testing the cursor's number for left and right: nothing happens */
    }
    if (cursor >= 3) {
        if (pad & PAD_RIGHT) {
            if (cursor >= 6) return;
            option_window(++Cursor);
        } else if (pad & PAD_LEFT) {
            if (cursor < 4) return;
            option_window(--Cursor);
        }
        return;
    }
    if (MenuTask != 0 || !(pad & PAD_LEFT)) return;
    point_to_file(cursor);
    if (!file_is_used()) return;
    MenuFlags |= MENU_LOCKED | MENU_TO_TOTALS;
    set_brightness(0x820F);
}

/* $809884, state 2: the panel of a new game: its three entries are objects (spawn $24C, state 2); left and right turn it, B, A or Start takes one
 * and starts the name entry (spawn $250) */
static void menu_panel(void)
{
    bool is_up = MenuFlags & MENU_PANEL;
    MenuFlags |= MENU_PANEL;
    if (!is_up) {
        spawn_no_slot(0x0252);
        MenuTask = 0;
        W16(0x1CA8) = take_palette(0xCA);
        W16(0x1CAC) = take_palette(0xCB);
        Blink = 0x1E;
        MenuCount = 2;
        do {
            spawn(0x024C);
            u16 entry = NewObject;
            W16(0x1CAA) = OBJ_ATTR(entry) & 0x0E00;
            W16(0x1CA6) = OBJ_VISIBLE(entry) & 0x0E00;
            OBJ_Y(entry) = mem16(0x80C322 + (u16)(Cursor * 2));
            OBJ_5C(entry) = OBJ_6A(entry) = MenuCount;
            OBJ_X(entry) = 0x0120;
            OBJ_STATE(entry) = 2;
        } while (!(--MenuCount & 0x8000));
        panel_words();
    }
    if (MenuFlags & MENU_LOCKED) return;
    u16 pad = Pad1New;
    if (pad & PAD_LEFT) {
        u16 c = PanelChoice - 1;
        if (c & 0x8000) c = 2;
        PanelChoice = MenuTask = c;
    } else if (pad & PAD_RIGHT) {
        u16 c = PanelChoice + 1;
        if (c >= 3) c = 0;
        PanelChoice = MenuTask = c;
    } else if (pad & (PAD_B | PAD_START | PAD_A)) {
        OBJ_STATE(CurObject)++;
        MenuFlags |= MENU_NAME;
        spawn_hidden(0x0250);
        TwoPlayerMode = PanelChoice;
    }
}

/* $809857, state 1: a file was chosen. A used one: its picture takes over (MENU_CHOSEN) and the menu ends. An empty one: the panel. */
static void menu_file_chosen(u16 o)
{
    SaveSlot = Cursor;
    point_to_file(Cursor);
    if (file_is_used()) {
        MenuFlags |= MENU_LOCKED | MENU_CHOSEN;
        dim_row(Cursor);
        return;
    }
    queue_effect(0x0666);
    OBJ_STATE(o)++;
    new_headline(0x16);
    menu_panel();
}

/* $8099C5: the word typed, looked up in the table of codes at $809A02: five letters and a word for each. true: it is one, and `value` is its word. */
static bool find_code(u16 *value)
{
    Tmp1A = 0;
    Tmp1C = 0;
    for (;;) {
        u16 code = Tmp1A;
        bool same = true;
        for (int i = 0; i < 4 && same; i++) same = W16(NAME_TEXT + i) == mem16(0x809A02 + code + i);
        if (same) {
            queue_effect(0x0705);
            *value = mem16(0x809A02 + code + 5);
            return true;
        }
        Tmp1A += 7;
        Tmp1C++;
        if (mem16(0x809A02 + Tmp1A) == 0) break;
    }
    refuse();
    return false;
}
NATIVE(0x8099C5, find_code, RTS, A | C | Z)
{
    u16 v, flags = MenuFlags;
    cpu.c = find_code(&v);
    if (cpu.c) { cpu.a = v; cpu.z = v == 0; }
    else { cpu.a = MENU_LOCKED; cpu.z = !(flags & MENU_LOCKED); }       /* what lock_pad() leaves */
}

/* $80996E, state 15: the code was typed. 0: the music test. $FFFF: the best times are set back. $FFFE: the two upper flags are cleared. Any other
 * word is flags for ModeFlags. Then the menu is as before. */
static void menu_code_typed(u16 o)
{
    OBJ_STATE(o) = 0;
    u16 code;
    if (find_code(&code)) {
        if (code == 0) {
            leave_fading();
            MenuFlags |= MENU_LOCKED | MENU_TO_MUSIC;
            return;
        }
        if (code == 0xFFFF) reset_times();
        else if (code == 0xFFFE) ModeFlags &= ~0xC000;
        else set_mode_flags(code);
    }
    back_to_choosing(3);
    light_row(Cursor);
    point_to_file(Cursor);
    empty_file_text();
    show_file();
    MenuFlags &= ~MENU_CODE;
}

/* $809C77, $809C8B: a sprite text of an option goes up or down a pixel, round its window ($B8-$D7) */
static void word_up(u16 entry)
{
    u8 y = W8(entry + 1) - 1;
    if (y < 0xB8) y = W8(0x001A);
    W8(entry + 1) = y;
}
NATIVE(0x809C77, word_up, RTS, X | Y) { ASSUME(cpu.x < 0x1F00); word_up(cpu.x); cpu.x += 4; }
static void word_down(u16 entry)
{
    u8 y = W8(entry + 1) + 1;
    if (y >= W8(0x001A)) y = 0xB7;
    W8(entry + 1) = y;
}
NATIVE(0x809C8B, word_down, RTS, X | Y) { ASSUME(cpu.x < 0x1F00); word_down(cpu.x); cpu.x += 4; }

/* $809ACE, $809B38, $809BA2, $809C0A (states 5, 12, 6, 13): an option turns to its other word in 8 frames: the four sprite texts move, and the
 * pieces of the frame around it are drawn anew (a bit that walks through its six bits of OptionBits). Then the option changes, also in the battery memory. */
static void menu_turns_option(u16 o, bool language, bool down)
{
    Tmp1A = 0x00D7;
    if (MenuCount == 0) { queue_effect(0x0666); MenuCount = 8; }
    u16 mask = language ? 0x003F : 0x0FC0;
    Tmp1C = OptionBits & mask;
    OptionBits &= ~mask & 0x0FFF;
    for (int i = 0; i < 4; i++) {
        u16 entry = SPRITE_TEXTS + (language ? 0x10 : 0) + 4 * i;
        if (down) word_down(entry); else word_up(entry);
    }
    if (!down) {
        bool out = Tmp1C & 1;
        Tmp1C >>= 1;
        if (language ? out : (Tmp1C & 0x0020) != 0) Tmp1C = language ? 0x0020 : 0x0800;
    } else {
        Tmp1C <<= 1;
        if (Tmp1C & (language ? 0x0040 : 0x1000)) Tmp1C = language ? 0x0001 : 0x0040;
    }
    OptionBits |= Tmp1C;
    if (--MenuCount != 0) return;
    lock_pad(6);
    OBJ_STATE(o) = 0;
    if (language) {
        Language ^= 1;
        SRAM8(SRAM_LANGUAGE) = Language;
        unpack_menu_texts();
        new_headline(0x0C);
    } else {
        StereoMono ^= 1;
        SRAM8(SRAM_STEREO) = StereoMono;
    }
}

/* $809782, state 7: "copy" was chosen: which file? */
static void menu_copy(u16 o)
{
    MenuTask = 10;
    Cursor = 0;
    CursorMax = 2;
    Blink = 0xFFFF;
    OBJ_STATE(o) = 0;
    queue_effect(0x0666);
    OptionBits ^= 0xC000;
    TextAttr = 0x1000;
    copy_names();
    new_headline(0x1A);
}

/* $8097B9, state 8: the file to copy; it must be used */
static void menu_copy_from(u16 o)
{
    OBJ_STATE(o) = 0;
    point_to_file(Cursor);
    if (!file_is_used()) { refuse(); return; }
    CopySource = Cursor;
    MenuTask = 13;
    queue_effect(0x0666);
    new_headline(0x1C);
}

/* $8097E3, state 9: where to; it must be empty */
static void menu_copy_to(u16 o)
{
    OBJ_STATE(o) = 0;
    point_to_file(Cursor);
    if (file_is_used()) { refuse(); return; }
    copy_file();
    back_to_choosing(3);
    light_row(Cursor);
    play_effect_if_free(0x0666);
}

/* $809804, state 10: "erase" was chosen */
static void menu_erase(u16 o)
{
    MenuTask = 7;
    Cursor = 0;
    CursorMax = 2;
    Blink = 0xFFFF;
    OBJ_STATE(o) = 0;
    OptionBits ^= 0x3000;
    TextAttr = 0x1000;
    erase_names();
    queue_effect(0x0666);
    new_headline(0x18);
}

/* $80983B, state 11: the file to erase */
static void menu_erase_file(u16 o)
{
    OBJ_STATE(o) = 0;
    if (!erase_file()) return;
    back_to_choosing(3);
    light_row(Cursor);
    point_to_file(Cursor);
    show_file();
    play_effect_if_free(0x0666);
}

/* $80974E */
static void file_menu(u16 state)
{
    u16 o = CurObject;
    MenuFlags |= MENU_BUSY;
    if (MenuFlags & MENU_LOCKED) return;
    switch (state) {
    case 0: menu_chooses(o); break;
    case 1: menu_file_chosen(o); break;
    case 2: menu_panel(); break;
    case 3: if (MenuFlags & MENU_NAME_DONE) { MenuFlags &= ~MENU_NAME_DONE; OBJ_STATE(o)++; } break;           /* $809947: the name entry runs */
    case 4: MenuFlags |= MENU_LOCKED | MENU_TO_MAP | MENU_CHOSEN; PlayersTurn = 0; WhoLeads = 1; break;        /* $809ABD: the names are there */
    case 5: menu_turns_option(o, false, false); break;
    case 6: menu_turns_option(o, true, false); break;
    case 7: menu_copy(o); break;
    case 8: menu_copy_from(o); break;
    case 9: menu_copy_to(o); break;
    case 10: menu_erase(o); break;
    case 11: menu_erase_file(o); break;
    case 12: menu_turns_option(o, false, true); break;
    case 13: menu_turns_option(o, true, true); break;
    case 14:                                            /* $809953: a code is being typed */
        if (MenuFlags & MENU_NAME_DONE) {
            MenuFlags &= ~MENU_NAME_DONE;
            OBJ_STATE(o)++;
            W16(NAME_TEXT + 4) = (W16(NAME_TEXT + 4) & 0x00FF) | 0xA000;
            put_name();
        }
        break;
    case 15: menu_code_typed(o); break;
    }
}
NATIVE(0x80974E, file_menu, OBJ, 0) { MENU_OBJECT; file_menu(state_index(16)); }

/* ================= type $1A8: the entry of a name, or of a code ================= */

/* $80AC66: one letter, the first of the alphabet; behind the fifth stands END ($27) */
static void first_letter(void)
{
    W16(NAME_LETTERS + 2) = 0;
    W16(NAME_LETTERS + 4) = 0x2700;
    W16(NAME_LETTERS) = 1;
}
NATIVE(0x80AC66, first_letter, RTS, 0) { first_letter(); }

/* $80B28E: RepeatPad holds the buttons that repeat; it comes back with those that count now: at once, after 16 frames, then every third */
void auto_repeat(void)
{
    if (!(PadHeld & RepeatPad)) { RepeatPad = 0; return; }
    u16 pressed = PadNew & RepeatPad;
    if (pressed) { RepeatPad = pressed; RepeatWait = 0x10; return; }
    if (RepeatWait != 0) { RepeatWait--; RepeatPad = 0; return; }
    RepeatWait = 2;
    RepeatPad &= PadHeld;
}
NATIVE(0x80B28E, auto_repeat, RTS, 0) { auto_repeat(); }

/* $80AC76: the letters' numbers become text (table $80C650; 0 = a space) */
static void letters_to_text(void)
{
    for (int i = 5; i >= 0; i--) {
        u8 letter = mem8(0x80C650 + W8(NAME_LETTERS + i));
        W8(NAME_TEXT + i) = letter ? letter : 0x20;
    }
    if (W8(0x1C91) != 5) W8(NAME_TEXT + 5) = 0x20;
    W8(NAME_TEXT + 6) = 0;
}
NATIVE(0x80AC76, letters_to_text, RTS, 0) { letters_to_text(); }

/* $80AC9C: while no button is held the letter being chosen blinks; a space blinks as a star */
static void blink_letter(void)
{
    if (PadHeld != 0 || (FrameCount & 0x0008)) return;
    u16 at = NAME_TEXT + (NamePos & 0xFF);
    W8(at) = W8(at) == 0x20 ? 0x2A : 0x20;
}
NATIVE(0x80AC9C, blink_letter, RTS, 0) { blink_letter(); }

/* $80AD92: the name is complete */
static void name_is_done(void)
{
    W16(NAME_LETTERS + NamePos) = 0x0027;
    W16(NAME_TEXT + NamePos) = 0x0020;
    NameCursorY = 0x0A00;
    MenuFlags &= ~MENU_NAME;
    OBJ_STATE(CurObject)++;
}

/* $80ACBE: up or right the next letter, down or left the one before; B or A takes it and goes on to the next place. Letter $26 is the arrow back,
 * $27 is END. Start ends the name, too. On the sixth place there are only those two. */
static void name_buttons(void)
{
    u16 pos = NamePos;
    ASSUME(pos <= 5);                                   /* counted here, 0-5 */
    if (pos == 5 && (RepeatPad & 0x0F00)) { W16(NAME_LETTERS + 5) ^= 1; return; }
    if (RepeatPad & (PAD_UP | PAD_RIGHT)) {
        u8 letter = W8(NAME_LETTERS + pos) + 1;
        if (letter >= NameLimit) letter = 1;
        W8(NAME_LETTERS + pos) = letter;
        queue_effect(0x0565);
        return;
    }
    if (RepeatPad & (PAD_DOWN | PAD_LEFT)) {
        u8 letter = W8(NAME_LETTERS + pos);
        if (letter != 0) {
            if (--letter == 0) letter = NameLimit - 1;
            W8(NAME_LETTERS + pos) = letter;
        }
        queue_effect(0x0565);
        return;
    }
    u16 pad = PadNew;
    if (pad & (PAD_B | PAD_A)) {
        u8 letter = W8(NAME_LETTERS + pos);
        if (letter == 0x26) {                           /* $80AD67: back */
            s8 before = W8(0x1C91) - 1;
            if (before >= 0) {
                W8(0x1C91) = before;
                if (before != 4) W8(NAME_LETTERS + pos) = 0;
            }
        } else if (letter == 0x27) {
            name_is_done();
        } else {
            if (pos + 1 >= 6) { name_is_done(); return; }
            if (pos + 1 >= 5) W8(NAME_LETTERS + 5) = 0x27;
            NamePos = ++pos;
            if (W8(NAME_LETTERS + pos) == 0) W8(NAME_LETTERS + pos) = W8(NAME_LETTERS + pos - 1);
        }
        queue_effect(0x0666);
        return;
    }
    if (pad & PAD_START) name_is_done();
    else if (pad & PAD_LEFT) NamePos--;                 /* never: left repeats, and was taken above */
}
NATIVE(0x80ACBE, name_buttons, RTS, 0) { ASSUME(is_object(CurObject)); name_buttons(); }

/* $80ADB2: the name goes to the player's five letters (`which`: 0 or 5), its last letter with bit 7; and it is drawn */
static void name_to_player(u16 which)
{
    ASSUME(NamePos <= 5);                               /* counted by name_buttons() */
    W16(PLAYER_NAME + which) = W16(NAME_TEXT);
    W16(PLAYER_NAME + 1 + which) = W16(NAME_TEXT + 1);
    W16(PLAYER_NAME + 3 + which) = W16(NAME_TEXT + 3);
    u16 last = which + NamePos;
    if (last != 0) W16(PLAYER_NAME - 1 + last) |= 0x0080;
    W8(NAME_TEXT + 5) = 0xA0;
    text_to_tilemap();
    put_name();
}
NATIVE(0x80ADB2, name_to_player, RTS, Y) { ASSUME(cpu.x <= 5 && NamePos <= 5); name_to_player(cpu.x); cpu.y = CurObject; }

/* a name without letters becomes that of the Kong (the two words are in the code) */
static void default_name(u16 a, u16 b, u16 c)
{
    if (W16(NAME_LETTERS) != 0x0027) return;
    W16(NAME_TEXT) = a;
    W16(NAME_TEXT + 2) = b;
    W16(NAME_TEXT + 4) = c;
}

/* $80AB50, state 0 */
static void name_begins(u16 o)
{
    OBJ_STATE(o)++;
    PadNew = 0;
    row_of_cursor();
    if (TwoPlayerMode == 0) next_row();
    W16(0x1C9E) = Language == 2 ? 0x29 : 0x28;
    first_letter();
    NamePos = 0;
    NameCursorY = 0;
    MenuTask = 3;
}

/* $80AB82, $80ABFE, states 1 and 3 */
static void name_is_typed(void)
{
    RepeatPad = 0x0F00;
    auto_repeat();
    letters_to_text();
    blink_letter();
    put_text_z(NAME_TEXT, 0x96 + TextRow);
    name_buttons();
}

/* $80AB98, state 2: the first name is there. A code ends here; a game of two asks for the second name. The game's variables are set to those of a new game. */
static void first_name_done(void)
{
    new_game_variables();
    if (!(MenuFlags & MENU_CODE)) {
        default_name(0x4944, 0x4958, 0x00C5);
        name_to_player(0);
        if (TwoPlayerMode != 0) {
            queue_effect(0x0666);
            OBJ_STATE(CurObject)++;
            first_letter();
            NamePos = 0;
            MenuFlags |= MENU_NAME;
            next_row();
            next_row();
            PlayersTurn = 1;
            WhoLeads = 2;
            new_headline(0x12);
            return;
        }
    }
    MenuFlags |= MENU_NAME_DONE;
    remove_object();
}

/* $80AC14, state 4: the second name. In a game by turns the second player gets his own new game. */
static void second_name_done(void)
{
    PlayersTurn = 0;
    WhoLeads = 1;
    if (TwoPlayerMode != 2) {
        default_name(0x494B, 0x4444, 0x00D9);
        name_to_player(5);
    } else {
        swap_players();
        new_game_variables();
        default_name(0x494B, 0x4444, 0x00D9);
        name_to_player(0);
        swap_players();
    }
    MenuFlags |= MENU_NAME_DONE;
    remove_object();
}

/* $80AB38 */
static void name_entry(u16 state)
{
    if (MenuFlags & MENU_LOCKED) return;
    switch (state) {
    case 0: name_begins(CurObject); break;
    case 1: case 3: name_is_typed(); break;
    case 2: first_name_done(); break;
    case 4: second_name_done(); break;
    }
}
NATIVE(0x80AB38, name_entry, OBJ, 0) { MENU_OBJECT; name_entry(state_index(5)); }

/* ================= type $1B0: the number of a file ================= */

/* $80A7EB: a sprite beside its file; with the picture of the file that was chosen it moves away */
static void file_number(u16 state)
{
    u16 o = CurObject;
    if (state == 0) {
        OBJ_STATE(o)++;
        ASSUME(OBJ_5C(o) < 3);                          /* show_all_files() gives each its file */
        OBJ_Y(o) = 0x1C + 0x30 * (OBJ_5C(o) + 1);
    }
    u16 chosen = ChosenPanel;
    if (chosen != 0) {
        ASSUME(is_object(chosen));
        if (OBJ_6A(chosen) == OBJ_5C(o)) { OBJ_X(o) = OBJ_X(chosen); OBJ_Y(o) = OBJ_Y(chosen); }
    }
    Tmp1A = (OBJ_5C(o) + 0x6F) | SpriteAttrA | 0x3000;
    ASSUME(OamPos >= OAM_BUFFER && OamPos < OAM_BUFFER_END);
    u8 x = OBJ_X(o) - 0x30;
    u8 y = ((OBJ_X(o) >> 8) | OBJ_Y(o)) - 0x16;
    W16(OamPos) = y << 8 | x;
    W16(OamPos + 2) = Tmp1A;
    OamPos += 4;
}
NATIVE(0x80A7EB, file_number, OBJ, 0) { MENU_OBJECT; file_number(state_index(2)); }

/* ================= type $330: the picture of a used file, and the three entries of the panel ================= */

#define PanelHere(o)  OBJ_5E(o)        /* the three places of the panel's round: here, ... */
#define PanelNext(o)  OBJ_4C(o)
#define PanelLast(o)  OBJ_4E(o)
#define PanelTime(o)  OBJ_62(o)
#define PanelFile(o)  OBJ_6A(o)        /* the file of a picture; of an entry of the panel: which entry */

/* $80AB28 */
static void picture_begins(u16 o)
{
    OBJ_STATE(o)++;
    OBJ_FRAME(o) += OBJ_5C(o) * 5;
}
NATIVE(0x80AB28, picture_begins, RTS, X | Y) { ASSUME(cpu.y < 0x1F00); picture_begins(cpu.y); cpu.x = cpu.y; }

/* $80A9A9, $80A9BA */
static void turn_left(u16 o)  { Tmp1A = PanelHere(o); PanelHere(o) = PanelNext(o); PanelNext(o) = PanelLast(o); PanelLast(o) = Tmp1A; }
static void turn_right(u16 o) { Tmp1A = PanelLast(o); PanelLast(o) = PanelNext(o); PanelNext(o) = PanelHere(o); PanelHere(o) = Tmp1A; }
NATIVE(0x80A9A9, panel_turns_left, RTS, X | Y) { ASSUME(cpu.x < 0x1F00); turn_left(cpu.x); }
NATIVE(0x80A9BA, panel_turns_right, RTS, X) { ASSUME(cpu.x < 0x1F00); turn_right(cpu.x); }

/* $80A9CB, $80A9EC: the palettes of an entry that is not the choice, and of the one that is */
static void entry_colours(u16 o, u16 palette, u16 palette_2)
{
    OBJ_ATTR(o) = (OBJ_ATTR(o) & ~0x0E00) | (palette & 0x0E00);
    Tmp1A = (palette_2 & 0x0E00) | 0x8002;
    OBJ_VISIBLE(o) = (OBJ_VISIBLE(o) & 0x4000) | (Tmp1A & ~0x4000);
}
NATIVE(0x80A9CB, entry_is_dim, RTS, X) { ASSUME(cpu.x < 0x1F00); entry_colours(cpu.x, W16(0x1CAC), W16(0x1CA8)); }
NATIVE(0x80A9EC, entry_is_lit, RTS, X) { ASSUME(cpu.x < 0x1F00); entry_colours(cpu.x, W16(0x1CAA), W16(0x1CA6)); }

/* $80AA89, $80AAC7: the strip of the chosen file opens, a line each frame, and closes: entries of the scroll and window tables (tables $80C343, $80C346:
 * where each file has them). Leaves what the original leaves in X and Y. */
static void move_strip(u16 o, s16 by, u16 *x, u16 *y)
{
    u16 file = PanelFile(o);
    u16 a = mem8(0x80C343 + file);
    W16(0xA18C + a) += by;
    u16 b = mem8(0x80C346 + file);
    W16(0xA1B0 + b) += by;
    W16(0xA1B5 + b) += by;
    W16(0xA1AD + b) -= by;
    W16(0xA1B2 + b) += by;
    *x = b;
    *y = file;
}
/* $80AB05: every fourth frame; X and Y are what the code before left */
static void move_strip_more(u16 x, u16 y)
{
    W16(0xA1AE + x)--;
    W16(0xA1B3 + x)--;
    W16(0xA18A + mem8(0x80C343 + y))--;
}

/* state 1, $80A862: the picture of a used file waits to be chosen, or erased */
static void picture_waits(u16 o)
{
    if (PanelFile(o) != Cursor) return;
    ASSUME((MenuFlags & (MENU_ERASED | MENU_CHOSEN)) != (MENU_ERASED | MENU_CHOSEN));       /* erasing ends in choosing again, and the file is empty then */
    if (MenuFlags & MENU_ERASED) { MenuFlags &= ~MENU_ERASED; remove_object(); }
    if (MenuFlags & MENU_CHOSEN) {
        MenuFlags &= ~MENU_CHOSEN;
        dim_row(Cursor);
        PanelTime(o) = 0x15;
        ChosenPanel = o;
        OBJ_STATE(o) = 6;
        FrameCount = 0;
        MenuFlags |= MENU_REDRAW;
        queue_effect(0x0769);
    }
}

/* states 4 and 5, $80A914, $80A922: an entry of the panel slides to its place (movement program $12), then waits for left, right or the choice */
static void entry_waits(u16 o)
{
    if (MenuFlags & MENU_NAME) {                        /* chosen: the entry becomes the picture of the new file, the others go */
        if (PanelChoice != PanelFile(o)) { remove_object(); return; }
        TwoPlayerMode = PanelChoice;
        OBJ_STATE(o) = 1;
        PanelFile(o) = Cursor;
        if (PanelChoice == 0) arrows_one(); else arrows_two();
        new_headline(PanelChoice == 0 ? 0x14 : 0x10);
        queue_effect(0x0666);
        return;
    }
    u16 pad = Pad1New;
    if (pad & PAD_LEFT) {
        turn_left(o);
        OBJ_STATE(o) = 3;
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0x0400;
        NamePos = 0x00A0;
    } else if (pad & PAD_RIGHT) {
        turn_right(o);
        OBJ_STATE(o) = 3;
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0xFC00;
        NamePos = 0x0040;
    }
}
static void entry_slides(u16 o)
{
    cpu.a = 0x0012;
    original(0xB9E003, RTL);
    if (!cpu.c) return;
    OBJ_STATE(cpu.x)++;
    entry_waits(cpu.y);
}

/* state 2, $80A8A5: an entry of the panel begins: entry n has turned n times */
static void entry_begins(u16 o)
{
    OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0xFA00;
    PanelHere(o) = 0x0040;
    PanelNext(o) = 0x0070;
    PanelLast(o) = 0x00A0;
    OBJ_ORDER(o) = 0x00A0;
    lock_pad(0x30);
    picture_begins(o);
    OBJ_STATE(o)++;
    u16 n = PanelFile(o);
    if (n != 0) {
        ASSUME(n < 3);
        do { turn_left(o); OBJ_ORDER(o) = --n; } while (n != 0);
        entry_colours(o, W16(0x1CAC), W16(0x1CA8));
    }
    entry_slides(o);
}

/* state 3, $80A8DA: the panel turns: the entry that goes round behind the others changes its direction and its order */
static void entry_turns(u16 o)
{
    if (PanelFile(o) == PanelChoice) entry_colours(o, W16(0x1CAA), W16(0x1CA6));
    else entry_colours(o, W16(0x1CAC), W16(0x1CA8));
    lock_pad(0x10);
    OBJ_ORDER(o) = OBJ_X(o);
    if (OBJ_X(o) == NamePos) {
        u16 speed = OBJ_XSPEED(o);
        if (speed & 0x8000) OBJ_ORDER(o) = 0;
        speed = -speed;
        speed = speed << 1 | speed >> 15;
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = speed;
    }
    OBJ_STATE(o)++;
    queue_effect(0x0565);
    entry_slides(o);
}

/* state 6, $80AA0D: the chosen file's strip opens and its picture goes up; at the end two bytes of the strip's table are exchanged */
static void picture_rises(u16 o)
{
    u16 x = o, y = o;
    bool move;
    if (--PanelTime(o) == 0) {
        u32 entry = 0xA1F4 + (u16)(Cursor * 4);
        u8 t = W8(entry);
        W8(entry) = W8(entry + 2);
        W8(entry + 2) = t;
        PanelTime(o) = 0x0C;
        OBJ_STATE(o)++;
        MenuFlags |= MENU_REDRAW;
        move = true;
    } else {
        OBJ_Y(o)--;
        move = !(MenuFlags & MENU_REDRAW);
        MenuFlags &= ~MENU_REDRAW;
    }
    if (move) move_strip(o, 1, &x, &y);
    if (!(FrameCount & 3)) {
        ASSUME(move);                                   /* else X and Y are the object's address: picture_waits() sets FrameCount to 0 so that this is not met in the first frame */
        move_strip_more(x, y);
    }
    if ((FrameCount & 3) == 3) OBJ_X(CurObject)++;
}

/* state 7, $80AA66: it goes down again, and the screen fades out */
static void picture_sinks(u16 o)
{
    u16 x, y;
    if (--PanelTime(o) == 0) {
        OBJ_STATE(o) = 1;
        set_brightness(0x820F);
    } else {
        OBJ_Y(o)++;
        bool redraw = MenuFlags & MENU_REDRAW;
        MenuFlags &= ~MENU_REDRAW;
        if (redraw) return;
    }
    move_strip(o, -1, &x, &y);
}

/* $80A84C */
static void file_picture(u16 state)
{
    u16 o = CurObject;
    switch (state) {
    case 0: picture_begins(o); picture_waits(o); break;
    case 1: picture_waits(o); break;
    case 2: entry_begins(o); break;
    case 3: entry_turns(o); break;
    case 4: entry_slides(o); break;
    case 5: entry_waits(o); break;
    case 6: picture_rises(o); break;
    case 7: picture_sinks(o); break;
    }
}
NATIVE(0x80A84C, file_picture, OBJ, 0) { MENU_OBJECT; file_picture(state_index(8)); }

/* ================= type $068: the hand ================= */

/* $80ADE7: beside the cursor's file; its picture and place by the task (table $80C32E: x and y for each). It blinks by going off the screen. */
static void hand(u16 state)
{
    u16 o = CurObject;
    if (state == 0) {
        OBJ_STATE(o)++;
        OBJ_5C(o) = OBJ_FRAME(o);
    }
    u16 entry = MenuTask * 4;
    OBJ_FRAME(o) = entry + MenuTask + OBJ_5C(o);
    OBJ_X(o) = mem16(0x80C32E + entry);
    Tmp1A = mem16(0x80C330 + entry);
    OBJ_Y(o) = mem16(0x80C322 + (u16)(Cursor * 2)) + Tmp1A;
    if (MenuFlags & MENU_TO_MAP) OBJ_X(o) |= 0x0100;
    else if (!(FrameCount & 0x0010)) OBJ_X(o) ^= 0x0100;
}
NATIVE(0x80ADE7, hand, OBJ, 0) { MENU_OBJECT; hand(state_index(2)); }
