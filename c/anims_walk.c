/* Routines of the animation scripts, part 1 ($B9A65D-$B9A91D): the Kong on the ground. docs/anims.md
 * The animations of standing, walking and running each keep a routine that looks, after every step, whether another of them fits
 * better now; and these routines are where every action of a Kong ends ("land": $B9A595, "stand": $B9A598 for the other banks).
 * State and animation go together: on foot by what is carried, on an animal by its kind. */
#include "anims.h"
/* A, X and Y at the end of the "show" routines are results: the Kongs' code goes on with X, and hands A on to the routine that makes
 * the Kong's box ($BCE2D4), which tests a flag with whatever is in it (c/kong_calls.h, body_box). They are what the new animation's
 * first step leaves (the engine's C sets them), except on the one way that says otherwise. */

/* state and animation of a Kong for standing, walking, running: on foot free, with a thing, with the partner; on an animal with a thing.
 * On an animal without a thing: a table of 4 words pairs (state, animation), one pair for each kind of animal. */
typedef struct { u16 free_animation, thing_animation, partner_state, partner_animation; u32 riding; u16 riding_thing_animation; } Gait;
static void show_gait(const Gait *g)
{
    u16 o = run_object();
    if (MountType == 0) {
        if (Carried == 0)              { OBJ_STATE(o) = STATE_WALK; begin_kong_animation(g->free_animation); }
        else if (Carried == OtherKong && g->partner_state) { OBJ_STATE(o) = g->partner_state; begin_kong_animation(g->partner_animation); }
        else                           { OBJ_STATE(o) = STATE_CARRY; begin_kong_animation(g->thing_animation); }
    } else if (Carried == 0) {
        u16 kind = MountType - TYPE_ELEPHANT;                 /* 0, 4, 8, 12; anything else reads behind the table as the original does */
        OBJ_STATE(o) = rom16(g->riding + kind);
        begin_animal_animation(rom16(g->riding + 2 + kind));
    } else {
        OBJ_STATE(o) = STATE_RIDE_CARRY;
        begin_animal_animation(g->riding_thing_animation);
    }
}

/* $B9A6F2: the Kong stands */
void show_standing(void) { static const Gait g = { 0x01, 0x11, STATE_TEAM_WALK, 0x2B, 0xB9A753, 0 }; show_gait(&g); }
NATIVE(0xB9A6F2, show_standing, RTS, A | X | Y) { show_standing(); }
/* $B9A6EE: the same for other banks (through $B9A598) */
NATIVE(0xB9A6EE, show_standing_far, RTL, A | X | Y) { show_standing(); }
NATIVE(0xB9A598, enter_show_standing_far, RTL, A | X | Y) { show_standing(); }          /* where other banks call it */

/* $B9A763: it walks */
void show_walking(void) { static const Gait g = { 0x02, 0x12, STATE_TEAM_WALK, 0x2C, 0xB9A7C4, 1 }; show_gait(&g); }
NATIVE(0xB9A763, show_walking, RTS, A | X | Y) { show_walking(); }

/* $B9A7D4: it runs. With the partner on the shoulders as with a thing: there is no running for the team (the state STATE_CARRY is then
 * the wrong one; that way was never seen running, the walking states of the team do not set KD_RUNS, probably). */
void show_running(void) { static const Gait g = { 0x04, 0x12, 0, 0, 0xB9A823, 2 }; show_gait(&g); }
NATIVE(0xB9A7D4, show_running, RTS, A | X | Y) { show_running(); }

/* $B9A833: if the Kong looks against the speed it wants, the animation of turning round begins. Result: it turns (the animations of
 * walking then do nothing else in this frame). Quirk: on an animal the routine forgets to set the carry, and the answer is whatever the
 * new animation's first step has left there. X stays the object for the callers; on an animal it is what that first step left. */
bool show_turning(void)
{
    u16 o = run_object();
    cpu.x = o;
    if (OBJ_XTARGET(o) == 0 || !looks_against(o, OBJ_XTARGET(o))) return false;
    if (MountType == 0) {
        begin_kong_animation(Carried == 0 ? 0x03 : Carried == OtherKong ? 0x2D : 0x13);
        return true;
    }
    if (Carried == 0) begin_animal_animation(3);
    else if (MountType == TYPE_SWORDFISH) begin_animal_animation(0x0C);         /* never seen running */
    else {                                                    /* with a thing the animal turns at once, and the thing with it. Never seen running */
        OBJ_ATTR(o) ^= ATTR_FLIP_X;
        ASSUME(has_block(Carried));
        OBJ_ATTR(Carried) ^= ATTR_FLIP_X;
        begin_animal_animation(1);
    }
    return cpu.c;
}
NATIVE(0xB9A833, show_turning, RTS, X | C) { cpu.c = show_turning(); }

static bool runs(void) { return KD_FLAGS(this_data()) & KD_RUNS; }

/* $B9A8D9: the Kong `o` falls: the falling speed's limit is the usual one again, state and animation of the air */
void show_falling(u16 o)
{
    normal_fall_max();
    if (MountType != 0) {
        begin_animal_animation(6);
        OBJ_STATE(run_object()) = MountType == TYPE_ELEPHANT ? STATE_RIDE_AIR : STATE_RIDE_68;
        cpu.a = MountType; cpu.x = CurObject; cpu.y = OBJ_STATE(CurObject);      /* what this way leaves; see above */
    } else if (Carried == OtherKong) {                        /* with the partner on the shoulders. Never seen running. (Also when nothing is carried and OtherKong is 0.) */
        OBJ_STATE(run_object()) = STATE_TEAM_CATCH;
        begin_kong_animation(0x31);
    } else {
        OBJ_STATE(o) = STATE_AIR_2;
        begin_kong_animation(0x0C);
    }
}
NATIVE(0xB9A8D9, show_falling, RTS, A | X | Y) { show_falling(script_object()); }

/* $B9A8B0: on the ground: stands when speed and wanted speed are 0, else walks or runs */
void show_moving(void)
{
    u16 o = run_object();
    if (pace(o) == PACE_STILL) show_standing();
    else if (runs()) show_running();
    else show_walking();
}
NATIVE(0xB9A8B0, show_moving, RTS, A | X | Y) { show_moving(); }

/* $B9A8A7: the end of most actions: on the ground (now or in the frame before) as show_moving, else falling */
void show_landing(void)
{
    u16 o = run_object();
    if (OBJ_CONTACT_WORD(o) & STANDS) show_moving();
    else show_falling(o);
}
NATIVE(0xB9A8A7, show_landing, RTS, A | X | Y) { show_landing(); }
/* $B9A8A3: the same for other banks (through $B9A595) */
NATIVE(0xB9A8A3, show_landing_far, RTL, A | X | Y) { show_landing(); }
NATIVE(0xB9A595, enter_show_landing_far, RTL, A | X | Y) { show_landing(); }

/* $B9A65D, after each step of standing: as soon as a speed is wanted the Kong walks or runs */
void walk_when_wanted(void)
{
    if (pace(run_object()) < PACE_STARTS) return;
    if (runs()) show_running(); else show_walking();
}
NATIVE(0xB9A65D, walk_when_wanted, RTS, 0) { walk_when_wanted(); }

/* $B9A683, called by the animations of walking and running: the Kong stands again when nothing is wanted and it is slower than $20 */
static void stand_when_slow(void)
{
    u16 o = run_object(), p = pace(o);
    if (p == PACE_STILL || (p == PACE_COASTS && magnitude(OBJ_XSPEED(o)) < 0x0020)) show_standing();
}
NATIVE(0xB9A683, stand_when_slow, RTS, 0) { stand_when_slow(); }

/* $B9A6A0, after each step of walking: turns round, or runs when the run button is held (KD_RUNS) and a speed is wanted */
static void walk_on(void)
{
    if (show_turning()) return;
    if (pace(object_left_in_x()) >= PACE_STARTS && runs()) show_running();
}
NATIVE(0xB9A6A0, walk_on, RTS, 0) { walk_on(); }

/* $B9A6C7, after each step of running: turns round, or walks when the run button is not held any more */
static void run_on(void)
{
    if (show_turning()) return;
    if (pace(object_left_in_x()) >= PACE_STARTS && !runs()) show_walking();
}
NATIVE(0xB9A6C7, run_on, RTS, 0) { run_on(); }
