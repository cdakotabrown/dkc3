/* The frames of the map and of the six screens inside its places: the modes that load_map() and load_screen() start (c/map_modes.c). Each one sends to the picture what the
 * last frame has prepared, reads the pads, goes on with its own things and collects the sprites. At its end it either waits for the next picture ($808006) or, when the
 * picture has gone dark, starts the next mode ($808003). docs/map.md */
#include "map.h"

#define BoatFlags     W16(0x0611)
#define BoothFlags    W16(0x0613)
#define ErupTime      W16(0x1D39)
#define Wreck         W16(0x1C97)
#define CounterObject W16(0x18DF)
#define Lives         W16(0x05D5)
#define AreaPlace     W16(0x05E9)       /* the area's place on the whole map */
#define MapKongX      W16(0x05F1)       /* where the Kongs were in the area; 0 = begin at the place */
#define LineColors    W8(0xA18F)        /* of the line that is chosen: flickers when it is taken */
enum { LINE_COLOR = 0x42 };
#define FadeAndBrightness  W16(0x04EC)

/* routines that exist only as the original's entries, with their arguments and results in cpu */
void native_run_workshop_picture(void), native_choose_boat(void), native_take_boat(void), native_move_boat_list(void);
void native_send_booths(void), native_run_glare(void), native_run_lamps(void), native_slide_booth_text(void), native_choose_booth_line(void), native_take_booth_line(void),
     native_move_booths(void);
void native_run_cabin_text(void), native_choose_answer(void), native_answers(void), native_settle_coins(void), native_send_first_lines(void);
void native_send_light(void), native_choose_in_cave(void), native_goes_on_in_cave(void);
void native_send_dimmed_colors(void), native_run_opening(void), native_shake_area(void);
void native_leave_area(void), native_keep_kongs(void), native_enter_place(void), native_draw_flags(void), native_draw_wreck(void), native_draw_explosions(void),
     native_draw_smoke(void), native_draw_waves(void);

/* ---- routines of the others that are not to be had as C functions yet ---- */
/* scene.h. back: the address behind the original's `jsl $BB85C1` in this frame, in bank $B4 */
static bool run_objects(u16 back)       { return run_objects_checked(0xB40000 | back); }
static void draw_texts(void)            { original(0xB6804B, RTL); }
/* $BBADD4. The counter, the pair and the clock are objects or none; the display reads their blocks through the address (c/world_status.c). Seen invented:
 * $18DF = $01xx, a block in the stack page, which the original's code and the C do not share */
static bool is_object_or_none(u16 o) { return o == 0 || is_object(o); }
static void draw_status_of_map(void)
{
    ASSUME(is_object_or_none(CounterObject) && is_object_or_none(W16(0x18E1)) && is_object_or_none(W16(0x18E3)));
    original(0xBB8606, RTL);
}
static void draw_all_bananas(void)      { original(0xB7E864, RTL); }
static void load_game(void)             { original(0x808066, RTL); }    /* $8092EB */
static void swap_players(void)          { original(0x80804B, RTL); }    /* $809399 */

/* ---- what they have in common ---- */
/* What a frame may rely on, since it runs every object: objects_have_routines() of scene.h, and the two Kongs are the first two blocks. */
static bool objects_are_whole(void)
{
    return objects_have_routines() && ((ActiveKong == 0x0878 && OtherKong == 0x08E6) || (ActiveKong == 0x08E6 && OtherKong == 0x0878));
}
#define FRAME_IS_SANE() ASSUME(objects_are_whole())
static void start_mode(u8 bank, u16 routine) { cpu.a = routine; cpu.x = bank; leave_to(0x808003); }
static void go_to_map(void)             { start_mode(0xB4, 0xB087); }
static void go_to_screen(void)          { start_mode(0xB4, 0x807B); }
static void go_to_level(void)           { start_mode(0x80, 0x8493); }
static bool demo_ends(void)             { if (!(GameFlags & 0x8000)) return false; start_mode(0x80, 0x803F); return true; }
static void frame_ends(void)            { hide_unused_sprites(); run_fade(); leave_to(0x808006); }

static void send_picture(u16 dma_and_hdma)
{
    cpu.db = 0xB4;
    ASSUME(!(dma_and_hdma & 0xFC));     /* DMA: channel 0 for the sprites, 1 for the text's lines. The others are HDMA's; started as DMA they would send what their registers happen to hold */
    reg16(MDMAEN, dma_and_hdma);
    send_uploads();
    send_palette();
}
static void picture_is_sent(void) { picture_on(); UploadTime = 0; UploadQueueEnd = 0; }
static void pads(void) { cpu.db = 0x80; read_pads(); cpu.db = 0xB4; }         /* $8089CA makes its own bank the data bank: the pause's sounds are written through it */

/* channel 1 sends the texts' lines in the next vertical blank only when a new one is there; then it starts to slide in */
static void start_new_text(u16 slide)
{
    bool new = ScreenFlags & SCREEN_NEW_TEXT;
    ScreenFlags &= ~SCREEN_NEW_TEXT;
    if (new) TextSlide = slide;
    DmaAndHdma = new ? 3 : 1;
}
/* is it time for the screen's next step? */
static bool step_is_due(void)
{
    if (ScreenWait == 0 || --ScreenWait != 0) return false;
    ScreenWait++;                       /* 1: the steps come frame by frame until one of them waits */
    return !(ScreenStep & 0x8000);
}
static void run_step(u16 steps, u16 a)  /* a table of addresses; a: what A holds when the step begins */
{
    ASSUME(ScreenStep < 7);
    cpu.a = a;
    cpu.x = ScreenStep * 2;
    original(B4(rom16(B4(steps + ScreenStep * 2))), RTS);
}

/* ================ $B4813A, the workshop ================ */
static bool workshop_is_left(void)      /* false: the frame goes on */
{
    if (!(GameFlags & 1)) {
        if (ScreenFlags & SCREEN_WAITS) { if (PadNew & PAD_B) hurry(); }
        else {
            if (skips_text()) return false;
            if (!(ScreenFlags & SCREEN_NO_INPUT)) {
                if (!(ScreenFlags & 0x4F)) native_choose_boat();
                if (!(ScreenStep & 0x8000)) { native_take_boat(); if (cpu.c) return false; }
                native_move_boat_list();
            }
        }
        if (!(ScreenFlags & SCREEN_LEAVES)) return false;
    }
    if (FadeAndBrightness != 0) return false;
    if (demo_ends()) return true;
    MapArea = 0;
    BoatFlags &= ~0x4000;
    if (Choice != 0) {
        WholeMapPart = Choice - 1;
        ScreenNumber |= 0x8000;
        MapFlags |= 4;
    }
    go_to_map();
    return true;
}
NATIVE(0xB4813A, workshop_frame, LEAVE, 0)
{
    FRAME_IS_SANE();
    enum { STEPS = 0x83F3 };
    send_picture((DmaAndHdma & 1) | 0x7E00);
    send_text(0x72E0);
    bool new_boat = BoatFlags & 0x0100;
    BoatFlags &= ~0x0100;
    if (new_boat) {
        ASSUME(W16(0x1C43) != 0 && W16(0x1C43) <= 0x1000);      /* the list's size in bytes. 0 means 64 KiB to DMA, and more than this goes on behind $7EFFFF at $7E0000: both send
                                                                 * the stack page, which the C does not fill as the original does */
        reg16(VMADDL, 0x7400);
        copy_to_vram(TEXT_MAP, 0x7E, W16(0x1C43));
    }
    native_run_workshop_picture();
    slide_text();
    picture_is_sent();
    pads();
    start_new_text(0xFFC4);
    if (step_is_due()) run_step(STEPS, ScreenStep * 2);
    if (workshop_is_left()) return;

    if (!run_objects(0x8237)) return;
    begin_sprites();
    draw_all_objects();
    cpu.db = 0xB4;
    bool lit = ScreenFlags & 0x0200 || (ScreenFlags & 0x0100 && FrameCount & 2);
    W16(0xA18F) = 0x3800 | (lit ? LINE_COLOR : 0);
    frame_ends();
}

/* ================ $B4874E, the booths ================ */
static bool booths_are_left(void)
{
    if (W16(0x1C63) != 0 && --W16(0x1C63) != 0) { if (!(ScreenFlags & SCREEN_LEAVES)) return false; }
    else {
        ScreenFlags &= ~0x8000;
        if (!(GameFlags & 1)) {
            if (ScreenFlags & SCREEN_WAITS) { if (PadNew & PAD_B && CounterObject == 0 && !(BoothFlags & 0x10)) hurry(); }
            else if (!(BoothFlags & 0x4000)) {
                if (skips_text()) return false;
                if (!(ScreenFlags & SCREEN_NO_INPUT)) {
                    if (!(ScreenFlags & 0x4F)) native_choose_booth_line();
                    native_take_booth_line();
                    if (cpu.c) return false;
                    native_move_booths();
                }
            }
            if (!(ScreenFlags & SCREEN_LEAVES)) return false;
        }
    }
    if (FadeAndBrightness != 0) return false;
    if (demo_ends()) return true;
    W16(0x054B) = PathTaken;            /* what was taken (probably); the level of the game reads it */
    W16(0x0543) = 0;
    if (Choice == 0) { go_to_map(); return true; }
    LevelNumber = 0x4D;
    W16(0x0549) = Choice >> 5 & 7;
    go_to_level();
    return true;
}
NATIVE(0xB4874E, booths_frame, LEAVE, 0)
{
    FRAME_IS_SANE();
    enum { STEPS = 0x8A8A, STEPS_LATER = 0x8A98 };
    send_picture((DmaAndHdma & 1) | 0xFE00);
    native_send_booths();
    picture_is_sent();
    pads();
    native_run_glare();
    native_run_lamps();
    start_new_text(0xFFD1);
    native_slide_booth_text();
    if (step_is_due()) run_step(BoothFlags & 4 ? STEPS : STEPS_LATER, BoothFlags);
    if (booths_are_left()) return;

    W8(0xA190) = 0x6C - W8(0xA18C);
    if (!run_objects(0x8884)) return;
    update_bananas();
    begin_sprites();
    if (!(BoothFlags & 0x10)) draw_marker(0xFC2B, 0);
    draw_status_of_map();
    draw_all_objects();
    draw_all_bananas();
    cpu.db = 0xB4;
    if (ScreenFlags & 0x0200) LineColors = LINE_COLOR;
    else if (ScreenFlags & 0x8100) LineColors = FrameCount & 2 ? LINE_COLOR : 0;
    frame_ends();
}

/* ================ $B48D82, the bears' cabins ================ */
/* 3 bytes each: routine, number of the next step */
static void run_cabin_step(void)
{
    u16 step = ScreenStep * 3 + ScreenSteps;
    ASSUME(ScreenStep < 0x40 && ScreenSteps >= 0x8000);
    ScreenStep = rom8(B4(step + 2));
    TextAt = rom16(B4(step));
    cpu.a = TextAt; cpu.y = 2;
    original(B4(TextAt), RTS);
}
static bool cabin_is_left(void)
{
    if (!(GameFlags & 1)) {
        if (ScreenFlags & SCREEN_WAITS) { if (PadNew & (PathTaken | PAD_B)) hurry(); }
        else {
            native_choose_answer();
            native_answers();
            if (cpu.c) return false;
        }
        if (!(ScreenFlags & SCREEN_LEAVES)) return false;
    }
    if (FadeAndBrightness != 0) return false;
    if (demo_ends()) return true;
    native_settle_coins();
    go_to_map();
    return true;
}
NATIVE(0xB48D82, cabin_frame, LEAVE, 0)
{
    FRAME_IS_SANE();
    send_picture(DmaAndHdma & 0xFF01);
    send_text(0x7EE0);
    bool first_lines = W16(0x1C91) & 1;
    W16(0x1C91) &= ~1;
    if (first_lines) native_send_first_lines();
    native_run_cabin_text();
    picture_is_sent();
    if (!(ScreenFlags & SCREEN_NO_INPUT)) pads();
    bool new = ScreenFlags & SCREEN_NEW_TEXT;
    ScreenFlags &= ~SCREEN_NEW_TEXT;
    W8(0x04E4) = new ? 3 : 1;           /* the low byte of DmaAndHdma: the channels of HDMA stay */
    if (step_is_due()) run_cabin_step();
    if (cabin_is_left()) return;

    begin_sprites();
    if (ScreenFlags & SCREEN_BIT_0 && FrameCount & 0x10) draw_marker(0xFCB1, 0x3800);          /* the two markers blink in turn */
    if (ScreenFlags & SCREEN_BIT_1 && !(FrameCount & 0x10)) draw_marker(0xFCB7, 0xB800);
    draw_status_of_map();
    W16(0x46) = 0x0200;
    if (!run_objects(0x8EAF)) return;
    draw_all_objects();
    frame_ends();
}

/* ================ $B49930, the cave with the save ================ */
static bool cave_is_left(void)
{
    if (ScreenFlags & SCREEN_WAITS) { if (PadNew & (PAD_B | 0x0200)) hurry(); }
    else {
        if (!(GameFlags2 & 0x20)) native_choose_in_cave();
        native_goes_on_in_cave();
        if (cpu.c) return false;
    }
    if (!(ScreenFlags & SCREEN_LEAVES) || FadeAndBrightness != 0) return false;
    if (demo_ends()) return true;
    if (GameFlags2 & 0x20) start_mode(0x80, 0x8048);        /* what the game has collected so far; it saves first */
    else go_to_map();
    return true;
}
NATIVE(0xB49930, cave_frame, LEAVE, 0)
{
    FRAME_IS_SANE();
    enum { STEPS = 0x9A15 };
    send_picture((DmaAndHdma & 1) | 0xFE00);
    send_text(0x72E0);
    native_send_light();                /* its 0 in Y is what cave_talk() uses, see there; reading the pads leaves it alone outside of demonstrations */
    slide_text();
    picture_is_sent();
    flicker_light();
    pads();
    ASSUME(DemoMode == 0);
    start_new_text(0xFFC4);
    if (step_is_due()) run_step(STEPS, ScreenStep * 2);
    if (cave_is_left()) return;

    if (!run_objects(0x99FD)) return;
    begin_sprites();
    draw_texts();
    draw_all_objects();
    frame_ends();
}

/* ================ $B49CD3, the round opening: the game is over ================ */
NATIVE(0xB49CD3, opening_frame, LEAVE, 0)
{
    FRAME_IS_SANE();
    send_picture(DmaAndHdma);
    native_send_dimmed_colors();
    picture_is_sent();
    pads();
    native_run_opening();
    if (ScreenFlags & SCREEN_LEAVES && FadeAndBrightness == 0) {
        if (TwoPlayerMode != 2) { leave_to(0x8082EC); return; }
        u16 time0 = PlayTime0, time1 = PlayTime1;       /* two players: the file is read again, with five lives; the other one's turn. The time is not given back */
        load_game();
        Lives = 5;
        PlayTime1 = time1;
        PlayTime0 = time0;
        swap_players();
        go_to_map();
        return;
    }
    if (!run_objects(0x9D40)) return;
    begin_sprites();
    draw_all_objects();
    frame_ends();
}

/* ================ $B49ED0, the cave with a bird that is still there ================ */
NATIVE(0xB49ED0, bird_cave_frame, LEAVE, 0)
{
    FRAME_IS_SANE();
    send_picture(DmaAndHdma);
    native_shake_area();
    scroll(BG2VOFS, cpu.a);
    picture_is_sent();
    cpu.db = 0x80;
    read_pads();
    if (PadNew & 0x0600) ScreenFlags |= 0x20;
    if (!run_objects(0x9F10)) return;
    begin_sprites();
    if (CounterObject != 0) draw_status_of_map();
    draw_all_objects();
    hide_unused_sprites();
    run_fade();
    if (FadeAndBrightness != 0 || W16(0x04ED) != 0) { leave_to(0x808006); return; }
    ScreenFlags = 0;
    FrameRoutine = NextFrameRoutine = 0x8362;
    go_to_map();
}

/* ================ $B4B179, the map ================ */
void native_upload_area_0(void), native_upload_area_1(void), native_upload_area_2(void), native_upload_area_3(void), native_upload_area_4(void), native_upload_area_5(void),
     native_upload_area_6(void), native_upload_area_7(void), native_upload_area_8(void);
void native_run_area_0(void), native_run_area_1(void), native_run_area_2(void), native_run_area_3(void), native_run_area_4(void), native_run_area_5(void),
     native_run_area_6(void), native_run_area_7(void), native_run_area_8(void);
/* $B4BBF7, $B4BC11 */
static void upload_area(void)
{
    static void (*const UPLOADS[])(void) = { native_upload_area_0, native_upload_area_1, native_upload_area_2, native_upload_area_3, native_upload_area_4, native_upload_area_5,
                                             native_upload_area_6, native_upload_area_7, native_upload_area_8 };
    ASSUME(MapArea <= 8);
    UPLOADS[MapArea]();
}
static void run_area(void)
{
    static void (*const FRAMES[])(void) = { native_run_area_0, native_run_area_1, native_run_area_2, native_run_area_3, native_run_area_4, native_run_area_5,
                                            native_run_area_6, native_run_area_7, native_run_area_8 };
    ASSUME(MapArea <= 8);
    FRAMES[MapArea]();
}

static void go_to_screen_quietly(void) { FrameRoutine = NextFrameRoutine = 0x8348; go_to_screen(); }

/* the picture is dark: where to? */
static void leave_the_map(void)
{
    if (demo_ends()) return;
    bool to_b2 = MapFlags2 & 0x0400;
    MapFlags2 &= ~0x0400;
    if (to_b2) { start_mode(0xB2, 0x84D0); return; }
    cpu.db = 0xB4;
    MapFlags &= ~0x4000;
    bool new_part = MapFlags2 & 4;
    MapFlags2 &= ~4;
    if (!new_part) {
        bool others_turn = MapFlags & 0x2000;
        MapFlags &= ~0x2000;
        if (others_turn) { swap_players(); go_to_map(); return; }
    }
    MapKongX = 0;
    if (MapPlace == 0) {                /* on a path that leads out of the area */
        native_leave_area();
        MapPlace = AreaPlace;
        MapArea = 0;
        go_to_map();
        return;
    }
    u16 kind = rom8(B4(place_record(MapPlace) + PLACE_KIND));
    if (kind >= 2 && MapArea == 0 && kind & 0x40) {         /* an area */
        MapArea = kind & 0x3F;
        AreaPlace = MapPlace;
        MapPlace = 0;
        go_to_map();
    } else if (kind < 2 || (kind == 2 && MapArea != 0)) { ScreenNumber = kind * 2; go_to_screen(); }
    else if (kind < 0x10) { ScreenNumber = swapped(kind - 3) | 0x0A; go_to_screen(); }         /* a bear */
    else if (kind & 0x80) { ScreenNumber = 8; go_to_screen_quietly(); }
    else if (kind < 0x1D) { ScreenNumber = kind << 8 | 8; go_to_screen_quietly(); }
    else {
        LevelNumber = kind;
        native_keep_kongs();
        FrameRoutine = NextFrameRoutine = 0x8348;
        go_to_level();
    }
}

/* the things that are no objects. Quirk: on the whole map A is not the area's number any more when it is compared, but what the drawing left there */
static void draw_things(void)
{
    cpu.a = MapArea;
    if (MapArea == 0) {
        native_draw_flags();
        if (Wreck != 0) {
            if (OBJ_5C(Wreck) != 0) { cpu.a = 0x20; native_draw_wreck(); }
            cpu.a = 0x10;
            native_draw_wreck();
        }
    }
    if (cpu.a == 8) native_draw_explosions();
    if (cpu.a == 3) native_draw_smoke();
    if (OBJ_STATE(ActiveKong) == 9 && WholeMapPart != 3) native_draw_waves();
}
NATIVE(0xB4B179, map_frame, LEAVE, 0)
{
    FRAME_IS_SANE();
    send_picture(DmaAndHdma);
    upload_area();
    picture_is_sent();
    if (FadeStep == 0 && MapFlags & 0x2000 && !(MapFlags2 & 4) && ErupTime == 0) {       /* the next player's turn: a moment, then the picture goes dark */
        bool waits = ScreenFlags & SCREEN_WAITS;
        ScreenFlags |= SCREEN_WAITS;
        if (!waits) ScreenWait = 0x20;
    }
    u16 kong = ActiveKong;
    if (MapPlace != 0 && OBJ_STATE(kong) & 0x8000) { OBJ_STATE(kong) &= 0x7FFF; show_place_name(2); }
    pads();

    bool stands_still = false;
    if (MapArea == 0 || !(MapFlags & 0x2000)) { run_area(); stands_still = GameFlags & 1; }
    if (!stands_still) {
        bool waits = ScreenFlags & SCREEN_WAITS;
        if (waits && --ScreenWait == 0) { set_brightness(0x820F); waits = false; }
        if (!waits && !(MapFlags & 0x2000)) native_enter_place();
    }
    begin_sprites();
    /* The list of paths belongs to the area's record: only $B4B0CE and $B4B436 write it, each together with the record (c/things_map.h asks the same). The Kong's own code
     * walks along it. Seen invented: $1C4F = $03 for $12; the records read from there are no paths, and the points copied (walk_path(), c/map_walk.c) run on through low memory */
    ASSUME(AreaPaths == rom16(B4(AreaRecord + 8)));
    if (!run_objects(0xB225)) return;
    draw_texts();
    draw_all_objects();
    cpu.db = 0xB4;
    draw_things();
    hide_unused_sprites();
    if (MapArea != 0 && MapPlace == 0 && ScreenFlags & SCREEN_WAITS && OBJ_5C(ActiveKong) != 0) { leave_to(0x808006); return; }        /* they are still on their way out */
    run_fade();
    if (FadeAndBrightness != 0) leave_to(0x808006); else leave_the_map();
}
