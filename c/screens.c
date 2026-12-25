/* Two screens of their own in bank $B2, $B29578-$B2A125. docs/screens.md
 *   $B29578  before a bonus level: what is to be done there, as a line of letters that go up and down; then the level is loaded
 *   $B29952  the cave of the queen (others set the mode $B284D0): she talks, text after text; when everything has been brought to her the wall
 *            in front of her breaks, and the game goes on to its other ending
 * Each is a mode that makes the screen, and a frame that is the next mode. */
#include "game.h"
#include "kernel.h"
#include "object.h"
#include "engine.h"
#include "engine_anim.h"
#include "engine_spawn.h"
#include "world.h"
#include "sound.h"
#include "boot.h"
#include "screens.h"

void send_uploads(void);                        /* area scene, $B3D843 */

#define NmiCall          W16(0x0052)            /* what an NMI calls while a frame's logic runs; bank in $54 */
#define NmiCallBank      W16(0x0054)
#define TextList         W16(0x0541)            /* where the list of objects ends that are lines of text */
#define TextObject       W16(0x1D93)            /* the first place of that list */
#define ModeFlags        W16(0x053B)            /* what the codes of the file menu have set */
#define Language         W16(0x06D6)
#define KongInFront      W16(0x05B5)
#define BirdsFound       W16(0x05CD)
#define MapFlags         W16(0x05FB)
#define MapFlags2        W16(0x05FD)
#define TextAttr         W16(0x00B4)            /* palette and priority of the text's letters */
#define TextAt           W16(0x0042)
#define TextBank         W16(0x0044)

enum { TEXT_LIST = 0x1D93, SHOW_BRIGHTNESS = 0x8337, FRAME_PLAIN = 0x8370, FRAME_LEVEL_FIRST = 0x8348, FRAME_COUNTED = 0x8362, LOAD_LEVEL = 0x8493 };
enum { MODE_OTHER_MUSIC = 0x0001 /* another tune for the bonus levels (a code, probably) */, MODE_OTHER_COLOURS = 0x0040 };
enum { BUTTONS_ON = PAD_B | PAD_START | PAD_A };

static u16 swapped(u16 v) { return v << 8 | v >> 8; }

static void clear_screen(void)
{
    screen_off();
    reset_registers();
}
/* what both frames begin with: the uploads of the frame before, in the vertical blank */
static void send_to_picture_chip(void)
{
    reg16(0x420B, DmaAndHdma);
    send_uploads();
    send_palette();
}
static void show_picture(void)
{
    reg8(0x2100, Brightness);
    UploadUsed = 0;
    UploadQueueUsed = 0;
}
/* the frame is over and the mode stays. A is compared there: the original leaves brightness and fade in it */
static void end_frame(void)
{
    cpu.a = W16(0x04EC);
    leave_to(0x808006);
}
static bool no_fade_runs(void) { return FadeStep == 0; }
static u16 text_colours(void) { return (take_palette(0x0F) | 0x3000) + 0x01C0; }

/* ---- a line of letters that go up and down ---------------------------------------------------------------------
 * The object's own routine has drawn the letters as tiles of 16 x 16 pixels, two rows of eight in VRAM from its first tile on. OBJ_5C = twice the
 * number of letters that are shown, X = the middle of the line. */
enum { BIG_SPRITE_BITS = 0xB298A2 /* for each of the four sprites of a byte in the upper table: its size bit */, WAVE = 0xB298AA /* 16 signed bytes: the height */ };
#define SPRITE_SIZES(sprite) W16(0x0400 + (((sprite) & 0x01FF) >> 4))

static u16 wave(u16 letter) { return rom8(WAVE + ((FrameCount + 2 * letter) & 0x0F)) << 8; }

/* $B29816 */
void draw_wavy_texts(void)
{
    ASSUME(TextList < 0x1F00);                  /* both callers ($B298FA, $80C1E4) set it to $1D93 just before */
    u16 object = W16(TextList);
    if (object == 0) return;
    cpu.db = 0xB2;                              /* and it stays: the original does not put its caller's back */
    ASSUME(is_object(object));                  /* an object's block: its routine put itself into the list. (Lower down it would lie over the scratch words that the original writes before it reads the object.) */
    u16 letters = OBJ_5C(object) >> 1, half_width = OBJ_5C(object) * 4;
    ASSUME(letters != 0 && OamPos >= OAM_BUFFER && OamPos + 4 * letters <= OAM_BUFFER_END);    /* a line of at most 24 letters ($B29704...) into the buffer that begin_sprites() has just emptied; with 0 the original would go round 65536 times */
    u16 tile = OBJ_ATTR(object);
    u16 place = swapped(((OBJ_X(object) - half_width) & 0xFF) << 8 | OBJ_Y(object));          /* x in the low byte, y in the high one, as a sprite has them */
    u16 sprite = OamPos;
    for (u16 i = 0; i < letters; i++, sprite += 4, place += 0x10) {
        W16(sprite) = place + wave(i);
        W16(sprite + 2) = tile;
        tile += 2;
        if ((tile & 0x0F) == 0) tile += 0x10;                   /* the next row of tiles is the letters' lower halves */
        SPRITE_SIZES(sprite) |= rom16(BIG_SPRITE_BITS + ((sprite & 0x0F) >> 1));
    }
    OamPos = sprite;
    W16(0x3A) = 0; W16(0x3E) = half_width; Tmp1A = FrameCount + 2 * (letters + 1); Tmp1E = place; Tmp20 = 0x0400 + (((sprite - 4) & 0x01FF) >> 4);          /* scratch */
}
NATIVE(0xB29816, draw_wavy_texts, RTL, 0) { draw_wavy_texts(); }

/* ---- before a bonus level ---------------------------------------------------------------------------------------- */
#define BonusKind        W8(0x075E)             /* of the level's header: 1 find the coin, 2 and 5 beat the enemies, 3 collect stars, 4 bananas */
#define BonusAmount      W8(0x075F)             /* how many, two decimal digits */
#define LevelSong        W16(0x0765)            /* of the level's header: 6 bits the song */
#define BonusTask        W16(0x15E2)            /* BonusKind, with 5 as 2 */
#define BonusFlags       W16(0x05AF)            /* GameFlags: bit 0 = the screen has begun to go */
enum { TASK_TEXTS = 0xB296EA /* for each language 4 words, from kind 1 on: the text's place in bank $B2 */, TASK_TILES = 0xB297F6 /* for each kind: the set of tiles */,
       TASK_TEXT = 0xFFE0 /* in $7E: where the object 0x208 reads it */ };

/* The tables and texts of this screen are read through the data bank. That is $B2 in play. With a level that is no bonus level (invented values) one
 * of the routines called on the way was seen to leave another one ($8E), and the original then reads its tables there. */
static u32 in_data_bank(u32 address) { return ((u32)cpu.db << 16) + address; }

/* $B29800: a text of bank $B2 into $7E; its end is a 0, which is copied, too. The first step copies a word. */
static void copy_task_text(u16 from, u16 to)
{
    u16 c = mem16(in_data_bank(from));
    do {
        ASSUME(to < 0x00FF || to >= 0x0200);    /* not into the stack: there the original writes over its own return address. The one caller copies to $7EFFE0 */
        W16(0x7E0000 + to) = c;
        to++; from++;
        c = mem16(in_data_bank(from)) & 0xFF;   /* the original reads a word each time: with an invented place that can be a register which a read changes */
    } while (c != 0);
    W16(0x7E0000 + to) = 0;
}
NATIVE(0xB29800, copy_task_text, RTS, 0) { copy_task_text(cpu.y, cpu.x); }

/* $B29578 */
static void bonus_intro_mode(void)
{
    cpu.db = 0xB2;
    NmiCall = SHOW_BRIGHTNESS; NmiCallBank = 0x80;
    clear_screen();
    clear_for_new_screen();
    clear_vram();
    clear_order_list();
    no_hdma();
    TextList = TEXT_LIST;
    TextAttr = text_colours();
    read_level_header(LevelNumber, LEVEL_HEADER);       /* of the bonus level: what kind it is, how many, its song */
    LevelFlags &= ~0xA000;
    ScreenTime = 0;
    FadeBegun = 0;
    BonusFlags &= ~1;
    load_palette(0x38, 0, 4);
    u16 colours = 0x33;
    if (TwoPlayerMode == 2 ? PlayersTurn != 0 : (ModeFlags & MODE_OTHER_COLOURS) != 0) colours = 0x4E;
    Tmp1A = colours;
    BonusTask = BonusKind == 5 ? 2 : BonusKind;
    load_palette(BonusTask + colours, 0x10, 0x1C);
    load_tiles(mem16(in_data_bank((TASK_TILES & 0xFFFF) + BonusTask * 2)));
    load_tiles(0x35);
    load_registers(0x2A);
    spawn_two_slots(0x0208);                    /* the line of letters */
    u16 line = NewObject;
    TextObject = 0;
    OBJ_60(line) = 0;
    OBJ_5E(line) = 0xFFFF;
    OBJ_Y(line) = 0xA8;
    OBJ_X(line) = 0x88;
    Tmp1A = BonusTask * 2;
    u16 text = mem16(in_data_bank((TASK_TEXTS & 0xFFFF) + (u16)(Language * 8 + BonusTask * 2)));
    u16 number_at = W16(0x3E) = mem8(in_data_bank(text));         /* its first byte: where the number stands, 0 = it has none */
    copy_task_text(text + 1, TASK_TEXT);
    if (BonusTask >= 3) {
        u16 units = W16(0x22) = (BonusAmount & 0x0F) + '0', tens = (BonusAmount >> 4) + '0';
        if (number_at != 0) W16(0x7E0000 + TASK_TEXT + number_at) = units << 8 | tens;
    }
    DmaAndHdma = 0x0001;
    reg8(0x210E, 0x10); reg8(0x210E, 0x00);
    play_song(LevelSong & 0x3F);
    if (ModeFlags & MODE_OTHER_MUSIC) {         /* the header had the other tune; the level itself shall find its usual one as the one that plays, and so leave the music alone */
        LevelSong -= 0x2A;
        SongNumber = LevelSong;
    }
    set_brightness(0x0200);
    TextList = TEXT_LIST;
    FrameRoutine = NextFrameRoutine = FRAME_PLAIN;
    cpu.a = 0x98BA; cpu.x = 0x00B2;
    leave_to(0x808003);
}
NATIVE(0xB29578, bonus_intro_mode, LEAVE, A | X) { bonus_intro_mode(); }

/* $B298BA: a button, or the time, ends it; the music changes to its second part then (not with the other tune, which plays on into the level) */
static void bonus_intro_frame(void)
{
    send_to_picture_chip();
    show_picture();
    if (no_fade_runs()) {
        read_pads();
        if (PadNew & BUTTONS_ON) {
            begin_fade_out();
            change_song_part(1);
        }
    }
    run_screen_objects();
    TextList = TEXT_LIST;
    if (ScreenTime > (ModeFlags & MODE_OTHER_MUSIC ? 0x01CC : 0x025D)) {
        begin_fade_out();
        bool going = BonusFlags & 1;
        BonusFlags |= 1;
        if (!going && !(ModeFlags & MODE_OTHER_MUSIC)) change_song_part(1);
    }
    begin_sprites();
    draw_wavy_texts();
    hide_unused_sprites();
    if (!screen_fade_is_over()) { end_frame(); return; }
    ModeRoutine = LOAD_LEVEL;
    W16(0x0050) = 0x80;
    cpu.a = FRAME_LEVEL_FIRST;
    leave_to(0x80803C);
}
NATIVE(0xB298BA, bonus_intro_frame, LEAVE, A) { bonus_intro_frame(); }

/* ---- the cave of the queen ------------------------------------------------------------------------------------- */
#define CaveFlags        W16(0x1C35)            /* CAVE_... */
#define TalkStage        W16(0x1C37)            /* which of the five routines the next step is */
#define TalkWait         W16(0x1C39)            /* frames until the next step; 0 = none comes */
#define TalkStep         W16(0x1C3B)            /* twice the number of the next text of this stage */
#define Queen            W16(0x1C3F)            /* the object that talks */
#define TextMover        W16(0x1C41)            /* an object whose height is where the text stands */
#define TextGroup        W16(0x1C45)
#define TextLines        W16(0x1C47)            /* of the text that was shown last */
#define WindowRadius     W16(0x1C49)            /* of the round window, 0 = none */
#define FlashLeft        W16(0x1C4B)            /* the white that is added to the picture while the wall breaks */
#define Glow             W16(0x15E4)            /* how bright the wall is: $80-$9F counts, and up to $5A it is also how far the wall has gone up */
#define Flicker          W16(0x15E6)            /* not 0: the glow goes up and down by chance */
#define BreakTime        W16(0x15E8)            /* 0 = the wall stands; else a clock that somebody else counts (not found in this range) */
#define TextSlide        W16(0x7EA171)
enum { CAVE_NEW_TEXT = 1 /* a text is ready to be sent */, CAVE_ENDING = 2 /* the ending follows */ };
enum { QUEEN_KNOWN = 0x0010 /* MapFlags2: she has told her story */, QUEEN_FREED_NEXT = 0x0040 /* MapFlags2: all is ready for the wall to break (set elsewhere; probably when the last bird has been brought) */ };
enum { BIRDS = 15, TEXT_PLACES = 0x7EA7BA /* words: where each text of the group begins, from: */, TEXTS = 0x7EA9DE, TEXT_MAP_ROW = 0xF580, WALL_GREYS = 0xB29E81, CAVE_HDMA = 0xB29EDA,
       WINDOW_EDGES = 0x7EA45A, KONG_PLACES = 0xB29D41 /* for each Kong: x, y, a word for +5E, drawing order */ };
enum { BREAK_STARTS = 0x0180, BREAK_ENDS = 0x01C0 };

static void fill_palette_places(void)  { original(0x80807E, RTL); }     /* area menu, $80C0F1: nobody gets a place for a palette ... */
static void empty_palette_places(void) { original(0x808081, RTL); }     /* ... and back, $80C104 */
static void clear_text_rows(u16 x)     { cpu.x = x; original(0x80806F, RTL); }          /* area menu, $80BCDC; it keeps X in scratch */
static void make_kongs(void)           { original(0xB8806F, RTL); }     /* area kongs, $B89EC6 */
static void set_active_kong(u16 which) { cpu.a = which; original(0xB8805A, RTL); }      /* area kongs, $B89C62 */
static void fill_in_names(u16 text)    { cpu.x = text; original(0xB48003, RTL); }       /* area scene, $B4A0DF */
static void draw_lines(u16 text, u16 at) { cpu.x = text; cpu.y = at; original(0xB48006, RTL); }        /* area scene, $B4A656: Tmp1A lines */

/* $B29D1B: a Kong stands at his place and walks in from the right */
static void place_kong(u16 kong, u32 place)
{
    ASSUME(kong < 0x1F00);                      /* ActiveKong, OtherKong: set_active_kong() has just set them to the first two blocks */
    OBJ_X(kong) = rom16(place);
    OBJ_Y(kong) = rom16(place + 2);
    OBJ_5E(kong) = rom16(place + 4);
    OBJ_ORDER(kong) = rom16(place + 6);
    OBJ_XTARGET(kong) = OBJ_XSPEED(kong) = 0xFEC8;
    OBJ_YSPEED(kong) = 0xFF90;
    OBJ_STATE(kong) = 4;
}
/* $B29CED */
static void place_cave_kongs(void)
{
    make_kongs();
    set_active_kong(KongInFront);
    if (!(GameFlags & 0x4000)) {                /* only one Kong is there: the other one is not drawn */
        ASSUME(OtherKong < 0x1F00);
        OBJ_VISIBLE(OtherKong) = 0xC000;
    }
    place_kong(ActiveKong, KONG_PLACES);
    place_kong(OtherKong, KONG_PLACES + 8);
}
NATIVE(0xB29CED, place_cave_kongs, RTS, 0) { place_cave_kongs(); }

/* $B2A0E5: both walk out to the right, and the stage after this one waits for the text to be read: 64 frames a line and 64 more */
static void kongs_leave(void)
{
    TalkWait = swapped(TextLines + 1) >> 2;
    for (int i = 0; i < 2; i++) {
        u16 kong = i == 0 ? ActiveKong : OtherKong;
        ASSUME(kong < 0x1F00);                  /* as in place_kong() */
        OBJ_5E(kong) = 0x0120;
        OBJ_STATE(kong) = 4;
        OBJ_XSPEED(kong) = OBJ_XTARGET(kong) = 0x0180;
    }
}

/* $B29F96: the text at `text` in $7E (its first byte is the number of lines, 1-4; a larger one is the first letter of a single line) goes into the
 * tile map, in the middle of the five rows */
static void draw_text(u16 text)
{
    Tmp1C = Tmp1E = 0;
    TextSlide = 0xFFC0;
    u16 lines = TextLines = W8(0x7E0000 + text);
    if (lines >= 5) { lines = 1; text--; }
    Tmp1A = lines;
    TextAt += (u16)(5 - lines) * 0x40;
    draw_lines(text, TextAt);
}
/* $B29F44: text `number` (times 2) of the cave's group, and the queen moves her beak */
static void show_cave_text(u16 number)
{
    clear_text_rows(number);
    Tmp20 = 0x2000;
    TextBank = 0x007E;
    TextAt = TEXT_MAP_ROW;
    u16 text = W16(TEXT_PLACES + number) + (TEXTS & 0xFFFF);
    fill_in_names(text);
    draw_text(text);
    CurObject = Queen;
    set_animation(0x0346);
    CaveFlags |= CAVE_NEW_TEXT;
}
NATIVE(0xB29F44, show_cave_text, RTS, 0) { show_cave_text(cpu.x); }

/* $B29F7E: the first "00" of the text becomes these two characters */
static void put_number(u16 characters, u16 number)
{
    Tmp1A = characters;
    u16 at = W16(TEXT_PLACES + number);
    int tries = 0x10000;
    do at++; while (W16(TEXTS + at) != 0x3030 && --tries != 0);
    ASSUME(tries != 0);                         /* the text has the place for it; without one the original looks for ever */
    W16(TEXTS + at) = characters;
}
NATIVE(0xB29F7E, put_number, RTS, 0) { put_number(cpu.a, cpu.x); }

/* ---- what she says: one routine for each stage, table $B29FCA; run when TalkWait has run down ---- */

/* $B2A024, stage 1: "bring me NN more". The number is divided by the console; while it does that, the original reads twice through the
 * pointer at $00, which is the frame count: any place of the caller's bank, also a register. */
static void say_how_many_left(void)
{
    reg16(0x4204, BIRDS - BirdsFound);
    reg16(0x4206, 10);                          /* 16 bits: $4207 gets a 0 */
    (void)mem16((u32)cpu.db << 16 | FrameCount);
    (void)mem16((u32)cpu.db << 16 | FrameCount);
    u16 tens = regr8(0x4214); tens |= regr8(0x4215) << 8;
    u16 units = regr8(0x4216); units |= regr8(0x4217) << 8;
    put_number(swapped((swapped(tens + '0') | units) + '0'), 0x18);
    show_cave_text(0x18);
    TalkWait = 0x0300;
    TalkStage = 3;
}
/* $B29FD4, stage 0: her story, six texts, the first time; later only how many are missing */
static void tell_story(void)
{
    if (BirdsFound == BIRDS) {
        MapFlags2 |= QUEEN_KNOWN;
        TalkStep = 0;
        TalkStage = 2;
        TalkWait++;
    } else if (MapFlags2 & QUEEN_KNOWN) say_how_many_left();
    else if (TalkStep == 12) {
        MapFlags2 |= QUEEN_KNOWN;
        TalkStage = 3;
        TalkWait++;
    } else {
        TalkStep += 2;
        show_cave_text(TalkStep - 2);
        TalkWait = 0x0180;
    }
}
/* $B2A086 */
static void end_talk(void)
{
    TalkStage = 4;
    kongs_leave();
}
/* $B2A067, stage 2: all have been found. Two texts that wait for a button, and the Kongs go; or, when all is ready, four texts, the wall breaks
 * during the second one, and the ending follows. */
static void say_all_found(void)
{
    if (!(MapFlags2 & QUEEN_FREED_NEXT)) {
        if (TalkStep == 4) { end_talk(); return; }
        show_cave_text(TalkStep + 12);
        TalkStep += 2;
        return;
    }
    TalkWait = 0x0180;
    if (TalkStep == 8) {
        CaveFlags |= CAVE_ENDING;
        end_talk();
        return;
    }
    if (TalkStep == 2) {
        BreakTime = 1;
        TalkWait = 0x0380;
    }
    show_cave_text(TalkStep + 16);
    TalkStep += 2;
}
/* $B2A0C6, stage 3: one of four goodbyes */
static void say_goodbye(void)
{
    show_cave_text(0x1A + (next_random() & 3) * 2);
    TalkStage++;
    kongs_leave();
}
/* $B2A0DD, stage 4 */
static void fade_cave_out(void) { set_brightness(0x820F); }

static void next_talk_step(void)
{
    ASSUME(TalkStage <= 4);                     /* the table has five entries; written are 0 (the mode), 2, 3, 4 and 3 + 1 */
    switch (TalkStage) {
    case 0: tell_story(); break;
    case 1: say_how_many_left(); break;
    case 2: say_all_found(); break;
    case 3: say_goodbye(); break;
    case 4: fade_cave_out(); break;
    }
}
NATIVE(0xB29FD4, tell_story, RTS, 0) { tell_story(); }
NATIVE(0xB2A024, say_how_many_left, RTS, 0) { say_how_many_left(); }
NATIVE(0xB2A067, say_all_found, RTS, 0) { say_all_found(); }
NATIVE(0xB2A0C6, say_goodbye, RTS, 0) { say_goodbye(); }

/* $B2A10A: once she is known, a button brings the next step at once */
static void button_hurries(void)
{
    if (BreakTime == 0 && (MapFlags2 & QUEEN_KNOWN) && (PadNew & (BUTTONS_ON | PAD_RIGHT))) TalkWait = 2;
}

/* ---- the wall ---- */

/* $B29E9F: the round window opens: inside it the picture is whitened */
static void begin_break(void)
{
    DmaAndHdma |= 0x8000;
    reg16(0x2130, 0x3322);
    reg16(0x212C, 0x0013);
    reg16(0x2125, 0x0030);
}
/* $B29EB8: and the picture is as before, without the wall */
static void end_break(void)
{
    WindowRadius = 0;
    reg16(0x2130, 0x1100);
    reg16(0x2131, 0x2011);
    reg16(0x212C, 0x0213);
    reg16(0x2125, 0x0000);
    reg8(0x2132, 0xE0);
}
/* $B29DB9: the wall's fifteen colours as greys by its glow, how far it has gone up, and at the end the colours of what is behind it */
static void show_wall(void)
{
    if (Flicker != 0 && (s16)(Glow - 0x0100) < 0) {
        u16 glow = (next_random() & 3) - 1 + Glow;
        Glow = glow & 0x8000 ? 0 : glow;
    }
    u16 glow = Glow;
    if ((s16)(glow - 0x80) < 0) glow = 0x80;
    if ((s16)(glow - 0x9F) >= 0) glow = 0x9F;
    u16 darker = Tmp1E = (glow & 0x1F) ^ 0x1F;
    reg8(0x2121, 0x71);
    for (int i = 0; i < 0x1E; i += 2) {
        u16 grey = rom16(WALL_GREYS + i) - darker;              /* the table has 2 to 31 */
        if (grey & 0x8000) grey = 0;
        Tmp1C = grey | grey << 10;
        u16 colour = Tmp1C | grey << 5;
        reg8(0x2122, colour); reg8(0x2122, colour >> 8);
    }
    u16 up = Tmp1A = 0x5C - (Glow >= 0x5A ? 0x5A : Glow);
    W8(0x7EA1DA) = W8(0x7EA1DC) = (u16)((up ^ 0x00FF) - 0x6D) >> 1;            /* the HDMA's line counts above and below it */
    reg8(0x2110, up); reg8(0x2110, 0);
    if (BreakTime & 0xFF00) {
        reg8(0x2121, 0x81);
        for (int i = 0; i < 0x1E; i++) reg8(0x2122, W8(0x7E3180 + i));
    }
}
/* $B29D64: each frame. While the wall breaks (BreakTime $180-$1BF) the window grows and the white fades. */
static void run_wall(void)
{
    u16 time = BreakTime;
    if (time < BREAK_STARTS) show_wall();
    else if (time == BREAK_STARTS) DmaAndHdma = 0x8001;
    else if (time == BREAK_STARTS + 1) {
        begin_break();
        FrameCount = 0;
    } else if (time >= BREAK_ENDS) {
        DmaAndHdma = 0x0E01;
        BreakTime = 0;
        end_break();
    } else {
        if (!((FlashLeft - 1) & 0x8000)) {
            FlashLeft--;
            reg8(0x2132, (FlashLeft & 0x1F) | 0xE0);
        }
        if ((u16)(WindowRadius + 6) < 0xA8) WindowRadius += 6;
    }
}
NATIVE(0xB29D64, run_wall, RTS, 0) { run_wall(); }

/* $B29BA4 */
static void break_sounds(void)
{
    if (BreakTime == 0x01A8) queue_effect(0x074F);
    else if (BreakTime == 0x01A2) queue_effect(0x050E);
}

/* $B29F14: the text's rows of the tile map to VRAM, and its layer is shown */
static void send_text(void)
{
    reg16(0x212C, 0x0217);
    reg16(0x2116, 0x72E0);
    reg16(0x4302, 0xF5C0);
    reg16(0x4308, 0xF5C0);
    reg16(0x4305, 0x0100);
    reg16(0x4300, 0x1801);
    reg8(0x4304, 0x7E);
    reg8(0x420B, 0x01);
}
/* $B29EFA: the text slides with the object that carries it */
static void move_text(void)
{
    ASSUME(TextMover < 0x1F00);                 /* an object's block: queen_mode() set it from NewObject */
    u16 slide = OBJ_Y(TextMover) + 10;
    TextSlide = slide;
    W16(0x7EA174) = 0x43 - slide;
}

/* $B29952 */
static void queen_mode(void)
{
    cpu.db = 0xB2;
    NmiCall = SHOW_BRIGHTNESS; NmiCallBank = 0x80;
    no_hdma();
    clear_screen();
    clear_vram();
    clear_for_new_screen();
    clear_order_list();
    play_song(0x23);
    load_palette(0x47, 0, 0x20);
    load_tiles(0x37);
    load_registers(0x30);
    W16(0x06D8) = W16(0x06DA) = 0xFFFF;
    W16(0x073C) = 0x4000;
    fill_palette_places();
    place_cave_kongs();
    spawn(0x0328);
    Queen = NewObject;
    empty_palette_places();
    spawn_hidden(0x0326);
    spawn_hidden(0x032C);
    W16(0x7EA1DA) = W16(0x7EA1DC) = 0x0240;     /* $B29D51: the HDMA table of channel 3; show_wall() sets its line counts */
    W16(0x7EA1DE) = 0x0001;
    static const struct { u8 channel; u16 mode_and_register, table; u8 indirect_bank; } hdma[4] = {
        { 1, 0x1102, 0xA174, 0x00 }, { 2, 0x1202, 0xA16A, 0x00 }, { 3, 0x3000, 0xA1DA, 0x7E }, { 7, 0x2641, 0xA25A, 0x7E } };
    for (int i = 0; i < 4; i++) {
        u16 at = 0x4300 + 0x10 * hdma[i].channel;
        reg16(at, hdma[i].mode_and_register);
        reg16(at + 2, hdma[i].table);
        reg8(at + 4, 0x7E);
        reg8(at + 7, hdma[i].indirect_bank);
    }
    WindowRadius = 1;
    FlashLeft = 0x3F;
    W16(0x7EA25A) = 0x00FF; W16(0x7EA25D) = 0x00FF;             /* channel 7's table: two blocks of lines, the window's edges for each line */
    W16(0x7EA25B) = 0xA47A; W16(0x7EA25E) = 0xA578;
    W16(0x7EA260) = 0x0000;
    W16(WINDOW_EDGES) = 0x0001;                                 /* left 1, right 0: closed, for every line */
    for (int i = 0; i <= 0x01E0; i++) W8(WINDOW_EDGES + 2 + i) = W8(WINDOW_EDGES + i);
    for (int i = 0; i <= 0x1D; i++) W8(0x7EA16A + i) = rom8(CAVE_HDMA + i);         /* the tables of channels 1 and 2 */
    DmaAndHdma = 0x8E01;
    spawn_hidden(0x0324);
    TextMover = NewObject;
    Tmp20 = Tmp1E = Tmp1C = 0;
    TextGroup = 0x14;
    unpack_texts(0x14);
    TalkStep = 0;
    TalkStage = 0;
    TalkWait = 0x60;
    TextAttr = text_colours();
    for (int i = 0; i < 4; i++) send_palette();
    set_brightness(0x0200);
    reg16(0x4302, 0x0200);                      /* the sprites, once */
    reg16(0x4308, 0x0200);
    reg16(0x4305, 0x0220);
    reg16(0x4300, 0x0400);
    reg8(0x4304, 0x00);
    reg8(0x420B, 0x01);
    cpu.a = 0x9AEF; cpu.x = 0x00B2;
    leave_to(0x808003);
}
NATIVE(0xB29952, queen_mode, LEAVE, A | X) { queen_mode(); }

/* $B29AEF */
static void queen_frame(void)
{
    send_to_picture_chip();
    run_wall();
    bool new_text = CaveFlags & CAVE_NEW_TEXT;
    CaveFlags &= ~CAVE_NEW_TEXT;
    if (new_text && BreakTime < 2) send_text();
    show_picture();
    if (WindowRadius != 0) window_circle(WindowRadius);
    if (no_fade_runs()) read_pads();
    move_text();
    break_sounds();
    if (TalkWait != 0 && --TalkWait == 0) next_talk_step();
    button_hurries();
    run_screen_objects();
    begin_sprites();
    draw_all_objects();
    hide_unused_sprites();
    if (!screen_fade_is_over()) { end_frame(); return; }
    if (CaveFlags & CAVE_ENDING) {              /* the ending ($809040) */
        MapFlags &= ~0x0040;
        DemoMode = 1;
        DemosLeft = 1;
        FrameCount = 0;
        ModeRoutine = 0x8069;
        W16(0x0050) = 0x80;
    } else {                                    /* back to the map ($B48009) */
        ModeRoutine = 0x8009;
        W16(0x0050) = 0xB4;
    }
    cpu.a = FRAME_COUNTED;
    leave_to(0x80803C);
}
NATIVE(0xB29AEF, queen_frame, LEAVE, A) { queen_frame(); }
