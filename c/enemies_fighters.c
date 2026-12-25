/* Enemies that walk, charge or fly, most of them beaten from above ($B6AB07-$B6B04B, $B6B745-$B6BA28). docs/enemies.md */
#include "enemies.h"

/* is it still turning, or slower on the way to its target? Then its animation runs faster */
static bool goes_other_way(u16 o, u16 speed) { return speed != 0 && facing_differs(speed, OBJ_ATTR(o)); }
static void goes_on(void) { run_movement(); leave_or_animate(); }

/* the first state of several types: the state after it is in the high byte */
static void begins_to_walk(u16 o)
{
    OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));
    target_follows_facing(o);
    OBJ_62(o) = OBJ_XTARGET(o);
}

/* ---- $B6AB07: type 3F8 ---- */
enum { WALKER_2_BEATEN = 2 };
static void walker_2(u16 o, u16 state)
{
    switch (state) {
    case 0:
        begins_to_walk(o);
        return;
    case 1:
        if (was_struck(0x38) != NOT_STRUCK || touch_kong(0x0888) >= KONG_BOUNCED) { be_beaten(WALKER_2_BEATEN, 0x23D); return; }     /* $B6AB49 */
        if (goes_other_way(o, OBJ_XSPEED(o)) && OBJ_ANIMATION(o) != 0x23C) OBJ_ANIM_SPEED(o) = 0x200;
        goes_on();
        return;
    case WALKER_2_BEATEN:
        beaten_flies();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6AB07, walker_2, OBJ, 0) { walker_2(entered_object(), entered_state()); }

/* ---- $B6AB6B: type 414, walks and hops in turn ----
 * +5C frames that it walks, +5E frames that it hops, +60, +64 its speed in each; +62 the speed now, +66 frames left, +6A counts to $32 for the sound of its steps */
enum { HOPWALKER_WALKS = 1, HOPWALKER_BEATEN, HOPWALKER_HOPS, HOPWALKER_WALKS_FOR = 6, HOPWALKER_HOPS_FOR };

/* $B6ACF4: true = beaten, its routine is over */
static bool hopwalker_contact(u16 how)
{
    AimX = how;
    if (was_struck(0x38) != NOT_STRUCK) play_sound(0x63C);
    else if (touch_kong(AimX) >= KONG_BOUNCED) play_sound(0x63B);
    else return false;
    be_beaten(HOPWALKER_BEATEN, 0x253);
    return true;
}
static void hopwalker_steps(u16 o) { if (++OBJ_6A(o) == 0x32) { OBJ_6A(o) = 0; play_sound(0x640); } }
static void hopwalker_goes(u16 o, u16 speed) { OBJ_XTARGET(o) = OBJ_62(o) = speed; OBJ_6A(o) = 0x31; }

static void hopwalker_walks(u16 o)                          /* $B6AB97 */
{
    if (hopwalker_contact(0x20)) return;
    hopwalker_steps(o);
    if (goes_other_way(o, OBJ_XTARGET(o)) && OBJ_ANIMATION(o) != 0x252 && OBJ_ANIMATION(o) != 0x256) OBJ_ANIM_SPEED(o) = 0x180;
    goes_on();
}
static void hopwalker_hops(u16 o)                           /* $B6ABDA */
{
    loop_sound(0x641);
    if (hopwalker_contact(0)) return;
    if (goes_other_way(o, OBJ_XTARGET(o))) {
        if (OBJ_ANIMATION(o) != 0x254 && OBJ_ANIMATION(o) != 0x255) OBJ_ANIM_SPEED(o) = 0x180;
        goes_on();
        return;
    }
    u16 speed = OBJ_YSPEED(o);
    run_movement();
    if (on_ground_now(o)) {                                 /* up again with 5/8 of the speed */
        Tmp1A = speed >> 1;
        OBJ_YSPEED(o) = negate((Tmp1A >> 2) + Tmp1A);
    }
    leave_or_animate();
}
static void hopwalker(u16 o, u16 state)
{
    switch (state) {
    case 0:
        begins_to_walk(o);
        OBJ_6A(o) = 0x31;
        return;
    case HOPWALKER_WALKS:
        hopwalker_walks(o);
        return;
    case HOPWALKER_BEATEN:
        beaten_flies();
        return;
    case HOPWALKER_HOPS:
        hopwalker_hops(o);
        return;
    case 4:
        OBJ_66(o) = OBJ_5C(o);
        hopwalker_goes(o, OBJ_60(o));
        OBJ_STATE(o) = HOPWALKER_WALKS_FOR;
        return;
    case 5:
        OBJ_66(o) = OBJ_5E(o);
        hopwalker_goes(o, OBJ_64(o));
        OBJ_STATE(o) = HOPWALKER_HOPS_FOR;
        return;
    case HOPWALKER_WALKS_FOR:
        if (--OBJ_66(o) != 0) { hopwalker_walks(o); return; }
        OBJ_STATE(o)++;
        OBJ_66(o) = OBJ_5E(o);
        start_animation(minus(OBJ_64(o) ^ OBJ_XTARGET(o)) ? 0x255 : 0x251);
        hopwalker_goes(o, OBJ_64(o));
        hopwalker_hops(o);
        return;
    case HOPWALKER_HOPS_FOR:
        if (--OBJ_66(o) != 0) { hopwalker_hops(o); return; }
        OBJ_STATE(o) = 8;                                   /* its animation goes on from there (probably) */
        OBJ_6A(o) = 0x19;
        hopwalker_walks(o);
        return;
    case 8:
        if (!hopwalker_contact(0)) goes_on();
        return;
    case 9:
        if (hopwalker_contact(0)) return;
        hopwalker_steps(o);
        if (goes_other_way(o, OBJ_XTARGET(o)) && OBJ_ANIMATION(o) != 0x254 && OBJ_ANIMATION(o) != 0x255) {
            OBJ_ANIM_SPEED(o) = 0x180;
            if (facing_differs(OBJ_XSPEED(o), OBJ_ATTR(o))) { leave_or_animate(); return; }
        }
        goes_on();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6AB6B, hopwalker, OBJ, 0) { hopwalker(entered_object(), entered_state()); }

/* ---- $B6AD25: type 418: stops for a while when a Kong runs into it from the front (probably: it bites); +64 frames that it stands ---- */
enum { BITER_WALKS = 1, BITER_BEATEN, BITER_STOPS, BITER_STANDS, BITER_TURNS };
/* $B6ADB4: true = its routine is over */
static bool biter_contact(u16 o)
{
    int what = KONG_BEAT_IT;
    u16 who = 0;
    if (was_struck(0x38) == NOT_STRUCK) { load_hit_box(); what = kong_contact_who(0x0854, 0x0858, &who); }
    if (what == KONG_NOT_TOUCHED) return false;
    if (what == KONG_BEAT_IT) { be_beaten(BITER_BEATEN, 0x25B); return true; }
    known_object(who);
    bool behind = facing_differs(OBJ_X(who) - OBJ_X(o), OBJ_ATTR(o));
    if (behind) start_animation(0x25C);
    OBJ_STATE(o) = behind ? BITER_TURNS : BITER_STOPS;
    return true;
}
static void biter(u16 o, u16 state)
{
    switch (state) {
    case 0:
        begins_to_walk(o);
        return;
    case BITER_WALKS:
        if (biter_contact(o)) return;
        if (goes_other_way(o, OBJ_XTARGET(o)) && OBJ_ANIMATION(o) != 0x259) OBJ_ANIM_SPEED(o) = 0x180;
        goes_on();
        return;
    case BITER_BEATEN:
        beaten_flies();
        return;
    case BITER_TURNS:
        if (OBJ_ANIMATION(o) == 0x25C) { run_animation(); return; }
        /* fall through */
    case BITER_STOPS:
        OBJ_STATE(o) = BITER_STANDS;
        OBJ_64(o) = 0x4B;
        start_animation(0x25A);
        /* fall through */
    case BITER_STANDS:
        if (biter_contact(o)) return;
        if (--OBJ_64(o) != 0) { run_animation(); return; }
        OBJ_STATE(o) = BITER_WALKS;
        start_animation(facing_differs(OBJ_XTARGET(o), OBJ_ATTR(o)) ? 0x259 : 0x258);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6AD25, biter, OBJ, 0) { biter(entered_object(), entered_state()); }

/* ---- $B6ADFC: type 1F0 makes the flyers of type 41C, one after another ----
 * +5C-+62 its timer; +2A the flyer's speed, +64, +66, +68, +6A its +5C, +5E, +60, +6A */
enum { SPAWN_DIVER = 0x130 };
static void diver_maker(u16 o, u16 state)
{
    ASSUME(state <= 1);                                     /* NO_SUCH_STATE */
    if (state == 0) { start_spawn_timer(o); OBJ_STATE(o)++; }
    if (spawn_timer(o) && spawn(SPAWN_DIVER)) {
        u16 diver = NewObject;
        OBJ_5C(diver) = OBJ_64(o);
        OBJ_5E(diver) = OBJ_66(o);
        OBJ_60(diver) = OBJ_68(o);
        OBJ_6A(diver) = OBJ_6A(o);
        OBJ_XSPEED(diver) = OBJ_XSPEED(o);
        if (minus(OBJ_XSPEED(o))) OBJ_ATTR(diver) ^= ATTR_FLIP_X;
    }
    leave_if_away();
}
NATIVE(0xB6ADFC, diver_maker, OBJ, 0) { diver_maker(entered_object(), entered_state()); }

/* $B6AFB9: the way from one height to another: +5C frames until the second half, +62 half the way, +66 half the square of the time: each frame +68 grows by +62, and
 * +64 by +68; each whole +66 in it is one pixel, `step` = 1 down, -1 up. In the second half +68 gets smaller. true = it is there */
bool goes_way(u16 o, u16 step)
{
    if (OBJ_66(o) == 0) return true;
    if (OBJ_5C(o) != 0 && --OBJ_5C(o) == 0) OBJ_62(o) = negate(OBJ_62(o));
    OBJ_68(o) += OBJ_62(o);
    u16 way = OBJ_68(o) + OBJ_64(o);
    while (way >= OBJ_66(o)) {
        way -= OBJ_66(o);
        if (minus(way)) return true;
        OBJ_Y(o) += step;
    }
    OBJ_64(o) = way;
    return false;
}
NATIVE(0xB6AFB9, goes_way, RTS, X | Y | C)     { ASSUME(OBJ_66(known_object(cpu.x)) == 0 || OBJ_66(cpu.x) >= 4); cpu.c = goes_way(cpu.x, cpu.y); }
NATIVE(0xB6AFB5, goes_way_far, RTL, X | Y | C) { ASSUME(OBJ_66(known_object(cpu.x)) == 0 || OBJ_66(cpu.x) >= 4); cpu.c = goes_way(cpu.x, cpu.y); }

/* ---- $B6AE42: type 41C: flies in, goes down (to +60 in twice +5E frames) and flies out at +6A; or it sits, dives when the Kong is near and sticks in a wall ---- */
enum { DIVER_BEATEN = 4, DIVER_WAITS, DIVER_WAKES, DIVER_RISES, DIVER_DIVES, DIVER_STICKS, DIVER_CARRIES = 0xAFF0 };

/* $B6AFF0: when all have run: one can stand on it while it sticks; it shakes when somebody lands on it */
static void diver_carries(void)
{
    int stands = stand_on_fixed_box(0x23);
    u16 o = CurObject;
    if (stands == RIDER_NONE) {
        if (OBJ_ANIMATION(o) != 0x265) return;
        start_animation(0x266);
        OBJ_ANIM_SPEED(o) = 0x300;
    } else if (stands == RIDER_NEW && !minus(OBJ_YSPEED(ActiveKong)) && OBJ_ANIMATION(o) != 0x265) start_animation(0x265);
}
NATIVE(0xB6AFF0, diver_carries, RTL, 0) { this_object(); known_object(ActiveKong); diver_carries(); }

static bool diver_contact(void)                             /* $B6B02A */
{
    if (was_struck(0x38) == NOT_STRUCK && touch_kong(0x0888) < KONG_BOUNCED) return false;
    be_beaten(DIVER_BEATEN, 0x262);
    return true;
}
static bool diver_begins_frame(void) { loop_level_sound(0x34); return diver_contact(); }
/* $B6AF9B: past +6A it is gone */
static void diver_goes_on(u16 o)
{
    run_movement();
    if (minus((u16)(OBJ_X(o) - OBJ_6A(o)) ^ OBJ_XSPEED(o))) run_animation(); else remove_object();
}
static void diver_goes_down(u16 o)                          /* $B6AE97 */
{
    if (diver_begins_frame()) return;
    if (goes_way(o, 1)) OBJ_STATE(o)++;
    diver_goes_on(o);
}
static void diver_dives(u16 o, u16 rate_x)                  /* $B6AF4F */
{
    approach_x_target(rate_x);
    move_with_ground();
    if (!(OBJ_CONTACT_WORD(o) & 2)) { leave_or_animate(); return; }
    play_level_sound(0x36);
    split_place();
    OBJ_STATE(o)++;
    start_animation(0x261);
}
static void diver(u16 o, u16 state)
{
    switch (state) {
    case 0:
        OBJ_STATE(o)++;
        OBJ_64(o) = 0;
        OBJ_68(o) = 0;
        /* fall through */
    case 1:
        if (diver_begins_frame()) return;
        if (--OBJ_5C(o) != 0) { diver_goes_on(o); return; }
        OBJ_STATE(o)++;
        OBJ_5C(o) = OBJ_5E(o);
        OBJ_62(o) = (u16)(OBJ_60(o) - OBJ_Y(o)) >> 1;
        OBJ_66(o) = square(OBJ_5E(o)) >> 1;
        /* fall through */
    case 2:
        diver_goes_down(o);
        return;
    case 3:
        if (!diver_begins_frame()) diver_goes_on(o);
        return;
    case DIVER_BEATEN:
        beaten_flies();
        return;
    case DIVER_WAITS:                                       /* +5C right, +5D left, +5E below, +5F above: where it sees the Kong */
        loop_level_sound(0x34);
        Tmp1C = OBJ_X(o) - W8(o + 0x5D);
        Tmp1E = OBJ_X(o) + W8(o + 0x5C);
        Tmp20 = OBJ_Y(o) - W8(o + 0x5F);
        W16(0x22) = OBJ_Y(o) + W8(o + 0x5E);
        if (object_in_box(0x1C, ActiveKong)) OBJ_STATE(o)++;
        leave_or_animate();
        return;
    case DIVER_WAKES:
        if (--OBJ_60(o) == 0) start_animation(0x25F); else leave_or_animate();
        return;
    case DIVER_RISES: {
        u16 most = OBJ_YTARGET(o);
        most = ~(u16)((most >> 3) - most - !(most >> 2 & 1));               /* 7/8 of it, and 0 or 1 more: the carry flag of the shift */
        if (most < OBJ_YSPEED(o)) { OBJ_STATE(o)++; OBJ_YTARGET(o) = 0; }
        approach_y_target(10);
        diver_dives(o, 7);
        return;
    }
    case DIVER_DIVES:
        if (OBJ_YSPEED(o) < 0x180 && OBJ_ANIMATION(o) != 0x260) start_animation(0x260);
        approach_y_target(6);
        diver_dives(o, 7);
        return;
    case DIVER_STICKS:
        if (leave_if_away()) return;
        defer_call(DIVER_CARRIES, THIS_BANK);
        run_animation();
        return;
    case 10:
        target_follows_facing(o);
        OBJ_STATE(o) = DIVER_WAITS;
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6AE42, diver, OBJ, 0) { known_object(ActiveKong); diver(entered_object(), entered_state()); }

/* ---- $B6B745: type 1F8 throws things of type 42C, one after another: +5C-+62 its timer, +64 how far (X), +66 the speed ---- */
enum { SPAWN_SPARK = 0x13A };
static void spark_maker(u16 o, u16 state)
{
    ASSUME(state <= 1);                                     /* NO_SUCH_STATE */
    if (state == 0) { start_spawn_timer(o); OBJ_STATE(o)++; }
    if (spawn_timer(o) && spawn(SPAWN_SPARK)) {
        play_level_sound(0x41);
        u16 spark = NewObject;
        OBJ_XSPEED(spark) = OBJ_66(o);
        if (!facing_differs(OBJ_66(o), OBJ_ATTR(spark))) OBJ_ATTR(spark) ^= ATTR_FLIP_X;
        OBJ_5C(spark) = OBJ_64(o);
    }
    leave_if_away();
}
NATIVE(0xB6B745, spark_maker, OBJ, 0) { spark_maker(entered_object(), entered_state()); }
static void spark(u16 o, u16 state)
{
    ASSUME(state <= 1);                                     /* NO_SUCH_STATE */
    if (state == 1) { beaten_flies(); return; }
    if (touch_kong_3(0, 0, 0xA0) == KONG_BEAT_IT) {
        play_sound(0x651);
        OBJ_STATE(o)++;
        begin_defeat(0x26D);
        throw_off();
        fall_away();
        return;
    }
    run_movement();
    if (minus((u16)(OBJ_X(o) - OBJ_5C(o)) ^ OBJ_XSPEED(o))) run_animation(); else remove_object();
}
NATIVE(0xB6B788, spark, OBJ, 0) { spark(entered_object(), entered_state()); }

/* ---- $B6B7D0: types 430 and 434, an enemy with something on its back; when it is beaten that falls off (probably) ----
 * +68, +69 where it falls to (from the place where it begins), +6A, +6B numbers for it, +6C what it is: rows of three words at $FF257C: palette, animation, +5C */
#define LOADS            0xFF257C
#define ONLY_ONCE        0xF424          /* 0, 2: bits of $05D7; when that is there already, it is number 4 */
#define ThingsFound      W16(0x05D7)     /* (probably) */
enum { TYPE_CARGO_SMALL = 0x430, SPAWN_CARGO = 0x6E, CARGO_FALLS = 3, CARGO_LEAVES, CARGO_OUT, REQUEST_JUMP_ON = 0x12, CARGO_NEEDS_KIND = 0x11 };

/* $B6B878 */
static void cargo_falls(u16 o, u16 speed, u16 animation)
{
    OBJ_XSPEED(o) = speed;
    OBJ_XTARGET(o) = 0;
    OBJ_YSPEED(o) = 0;
    OBJ_YTARGET(o) = 0;
    OBJ_MOVEMENT(o) = 0x0D;
    OBJ_CONSTANTS(o) = rom16(0xFF1BC6);
    spawn(SPAWN_CARGO);
    u16 load = NewObject;
    if (OBJ_6C(o) < 4 && (b6w(ONLY_ONCE + OBJ_6C(o)) & ThingsFound)) OBJ_6C(o) = 4;
    if (OBJ_6C(o) == CARGO_NEEDS_KIND) {
        cpu.x = load;
        original(0xBB85EB, RTL);
        OBJ_ATTR(load) |= W16(0x18F7) & 0x1E0;
    }
    u16 row = OBJ_6C(o) * 6;
    OBJ_5C(load) = rom16(LOADS + 4 + row);
    OBJ_AWAY_TIME(load) = 0x8080;
    u16 palette = rom16(LOADS + row), look = rom16(LOADS + 2 + row);
    if (palette >= 0x100) call_a(0xBB8609, palette);
    else OBJ_ATTR(load) ^= (take_palette(palette) ^ OBJ_ATTR(load)) & 0x0E00;
    start_animation_of_new(look);
    OBJ_ATTR(load) &= ~ATTR_FLIP_X;
    bool left = looks_left(o);
    if (OBJ_TYPE(o) == TYPE_CARGO_SMALL) OBJ_X(load) += left ? -0x14 : 0x0E;
    else OBJ_X(load) += left ? -0x1D : 0x15;
    bool carry = OBJ_Y(load) >= 2;
    OBJ_Y(load) -= 2;
    OBJ_66(load) = W8(o + 0x6B);
    OBJ_6A(load) = W8(o + 0x6A);
    u16 aside = sign_extend(W16(o + 0x69));
    OBJ_62(load) = OBJ_X(load) + (left ? negate(aside) : aside + carry);         /* the branch leaves out the `clc`, too: one more to the right */
    OBJ_64(load) = OBJ_Y(load) + sign_extend(OBJ_68(o));
    OBJ_STATE(o) = CARGO_FALLS;
    start_animation(animation);
}
/* $B6B818 */
static void cargo_beaten(u16 o, u16 animation)
{
    OBJ_COLLIDES(o) = 0;
    bool from_right;                                        /* bit 15: the way it is thrown */
    if (OBJ_STATE(o) >= 6) from_right = negate(OBJ_ATTR(o)) >> 14 & 1;
    else from_right = minus(OBJ_X(o) - OBJ_X(OtherObject));
    if (OtherObject == ActiveKong && KongRequest == REQUEST_JUMP_ON && ask_kong_action(0x13)) {
        AskedXSpeed = from_right ? 0x200 : -0x200;          /* the Kong goes the other way */
        AskedYSpeed = 0;
        AskedValue = 0;
    }
    u16 speed = from_right != looks_left(o) ? 0x300 : 0x80;
    cargo_falls(o, from_right ? negate(speed) : speed, animation);
}
static void cargo(u16 o, u16 state)
{
    switch (state) {
    case 0:
        OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));
        target_follows_facing(o);
        look_at_kong(o);
        OBJ_62(o) = OBJ_XTARGET(o);
        return;
    case 1: case 6:
        if (touch_kong_3(0, 0, 0xA0) == KONG_BEAT_IT) cargo_beaten(o, 0x270); else goes_on();
        return;
    case 2: case 7:
        if (was_struck(0x38) != NOT_STRUCK || touch_kong(0x0AA8) >= KONG_BOUNCED) cargo_beaten(o, 0x276); else goes_on();
        return;
    case CARGO_FALLS:
        run_movement();
        run_animation();
        return;
    case CARGO_LEAVES:
        OBJ_XTARGET(o) = looks_left(o) ? -0x500 : 0x500;
        OBJ_YSPEED(o) = 0;
        OBJ_YTARGET(o) = -0x400;
        OBJ_STATE(o)++;
        /* fall through */
    case CARGO_OUT:
        run_movement_program(1);
        if (magnitude(OBJ_XSPEED(o)) >= 0x480) OBJ_XTARGET(o) = 0;
        approach_x_target(OBJ_XTARGET(o) != 0 ? 8 : 4);
        approach_y_target(2);
        remove_or_animate();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6B7D0, cargo, OBJ, 0)
{
    u16 o = entered_object(); known_object(ActiveKong);
    ASSUME(OBJ_6C(o) < 0x80);                               /* a row of the table */
    cargo(o, entered_state());
}

/* ---- $B6B9F9, $B6BA00, $B6BA07: types 438, 43C, 440: things of bank BB that slide a little until they stand ---- */
static void slides_out(u16 o, u16 state)                    /* $B6BA0E */
{
    if (state != 0) return;
    approach_x_target(4);
    if (OBJ_XSPEED(o) != 0) move_with_ground();
}
NATIVE(0xB6BA0E, slides_out, RTS, A | X | Y)
{
    u16 a = cpu.a, x = cpu.x, y = cpu.y;
    slides_out(this_object(), cpu.x);
    cpu.a = a; cpu.x = x; cpu.y = y;
}
NATIVE(0xB6B9F9, sliding_438, OBJ, 0) { u16 o = entered_object(), state = entered_state(); ASSUME(state < 8); slides_out(o, state); go_on_as(0xBBC815, o, state); }
NATIVE(0xB6BA00, sliding_43C, OBJ, 0) { u16 o = entered_object(), state = entered_state(); ASSUME(state < 8); slides_out(o, state); go_on_as(0xBBC818, o, state); }
NATIVE(0xB6BA07, sliding_440, OBJ, 0) { u16 o = entered_object(), state = entered_state(); ASSUME(state < 8); slides_out(o, state); go_on_as(0xBBC81B, o, state); }
