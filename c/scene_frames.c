/* A level's frame after the uploads: the logic programs of the table $B3A62E, one for each kind of level (LogicProgram). They read the pads, run the level's objects, move the
 * camera and the layers, collect the sprites, and let the kind's own scenery go on; then the frame is over (jump to $808006). docs/scene.md
 * The order of the calls differs between the kinds and matters: what the objects read of the camera is this frame's in some levels and the last one's in others. */
#include "scene.h"
#include "engine_level.h"

/* ---- routines of the others that are not to be had as C functions yet ---- */
/* scene.h. back: the address behind the original's `jsl $BB85C1` in this program (bank $B3), which lies on the stack while the objects run */
static bool run_objects(u16 back)       { return run_objects_of_level(0xB30000 | back); }
static void draw_drops(void)            { original(0xB6804E, RTL); }
static void draw_texts(void)            { original(0xB6804B, RTL); }
static void draw_two_long_texts(void)   { original(0x80804E, RTL); }    /* $8086C9: two texts that run by themselves ($1D8B, $1D8F), over the level that stands still */

#define LongTexts     (GameFlags2 & 0x7000)
#define FadeAndBrightness  W16(0x04EC)

#define FRAME_IS_SANE() LEVEL_IS_SANE()         /* scene.h */
static void frame_ends(void) { leave_to(0x808006); }

/* $B3A694: the level stands still: pause, or it is being left while the picture goes dark. This frame does not count. */
static void level_frozen(void)
{
    FrameCount--;
    if (LongTexts) draw_two_long_texts();
    else {
        run_fade();
        if (FadeAndBrightness == 0) {
            GameFlags &= ~FLAG_PAUSED;
            cpu.s -= 3;                 /* called with jsl, and does not come back */
            leave_by_reason();
            return;
        }
    }
    frame_ends();
}
NATIVE(0xB3A694, level_frozen, LEAVE, 0) { FRAME_IS_SANE(); level_frozen(); }

/* how nearly all of them begin; false: the level stands still, and the frame is already over */
static bool level_runs(void)
{
    cpu.db = 0x80;                      /* what read_pads() leaves for all that follows */
    if (!read_pads()) return true;
    level_frozen();
    return false;
}
/* false in all three: the level was left, and the frame is already over */
static bool run_and_follow(u16 back) { spawn_from_level(); if (!run_objects(back)) return false; update_camera(); return true; }
static bool follow_and_run(u16 back) { spawn_from_level(); update_camera(); return run_objects(back); }        /* the objects see where the camera is now */
static void sprites_end(void)    { hide_unused_sprites(); }
static void fade_and_end(void)   { run_fade(); frame_ends(); }

/* ---- levels with nothing of their own ---- */
static void plain_level(void (*layer)(void), bool bubbles, u16 back)
{
    if (!level_runs()) return;
    if (!run_and_follow(back)) return;
    layer();
    draw_level_sprites();
    if (bubbles) run_particles();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3B226, logic_unused_03, LEAVE, 0) { FRAME_IS_SANE(); plain_level(update_layer_32, true, 0xB234); }
NATIVE(0xB3B253, logic_coral, LEAVE, 0)     { FRAME_IS_SANE(); plain_level(update_layer_80, true, 0xB261); }
NATIVE(0xB3C396, logic_plain, LEAVE, 0)     { FRAME_IS_SANE(); plain_level(update_layer_sideways, false, 0xC3A4); }

/* ---- levels whose blocks change ---- */
static void changing_level(void (*layer)(void), u16 back)
{
    if (!level_runs()) return;
    if (!run_and_follow(back)) return;
    change_block();
    layer();
    draw_level_sprites();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3AC96, logic_brown_woods, LEAVE, 0)  { FRAME_IS_SANE(); changing_level(update_layer_96, 0xACA4); }
NATIVE(0xB3B2E8, logic_white_cliffs, LEAVE, 0) { FRAME_IS_SANE(); changing_level(update_layer_32, 0xB2F6); }
NATIVE(0xB3B314, logic_blue_cliffs, LEAVE, 0)  { FRAME_IS_SANE(); changing_level(update_layer_80, 0xB322); }
NATIVE(0xB3B340, logic_red_factory, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!run_and_follow(0xB34E)) return;
    change_block();
    update_layer_sideways();
    draw_level_sprites();
    sprites_end();
    run_belts();
    fade_and_end();
}

/* ---- water ---- */
/* ripple_lake() parks the stack pointer in $22, and there it stays; so S has to be what it is behind the original's jsr */
static void ripple_the_lake(void) { cpu.s -= 2; ripple_lake(); cpu.s += 2; cpu.db = 0xB3; }
NATIVE(0xB3A6C1, logic_lake, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    ripple_the_lake();
    watch_surface();
    if (!run_and_follow(0xA6D5)) return;
    change_block();
    update_layer_sideways();
    draw_level_sprites();
    run_particles();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3ACC2, logic_woods, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!run_and_follow(0xACD0)) return;
    change_block();
    update_layer_high();
    draw_level_sprites();
    watch_surface();
    run_particles();
    sprites_end();
    bend_woods();
    fade_and_end();
}
NATIVE(0xB3B934, logic_night, LEAVE, 0)
{
    FRAME_IS_SANE();
    cpu.db = 0x80;
    bool paused = read_pads();
    ripple_river();                     /* the river goes on in the pause */
    cpu.db = 0xB3;
    if (paused) { level_frozen(); return; }
    watch_surface();
    if (!run_and_follow(0xB948)) return;
    change_block();
    fetch_top_column();
    update_layer_sideways();
    draw_level_sprites();
    run_particles();
    sprites_end();
    fade_and_end();
}
/* the caves; those with water have it at the bottom */
static void cave_level(void (*layer)(void), u16 back)
{
    if (!level_runs()) return;
    if (!run_and_follow(back)) return;
    layer();
    draw_level_sprites();
    if (!(WaterLevel & 0x8000)) {
        watch_surface();
        run_particles();
        if (GameFlags & 0x10) GameFlags |= FLAG_SWAP_SIDES;     /* the pads of the next frame */
    }
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3C281, logic_unused_0c, LEAVE, 0)       { FRAME_IS_SANE(); cave_level(update_layer_80, 0xC28F); }
NATIVE(0xB3C23E, logic_cave, LEAVE, 0)            { FRAME_IS_SANE(); ripple_pool(); cave_level(update_layer_80, 0xC28F); }
NATIVE(0xB3C243, logic_flooded_cave, LEAVE, 0)    { FRAME_IS_SANE(); ripple_pool(); cave_level(update_layer_96, 0xC254); }
NATIVE(0xB3C262, logic_flooded_cave_23, LEAVE, 0) { FRAME_IS_SANE(); ripple_pool(); cave_level(update_layer_80, 0xC273); }

static void waterfall_level(void (*layer)(void), u16 back)
{
    if (!level_runs()) return;
    if (!run_and_follow(back)) return;
    layer();
    draw_level_sprites();
    sprites_end();
    run_waterfall();
    fade_and_end();
}
NATIVE(0xB3C3BF, logic_waterfalls_56, LEAVE, 0) { FRAME_IS_SANE(); waterfall_level(update_layer_32, 0xC3CD); }
NATIVE(0xB3C3EB, logic_waterfalls, LEAVE, 0)    { FRAME_IS_SANE(); waterfall_level(update_layer_80, 0xC3F9); }

/* the reefs that a fish lights. Quirk: place_spot() ends with rts and is called with jsl: one byte stays on the stack until the next frame sets it up again */
static void dark_reef(void (*layer)(void), u16 back)
{
    if (!level_runs()) return;
    if (!run_and_follow(back)) return;
    run_reef_light();
    place_spot();
    cpu.s--;
    layer();
    draw_level_sprites();
    run_particles();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3B280, logic_dark_reef_22, LEAVE, 0) { FRAME_IS_SANE(); dark_reef(update_layer_80, 0xB28E); }
NATIVE(0xB3B2B4, logic_dark_reef, LEAVE, 0)    { FRAME_IS_SANE(); dark_reef(update_layer_32, 0xB2C2); }

/* ---- mills, pipes, trees, snow, garden ---- */
NATIVE(0xB3B402, logic_pipes, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!run_and_follow(0xB410)) return;
    update_layer_80();
    draw_level_sprites();
    sprites_end();
    run_pipes();
    fade_and_end();
}
NATIVE(0xB3B555, logic_mill, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    Platform2 = Platform1;              /* the objects enter theirs again in each frame */
    Platform1 = 0;
    if (!run_and_follow(0xB569)) return;
    update_layer_80();
    open_door();
    draw_level_sprites();
    sprites_end();
    if (fade_mill(true)) cpu.db = 0xB3;
    fade_and_end();
}
NATIVE(0xB3C639, logic_lamp_mill, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!run_and_follow(0xC647)) return;
    cpu.db = 0xB3;
    choose_lamp();
    swing_lamp();
    update_layer_80();
    open_door();
    draw_level_sprites();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3BF82, logic_tree_house, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    run_tree_house();
    if (!run_and_follow(0xBF93)) return;
    open_tree();
    update_layer_32();
    draw_level_sprites();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3BC48, logic_snow, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!run_and_follow(0xBC56)) return;
    find_weather(OBJ_X(ActiveKong));
    run_snow(true);
    cpu.db = 0xB3;
    update_layer_sideways();
    draw_level_sprites();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3C4B4, logic_garden, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!follow_and_run(0xC4C6)) return;
    update_layer_32();
    draw_level_sprites();
    sprites_end();
    bend_stem(true);
    fade_and_end();
}

/* ---- one screen, no camera ---- */
NATIVE(0xB3C48B, logic_booth, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    spawn_from_level();
    if (!run_objects(0xC499)) return;
    begin_sprites();
    draw_texts();
    draw_all_objects();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3CB21, logic_snowballs, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    spawn_from_level();
    if (!run_objects(0xCB2F)) return;
    begin_sprites();
    draw_screen_sprites();
    sprites_end();
    fade_and_end();
}

/* ---- the bosses ---- */
NATIVE(0xB3C417, logic_waterfall_boss, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!run_and_follow(0xC425)) return;
    update_layer_80();
    begin_sprites();
    draw_drops();
    draw_screen_sprites();
    sprites_end();
    run_waterfall();
    fade_and_end();
}
NATIVE(0xB3CB46, logic_laboratory, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    update_camera();
    if (!run_objects(0xCB54)) return;
    begin_sprites();
    draw_screen_sprites();
    sprites_end();
    run_laboratory();
    if (SceneWanted == 0) run_liquid();
    fade_and_end();
}
NATIVE(0xB3CF8B, logic_factory_boss, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!follow_and_run(0xCF9D)) return;
    update_layer_80();
    begin_sprites();
    draw_screen_sprites();
    sprites_end();
    draw_beam();
    run_liquid();
    fade_and_end();
}
NATIVE(0xB3D174, logic_mill_boss, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!follow_and_run(0xD186)) return;
    spot_on_boss();
    cpu.s--;                            /* as in dark_reef() */
    update_layer_80();
    open_door();
    draw_level_sprites();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3D1A4, logic_reef_boss, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    if (!follow_and_run(0xD1B6)) return;
    draw_reef_boss();
    update_layer_32();
    draw_level_sprites();
    run_particles();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3D5B1, logic_castle, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (!level_runs()) return;
    update_camera();
    if (!run_objects(0xD5BF)) return;
    begin_sprites();
    draw_screen_sprites();
    sprites_end();
    run_castle();
    run_floor();
    fade_and_end();
}

/* ---- pictures without play ---- */
NATIVE(0xB3A678, logic_room, LEAVE, 0)          /* cannot be paused */
{
    FRAME_IS_SANE();
    cpu.db = 0x80;
    read_pads();
    if (!run_objects(0xA680)) return;
    begin_sprites();
    draw_all_objects();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3D552, logic_still, LEAVE, 0)         /* does not read the pads itself */
{
    FRAME_IS_SANE();
    if (GameFlags & FLAG_PAUSED) { level_frozen(); return; }
    if (!run_objects(0xD55E)) return;
    draw_level_sprites();
    sprites_end();
    fade_and_end();
}
NATIVE(0xB3D820, logic_room_19, LEAVE, 0)
{
    FRAME_IS_SANE();
    if (GameFlags & FLAG_PAUSED) { level_frozen(); return; }
    if (!run_objects(0xD82C)) return;
    update_camera();
    draw_level_sprites();
    sprites_end();
    fade_and_end();
}

/* $B3D59E: the end of the view of the lake, when the picture has gone dark */
static void leave_lake_view(void)
{
    ASSUME(W16(0x04C8) < 3);            /* SaveSlot: RecordTime ($80B4C8) reads that file of the battery memory; the menu writes 0 to 2 (c/menu_save.c asks the same) */
    original(0x80805D, RTL);
    W16(0xBA) = 0;
    cpu.a = 0x805A;
    cpu.x = 0x0080;
    leave_to(0x808003);
}
NATIVE(0xB3D59E, leave_lake_view, LEAVE, A | X) { FRAME_IS_SANE(); leave_lake_view(); }
NATIVE(0xB3D571, logic_lake_view, LEAVE, 0)
{
    FRAME_IS_SANE();
    cpu.db = 0x80;
    read_pads();
    ripple_the_lake();
    update_camera();
    if (!run_objects(0xD580)) return;
    begin_sprites();
    draw_all_objects();
    sprites_end();
    run_fade();
    if (FadeAndBrightness == 0 && W16(0x04ED) == 0) leave_lake_view(); else frame_ends();
}

/* ---- $B38076: the frame of all levels: what has to happen in the vertical blank, by the kind of level, then its logic ---- */
void native_upload_room(void), native_upload_lake(void), native_upload_woods(void), native_upload_coral(void), native_upload_cliffs(void),
     native_upload_red_factory(void), native_upload_pipes(void), native_upload_mill(void), native_upload_night(void), native_upload_snow(void),
     native_upload_tree_house(void), native_upload_plain(void), native_upload_waterfalls(void), native_upload_booth(void), native_upload_garden(void),
     native_upload_lit_mill(void), native_upload_snowballs(void), native_upload_mill_boss(void), native_upload_reef_boss(void), native_upload_flooded_cave(void),
     native_upload_cave(void), native_upload_waterfall_boss(void), native_upload_laboratory(void), native_upload_factory_boss(void), native_upload_dark_reef(void),
     native_upload_still(void), native_upload_lake_view(void), native_upload_castle(void);
static void (*const UPLOADS[])(void) = {      /* table $B380AC, by UploadProgram */
    native_upload_room, native_upload_lake, native_upload_woods, native_upload_coral, native_upload_cliffs, native_upload_red_factory, native_upload_pipes,
    native_upload_mill, native_upload_night, native_upload_woods, native_upload_snow, native_upload_tree_house, native_upload_plain, native_upload_waterfalls,
    native_upload_booth, native_upload_booth, native_upload_garden, native_upload_lit_mill, native_upload_snowballs, native_upload_mill_boss, native_upload_reef_boss,
    native_upload_plain, native_upload_coral, native_upload_waterfalls, native_upload_cliffs, native_upload_flooded_cave, native_upload_cave,
    native_upload_waterfall_boss, native_upload_laboratory, native_upload_factory_boss, native_upload_dark_reef, native_upload_still, native_upload_lake_view,
    native_upload_castle, native_upload_dark_reef, native_upload_flooded_cave,
};
static void (*const LOGIC[])(void) = {        /* table $B3A62E, by LogicProgram */
    native_logic_room, native_logic_lake, native_logic_brown_woods, native_logic_unused_03, native_logic_white_cliffs, native_logic_red_factory, native_logic_pipes,
    native_logic_mill, native_logic_night, native_logic_woods, native_logic_snow, native_logic_tree_house, native_logic_unused_0c, native_logic_waterfalls_56,
    native_logic_booth, native_logic_booth, native_logic_garden, native_logic_lamp_mill, native_logic_snowballs, native_logic_mill_boss, native_logic_reef_boss,
    native_logic_plain, native_logic_coral, native_logic_waterfalls, native_logic_blue_cliffs, native_logic_flooded_cave, native_logic_cave, native_logic_waterfall_boss,
    native_logic_laboratory, native_logic_factory_boss, native_logic_dark_reef, native_logic_still, native_logic_lake_view, native_logic_castle,
    native_logic_dark_reef_22, native_logic_flooded_cave_23, native_logic_room_19,
};
NATIVE(0xB38076, level_frame, LEAVE, 0)
{
    FRAME_IS_SANE();
    ASSUME(UploadProgram < 36 && LogicProgram < 37);
    UPLOADS[UploadProgram]();
    /* here the original asks $4212 whether the vertical blank is over, and does the same either way */
    UploadTime = 0;
    UploadQueueEnd = 0;
    LOGIC[LogicProgram]();
}
