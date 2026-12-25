/* Things that move other things ($B6923F-$B697F9, $B6950D...): the button with its lift, and the wheels with a runner that open gates. docs/enemies.md
 * Things that belong together have the same group in the level's list; each group has a word that says how far it is: 0 down or closed, $FF up or open. */
#include "enemies.h"

/* ---- $B6923F: type 38C, the button; $B69338: type 390, the lift; $B693FF: type 394, its wheel ---- */
#define LiftHeight(group_index)  W16(0x1B6F + (group_index))        /* 0-$FF for each group */
enum { TYPE_LIFT = 0x390, TYPE_LIFT_WHEEL = 0x394 };

/* a height 0-$FF as a part of `size` pixels */
static u16 part_of(u8 size, u8 height) { return hw_multiply(size, height) >> 8; }

/* $B692F9: the original stops the processor when the level's list lacks it */
static u16 needed_in_group(u16 type) { u16 other = find_in_group(type); ASSUME(other != 0); return other; }
NATIVE(0xB692F9, needed_in_group, RTS, A | X | Y) { cpu.a = cpu.y = needed_in_group(cpu.a); cpu.x = CurObject; }

/* $B69301: has something hit it since the last frame? The message is taken. */
enum { MESSAGE_PRESSED = 0x40 };
static bool button_is_pressed(u16 o)
{
    bool pressed = OBJ_MESSAGE(o) & MESSAGE_PRESSED;
    OBJ_MESSAGE(o) = 0;
    return pressed;
}
NATIVE(0xB69301, button_is_pressed, RTS, X | Y | Z) { cpu.z = !button_is_pressed(this_object()); cpu.x = CurObject; }

/* $B69441: the button goes down while its lift is up: +64 its place, +66 how many pixels */
static void button_follows_lift(u16 o) { OBJ_32(o) = part_of(OBJ_66(o), LiftHeight(group_index(o))) + OBJ_64(o); }
NATIVE(0xB69441, button_follows_lift, RTS, X | Y) { ASSUME(cpu.x == this_object()); ASSUME(group_index(cpu.x) < 0x3E); button_follows_lift(cpu.x); cpu.y = group_index(cpu.x); }

/* $B6930B: moves the second picture so that its middle is at (x, y), given in the two bytes of `place` in units of 256 (probably: a light) */
void aim_light(u16 place)
{
    Tmp1C = place;
    Tmp1A = LightHeight >> 1;
    LightY = (place & 0xFF00) + 0x3C00 - Tmp1A;
    Tmp1A = LightWidth >> 1;
    LightX = (place << 8) + 0x4000 - Tmp1A;
}
NATIVE(0xB6930B, aim_light, RTS, 0) { aim_light(cpu.y); }

static void button(u16 o, u16 state)
{
    switch (state) {
    case 3:
        LiftHeight(group_index(o)) = 0;
        OBJ_2C(o) = OBJ_X(o);
        OBJ_64(o) = OBJ_32(o) = OBJ_Y(o);
        OBJ_STATE(o) = 0;
        /* fall through */
    case 0:                                                 /* waits */
        OBJ_Y(o) = OBJ_32(o);
        button_follows_lift(o);
        if (button_is_pressed(o)) {
            OBJ_STATE(o)++;
            play_sound(0x66A);
            play_sound(0x76B);
            OBJ_6A(needed_in_group(TYPE_LIFT))++;           /* the lift makes its own sound when it goes down again */
        } else if (hand_box_to_kong(2)) return;            /* it does not leave with a Kong on it */
        leave_if_away();
        return;
    case 1:                                                 /* is held down: the lift goes up by +60 each frame */
        OBJ_Y(o) = OBJ_32(o);
        if (button_is_pressed(o)) {
            if (OBJ_68(o) != 0) { LightFlags |= 0xC000; aim_light(OBJ_68(o)); }
            OBJ_60(needed_in_group(TYPE_LIFT)) = OBJ_60(o);
            button_follows_lift(o);
        } else {
            LightX = 0;
            LightY = 0;
            OBJ_5C(o) = 0x1E;
            OBJ_STATE(o)++;
            u16 lift = needed_in_group(TYPE_LIFT);
            OBJ_60(lift) = 0;
            if (on_screen(lift)) play_sound(0x773);
        }
        leave_if_away();
        return;
    case 2:                                                 /* cannot be pressed for half a second */
        OBJ_Y(o) = OBJ_32(o);
        if (--OBJ_5C(o) == 0) OBJ_STATE(o) = 0;
        button_follows_lift(o);
        leave_if_away();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6923F, button, OBJ, 0) { ASSUME(group_index(entered_object()) < 0x3E); button(CurObject, entered_state()); }      /* the level's list gives it a group */

/* The lift: +5C its lowest Y, +5E how many pixels it goes up, +60 from the button, +62, +64 how fast it goes down: +62 / 256 each time that +66 is over */
static void lift(u16 o, u16 state)
{
    ASSUME(state <= 1);                                     /* NO_SUCH_STATE */
    if (state == 0) {
        OBJ_60(o) = 0;
        OBJ_66(o) = 0;
        OBJ_5C(o) = OBJ_Y(o);
        OBJ_GROUND_Y(o) = OBJ_ORDER(o);
        OBJ_68(o) = 0;
        OBJ_STATE(o)++;
    }
    if (OBJ_6A(o) != 0 && on_screen(o)) { OBJ_6A(o) = 0; play_sound(0x774); }
    carry_on_top();
    u16 wheel = needed_in_group(TYPE_LIFT_WHEEL);
    OBJ_5E(wheel) = OBJ_60(o) != 0 ? OBJ_60(o) : OBJ_62(o);
    Tmp1A = wheel;
    u16 group = group_index(o);
    AimX = part_of(OBJ_5E(o), LiftHeight(group));
    OBJ_Y(o) = OBJ_5C(o) - AimX;
    if (OBJ_60(o) != 0) {                                   /* up */
        u16 height = OBJ_60(o) + LiftHeight(group);
        if (height >= 0xFF) LiftHeight(group) = 0xFF;
        else {
            LiftHeight(group) = height;
            OBJ_60(o) = 0;
            OBJ_5C(wheel) = 1;
        }
    } else {                                                /* down */
        OBJ_66(o) = (OBJ_66(o) & 0xFF) + OBJ_64(o);
        if (OBJ_66(o) >= 0x100) {
            u16 height = LiftHeight(group) - OBJ_62(o);
            if (minus(height)) LiftHeight(group) = 0;
            else { LiftHeight(group) = height; OBJ_5C(wheel) = 0; }
        } else { OBJ_60(wheel)++; OBJ_5C(wheel) = 0; }      /* stands still in this frame */
    }
    leave_if_away();
}
NATIVE(0xB69338, lift, OBJ, 0) { ASSUME(group_index(entered_object()) < 0x3E); lift(CurObject, entered_state()); }

/* The wheel turns as fast as the lift goes, and stands still with it at both ends */
static void lift_wheel(u16 o, u16 state)
{
    ASSUME(state <= 1);                                     /* NO_SUCH_STATE */
    if (state == 0) { OBJ_GROUND_Y(o) = OBJ_ORDER(o); OBJ_STATE(o)++; }
    u16 height;
    if (OBJ_60(o) == 0 && (height = LiftHeight(group_index(o))) != 0 && height != 0xFF) {
        OBJ_ANIM_SPEED(o) = hw_multiply(0x40, OBJ_5E(o));
        run_animation();
    } else OBJ_ANIM_SPEED(o) = 0;
    OBJ_60(o) = 0;
    leave_if_away();
}
NATIVE(0xB693FF, lift_wheel, OBJ, 0) { ASSUME(group_index(entered_object()) < 0x3E); lift_wheel(CurObject, entered_state()); }

/* ---- Sets of wheels that open a gate ----
 * $B6950D: type 100, a wheel; $B6966D: type 398, who runs in it; $B69473: type 17C, one for each set; $B69465: type 180; $B696AB: type 1F4; $B696B5: type 39C, the gate.
 * Each of three sets has 12 bytes, one for each wheel, 1 = somebody still runs in it. When a set is empty its gate opens. */
#define WHEEL_LISTS      0x947C                             /* three words: where the bytes of each set are */
#define SetsAreKept      W16(0x054F)                        /* not 0: the sets were begun before (type 180) */
#define GateOpening(set) W16(0x0551 + (set) * 2)            /* 0-$FF */
#define SetsBegun        W16(0x1B6D)                        /* a bit for each set */
#define Shown15E6        W16(0x15E6)                        /* what the level shows (probably: the number on the display) */

/* $B696FE: how many still run in this set. Tmp1A and Tmp1C count in 8 bits */
static u16 runners_left(u16 set)
{
    u16 wheels = b6w(WHEEL_LISTS + set * 2);
    Tmp1C = 0;
    for (int i = 0; i < 12; i++) Tmp1C += W8(wheels + i) != 0;
    W8(0x1A) = 0;
    return Tmp1C;
}
NATIVE(0xB696FC, runners_left_5C, RTS, A | X | Z) { ASSUME(OBJ_5C(known_object(cpu.x)) < 3); cpu.a = runners_left(OBJ_5C(cpu.x)); cpu.z = cpu.a == 0; }
NATIVE(0xB696F5, runners_left_5D, RTS, A | X | Y | Z) { ASSUME(W8(known_object(cpu.x) + 0x5D) < 3); u16 set = W8(cpu.x + 0x5D); cpu.a = runners_left(set); cpu.y = b6w(WHEEL_LISTS + set * 2) + 12; cpu.z = cpu.a == 0; }

/* $B6971D: the byte of this wheel: +5C which one, +5D of which set */
static u16 wheel_byte(u16 o) { AimX = b6w(WHEEL_LISTS + W8(o + 0x5D) * 2); return AimX + W8(o + 0x5C); }
NATIVE(0xB6971D, wheel_byte, RTS, X | Y) { cpu.y = wheel_byte(known_object(cpu.x)); }

/* $B69465: type 180: from now on the sets keep what they are (probably: it stands behind a point where one starts again) */
NATIVE(0xB69465, wheel_sets_keeper, OBJ, 0) { entered_object(); SetsAreKept++; suspend_place(); free_object(); }

/* $B694FF: the original counts in 8 bits and tests afterwards, so 0 means 256 */
static u16 fill_bytes(u16 at, u8 value, u16 count)
{
    AimX = count;
    do W8(at++) = value; while (--W8(0x1C15) != 0);
    return at;
}
NATIVE(0xB694FF, fill_bytes, RTS, X | Y) { ASSUME(cpu.y < 0x1D00 && W8(0x1C15) != 0 && W8(0x1C15) <= 12); cpu.y = fill_bytes(cpu.y, cpu.a, AimX); }

/* +5C which set, +5E how many wheels it has, +60 how fast its gate opens */
static void wheel_set(u16 o, u16 state)
{
    u16 set = OBJ_5C(o);
    switch (state) {
    case 0: {
        u16 bit = Tmp1A = 1 << set;
        if (SetsBegun & bit) { suspend_place(); free_object(); return; }
        SetsBegun |= bit;
        OBJ_STATE(o)++;
        if (SetsAreKept == 0) {
            GateOpening(set) = 0;
            u16 rest = fill_bytes(b6w(WHEEL_LISTS + set * 2), 1, OBJ_5E(o));
            fill_bytes(rest, 0, 12 - OBJ_5E(o));
        }
    }   /* fall through */
    case 1:
        if (runners_left(set) != 0) return;
        if (set == 2) W16(0x18F5) = 0x20;
        GateOpening(set) += OBJ_60(o);
        if (GateOpening(set) >= 0xFF) { OBJ_STATE(o)++; GateOpening(set) = 0xFF; }
        return;
    case 2:                                                 /* open */
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB69473, wheel_set, OBJ, 0)
{
    ASSUME(OBJ_5C(entered_object()) < 3 && OBJ_5E(CurObject) > 0 && OBJ_5E(CurObject) < 12);       /* three sets of up to 11 wheels in the only level that has them */
    wheel_set(CurObject, entered_state());
}

/* $B696AB: type 1F4: shows how many of its set still run */
NATIVE(0xB696AB, runners_display, OBJ, 0) { ASSUME(OBJ_5C(entered_object()) < 3); Shown15E6 = runners_left(OBJ_5C(CurObject)); leave_if_away(); }

/* $B696B5: +5C its place when closed, +5E how many pixels it goes up, +60 its set */
static void gate(u16 o, u16 state)
{
    ASSUME(state <= 1);                                     /* NO_SUCH_STATE */
    if (state == 0) { OBJ_5C(o) = OBJ_Y(o); OBJ_STATE(o)++; }
    AimX = part_of(OBJ_5E(o), GateOpening(OBJ_60(o)));
    OBJ_Y(o) = OBJ_5C(o) - AimX;
    carry_on_top();
    leave_if_away();
}
NATIVE(0xB696B5, gate, OBJ, 0) { ASSUME(OBJ_60(entered_object()) < 3); gate(CurObject, entered_state()); }

/* The wheel is a thing to stand on, too. +5E who runs in it, +60 flips and +62 kind for him, +64 frames until the end of its runner counts, +5C, +5D see wheel_byte() */
#define RUNNER_KINDS     0xF476                             /* addresses of 8 bytes: animation, its speed, x and y from the wheel, animation when beaten */
enum { WHEEL_CARRIES = 0x9668, WHEEL_TURNS = 1, WHEEL_STANDS = 2, WHEEL_IS_EMPTIED = 3, WHEEL_RUNS_DOWN = 4 };
NATIVE(0xB69668, wheel_carries, RTL, 0) { this_object(); stand_on_box(cpu.a); }       /* types $128-$20F stand with the fixed box whose number happens to be in A */

static void wheel_ends(u16 o)
{
    if (!leave_if_away()) { defer_call(WHEEL_CARRIES, 0xB6); return; }
    if (OBJ_5E(o) != 0) { CurObject = OBJ_5E(o); remove_object(); CurObject = o; }
}
static void wheel_turns(u16 o)
{
    run_animation();
    loop_level_sound(0x24);
    loop_level_sound(0x25);
    wheel_ends(o);
}
static void wheel_gets_runner(u16 o)
{
    spawn(0x9C);
    u16 runner = NewObject;
    OBJ_5C(runner) = o;
    OBJ_5E(o) = runner;
    OBJ_STATE(o)++;
    u16 flips = (OBJ_60(o) & 1) << 14 | (OBJ_60(o) & 2) << 14 | OBJ_60(o) >> 3;        /* bit 0 mirrored, bit 1 upside down */
    u16 kind = b6w(RUNNER_KINDS + OBJ_62(o) * 2);
    OBJ_ANIM_SPEED(runner) = b6w(kind + 2);
    OBJ_X(runner) += (s8)b6b(kind + 4);
    OBJ_Y(runner) += (s8)b6b(kind + 5);
    OBJ_ATTR(runner) ^= flips ^ ATTR_FLIP_X;
    OBJ_5E(runner) = b6w(kind + 6);
    start_animation_of_new(b6w(kind));
    OBJ_ANIM_SPEED(NewObject) = b6w(kind + 2);
}
static void wheel(u16 o, u16 state)
{
    if (OBJ_64(o) != 0 && --OBJ_64(o) == 0) {               /* $B6950D: one less */
        W16(0x15EA) = 0x20;
        W8(wheel_byte(o)) = 0;
        if (runners_left(W8(o + 0x5D)) == 0) { play_sound(0x773); play_sound(0x772); }
        else play_sound(0x771);
    }
    switch (state) {
    case 0: {
        split_place();
        bool second = W16(0x1C33) & 8;                      /* every other wheel gets the other picture */
        W16(0x1C33) ^= 8;
        start_animation(second ? 0x19F : 0x19E);
        if (W8(o + 0x5D) != 3 && W8(wheel_byte(o)) == 0) {  /* nobody left in it since it was here the last time */
            OBJ_STATE(o) = WHEEL_STANDS;
            OBJ_5E(o) = 0;
        } else {
            if (W8(o + 0x5D) == 3) wheel_byte(o);           /* set 3 does not count: only its scratch */
            wheel_gets_runner(o);
        }
    }   /* fall through */
    case WHEEL_TURNS:
        wheel_turns(o);
        return;
    case WHEEL_STANDS:
        if (!leave_if_away()) defer_call(WHEEL_CARRIES, 0xB6);
        return;
    case WHEEL_IS_EMPTIED:
        OBJ_STATE(o) = WHEEL_RUNS_DOWN;
        OBJ_64(o) = 0x1E;
        /* fall through */
    case WHEEL_RUNS_DOWN: {
        u16 speed = OBJ_ANIM_SPEED(o) - 1;
        if (speed < 0x0F) OBJ_STATE(o) = WHEEL_STANDS;
        else { OBJ_ANIM_SPEED(o) = speed; run_animation(); loop_sound(0x569); }
        wheel_ends(o);
        return;
    }
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6950D, wheel, OBJ, 0)
{
    u16 o = entered_object();
    ASSUME(W8(o + 0x5D) <= 3 && W8(o + 0x5C) < 12);         /* from the level's list */
    ASSUME(OBJ_64(o) != 1 || W8(o + 0x5D) < 3);             /* nobody frees a wheel of set 3 (probably) */
    ASSUME(entered_state() != 0 || OBJ_62(o) < 10);
    wheel(o, entered_state());
}

/* $B6966D: +5C his wheel, +5E his animation when he is beaten */
static void wheel_runner(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (was_struck(0x38) == NOT_STRUCK) { run_animation(); return; }
        OBJ_STATE(o)++;
        begin_defeat(OBJ_5E(o));
        play_sound(0x63C);
        throw_off();
        OBJ_STATE(OBJ_5C(o)) = WHEEL_IS_EMPTIED;
        OBJ_5E(OBJ_5C(o)) = 0;                              /* see below */
        fall_away();
        return;
    case 1:
        beaten_flies();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6966D, wheel_runner, OBJ, 0) { known_object(OBJ_5C(entered_object())); wheel_runner(CurObject, entered_state()); }
