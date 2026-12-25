/* The Kongs, 11: walks without the pad: the way into a cave, up to a chief, before a boss. States $70-$77 and the scripts that drive them ($B8F2BB-$B8FA1C).
 * A script is a list of steps in the ROM: time, routine, 0-2 words. docs/kongs.md has the steps; list of the 15 scripts: $B8F3F5. */
#include "kong.h"

enum { SCRIPTS = 0xB8F3F5 };

/* A step's routine gives its length in bytes; with ON the next one begins at once. 0: it is done again and again: the last step of a script. */
enum { ON = 0x8000, STAY = 0 };

static void partner_follows_now(void)           /* $B8F62C */
{
    if ((GameFlags & GF_PARTNER) && MountType == 0) set_state(other_kong(), STATE_FOLLOW);
}
NATIVE(0xB8F62C, partner_follows_now, RTS, 0) { partner_follows_now(); }

static void walk_fast(bool fast) { u16 d = this_data(); KD_FLAGS(d) = fast ? KD_FLAGS(d) | KD_RUNS : KD_FLAGS(d) & ~KD_RUNS; }
static void begin_walk(void)                    /* state $73 on the ground */
{
    u16 k = this_object();
    set_state(k, STATE_SCRIPT_WALK);
    kong_animation_once(0x02);
    OBJ_YSPEED(k) = 0;
}
static void put_at(u16 kong, u16 x, u16 y) { OBJ_X(kong) = x; OBJ_Y(kong) = y; }
static void set_layer(u16 kong, u16 layer) { OBJ_ATTR(kong) = (OBJ_ATTR(kong) & ~ATTR_PRIORITY) | layer; }

/* ---- the steps; a and b are their words */
static u16 step_music(u16 a, u16 b)       { music(1); return 4 | ON; }                                      /* $B8F5B9 */
static u16 step_load_music(u16 a, u16 b)  { music_load(0x20); return 4 | ON; }                              /* $B8F5C6 */
static u16 step_state(u16 a, u16 b)       { set_state(active_kong(), a); return 6; }                        /* $B8F5D3 */
static u16 step_place(u16 a, u16 b)                                                                         /* $B8F5E2: both Kongs */
{
    put_at(active_kong(), a, b);
    put_at(other_kong(), a, b);
    new_trail(0x1F, 2, 0, 0);
    return 8 | ON;
}
static u16 step_event(u16 a, u16 b)       { load_picture_set(a); return 6 | ON; }                        /* $B8F615 */
static u16 step_leave(u16 a, u16 b)       { LeaveReason = 0; leave_level(); return STAY; }                  /* $B8F624 */
static u16 step_wait_standing(u16 a, u16 b) { set_state(active_kong(), STATE_SCRIPT_STAND); return 4; }     /* $B8F641 */
static u16 step_stop(u16 a, u16 b)                                                                          /* $B8F64F */
{
    select_active_kong();
    send_partner_back();
    let_go_of_carried();
    u16 k = this_object();
    set_state(k, STATE_SCRIPT_WALK);
    OBJ_XTARGET(k) = 0;
    OBJ_YSPEED(k) = 0;
    OBJ_VISIBLE(k) = 0;
    partner_follows_now();
    return 4;
}
static u16 step_until_landed(u16 a, u16 b) { ScriptUntilLanded = 0xFFFF; return 4; }                         /* $B8F66E */
static u16 step_stand(u16 a, u16 b)                                                                         /* $B8F67A */
{
    select_active_kong();
    stand();
    set_state(this_object(), STATE_SCRIPT_STAND);
    OBJ_XTARGET(this_object()) = 0;
    partner_follows_now();
    return 4;
}
static u16 step_turn_right(u16 a, u16 b)                                                                    /* $B8F6DB: only if it looks left */
{
    select_active_kong();
    if (!looks_left(this_object())) return 4 | ON;
    kong_animation_once(0x03);
    partner_follows_now();
    return 4;
}
static u16 step_cheer(u16 a, u16 b)                                                                         /* $B8F6F9 */
{
    select_active_kong();
    kong_animation_once(0x40);
    set_state(other_kong(), STATE_SCRIPT_CHEER);
    return 4;
}
static u16 walk_away(bool left)
{
    select_active_kong();
    walk_fast(false);
    if (left) walk_left(); else walk_right();
    begin_walk();
    partner_follows_now();
    return 4;
}
static u16 step_walk_left(u16 a, u16 b)   { return walk_away(true); }                                       /* $B8F712 */
static u16 step_walk_right(u16 a, u16 b)  { return walk_away(false); }                                      /* $B8F724 */
static u16 step_walk_to(u16 a, u16 b)                                                                       /* $B8F788: until X = a */
{
    KD_FLAGS(active_data()) &= ~KD_RUNS;
    ScriptGoalX = a;
    select_active_kong();
    ScriptFromX = OBJ_X(this_object());
    begin_walk();
    if (ScriptGoalX == ScriptFromX) return 6;
    if (ScriptGoalX > ScriptFromX) walk_right(); else walk_left();
    partner_follows_now();
    return 6;
}
static u16 step_jump(u16 a, u16 b)                                                                          /* $B8F7DE */
{
    select_active_kong();
    gravity_rising();
    normal_fall_max();
    kong_animation(0x08);
    set_state(this_object(), STATE_SCRIPT_WALK);
    partner_follows_now();
    return 4;
}
static u16 step_end(u16 a, u16 b)                                                                           /* $B8F80B: the pad again */
{
    land();
    if (GameFlags & GF_PARTNER) set_state(other_kong(), STATE_FOLLOW);
    return STAY;
}
static u16 step_both_behind(u16 a, u16 b)   { set_layer(active_kong(), 0x2000); set_layer(other_kong(), 0x2000); return 4 | ON; }       /* $B8F822 */
static u16 step_front(u16 a, u16 b)         { set_layer(active_kong(), 0x3000); return 4 | ON; }            /* $B8F842 */
static u16 step_partner_front(u16 a, u16 b) { set_layer(other_kong(), 0x3000); return 4 | ON; }             /* $B8F852 */
static u16 step_partner_comes(u16 a, u16 b)                                                                 /* $B8F862: if there is none it walks in from the right as far as X = a */
{
    if (GameFlags & GF_PARTNER) return 6 | ON;
    u16 k = other_kong();
    OBJ_5C(k) = a;
    select_other_kong();
    set_state(k, STATE_SCRIPT_OTHER);
    put_at(k, 0x0300, 0x01A0);
    OBJ_ATTR(k) |= ATTR_FLIP_X;
    walk_fast(false);
    walk_left();
    gravity_rising();
    normal_fall_max();
    kong_animation(0x08);
    select_active_kong();
    return 6 | ON;
}
static u16 step_078f(u16 a, u16 b)        { W16(0x078F) = 6; return 4; }                                    /* $B8F8B7 */
static u16 step_make_three(u16 a, u16 b)                                                                    /* $B8F8C3 */
{
    make_object(0x036C);
    make_object(0x036E);
    spawn_hidden(0x035C);
    OBJ_5C(NewObject) = 5;
    return 4;
}
static u16 step_make(u16 a, u16 b)        { make_object(a); return 6; }                                     /* $B8F8E5 */
static void begin_float(bool left, bool fast)   /* state $72: without gravity */
{
    walk_fast(fast);
    if (left) walk_left(); else walk_right();
    OBJ_YSPEED(this_object()) = 0;
}
static u16 step_partner_floats(u16 a, u16 b)                                                                /* $B8F8F2 */
{
    select_other_kong();
    begin_float(false, true);
    kong_animation_once(0x02);
    set_state(this_object(), STATE_SCRIPT_FLOAT);
    select_active_kong();
    return 4;
}
static u16 step_float_left(u16 a, u16 b)                                                                    /* $B8F91C */
{
    select_active_kong();
    begin_float(true, false);
    kong_animation_once(0x02);
    set_state(this_object(), STATE_SCRIPT_FLOAT);
    return 4;
}
static void own_palette(void) { set_palette(this_object(), this_object() == Kong1Object ? 7 : 8); }         /* $B8F994 */
NATIVE(0xB8F994, own_palette, RTS, 0) { own_palette(); }
static void drift(u16 x, u16 speed)
{
    u16 k = this_object();
    put_at(k, x, 0x01E0);
    OBJ_XSPEED(k) = OBJ_XTARGET(k) = speed;
    OBJ_ATTR(k) = (OBJ_ATTR(k) & ~ATTR_FLIP_X) | (speed & 0x8000 ? ATTR_FLIP_X : 0);
    kong_animation_once(0x3F);
    own_palette();
}
static u16 step_drift_together(u16 a, u16 b)                                                                /* $B8F942: from both sides */
{
    select_other_kong();
    drift(0x02B0, 0xFF40);
    select_active_kong();
    drift(0x0160, 0x00C0);
    return 4;
}
static u16 step_float_right(u16 a, u16 b)                                                                   /* $B8F9A4 */
{
    select_active_kong();
    begin_float(false, true);
    kong_animation_once(0x04);
    set_state(this_object(), STATE_SCRIPT_FLOAT);
    partner_follows_now();
    return 4;
}
static u16 step_fall(u16 a, u16 b)                                                                          /* $B8F9CD */
{
    select_active_kong();
    gravity_falling();
    normal_fall_max();
    kong_animation(0x08);
    set_state(this_object(), STATE_SCRIPT_JUMP);
    partner_follows_now();
    return 4;
}
static u16 step_box(u16 a, u16 b)         { body_box(ScriptTime); return 4 | ON; }                          /* $B8F9F0 */
static u16 step_poke(u16 a, u16 b)        { W16(a) = b; return 8 | ON; }                                    /* $B8F9FA: a word of memory */
static u16 step_wait_for(u16 a, u16 b)                                                                      /* $B8FA09: until somebody sets one of the bits a in $194F */
{
    if (!(a & W16(0x194F))) return STAY;
    W16(0x194F) &= ~a;
    return 6 | ON;
}

static const struct { u16 address; u16 (*run)(u16 a, u16 b); } steps[] = {
    {0xF5B9, step_music}, {0xF5C6, step_load_music}, {0xF5D3, step_state}, {0xF5E2, step_place}, {0xF615, step_event}, {0xF624, step_leave}, {0xF641, step_wait_standing}, {0xF64F, step_stop},
    {0xF66E, step_until_landed}, {0xF67A, step_stand}, {0xF6DB, step_turn_right}, {0xF6F9, step_cheer}, {0xF712, step_walk_left}, {0xF724, step_walk_right}, {0xF788, step_walk_to},
    {0xF7DE, step_jump}, {0xF80B, step_end}, {0xF822, step_both_behind}, {0xF842, step_front}, {0xF852, step_partner_front}, {0xF862, step_partner_comes}, {0xF8B7, step_078f},
    {0xF8C3, step_make_three}, {0xF8E5, step_make}, {0xF8F2, step_partner_floats}, {0xF91C, step_float_left}, {0xF942, step_drift_together}, {0xF9A4, step_float_right}, {0xF9CD, step_fall},
    {0xF9F0, step_box}, {0xF9FA, step_poke}, {0xFA09, step_wait_for},
};

/* $B8F3A4: begins the step at ScriptPos, and those behind it as long as they say so */
static void begin_steps(void)
{
    cpu.db = 0xB8;
    ScriptTime = 0;
    for (;;) {
        u32 step = 0xB80000 | (u16)(rom16(SCRIPTS + ScriptNumber * 2) + ScriptPos);
        ScriptTime += rom16(step);
        ScriptGoalX = 0;
        ScriptUntilLanded = 0;
        u16 address = rom16(step + 2), result = STAY;
        unsigned i = 0;
        while (i < sizeof steps / sizeof steps[0] && steps[i].address != address) i++;
        ASSUME(i < sizeof steps / sizeof steps[0]);         /* all 15 scripts use only these */
        result = steps[i].run(rom16(step + 4), rom16(step + 6));
        ScriptPos += result & ~ON;
        if (!(result & ON)) return;
    }
}

/* $B8F39B */
void start_script(u16 number)
{
    ASSUME(number < 15 && number != 4);         /* the list has 15; number 4 is empty */
    ScriptNumber = number;
    ScriptPos = 0;
    begin_steps();
}
NATIVE(0xB8F39B, start_script, RTS, 0) { start_script(cpu.a); }

/* $B8F35B: a step lasts until the goal is reached or passed, until the Kong stands on the ground, or some frames */
void run_script(void)
{
    u16 k = this_object();
    if (k == OtherKong) return;
    if (ScriptTime == 0) { begin_steps(); return; }
    if (ScriptGoalX != 0) {
        if (ScriptGoalX != OBJ_X(k)) {
            bool before = ScriptGoalX >= OBJ_X(k);
            Tmp3A = Tmp3A >> 1 | (before ? 0x8000 : 0);
            if (before == (ScriptGoalX >= ScriptFromX)) return;
        }
        OBJ_X(k) = ScriptGoalX;
        OBJ_X_FRACTION(k) = 0;
        OBJ_XSPEED(k) = 0;
        OBJ_XPUSH(k) = 0;
        OBJ_XTARGET(k) = 0;
        begin_steps();
    } else if (ScriptUntilLanded != 0) {
        if (OBJ_GROUND_BELOW(k) != 0) return;
        ScriptUntilLanded = 0;
        begin_steps();
    } else ScriptTime--;
}
NATIVE(0xB8F35B, run_script, RTS, 0) { run_script(); }

/* ---- the states ---- */

NATIVE(0xB8F2BB, state_script_hidden, OBJ, 0) { y_is_this(); run_script(); }                                             /* 70 */
NATIVE(0xB8F2C1, state_script_stand, OBJ, 0)  { y_is_this(); run_animation_keep_state(); run_script(); }                 /* 71 */
static void script_float(void)
{
    approach_x_target(0x0B);
    move_freely();
    run_animation_keep_state();
    run_script();
}
NATIVE(0xB8F2CE, state_script_float, OBJ, 0) { ASSUME(is_object(CurObject)); script_float(); }      /* $B8F2CB runs into it with another Y */                                          /* 72 */
NATIVE(0xB8F2CB, state_script_jump, OBJ, 0)  { y_is_this(); kong_gravity(); script_float(); }                            /* 76 */
NATIVE(0xB8F2E2, state_script_walk, OBJ, 0)                                                                 /* 73 */
{
    y_is_this();
    kong_gravity();
    approach_goal();
    walk_move();
    run_animation_keep_state();
    run_script();
}
/* 74: the partner that step_partner_comes() has called: walks to X = OBJ_5C, then it is the partner as usual */
NATIVE(0xB8F2F6, state_script_other, OBJ, 0)
{ y_is_this();
    kong_gravity();
    approach_goal();
    u16 k = this_object();
    if (OBJ_X(k) >= 0x02D0) { move_freely(); run_animation_keep_state(); return; }                          /* still out of the picture: no walls there */
    if (OBJ_5C(k) < OBJ_X(k)) { walk_move(); run_animation_keep_state(); return; }
    set_state(k, STATE_FOLLOW);
    GameFlags |= GF_PARTNER;
    new_trail(0x1F, 2, 0, 0);
}
/* 75: the Kong begins the level with the script OBJ_5C */
NATIVE(0xB8F339, state_script_start, OBJ, 0)
{
    u16 k = cpu.y;                              /* the object being run; the script's first step may choose another one as such */
    ASSUME(is_object(k));
    set_state(k, STATE_SCRIPT_HIDDEN);
    start_script(OBJ_5C(k));
}
NATIVE(0xB8F348, state_script_cheer, OBJ, 0)                                                                /* 77 */
{
    y_is_this();
    set_state(this_object(), STATE_SCRIPT_STAND);
    kong_animation_once(0x40);
    run_script();
}
