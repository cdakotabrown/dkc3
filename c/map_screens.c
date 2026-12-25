/* The six screens inside places of the map: their makers (records, table $B4F638; +6) and what their frames call. docs/map.md
 * What each one is comes from what it does: 0 a workshop that builds boats, 1 a cave where the game is saved, 2 booths with a throwing game, 3 the bears, 4 fades by itself, 5 a cave
 * with a bird. */
#include "map.h"

#define DB_IS_B4() (cpu.db = cpu.k)
#define BoatFlags     W16(0x0611)
#define BoothFlags    W16(0x0613)
#define Belongings    W16(0x0605)
#define Wheels        W16(0x0603)
#define WheelsBrought W16(0x1C9B)
#define BirdsFound    W16(0x05CD)
#define DkCoins       W16(0x05CF)
#define GiftObject    W16(0x18E7)
#define PadExit       W16(0x1C59)
#define StepsLeft     W16(0x1C65)       /* of a movement of 17 steps; negative = it is over */
#define ListX         W16(0x1C6D)
enum { WAIT_LINE = 0x0140 };

static void set_animation(u16 animation) { cpu.a = animation; original(0xB9A000, RTL); }
static void start_music(u16 n)           { cpu.a = n; original(0xB28009, RTL); }
static void start_music_and(u16 n)       { cpu.a = n; original(0xB2800C, RTL); }
static void unpack_picture(u16 n)        { load_picture_set(n); DB_IS_B4(); }
static bool music_is_kept(void)          { W16(0x044A) = GameFlags & 0x8000; return W16(0x044A) != 0; }

/* $B48021: every screen of the map begins with it. The frame routine for a late frame is $808337. */
void begin_screen(void)
{
    DB_IS_B4();
    W16(0x52) = 0x8337;
    W16(0x54) = 0x80;
    W16(0x7E) = 0;
    UploadTimeMax = 0x1400;
    ScreenFlags = 0;
    GameFlags &= ~1;
    screen_off();
    original(0x808009, RTL);
    original(0x80800C, RTL);
    original(0x80801B, RTL);
    clear_order_list();
    W16(0x0541) = 0x1D93;
    W16(0x7E) = 0;
    reg16(DMA_SOURCE(0), OAM_BUFFER); reg16(HDMA_NOW(0), OAM_BUFFER);
    reg16(DMA_SIZE(0), 0x0220);
    reg16(DMA_MODE(0), 0x0400);
    reg8(DMA_BANK(0), 0);
    reg8(MDMAEN, 1);
}
NATIVE(0xB48021, begin_screen, RTS, 0) { begin_screen(); }

/* $B4811C: a thing for the bears was found: A = its bit. The first time it is put on a list at $0609, else $2000 is set (probably: "you have one already") */
NATIVE(0xB4811C, find_belonging, RTL, 0)
{
    u16 thing = cpu.a, before = Belongings & thing;
    Belongings |= thing;
    if (before) { Belongings |= 0x2000; return; }
    Tmp1A = thing;
    u16 at = 0x0607;
    do { at += 2; ASSUME(at < 0x0640); } while (W16(at) != 0);         /* the list has as many places as there are things (probably) */
    W16(at) = thing;
}

/* $B4A159: a list of objects: number and how it is made: 0 plain, $FE without a sprite slot, bit 7 hidden, else with that many slots. The last one is the speaker */
u16 make_objects(u16 list)
{
    do {
        u16 object = rom16(B4(list));
        u8 how = rom8(B4(list + 2));
        if (how == 0) make_thing(object);
        else if (how == 0xFE) make_no_slot(object);
        else if (how & 0x80) make_hidden(object);
        else { cpu.y = object; cpu.a = how; original(0xBB8588, RTL); }
        list += 3;
    } while (rom16(B4(list)) != 0);
    return Speaker = CurObject = NewObject;
}
NATIVE(0xB4A159, make_objects, RTS, X) { ASSUME(cpu.x >= 0xD000 && rom16(B4(cpu.x)) != 0 && rom16(B4(cpu.x)) < 0x0400); cpu.x = make_objects(cpu.x); }

/* $B4A2CF: the Kongs come in from the left. List: x, y, x, y, where they stop (first, second) */
#define KONGS_ARE_SANE() ASSUME((ActiveKong == 0x0878 && OtherKong == 0x08E6) || (ActiveKong == 0x08E6 && OtherKong == 0x0878))
static void walk_in(u16 kong, u16 x, u16 y, u16 stop, u16 speed)
{
    OBJ_X(kong) = x; OBJ_Y(kong) = y;
    OBJ_5E(kong) = stop;
    OBJ_XSPEED(kong) = OBJ_XTARGET(kong) = speed;
    OBJ_STATE(kong) = 1;
}
static void kongs_walk_in(u16 list)
{
    walk_in(ActiveKong, rom16(B4(list)), rom16(B4(list + 2)), rom16(B4(list + 8)), 0x0138);
    if (ScreenNumber == 2) {
        bool before = MapFlags & 2;
        MapFlags |= 2;
        if (!before) {                  /* the first time in the cave: only one is seen, the other one falls in */
            OBJ_Y(OtherKong) = 0xB8;
            one_falls_in(OtherKong, 0x70);
            OBJ_STATE(OtherKong) = 0;
            GameFlags |= 0x4000;
            OBJ_5E(ActiveKong) = 0x30;
            return;
        }
    }
    walk_in(OtherKong, rom16(B4(list + 4)), rom16(B4(list + 6)), rom16(B4(list + 10)), 0x0120);
}
NATIVE(0xB4A2CF, kongs_walk_in, RTS, 0) { KONGS_ARE_SANE(); ASSUME(cpu.x >= 0xF600 && cpu.x < 0xF700); kongs_walk_in(cpu.x); }

/* ---- layers that move up and down when something shakes: $B4A016 ---- */
#define ShakeStep W16(0x1C8B)
static void shake_layers(void)
{
    enum { SHAKES = 0xB4A043 };
    if (ShakeStep & 0x8000) return;
    CameraY = rom16(SHAKES + ShakeStep * 2);
    ShakeStep--;
    scroll(BG1VOFS, CameraY);
    scroll(BG2VOFS, (CameraY - 4) * 2);
}
NATIVE(0xB4A016, shake_layers, RTS, 0) { ASSUME((s16)ShakeStep < 16); shake_layers(); }
static void still_layers(void) { ShakeStep = 0xFFFF; CameraY = 7; scroll(BG1VOFS, 7); }
NATIVE(0xB49FFE, still_layers, RTS, 0) { still_layers(); }

/* $B49FAA: the frame of the bears' cabins: the text slides, the box gets its light */
static void run_cabin_text(void)
{
    slide_text();
    u16 slide;
    if (ScreenFlags & SCREEN_NEW_TEXT) slide = TextSlide = 0xFFC4; else slide = TextSlide;
    if (slide & 0x8000) {
        W8(0xA18C) = -slide + 0x3A - W8(0xA163);
        reg8(COLDATA, 0xE7);
        W8(0xA190) = W8(0xA163);
        reg16(WH0, W16(0xA19C));
    }
    if (W16(0x061F) & 0x2000) { W16(0x061F) &= ~0x2000; ShakeStep = 0x0F; }
    ASSUME((s16)ShakeStep < 16);
    shake_layers();
}
NATIVE(0xB49FAA, run_cabin_text, RTS, 0) { run_cabin_text(); }

/* ---- a light that flickers: $B49F63, $B49F4B ---- */
#define LightTime     W16(0xA75A)
#define LightNow      W16(0xA75C)
#define LightGoal     W16(0xA75E)
void flicker_light(void)
{
    if (--LightTime == 0) {
        next_random();
        LightGoal = (LightGoal ^ 3) & 3;
        LightTime = (next_random() & 0x1F) + 3;
    }
    if (!(FrameCount & 1) && LightNow != LightGoal) LightNow += LightNow < LightGoal ? 1 : -1;
}
NATIVE(0xB49F63, flicker_light, RTS, Y) { flicker_light(); }              /* Y stays: cave_talk() */
static void send_light(void) { load_palette(rom16(0xB4FCC4 + (LightNow & 3) * 2), 0, 0x20); }
NATIVE(0xB49F4B, send_light, RTS, Y) { send_light(); cpu.y = 0; }          /* the first colour's number stays in Y until cave_talk() */

/* ================ screen 1: the workshop: up to four pictures in a list that moves ================ */
enum { BOATS = 0xB4F469 /* 4 bytes each: address of the name, column, row */, BOAT_LISTS = 0xB4874B /* by $06D6: three languages (probably) */, LIST_MOVES = 0xB4F421, BOX_MOVES = 0xB4F445 };
#define Language      W16(0x06D6)
#define ListY         W16(0xA1A0)
#define NewBoat       W16(0x1C93)
#define NewBoatWords  W16(0x1C43)

static void draw_name(u16 boat)         /* "^c" and the address of the name, put together in memory */
{
    Tmp1E = rom16(BOATS + boat);
    Tmp1A = rom16(BOATS + 2 + boat);
}
static void make_boat_list(void)
{
    ASSUME(Language < 3);
    ListY = 0x43;
    ScreenFlags |= 0x10;
    clear_text(0x23FF);
    LastChoice = Choice = 0;
    StepsLeft = 0xFFFF;
    Tmp1C = 0x635E;
    u16 boat = rom8(BOAT_LISTS + Language);
    BigLetterTiles = 0x1C00;
    for (ListX = 0x0400; ; boat += 4) { /* $0400, $0800, ...: which ones there are */
        draw_name(boat);
        draw_big_text(0x1A);
        if ((ListX & 0x4000) || !(BoatFlags & ListX)) break;
        ListX <<= 1;
        Choice++;
        LastChoice++;
        ListY -= 0x18;
    }
    BigLetterTiles = 0x1C00;
    draw_frames();
    ListX = 0x302C;
    begin_text_box(0x31E7);
}
NATIVE(0xB4A347, make_boat_list, RTS, 0) { make_boat_list(); }
static void draw_new_boat(void)         /* $B48701 */
{
    Tmp1C = 0x635E;
    draw_name((rom8(BOAT_LISTS + Language) + NewBoat) & 0xFFFF);
    clear_text_part(0x3EFF, NewBoatWords);
    start_text();
    draw_big_text(0x1A);
    draw_frames();
    BoatFlags |= 0x0100;
    play_sound(0x0778);
}
NATIVE(0xB48701, draw_new_boat, RTS, 0) { ASSUME(Language < 3 && NewBoat <= 0x10 && !(NewBoat & 3) && NewBoatWords != 0 && NewBoatWords <= 0x0800); draw_new_boat(); }
static void begin_new_boat(u16 boat) { NewBoat = boat; ScreenFlags |= SCREEN_BIT_1; StepsLeft = 0x11; BoatFlags |= 0x20; }
NATIVE(0xB486EB, begin_new_boat, RTS, X) { begin_new_boat(cpu.x); }

/* $B486BC: a moving picture: four of 160 bytes, a new one each 8 frames */
NATIVE(0xB486BC, run_workshop_picture, RTS, 0)
{
    if (FrameCount & 7) return;
    reg16(VMADDL, 0x2010);
    copy_to_vram(0x1F20 + (FrameCount >> 3 & 3) * 0xA0, 0xFC, 0xA0);
}

/* $B48274: up and down in the list; between two boats there is a stop at each ($10/$20) */
NATIVE(0xB48274, choose_boat, RTS, 0)
{
    if (PadNew & PAD_UP) {
        if (Choice == LastChoice) return;
        if (ScreenFlags & 0x20) { ScreenFlags &= ~0x20; ScreenFlags |= 0x14; }
        else { play_sound(0x0762); ScreenFlags |= 2; }
        Choice++;
        StepsLeft = 0x11;
    }
    if ((PadNew & PAD_DOWN) && Choice != 0) {
        if (ScreenFlags & 0x10) { ScreenFlags &= ~0x10; ScreenFlags |= 0x28; }
        else { play_sound(0x0762); ScreenFlags |= 1; }
        Choice--;
        StepsLeft = 0x11;
    }
}
/* $B482DE: right or a button takes it, left goes out. True = something was decided */
static bool take_boat(void)
{
    bool moves = !(StepsLeft & 0x8000);
    if (!(PadNew & PAD_RIGHT)) {
        if ((PadNew & PAD_LEFT) && !moves) {
            if (W16(OtherKong + 0x5A) != 0) return false;
            Choice = 0;
            ScreenStep = 1;
            ScreenWait = 1;
            ScreenFlags |= 0x0200;
            return true;
        }
        if (!button_let_go(PadNew & PAD_LEFT ? StepsLeft : PadNew)) return false;
    }
    if (moves || W16(OtherKong + 0x5A) != 0) return false;
    if (ScreenFlags & SCREEN_WAITS) return true;
    ScreenWait = ScreenStep = 1;
    play_sound(0x066D);
    return true;
}
NATIVE(0xB482DE, take_boat, RTS, C) { KONGS_ARE_SANE(); cpu.c = take_boat(); }

static bool box_up(void)                /* $B48394: the result is the carry of its last sum: the next movement is looked at only if it is set */
{
    if (!(ScreenFlags & 4)) return true;
    ASSUME(StepsLeft < 0x20);           /* they begin with at most that many */
    u16 by = rom16(BOX_MOVES + (u16)(StepsLeft * 2)), y = W16(0xA18C);
    ListX -= by;
    W16(0xA18C) = y - by;
    if (--StepsLeft & 0x8000) ScreenFlags &= ~4;
    return y >= by;
}
static void box_down(void)              /* $B483C4 */
{
    if (!(ScreenFlags & 8)) return;
    ASSUME(StepsLeft < 0x20);
    u16 by = rom16(BOX_MOVES + (u16)(StepsLeft * 2));
    ListX += by;
    W16(0xA18C) += by;
    if (--StepsLeft & 0x8000) ScreenFlags &= ~8;
}
NATIVE(0xB48394, box_up, RTS, C) { cpu.c = box_up(); }
NATIVE(0xB483C4, box_down, RTS, 0) { box_down(); }
static void move_box(void) { if (box_up()) box_down(); }
NATIVE(0xB48338, move_boat_list, RTS, 0)
{
    ASSUME((ScreenFlags & 3) != 3);
    ASSUME(!(ScreenFlags & 3) || StepsLeft < 0x20);     /* they begin with at most that many; far behind the table the original reads memory, not ROM */
    if (ScreenFlags & 1) {
        ListY += rom16(LIST_MOVES + (u16)(StepsLeft * 2));
        if (--StepsLeft & 0x8000) ScreenFlags &= ~1;
    } else if (ScreenFlags & 2) {
        ListY -= rom16(LIST_MOVES + (u16)(StepsLeft * 2));
        if (--StepsLeft & 0x8000) {
            ScreenFlags &= ~2;
            if (BoatFlags & 0x20) {
                ASSUME(Language < 3 && NewBoat <= 0x10 && !(NewBoat & 3) && NewBoatWords != 0 && NewBoatWords <= 0x0800);
                BoatFlags &= ~0x20;
                draw_new_boat();
            }
        }
    }
    move_box();
}

/* its steps: table $B483F3 */
enum { BUILDER = 0x02D8 };
static void free_input(void) { ScreenFlags &= ~0x4200; }
NATIVE(0xB483FD, workshop_begin, RTS, 0)
{
    if (!(BoatFlags & 0x4000) && (MapFlags & 4)) {      /* they come back with a new boat (probably) */
        erase_text();
        show_text(0x3E, 0x2000, BUILDER);
        walk_out_left();
        ScreenWait = 0x0150;
        ScreenStep = Choice = 0;
        return;
    }
    if ((BoatFlags & 0x8000) && !(BoatFlags & 0x03F8) && !(Belongings & 0x2043) && !(W16(0x0693) & 2)) free_input();
    ScreenStep--;
}
NATIVE(0xB4845A, workshop_first_words, RTS, 0)
{
    KONGS_ARE_SANE();
    if (!(BoatFlags & 0x8000)) {
        if (!say_next(0, BUILDER)) {
            ScreenWait = WAIT_LINE;
            if (TalkCount == 2) { OBJ_STATE(OtherKong) = 2; OBJ_VISIBLE(OtherKong) = 0; }
            return;
        }
        ScreenWait = 0;
        stop_text();
        free_input();
    }
    ScreenStep--;
}
static void coins_missing(u16 n)        /* $B485D5: "00" in the text becomes the number. The original waits for the division by reading memory at the address the frame counter has. */
{
    reg16(WRDIVL, n);
    reg16(WRDIVB, 10);
    u16 tens = regr16(RDDIVL), ones = regr16(RDMPYL);
    set_digits(0x3C, swapped((swapped(tens + '0') | ones) + '0'));
    show_text(0x3C, 0x2000, BUILDER);
}
NATIVE(0xB485D5, coins_missing, RTS, 0) { ASSUME(cpu.a < 100); coins_missing(cpu.a); }
static void one_more(void) { Choice++; LastChoice++; }
static void build_last_boat(void)       /* $B4860B */
{
    ASSUME(is_object(Speaker));         /* `stz $38,x`: with an X from $2000 on the original would write to the registers of bank $00 */
    OBJ_STATE(Speaker) = 0;
    DkCoins = 0;
    one_more();
    BoatFlags &= ~0x0200;
    BoatFlags |= 0x2000;
    NewBoatWords = 0x0100;
    begin_new_boat(0x10);
}
NATIVE(0xB4860B, build_last_boat, RTS, 0) { build_last_boat(); }
static void build_third_boat(void)      /* $B48632 */
{
    Belongings &= ~0x2000;
    one_more();
    BoatFlags |= 0x1000;
    NewBoatWords = 0x01C0;
    begin_new_boat(0x0C);
    erase_text();
    show_text(0x34, 0x2000, BUILDER);
}
NATIVE(0xB48632, build_third_boat, RTS, 0) { build_third_boat(); }
static void workshop_free(void) { ScreenWait = 0; ScreenStep--; free_input(); }
static void workshop_free_quiet(void) { stop_text(); workshop_free(); }
static bool builder_says(u16 list) { if (say_next(list, BUILDER)) return true; ScreenWait = WAIT_LINE; return false; }
NATIVE(0xB48497, workshop_talk, RTS, 0)
{
    enum { ALL_COINS = 41 };
    if (!(StepsLeft & 0x8000)) return;
    ASSUME(is_object(Speaker));         /* the builder: its state and +66 are written through the data bank $B4; with an X from $8000 on that is the cartridge and nothing is
                                           written (seen with an invented $BCC2: "WBCFA:00/01", the C wrote into bank $7E) */
    if (BoatFlags & 0x0200) {
        if (DkCoins != ALL_COINS) { coins_missing(ALL_COINS - DkCoins); workshop_free(); return; }
    } else if (DkCoins == ALL_COINS) BoatFlags |= 0x0240;
    if (BoatFlags & 0x0200) {
        OBJ_STATE(Speaker)++;
        if (builder_says(0x0C)) { build_last_boat(); workshop_free_quiet(); }
        return;
    }
    if (!(BoatFlags & 0x40) && (W16(0x0693) & 2)) {
        if (builder_says(9)) { BoatFlags |= 0x0240; workshop_free_quiet(); }
        return;
    }
    if (Belongings & 0x2000) {
        OBJ_STATE(Speaker)++;
        W16(Speaker + 0x66) = 2;
        if (builder_says(0x15)) { build_third_boat(); workshop_free(); }
        return;
    }
    if (Belongings & 2 ? !(BoatFlags & 0x10) : false) {
        if (builder_says(0x12)) { BoatFlags |= 0x10; workshop_free_quiet(); }
        return;
    }
    if ((Belongings & 2) || (!(Belongings & 1) && !(BoatFlags & 8))) {
        say_one_of(BoatFlags & 0x1000 ? 0x18 : 3, BUILDER);
        workshop_free();
        return;
    }
    if (MapFlags & 8) {
        MapFlags &= ~8;
        one_more();
        BoatFlags |= 0x0800;
        BoatFlags &= ~8;
        NewBoatWords = 0x0280;
        begin_new_boat(8);
        workshop_free_quiet();
        return;
    }
    BoatFlags |= 8;
    if (OBJ_STATE(Speaker) == 0) { OBJ_STATE(Speaker)++; W16(Speaker + 0x66) = 1; }
    if (say_next(0x0F, BUILDER)) MapFlags |= 8;
    ScreenWait = WAIT_LINE;
}
NATIVE(0xB48661, workshop_goodbye, RTS, 0)
{
    ScreenFlags |= SCREEN_WAITS;
    ScreenFlags &= ~SCREEN_TEXT_STAYS;
    erase_text();
    if (Choice == 0) {
        walk_out_left();
        W8(0xA18F) = 0x42;
        MapFlags &= ~4;
        ScreenWait = 0x0150;
    } else {
        drive_off();
        ScreenWait = 0x80;
    }
    say_one_of(6, BUILDER);
    ScreenStep--;
}

/* ================ screen 0: the cave ================ */
enum { BIRDS_IN_ALL = 0x0F };
NATIVE(0xB4AD45, stand_still, RTS, 0) { ASSUME(cpu.x == 0x0878 || cpu.x == 0x08E6); u16 k = cpu.x; OBJ_X(k) = OBJ_5E(k); OBJ_STATE(k) = OBJ_MOVEMENT(k) = OBJ_XTARGET(k) = 0; }
static void stand_still(u16 k) { OBJ_X(k) = OBJ_5E(k); OBJ_STATE(k) = OBJ_MOVEMENT(k) = OBJ_XTARGET(k) = 0; }
static void kongs_stand_still(void) { stand_still(ActiveKong); OBJ_Y(OtherKong) -= 0x10; stand_still(OtherKong); }
NATIVE(0xB4AD34, kongs_stand_still, RTS, 0) { KONGS_ARE_SANE(); kongs_stand_still(); }

#define CaveAnimation W16(0x0547)
static void cave_words(u16 list)        /* what is said depends on who sits there (probably) */
{
    if (CaveAnimation == 0x02E6) return;
    if (CaveAnimation >= 0x02E5) list = 0x12;
    say_one_of(list, 0);
}
NATIVE(0xB4AB46, make_cave, RTS, 0)
{
    PALETTES_ARE_PLAIN();
    W16(0xA8DA) = PlayTime0;
    W16(0xA8DC) = PlayTime1;
    W16(0xB8) = 0x05FD;
    ScreenTexts = 0xF979;
    show_kongs();
    make_objects(0xF91C);
    u16 mood = 0;
    if (MapFlags2 & 0x8000) {
        original(0x80807E, RTL);
        take_palette(0x5A);
        original(0x808081, RTL);
        if (BirdsFound >= BIRDS_IN_ALL) {
            GameFlags2 &= ~0x80;
            if (!(GameFlags2 & 0x40)) GameFlags2 |= 0x80;
            GameFlags2 |= 0x40;
            ScreenFlags |= SCREEN_NO_INPUT;
            MapFlags2 |= 0x2040;
            make_no_slot(0xD8);
        } else {
            cpu.c = !spawn_no_slot(0xD8);           /* the carry gets into the random number */
            if (!(W16(0x0656) & 2)) { cpu.x = 0; cpu.a = 3; original(0xB58006, RTL); mood = cpu.a; }
        }
    }
    W16(0x3E) = mood;
    if (!music_is_kept() && !(GameFlags2 & 0x20)) start_music_and(swapped(W16(0x3E)) | 5);
    if (MapFlags2 & 0x8000) {
        set_animation(W16(0x3E) + 0x02E4);
        if (W16(0x3E) != 0) { cpu.x = Speaker; cpu.a = 0xE1; original(0xBB85A0, RTL); }
    }
    kongs_walk_in(0xF67D);
    send_four_palettes();
    LightTime = 0x10;
    LightNow = LightGoal = 0;
    set_channels(0xF301);
    lay_out(0xF2BF, 0);
    W16(0xA18A) = 0x5020; W16(0xA18C) = 0x500C; W16(0xA18E) = 0x5010; W16(0xA190) = 0x5070;
    lines_at(0xA55A, 0x18, 0xA57A);
    lines_at(0xA55D, 0xFF, 0xA57C);
    lines_at(0xA560, 0xFF, 0xA67A);
    W16(0xA57A) = 0xFF;
    u16 light = 0x8600;                 /* a slanted beam: left and right side on each line */
    for (u16 i = 0; i < 0x01C0; i += 2) {
        W16(0xA57C + i) = light;
        if (i >= 0xAC) light -= 0xEC;
        light += 0xD0;
    }
    u8 left = 0x76;
    for (u16 i = 0; i < 0x01C0; i += 2) { W8(0xA57C + i) = left; left -= 2; if (left & 0x80) left = 0; }
    load_palette_2(0x94, 0x70, 4);
    W16(0x1C41) = 0;
    ScreenStep = MapFlags2 & 0x8000 ? 3 : 4;
    start_text_upload();
    begin_text_box(0x3C90);
    darken_text();
    TextSlide = 0xFFFF;
    Choice = 0xFFFF;
    if (!(GameFlags2 & 0x20)) {
        lift_other();
        CaveAnimation = OBJ_ANIMATION(Speaker);
        return;
    }
    kongs_stand_still();
    Choice = 0;
    set_animation(CaveAnimation);
    ScreenStep = 1;
    ScreenWait = 0x0150;
    cave_words(6);
}

/* the menu of the cave: two things that can be chosen, left and right */
#define LeftObject  W16(0x1C4F)
#define RightObject W16(0x1C45)
static void leave_cave_menu(void)       /* $B49BF3 */
{
    ScreenFlags |= SCREEN_WAITS;
    ScreenStep--;
    Choice = 0;
    ScreenWait = 1;
}
NATIVE(0xB49BF3, leave_cave_menu, RTS, 0) { leave_cave_menu(); }
#define MENU_IS_SANE() ASSUME((LeftObject == 0 || (LeftObject >= 0x0878 && LeftObject < 0x1480)) && (RightObject == 0 || (RightObject >= 0x0878 && RightObject < 0x1480)))
NATIVE(0xB49C06, choose_in_cave, RTS, 0)
{
    MENU_IS_SANE();
    if (ScreenFlags & SCREEN_NO_INPUT) return;
    if ((s16)(ScreenStep - 2) < 0) {
        if (PadNew & PAD_LEFT) {
            Choice = 0;
            W16(LeftObject + 0x60) = 6;
            W16(RightObject + 0x60) = 1;
            bool before = ScreenFlags & 1;
            ScreenFlags |= 1;
            if (!before) {
                if (!(GameFlags2 & 0x20)) play_sound(0x076C);
                return;
            }
        } else if (PadNew & PAD_RIGHT) {
            W16(RightObject + 0x60) = 6;
            Choice = 1;
            W16(LeftObject + 0x60) = 1;
            bool before = ScreenFlags & 1;
            ScreenFlags &= ~1;
            if (before) play_sound(0x076C);
        }
    }
    if (!(PadNew & PAD_LEFT) || LeftObject != 0) return;
    leave_cave_menu();
    GameFlags2 &= ~0x20;
    ScreenStep = 0;
    cave_words(6);
    ScreenWait = 0x0150;
    walk_out_left();
}
/* $B49CA9: B or Start goes on, when the text is there */
NATIVE(0xB49CA9, goes_on_in_cave, RTS, C)
{
    cpu.c = 0;
    if (!(PadNew & (PAD_B | PAD_START))) return;
    if (!(ScreenStep == 1 && CaveAnimation == 0x02E6) && ((u16)(TextSlide + 2) & 0x8000)) return;
    ScreenWait = 1;
    cpu.c = 1;
}
/* its steps: table $B49A15 */
NATIVE(0xB49A1F, cave_first_words, RTS, 0) { if (MapFlags2 & 0x8000 || say_next(0, 0)) ScreenStep -= 2; else ScreenWait = WAIT_LINE; }
static void cave_talk_ends(void)        /* $B49AF2: the last bird: everything of the map begins anew at another place (probably) */
{
    MapArea = 0;
    MapPlace = 1;
    W16(0x05ED) = 0;
    MapFlags &= ~0x44;
    BoatFlags &= ~0x4000;
    MapFlags2 &= ~0x2040;
    cpu.a = 0x2040; cpu.db = 0xB4;      /* as the original has them at the call */
    original(0x80802A, RTL);            /* $8091A3: the game is saved */
    MapFlags2 |= 0x2040;
    GameFlags2 |= 0x20;
    ScreenWait = 1;
    ScreenStep = 1;
    Choice = 0;
}
/* Quirk: two of the texts take as the speaker's animation what is in Y, and nothing sets it here. It is the 0 (= none) of send_light(), earlier in the frame. */
NATIVE(0xB49A41, cave_talk, RTS, 0)
{
    enum { TOLD = 0x4000 };
    if (MapFlags2 & 0x2000) {
        if (say_next(0x0F, cpu.y)) { cave_talk_ends(); return; }
    } else if ((W16(0x0656) & 2) && !(W16(0x0621) & TOLD)) {
        if (BirdsFound == 0) show_text(0x48, 0x2000, 0);
        else if (!say_next(0x0C, cpu.y)) { ScreenWait = 0x0150; return; }
        W16(0x0621) |= TOLD;
        ScreenStep--;
    } else {
        u16 text = 0;
        if (CaveAnimation == 0x02E6) {
            if (GameFlags2 & 0x20) { ScreenWait = 1; ScreenStep--; return; }
            text = GameFlags & 0x4000 ? 0x44 : 0x46;
        } else if (BirdsFound != 0) {
            bool before = MapFlags2 & 0x20;
            MapFlags2 |= 0x20;
            if (!before) text = 8;
        }
        if (text != 0) show_text(text, 0x2000, 0);
        else say_one_of(CaveAnimation == 0x02E5 ? 9 : 3, 0);
        ScreenStep--;
    }
    ScreenWait = 0x0150;
}
NATIVE(0xB49B3A, cave_menu, RTS, 0)
{
    if (MapFlags & 0x20) { MapFlags &= ~0x20; Choice = 1; ScreenWait = 1; ScreenStep--; return; }
    erase_text();
    LeftObject = make_thing(0x0214);
    RightObject = make_thing(0x0216);
    if (Choice == 0) { W16(LeftObject + 0x60) = 6; W16(RightObject + 0x60) = 1; }
    if (CaveAnimation == 0x02E6) { stop_text(); ScreenFlags &= ~SCREEN_NEW_TEXT; }
    else show_text(0x32, 0x2000, 0);
    ScreenWait = 0;
    ScreenStep--;
}
NATIVE(0xB49B97, cave_chosen, RTS, 0)
{
    MENU_IS_SANE();
    W16(LeftObject + 0x6C) = 1;
    W16(RightObject + 0x6C) = 1;
    if (Choice != 0) {
        play_sound(0x066D);
        leave_cave_menu();
        GameFlags2 |= 0x20;
        stop_text();
        return;
    }
    leave_cave_menu();
    bool before = GameFlags2 & 0x20;
    GameFlags2 &= ~0x20;
    if (!before) { play_sound(0x066D); cave_words(6); }
    ScreenWait = 0x0150;
    walk_out_left();
}

/* ================ screen 2: the booths ================ */
#define BoothX        W16(0x1C37)
#define BoothGoal     W16(0x1C51)
#define BoothSpeed    W16(0x1C53)
#define BoothFrames   W16(0x1C55)
#define BoothLast     W16(0x1C57)
#define ShopKeeper    0x02E1
static void make_booth_list(void)
{
    ListX = 0x905B;
    ScreenFlags |= 0x10;
    BoothX = 0xFFA8;
    clear_text(0x3EFF);
    StepsLeft = 0xFFFF;
    BigLetterTiles = 0x3C00;
    draw_big_text(Language == 0 ? 0xF52F : Language == 1 ? 0xF58E : 0xF5E3);
    TextAt = 0xF580;
    fill_box(0x20BE, 0x20, 7);
    TextAt = 0xFD80;
    fill_box(0x20BE, 0x20, 7);
    reg16(VMADDL, 0x7400);
    copy_to_vram(TEXT_MAP, 0x7E, 0x1000);
    W16(0xA196) = W16(0xA199) = 0xF489;
    scroll(BG2VOFS, 4);
}
NATIVE(0xB4A410, make_booth_list, RTS, 0) { make_booth_list(); }
NATIVE(0xB4A9F1, make_booths, RTS, 0)
{
    PALETTES_ARE_PLAIN();
    if (!music_is_kept()) start_music(9);
    W16(0xB8) = 0x0613;
    BoothFlags &= ~0x10;
    ScreenTexts = 0xF961;
    W16(0x18F7) = W16(0xB6) = (take_palette(0x0F) & 0x0E00) | 0x01A0;
    W16(0x06F2) = 0xFFFF;
    u16 level = LevelNumber;
    LevelNumber = 0;
    place_bananas();
    LevelNumber = level;
    W16(0x18D1) = W16(0x05D5);
    W16(0x18D3) = 0;
    show_kongs();
    make_objects(0xF917);
    kongs_walk_in(0xF666);
    set_channels(0xF2CA);
    lay_out(0xF2F6, 0);
    load_palette_2(0x95, 0x70, 4);
    W16(0x1C41) = 0;
    W16(0x1C45) = 0;
    Choice = 0;
    W16(0xA18C) = 0x423B;
    W8(0xA18F) = 0;
    make_booth_list();
    DB_IS_B4();
    clear_text(0x2000);
    load_palette(3, 0xF0, 1);
    PadExit = 0;
    start_text_upload();
    TextAt = 0xF322;
    fill_box(0x2D7F, 0x0E, 8);
    dma_to_vram(0x7000, TEXT_MAP, 0x7E, 0x0800);
    darken_text();
    TextSlide = 0xFFFF;
    ScreenStep = 4;
    BoothLast = 1;
    BoothFrames = 0;
    put_kongs_in_layer(0x2000);
    if (!(BoothFlags & 0x4000)) {
        make_coin_counter();
        W16(CoinObject + 0x62) = 0;
        order_kongs();
        if (BoothFlags & 0x8000) return;
    } else kongs_come_back();
    ScreenFlags |= 0x4200;
}

/* $B488DA: in the vertical blank: three lamps, layers, the text */
#define LAMPS 0xA1AB
NATIVE(0xB488DA, send_booths, RTS, 0)
{
    KONGS_ARE_SANE();
    reg8(CGADD, 0x5C);
    for (int i = 0; i < 6; i++) reg8(CGDATA, W8(LAMPS + i));
    reg16(0x2124, (s16)(OBJ_X(ActiveKong) - 0x60) >= 0 ? 0x0800 : 0);
    send_text(0x72E0);
    scroll(BG2HOFS, BoothX);
    if (W8(0xA171) == 0xD3) W8(0xA193) = 0xC1;
}
NATIVE(0xB48D33, run_lamps, RTS, 0)
{
    if (FrameCount & 7) return;
    u16 first = W16(LAMPS);
    W16(LAMPS) = W16(LAMPS + 2);
    W16(LAMPS + 2) = W16(LAMPS + 4);
    W16(LAMPS + 4) = first;
}
/* $B48D06: a light goes over the booths and waits */
NATIVE(0xB48D06, run_glare, RTS, 0)
{
    if (!(--W8(0x1C41) & 0x80)) return;
    u8 v = W8(0x1C3F) & 0x1F;
    if (v >= 0x1E) W16(0x1C41) = 0x26;
    W8(0xA1A0) = v | 0x80;
    W8(0xA1A1) = v | 0x20;
    W8(0x1C3F) -= 2;
}
NATIVE(0xB48D55, slide_booth_text, RTS, 0)
{
    if (ScreenFlags & SCREEN_TEXT_STAYS) return;
    u16 slide = TextSlide + 2;
    if (!(slide & 0x8000)) return;
    TextSlide = slide;
    W16(0xA174) = -slide;
    W8(0xA160) = -slide + 0x40 - W8(0xA163);
}
NATIVE(0xB48935, choose_booth_line, RTS, 0)
{
    if (PadHeld & PAD_DOWN) {
        if ((Choice & 0xFF) == BoothLast) return;
        ScreenFlags |= 8;
        StepsLeft = 0x11;
        Choice++;
    } else if (PadHeld & PAD_UP) {
        if ((Choice & 0xFF) == 0) return;
        ScreenFlags |= 4;
        StepsLeft = 0x11;
        Choice--;
    } else return;
    play_sound(0x076C);
}
NATIVE(0xB48983, take_booth_line, RTS, C)
{
    bool moves = !(StepsLeft & 0x8000);
    u16 pads = PadNew;
    cpu.c = 0;
    if (ScreenStep >= 2 && (pads & PAD_LEFT)) {
        if (!moves) {
            ScreenStep = 2;
            ScreenWait = Choice = 1;
            ScreenFlags |= 0x4200;
            cpu.c = 1;
            return;
        }
        ASSUME(StepsLeft < 0x20);
        pads = StepsLeft;               /* (no button) */
    }
    if (!button_let_go(pads)) return;
    if ((s16)BoothFrames > 0 || moves) return;
    ScreenWait = 1;
    cpu.c = 1;
}

/* $B489CA: the list goes from one booth's prices to the other's: faster until half of the way, then slower */
static void booth_step(bool add, u16 bit)
{
    BoothX += add ? BoothSpeed : -BoothSpeed;
    if (!(--BoothFrames & 0x8000)) return;
    BoothX = BoothGoal;
    W8(0xA18F) = 0;
    ScreenFlags &= ~bit;
}
NATIVE(0xB489CA, move_booths, RTS, 0)
{
    if (ScreenFlags & 3) {
        W8(0xA18F) = 0x42;
        bool to_right = ScreenFlags & 1, short_of = (s16)(BoothX - BoothGoal) < 0;
        u16 faster = BoothSpeed + 2, slower = BoothSpeed - 2;
        if (to_right == short_of) {
            if ((s16)(faster - 6) < 0) BoothSpeed = faster;
            booth_step(to_right, to_right ? 1 : 2);
        } else if (slower == 0xFFFA && !to_right) booth_step(true, 1);           /* quirk: a jump into the other direction's code */
        else {
            if ((s16)(slower - 0xFFFA) > 0) BoothSpeed = slower;
            booth_step(to_right, to_right ? 1 : 2);
        }
    }
    move_box();
}

static void begin_booth_move(u16 by) { BoothGoal = BoothX + by; BoothFrames = 0x22; BoothSpeed = 0; }
NATIVE(0xB48CF2, begin_booth_move, RTS, X) { begin_booth_move(cpu.a); }
static void keeper_moves(void)          /* $B48CD9: an animation for each step 0..2 */
{
    u16 animation = rom16(0xB48CEC + (u16)(ScreenStep * 2));
    CurObject = Speaker;
    set_animation(animation);
}
NATIVE(0xB48CD9, keeper_moves, RTS, 0) { ASSUME(ScreenStep < 3); keeper_moves(); }

static bool booth_paid(void)            /* $B48C47 */
{
    u16 left;
    if (pay(2, &left)) return true;
    say_one_of(9, 0);
    play_sound(0x056D);
    play_sound(0x066E);
    return false;
}
#define COINS_ARE_SANE() ASSUME(BearCoins < 0x0100 && CoinObject >= 0x0878 && CoinObject < 0x1480)
NATIVE(0xB48C47, booth_paid, RTS, C) { COINS_ARE_SANE(); cpu.c = booth_paid(); }
/* its steps: tables $B48A8A and, for those who have played, $B48A98 */
NATIVE(0xB48AD1, booth_leave, RTS, 0) { begin_leaving(); W16(0x0545) = 0; }
NATIVE(0xB48AE7, booth_greet, RTS, 0) { say_one_of(3, 0x02E0); ScreenWait = 0; ScreenStep--; }
NATIVE(0xB48AA9, booth_after_game, RTS, 0)
{
    enum { RESULTS = 0xB48AA6 };
    ASSUME(W16(0x0545) < 3);
    say_one_of(rom8(RESULTS + W16(0x0545)), 0);
    ScreenFlags |= 0x0300;
    ScreenStep = 0;
    ScreenWait = 0x01C0;
    BoothFlags &= ~0x4000;
    Choice = 0;
}
NATIVE(0xB48AF7, booth_first_words, RTS, 0)
{
    if (BoothFlags & 0x4000) { ScreenStep = 6; return; }
    if (!(BoothFlags & 0x8000)) {
        if (!say_next(0, ShopKeeper)) { ScreenWait = WAIT_LINE; return; }
        ScreenWait = 0;
        stop_text();
        ScreenStep--;
        free_input();
        W8(0xA18F) = 0;
    }
    ScreenStep--;
}
NATIVE(0xB48B3C, booth_enter, RTS, 0)
{
    begin_booth_move(0x68);
    ScreenFlags |= 0x8001;
    ScreenFlags &= ~SCREEN_TEXT_STAYS;
    erase_text();
    ScreenWait = 0;
    bool goes = (Choice & 0xFF) != 0;
    if (goes) { say_one_of(6, ShopKeeper); walk_out_left(); }
    if (goes || !booth_paid()) {
        ScreenFlags |= SCREEN_WAITS;
        ScreenWait = 0x80;
        ScreenStep = 1;
        Choice = 0;
    } else {
        play_sound(0x066D);
        W16(0x1C63) = 0x10;
        BoothLast = 2;
        Choice |= 0x0100;
        if (PadExit != 0) { ScreenFlags |= SCREEN_WAITS; ScreenWait = 0x80; ScreenStep--; }
        else show_text(0x30, 0x2000, ShopKeeper);
    }
    ScreenStep--;
    keeper_moves();
}
NATIVE(0xB48BC8, booth_enter_again, RTS, 0)
{
    ScreenFlags |= SCREEN_WAITS;
    ScreenFlags &= ~SCREEN_TEXT_STAYS;
    erase_text();
    ScreenWait = 0x90;
    bool goes = Choice != 0;
    if (goes) { say_one_of(6, ShopKeeper); walk_out_left(); }
    if (goes || !booth_paid()) {
        ScreenFlags |= SCREEN_WAITS;
        ScreenWait = 0x80;
        Choice = 0;
        ScreenStep = 0;
        return;
    }
    play_sound(0x066D);
    u16 game = BoothFlags & 3;
    show_text(0x2A + game * 2, 0x2000, ShopKeeper);
    Choice = rom16(0xB48C41 + game * 2);
    go_to_game();
    ScreenStep -= 2;
    keeper_moves();
}
NATIVE(0xB48C6B, booth_chosen, RTS, 0)
{
    ASSUME((Choice & 0xFF) < 3);
    play_sound(0x066D);
    ScreenFlags |= SCREEN_WAITS;
    erase_text();
    show_text(rom16(0xB48CB4 + (Choice & 0xFF) * 2), 0x2000, ShopKeeper);
    Choice |= rom8(0xB48CB1 + (Choice & 0xFF));
    ScreenWait = 0x90;
    go_to_game();
    ScreenStep--;
    keeper_moves();
}
NATIVE(0xB48CBA, booth_back, RTS, 0)
{
    begin_booth_move(0xFF98);
    ScreenFlags |= 2;
    Choice = 0;
    ScreenStep = 2;
    ScreenWait = 1;
    keeper_moves();
}

/* ================ screen 1: its maker ================ */
NATIVE(0xB4A8F1, make_workshop, RTS, 0)
{
    MapFlags &= ~0x40;
    if (!music_is_kept()) start_music(0x15);
    W16(0xB8) = 0x0611;
    ScreenTexts = 0xF946;
    show_kongs();
    make_objects(0xF90F);
    kongs_walk_in(0xF64F);
    W16(0x06E8) = W16(0x06E6) = 0xFFFF;
    GiftObject = make_no_slot(0x025C);
    OBJ_5E(GiftObject) = 0x0D00;
    W16(0x06E8) = W16(0x06E6) = 0;
    set_channels(0xF299);
    lay_out(0xF2BF, 0);
    load_palette_2(0x94, 0x70, 4);
    ScreenStep = 4;
    W16(0xA18C) = 0x420C;
    W16(0xA18F) = 0x3800;
    if ((MapFlags & 4) || (Belongings & 0x2003) || !(BoatFlags & 0x8000) || (BoatFlags & 0x0438)) ScreenFlags |= 0x4200;
    make_boat_list();
    start_text_upload();
    TextAt = 0xF10C;
    fill_box(0x05CD, 0x0B, 0x0A);
    dma_to_vram(0x7000, TEXT_MAP, 0x7E, 0x0400);
    darken_text();
    TextSlide = 0xFFFF;
    unpack_picture(5);
    if (BoatFlags & 0x4000) both_fall_in();
}

/* ================ screen 5: the bears ================ */
/* $B48E65: the coins that were left are taken over when the screen is left */
NATIVE(0xB48E65, settle_coins, RTS, 0) { if (W16(0x1D45) != 0) BearCoins = W16(0x1D45); }
NATIVE(0xB48EBF, choose_answer, RTS, 0)
{
    if (!(ScreenFlags & SCREEN_CHOICE)) return;
    ScreenFlags |= SCREEN_BIT_0 | SCREEN_BIT_1;         /* arrows up and down */
    if (Choice == 0) ScreenFlags &= ~SCREEN_BIT_0;
    if (Choice == LastChoice) ScreenFlags &= ~SCREEN_BIT_1;
    if (PadNew & PAD_DOWN) {
        if ((s16)(Choice - LastChoice) < 0) { play_sound(0x076C); Choice++; }
    } else if (PadNew & PAD_UP) {
        if (Choice != 0) { play_sound(0x076C); Choice--; }
    } else return;
    highlight_choice(Choice);
}
/* $B48F1E. Quirk: also true while the text stands still and nothing is pressed: the carry of a comparison is left over. The frame then does not look whether it is over. */
static bool answers(void)
{
    if (PadNew & PadExit) { ScreenWait = ScreenStep = 1; Choice = 0; return true; }
    if (TextSlide < 0xFFFE) return false;
    if (PadNew & PAD_B) {
        if (ScreenFlags & SCREEN_CHOICE) Choice++;
        ScreenWait = 1;
    }
    return true;
}
NATIVE(0xB48F1E, answers, RTS, C) { cpu.c = answers(); }

/* $B4A196: the bear and its thing; the Kongs come from the left or from the right (a bit for each bear) */
static void kong_enters(u16 kong, u16 x, u16 stop, u16 speed)
{
    OBJ_X(kong) = x;
    OBJ_5E(kong) = stop;
    OBJ_XSPEED(kong) = OBJ_XTARGET(kong) = speed;
}
#define BEAR_IS_SANE() ASSUME(BearNumber < 13 && ScreenRecord == 0xF6AA + BearNumber * 16)
static void make_bear(void)
{
    enum { FROM_LEFT = 0x1214 };
    KONGS_ARE_SANE();
    BEAR_IS_SANE();
    Speaker = make_thing(0x0220);
    OBJ_5E(Speaker) = BearNumber;
    W16(Speaker + 0x6A) = ScreenProgress;
    u8 thing = rom8(B4(ScreenRecord + 14));
    if (thing != 0) {
        if (thing & 0x80) make_thing(0x023E);
        else {
            u16 it = make_thing(0x01FC);
            W16(Speaker + 0x68) = it;
            Tmp1A = thing;
            OBJ_5E(it) = thing * 5;
            u16 palette = take_palette(rom8(B4(ScreenRecord + 13)));
            u16 now = NewObject;
            OBJ_ATTR(now) ^= (OBJ_ATTR(now) ^ palette) & 0x0E00;
        }
        W16(NewObject + 0x5C) = Speaker;
    }
    u16 kong = ActiveKong, other = OtherKong;
    if (FROM_LEFT >> BearNumber & 1) {
        PadExit = PAD_LEFT;
        mirror_rows(0x7400, 0x1C);      /* the picture is turned round */
        ASSUME(GiftObject < 0x1480);    /* an object: above $2000 the original's sta $12,x does not reach memory */
        OBJ_X(GiftObject) = 0x60;
        OBJ_X(Speaker) = 0x0100 - OBJ_X(Speaker);
        OBJ_ATTR(Speaker) ^= 0x4000;
        kong_enters(kong, 0xFFE0, 0x60, 0x0138);
        kong_enters(other, 0xFFD0, 0x3B, 0x0138);
    } else {
        PadExit = PAD_RIGHT;
        kong_enters(kong, 0x0120, 0xA0, 0xFEC8);
        kong_enters(other, 0x0130, 0xC6, 0xFEC8);
    }
    OBJ_Y(kong) = 0xAA;
    OBJ_Y(other) = 0xA2;
    OBJ_ORDER(other) = 0xEE;
    OBJ_ORDER(kong) = 0xEF;
    OBJ_STATE(kong) = OBJ_STATE(other) = 4;
    if (BearNumber == 3 && (W16(0x061B) & 8)) OBJ_5E(Speaker + OBJECT_SIZE) = 0x4B;
}
NATIVE(0xB4A196, make_bear, RTS, 0) { make_bear(); }

/* $B4AEFB: a cabin's picture out of pieces: number (bit 7: mirrored, bit 6: in front), place in VRAM. A piece: columns, rows, address of its tiles in bank $F5 */
static u8 find_piece(u16 number, u16 list)              /* $B4AF56 */
{
    enum { PIECES = 0xF5702E };
    if (number & 0x80) Tmp1A++;
    if (number & 0x40) Tmp1C = 0x2000;
    u32 piece = PIECES + (number & 0x3F) * 4;
    Tmp1E = rom8(piece);
    Tmp20 = rom8(piece + 1);
    W16(0x22) = rom16(piece + 2);
    W16(0x24) = 0xF5;
    W16(0x26) = W16(0x28) = rom16(B4(list + 1));
    return Tmp1A;
}
NATIVE(0xB4AF56, find_piece, RTS, 0) { ASSUME(cpu.x >= 0xFA00 && cpu.x < 0xFFF0 && cpu.db == 0xB4); find_piece(cpu.a, cpu.x); }
static void draw_pieces(void)
{
    u16 list = cpu.x;
    ASSUME(list >= 0xFAC0 && list < 0xFCC0);
    for (;; list += 3) {
        Tmp1A = Tmp1C = 0;
        if (rom16(B4(list)) == 0) return;
        bool mirrored = find_piece(rom16(B4(list)), list);
        ASSUME(Tmp1E != 0 && Tmp1E <= 0x40 && Tmp20 != 0 && Tmp20 <= 0x20);
        for (u16 rows = Tmp20; rows > 0; rows--) {
            for (u16 left = Tmp1E; left > 0; left--, W16(0x22) += 2) {
                reg16(VMADDL, mirrored ? W16(0x26) + left : W16(0x26));
                if (!mirrored) W16(0x26)++;
                reg16(VMDATAL, (rom16(0xF50000 | W16(0x22)) ^ (mirrored ? 0x4000 : 0)) | Tmp1C);
            }
            W16(0x26) = W16(0x28) += 0x20;
        }
    }
}
NATIVE(0xB4AEFB, draw_pieces, RTS, 0) { draw_pieces(); }
static void write_title(void)           /* $B4AEE9 */
{
    u16 text = rom8(B4(ScreenRecord + 8));
    Tmp20 = Tmp1E = 0;
    cpu.a = text;
    original(0xB78027, RTL);
}
NATIVE(0xB4AEE9, write_title, RTS, 0) { ASSUME(ScreenRecord >= 0xF6AA && ScreenRecord < 0xF77A); write_title(); }

NATIVE(0xB4AD89, make_cabin, RTS, 0)
{
    ASSUME(BearNumber >> 8 < 13);
    WheelsBrought = Wheels | W16(0x05D1);
    if (!music_is_kept()) {
        if ((BearNumber & 0xFF00) == 0x0600 && !(W16(0x0621) & 0x10)) start_music_and(0x0104); else start_music(4);
    }
    show_kongs();
    put_kongs_in_layer(0x2000);
    GiftObject = make_no_slot(0x025C);
    OBJ_5E(GiftObject) = BearNumber;
    BearNumber = BearNumber >> 8;
    ScreenRecord = 0xF6AA + BearNumber * 16;
    W16(0xB8) = 0x0615 + BearNumber * 2;
    make_bear();
    cpu.x = rom16(B4(ScreenRecord + 6));
    draw_pieces();
    if (rom8(B4(ScreenRecord + 3)) & 0x80) make_coin_counter();
    set_channels(0xF32D);
    lay_out(0xF34D, 0);
    ScreenTexts = rom16(B4(ScreenRecord));
    ScreenSteps = rom16(B4(ScreenRecord + 11));
    ScreenStep = rom8(B4(ScreenRecord + 3)) & 0x7F;
    start_text_upload();
    write_title();
    unpack_picture(rom8(B4(ScreenRecord + 15)));
    u16 palette = rom8(B4(ScreenRecord + 2));
    if (palette == 0x1B && W8(0x0604) != 5) palette = 0x16;             /* the last one, until its machine is ready */
    load_palette(palette, 0, 0x20);
    reg8(CGADD, 0x11);
    reg8(CGDATA, 0xFF);
    reg8(CGDATA, 0x03);
    reg8(CGADD, 1);
    reg8(CGDATA, rom8(0xB4AECF + BearNumber * 2));
    reg8(CGDATA, rom8(0xB4AED0 + BearNumber * 2));
    OBJ_ATTR(Speaker) ^= (take_palette(rom16(B4(ScreenRecord + 4))) ^ OBJ_ATTR(Speaker)) & 0x0E00;
    send_four_palettes();
    darken_text();
    TalkCount = 0;
    still_layers();
    TextSlide = 0;
    W16(0x1C41) = 0;
    Choice = 0;
    DmaAndHdma = 0x1E03;
}

/* ================ screen 3: a round opening that closes ================ */
#define Opening       W16(0x15E4)       /* 0..$7F */
#define OpeningGrows  W16(0x15E6)
NATIVE(0xB4AD50, make_opening, RTS, 0)
{
    set_channels(0xF358);
    make_objects(0xF924);
    start_music(0x14);
    W16(0x46) = 0xA8DE;
    W16(0x48) = 0x7E;
    OpeningGrows = 1;
    W16(0x1C63) = 0x03C0;
    unpack_picture(6);
    DmaAndHdma = 0x0201;
}
static void send_dimmed_color(u16 light)        /* $B49DBF: blue and green, a bit more of ... than of red (probably) */
{
    u16 v = light - Tmp1A;
    if (v & 0x8000) v = 0;
    if (v >= 0x1F) v = 0x1F;
    Tmp1E = v;
    u16 red = (v >> 2) + v;
    if (red >= 0x1F) red = 0x1F;
    Tmp1C = red | v << 10;
    u16 color = v << 5 | Tmp1C;
    reg8(CGDATA, color & 0xFF);
    reg8(CGDATA, color >> 8);
}
NATIVE(0xB49DBF, send_dimmed_color, RTS, 0) { send_dimmed_color(cpu.a); }
NATIVE(0xB49D54, send_dimmed_colors, RTS, 0)
{
    static const u8 light[14] = { 0x03, 0x07, 0x0A, 0x0E, 0x11, 0x15, 0x18, 0x1C, 0x1F, 0x20, 0x22, 0x24, 0x26, 0x28 };
    ASSUME(Opening < 0x4000);
    Tmp1A = ((Opening >> 2) + Opening) >> 2;
    reg8(CGADD, 2);
    for (int i = 0; i < 14; i++) send_dimmed_color(light[i]);
}
NATIVE(0xB49DF9, run_opening, RTS, 0)
{
    enum { ROUND = 0xB4FCD2 /* 128 words */ };
    ASSUME(Opening < 0x80);
    if (--W16(0x1C63) & 0x8000 || (PadNew & PAD_START)) ScreenFlags |= 0x8000;
    u16 size = Opening;
    if (OpeningGrows == 1) {
        if (size == 0x18) { play_sound_2(0x0668); play_sound_2(0x0769); }
        size++;
        if (size >= 0x40) ScreenFlags |= SCREEN_NO_INPUT;
        if (size >= 0x7F) size = 0x7F;
    } else {
        size -= 6;
        if (size == 0x31) { play_sound_2(0x066A); play_sound_2(0x076B); }
        if (size & 0x8000) {
            bool before = ScreenFlags & SCREEN_LEAVES;
            ScreenFlags |= SCREEN_LEAVES;
            if (!before) W16(0x04EC) = 0x820F;
            size = 0;
        }
    }
    Opening = size;
    u16 r = ~rom16(ROUND + (size ^ 0x7F) * 2) & 0xFF;
    r += r >> 2;
    u16 v = ~r + 0xF0;
    Tmp1C = r >> 1 & 0xFFFE;
    for (u16 i = 0; i < 0x01C0; i += 2) {
        Tmp1A = v;
        u16 x = v & 0x01FF;
        W16(0xA15A + i) = x >= 0x0100 ? 0 : x;
        u32 sum = swapped(v) + Tmp1C;
        v = swapped(sum + (sum >> 16));
    }
}

/* ================ screen 4: the cave with a bird ================ */
NATIVE(0xB4AF94, make_bird_cave, RTS, 0)
{
    if (!music_is_kept()) start_music(0x1B);
    UploadTimeMax = 0x1400;
    make_thing(0x0272);
    make_thing(0x0274);
    set_active_kong(PlayerKind);
    if (!(GameFlags & 0x4000)) OBJ_VISIBLE(OtherKong) = 0xC000;
    BearNumber = W8(0x1C60);
    if (PLACE_FLAGS(BearNumber) & 2) W16(0x0742)--; else make_thing(0x02BA);
    make_objects(0xF938);
    original(0x80807B, RTL);
    DmaAndHdma = 1;
    send_four_palettes();
    unpack_picture(3);
}
