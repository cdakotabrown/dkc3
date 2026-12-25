/* Enemies that the Kongs can carry and throw ($B6A78E-$B6AB06, $B6B04C-$B6B744). docs/enemies.md. What a thrown thing does in general is in bank BE ($BEC02D...). */
#include "enemies.h"

#define Carried      W16(0x186B)        /* also in c/kong.h */
enum { REQUEST_BOUNCE_ON = 0x11 };

/* bank BE, not in C yet */
static u16  thrown_state(u16 o, u16 state, bool *broken)    /* takes the message that it is picked up or thrown: the constants say which state that is. broken: message $0C00 */
{
    cpu.a = cpu.x = state * 2; cpu.y = o;
    original(0xBEC036, RTL);
    if (broken) *broken = cpu.c;
    return cpu.x / 2;
}
static bool is_stunned(void)            { original(0xBEC033, RTL); return cpu.c; }      /* something has jumped on it or hit it: the constants say what comes next */
static void stay_in_hands(void)         { original(0xBEC02D, RTL); }
static bool hits_in_hands(void)         { original(0xBEC039, RTL); return cpu.c; }
static bool hits_in_flight(void)        { original(0xBEC03C, RTL); return cpu.c; }
static void burst(void)                 { original(0xBEC030, RTL); }
static void leaves_hands(u16 o)         { if (o == Carried) Carried = 0; }
static void can_be_carried(u16 o)       { OBJ_COLLIDES(o) |= 1; }                       /* $B5F14A */
static void cannot_be_carried(u16 o)    { OBJ_COLLIDES(o) &= ~1; }                      /* $B5F152 */

/* moves on after a throw; when it lands it bounces with 1/2 + 1/16 of its speed */
static void bounces_along(u16 o)
{
    u16 speed = OBJ_YSPEED(o);
    run_movement();
    if (!on_ground_now(o)) return;
    Tmp1A = speed >> 1;
    OBJ_YSPEED(o) = negate((Tmp1A >> 3) + Tmp1A);
}

/* ---- $B6A78E: type 3E0, somebody in a barrel ----
 * Until the Kong comes near it is a barrel; then he runs in it. +5C the second part (type 3E4: arms and legs, probably), +5E..+61 the area that he watches: right, left, below,
 * above; +62 frames, +66 how fast he runs, +68 frames */
enum { SPAWN_BARREL_RUNNER = 0xE2, TYPE_BARREL = 0x3E0 };
enum { BARREL_STUNNED, BARREL_WAITS = 5, BARREL_LOOKS, BARREL_STARTS, BARREL_FLIES_BACK, BARREL_ON_GROUND, BARREL_IS_LEFT, BARREL_OPENS, BARREL_RUNS, BARREL_BROKEN = 14 };
#define RUNNER(o) OBJ_5C(o)

/* $B6AAB0 */
static bool barrel_sees_kong(u16 o)
{
    Tmp1A = OBJ_X(o) - W8(o + 0x5F);
    Tmp1C = OBJ_X(o) + W8(o + 0x5E);
    Tmp1E = OBJ_Y(o) - W8(o + 0x61);
    Tmp20 = OBJ_Y(o) + W8(o + 0x60);
    return object_in_box(0x1A, ActiveKong);
}
NATIVE(0xB6AAB0, barrel_sees_kong, RTS, X | Y | C) { known_object(ActiveKong); cpu.c = barrel_sees_kong(current_in_x()); cpu.x = CurObject; cpu.y = ActiveKong; }

static void both_show(u16 o, u16 runner, u16 barrel) { NewObject = known_object(RUNNER(o)); start_animation_of_new(runner); start_animation(barrel); }

/* $B6AA3A: thrown back by the Kong or a wall */
static void barrel_thrown_back(u16 o)
{
    OBJ_XSPEED(o) = negate(OBJ_XSPEED(o));
    OBJ_XTARGET(o) = half(OBJ_XSPEED(o));
    OBJ_YSPEED(o) = -0x400;
    both_show(o, 0x226, 0x225);
}
NATIVE(0xB6AA3A, barrel_thrown_back, RTS, X) { known_object(RUNNER(current_in_x())); barrel_thrown_back(cpu.x); cpu.x = CurObject; }

/* $B6AA62: he is hit: a runner that is not drawn is gone at once */
static void runner_beaten(u16 o)
{
    play_sound(0x637);
    u16 state = OBJ_STATE(o);
    OBJ_STATE(o) = BARREL_IS_LEFT;
    OBJ_XTARGET(o) = 0;
    if (OBJ_VISIBLE(known_object(RUNNER(o))) != 0) {
        OBJ_STATE(o)++;
        u16 runner = RUNNER(o);
        RUNNER(o) = 0;
        remove_known_object(runner);
        start_animation(0x21C);
    } else if (state == BARREL_LOOKS) both_show(o, 0x224, 0x223);
    else both_show(o, 0x228, 0x227);
}
NATIVE(0xB6AA62, runner_beaten, RTS, 0) { known_object(RUNNER(current_in_x())); runner_beaten(cpu.x); }

/* $B6AAE9 */
static void both_animate(u16 o)
{
    run_animation();
    if (RUNNER(o) == 0) return;
    CurObject = known_object(RUNNER(o));
    run_animation();
    CurObject = o;
}
NATIVE(0xB6AAE9, both_animate, RTS, 0) { other_object(RUNNER(this_object())); both_animate(CurObject); }

static bool barrel_leaves(u16 o)
{
    if (!leave_if_away()) return false;
    if (RUNNER(o) != 0) remove_known_object(RUNNER(o));
    return true;
}
static void barrel_stays(u16 o) { if (barrel_leaves(o)) forget_place(); else both_animate(o); }         /* $B6A8FC */
static void barrel_breaks(u16 o)                            /* $B6A86C */
{
    leaves_hands(o);
    play_sound(0x60C);
    burst();
    OBJ_STATE(o) = BARREL_BROKEN;
    OBJ_VISIBLE(o) = HIDDEN;
    OBJ_68(o) = 11;
    forget_place();
}
/* what touches him while he runs: KONG_NOT_TOUCHED ... KONG_BEAT_IT, that also for an attack */
static int runner_contact(void)
{
    if (was_struck(0x38) != NOT_STRUCK) return KONG_BEAT_IT;
    load_hit_box();
    KeepPlace++;
    return kong_contact(0x0859);
}

static void barrel(u16 o, u16 state)
{
    int what;
    switch (state) {
    case BARREL_OPENS:                                      /* he is out: an empty barrel is left */
        OBJ_XSPEED(o) = 0;
        OBJ_XTARGET(o) = 0;
        OBJ_STATE(o) = BARREL_STUNNED;
        OBJ_62(o) = 0xC8;
        OBJ_MOVEMENT(o) = 0x40;
        can_be_carried(o);
        /* fall through */
    case BARREL_STUNNED:
        if (is_stunned()) { set_palette_of(o, 0x5D); return; }
        if (--OBJ_62(o) == 0) { OBJ_STATE(o) = BARREL_WAITS; cannot_be_carried(o); }
        run_movement();
        leave_or_animate();
        return;
    case 2:                                                 /* is put down */
        OBJ_62(o) = 0xC8;
        /* fall through */
    case 1: case 3:                                         /* in the Kong's hands */
        stay_in_hands();
        run_animation();
        if (hits_in_hands()) barrel_breaks(o);
        return;
    case 4:                                                 /* thrown */
        if (hits_in_flight() || (OBJ_CONTACT_WORD(o) & 2)) { barrel_breaks(o); return; }
        bounces_along(o);
        leave_or_animate();
        return;
    case BARREL_WAITS:
        if (barrel_sees_kong(o)) {
            OBJ_STATE(o) = BARREL_LOOKS;
            OBJ_MOVEMENT(o) = 0x48;
            cannot_be_carried(o);
            look_at_kong(o);
            spawn(SPAWN_BARREL_RUNNER);
            OBJ_5C(NewObject) = o;
            RUNNER(o) = NewObject;
            OBJ_5E(NewObject) = OBJ_PLACE(o);
            look_at_kong(NewObject);
            start_animation(0x21D);
        }
        barrel_leaves(o);
        return;
    case BARREL_LOOKS:
        if (runner_contact() != KONG_NOT_TOUCHED) runner_beaten(o);
        barrel_stays(o);
        return;
    case BARREL_ON_GROUND:                                  /* on lower ground than the Kong and out of his sight he gives up */
        if (OBJ_GROUND_Y(ActiveKong) < OBJ_GROUND_Y(o) && !barrel_sees_kong(o)) { runner_beaten(o); return; }
        OBJ_STATE(o) = BARREL_STARTS;
        /* fall through */
    case BARREL_STARTS:
        OBJ_XSPEED(o) = 0;
        if (!facing_differs(OBJ_X(ActiveKong) - OBJ_X(o), OBJ_ATTR(o)) && facing_differs(OBJ_66(o), OBJ_ATTR(o))) OBJ_66(o) = negate(OBJ_66(o));
        OBJ_XTARGET(o) = OBJ_66(o);
        OBJ_STATE(o) = BARREL_RUNS;
        both_show(o, 0x220, 0x21F);
        /* fall through */
    case BARREL_RUNS:
        what = runner_contact();
        if (what == KONG_BEAT_IT) { runner_beaten(o); return; }
        if (what != KONG_NOT_TOUCHED) {
            play_sound(0x637);
            barrel_thrown_back(o);
            OBJ_STATE(o) = BARREL_STARTS << 8 | BARREL_FLIES_BACK;          /* the high byte: what comes after it */
            return;
        }
        if (OBJ_CONTACT_WORD(o) & 2) {
            OBJ_XSPEED(o) = OBJ_66(o);
            barrel_thrown_back(o);
            OBJ_STATE(o) = BARREL_ON_GROUND << 8 | BARREL_FLIES_BACK;
        }
        run_movement();
        put_at_same_place(o, known_object(RUNNER(o)));
        barrel_stays(o);
        return;
    case BARREL_FLIES_BACK:
        what = runner_contact();
        if (what == KONG_BEAT_IT) { runner_beaten(o); return; }
        if (what != KONG_NOT_TOUCHED) { barrel_thrown_back(o); OBJ_STATE(o) = BARREL_STARTS << 8 | BARREL_FLIES_BACK; return; }
        run_movement_program(0x49);
        put_at_same_place(o, known_object(RUNNER(o)));
        if (OBJ_CONTACT_WORD(o) & 1) OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));
        barrel_leaves(o);
        return;
    case BARREL_IS_LEFT:
        run_movement_program(0x40);
        /* The runner that was hit while he was not drawn plays his last animation; when he is gone +5C is 0 and the barrel stays in this state
         * for a few frames more (level 70, seed 1: four, then state 11). The original then puts "him" at the barrel's place all the same:
         * the words $12 and $16 of memory get the barrel's X and Y. Who clears +5C was not found (not a step of this bank). */
        put_at_same_place(o, other_object(RUNNER(o)));
        barrel_stays(o);
        return;
    case 13:
        OBJ_STATE(o) = BARREL_STUNNED;
        set_palette_of(o, 0x5B);
        return;
    case BARREL_BROKEN:
        if (--OBJ_68(o) == 0) { play_sound(0x62E); forget_place(); remove_object(); }
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6A78E, barrel, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    known_object(ActiveKong);
    state = thrown_state(o, state, 0);
    barrel(o, state);
}

/* $B6B22E: something that belongs to an object of `type`: is it still that one? Else it goes, too. true = gone (the original throws the return address away) */
static bool owner_is_gone(u16 o, u16 type)
{
    u16 owner = OBJ_5C(o);
    if (OBJ_TYPE(owner) == type && OBJ_5E(o) == OBJ_PLACE(owner)) return false;
    remove_object();
    return true;
}
NATIVE(0xB6AAFE, barrel_runner, OBJ, 0) { u16 o = entered_object(); known_object(OBJ_5C(o)); owner_is_gone(o, TYPE_BARREL); }      /* type 3E4 */

/* ---- $B6B04C: type 420, somebody in a barrel who throws bombs (probably); $B6B225: type 424, he himself ----
 * +5C-+62 the timer, +64 he, +66 not 0: three at a time, +67 not 0: aims at the Kong; +68, +6A speeds, +6C how far apart they fall */
enum { TYPE_THROWER_BARREL = 0x420, SPAWN_THROWER = 0x132, SPAWN_BOMB = 0x134 };
#define THROWER(o) OBJ_64(o)

static void thrower_barrel_leaves(u16 o) { if (leave_if_away()) remove_known_object(THROWER(o)); }      /* $B6B201 */
static void thrower_barrel_breaks(u16 o)                    /* $B6B195 */
{
    leaves_hands(o);
    remove_known_object(THROWER(o));
    play_sound(0x62E);
    play_sound(0x60C);
    burst();
    forget_place();
    remove_object();
}
/* $B6B211 and $B6B21A: `aside` = how far beside the aim */
static void throws_bomb(u16 number, u16 aside)
{
    bool carry = !spawn_no_slot(number);
    OBJ_5E(NewObject) = aside;
    OBJ_60(NewObject) = random_below(4, carry);
}
NATIVE(0xB6B21A, bomb_height, RTS, 0) { OBJ_60(known_object(cpu.y)) = random_below(4, cpu.c); }

static void thrower_barrel(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (is_stunned()) {
            set_palette_of(o, 0x6F);
            NewObject = THROWER(o);
            start_animation_of_new(0x267);
        } else if (!spawn_timer(o)) run_movement();
        else {
            u16 thrower = NewObject = THROWER(o);
            put_at_same_place(o, thrower);
            start_animation_of_new(0x268);
            if (W8(o + 0x67) != 0 && !facing_differs(OBJ_X(o) - OBJ_X(ActiveKong), OBJ_ATTR(thrower))) OBJ_ATTR(thrower) ^= ATTR_FLIP_X;
            else if (facing_differs(OBJ_68(o), OBJ_ATTR(thrower))) OBJ_68(o) = negate(OBJ_68(o));
            if (W8(o + 0x66) != 0) {
                throws_bomb(SPAWN_BOMB, negate(OBJ_6C(o)));
                throws_bomb(SPAWN_BOMB + 2, 0);
                throws_bomb(SPAWN_BOMB + 4, OBJ_6C(o));
            } else {
                spawn_no_slot(SPAWN_BOMB + 2);
                OBJ_5E(NewObject) = random_below(OBJ_6C(o) << 1, OBJ_6C(o) >> 15) - OBJ_6C(o);
                OBJ_60(NewObject) = 0;
            }
        }
        break;
    case 1: case 2: case 3:                                 /* in the Kong's hands */
        stay_in_hands();
        run_animation();
        if (hits_in_hands()) thrower_barrel_breaks(o);
        return;
    case 4:                                                 /* thrown */
        if (hits_in_flight() || (OBJ_CONTACT_WORD(o) & 2)) { thrower_barrel_breaks(o); return; }
        bounces_along(o);
        run_animation();
        break;
    case 5: {
        start_spawn_timer(o);
        spawn(SPAWN_THROWER);
        u16 thrower = THROWER(o) = NewObject;
        OBJ_5C(thrower) = o;
        OBJ_5E(thrower) = OBJ_PLACE(o);
        OBJ_STATE(o) = 0;
        u16 flip = OBJ_ATTR(o) & ATTR_FLIP_X;               /* he looks to where the list says; the barrel is never flipped */
        OBJ_ATTR(thrower) |= flip;
        OBJ_ATTR(o) ^= flip;
        break;
    }
    case 6:
        start_spawn_timer(o);
        OBJ_62(o) = 0x28;
        OBJ_STATE(o) = 0;
        set_palette_of(o, 0x6D);
        break;
    default: NO_SUCH_STATE;
    }
    thrower_barrel_leaves(o);
}
NATIVE(0xB6B04C, thrower_barrel, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    known_object(ActiveKong);
    state = thrown_state(o, state, 0);
    if (state != 5) known_object(THROWER(o));
    thrower_barrel(o, state);
}
NATIVE(0xB6B225, thrower, OBJ, 0) { u16 o = entered_object(); known_object(OBJ_5C(o)); if (!owner_is_gone(o, TYPE_THROWER_BARREL)) run_animation(); }

/* ---- $B6B240: type 0B8, the bomb; $B6B404: type 4A0, what is left of it ----
 * +5C the barrel, +5E, +60 how far beside the aim, +62, +64 the aim, +66, +6A speeds (movement program), +6C frames that it hops about before it bursts */
enum { SPAWN_BURST = 0x144, BOMB_HOPS = 4 };

/* $B6B38F: `whose`: the object whose +4C says that it can touch the Kong: in the bomb's first frame, by mistake, the barrel's */
static bool bomb_touches_kong(u16 whose)
{
    if (OBJ_4C(whose) == 0) return false;
    load_hit_box();
    NoContactEffect++;
    return kong_contact(0) != KONG_NOT_TOUCHED;
}
NATIVE(0xB6B38F, bomb_touches_kong, RTS, C) { this_object(); cpu.c = bomb_touches_kong(known_object(cpu.y)); }

/* $B6B3D6: the burst flies up a little, looking to a side by chance */
static void burst_begins(u16 burst, bool carry)
{
    OBJ_MOVEMENT(burst) = 3;
    OBJ_YSPEED(burst) = -0x80;
    Tmp1A = random_below(2, carry) << 14;
    OBJ_ATTR(burst) = (OBJ_ATTR(burst) & ~ATTR_FLIP_X) | Tmp1A;
    cpu.c = 0;                                              /* the last shift; the sounds hand it on, and bomb_bursts() makes a number with it */
    play_sound(0x64F);
    play_sound(0x750);
}
NATIVE(0xB6B3D6, burst_begins, RTL, X | C) { u16 burst = cpu.x; burst_begins(known_object(burst), cpu.c); cpu.x = burst; }
/* $B6B3C6 ($B68036): the object in X becomes a burst itself: the burst's palette, its animation (given to the object being run), then as above.
 * The random number takes the carry flag that the animation's start leaves. */
void becomes_burst(u16 o)
{
    set_palette_of(o, 0x11);
    start_animation(0x26B);
    burst_begins(o, cpu.c);
}
NATIVE(0xB6B3C6, becomes_burst, RTL, X | C) { u16 o = cpu.x; becomes_burst(known_object(o)); cpu.x = o; }
void bomb_bursts(void)                               /* $B6B3A4 */
{
    bool carry = !spawn(SPAWN_BURST);
    u16 burst = NewObject;
    burst_begins(burst, carry);
    OBJ_ANIM_SPEED(burst) = 0x100 - (random_below(0x28, cpu.c) << 1);       /* the carry flag that the sound leaves */
    remove_object();
}
static void bomb_flies(u16 whose) { if (!bomb_touches_kong(whose)) { run_movement(); if (OBJ_CONTACT_WORD(CurObject) == 0) return; } bomb_bursts(); }

static void bomb(u16 o, u16 state)
{
    u16 barrel = OBJ_5C(o);
    switch (state) {
    case 0:                                                 /* he has it; when he is not drawn (the barrel was hit) it falls */
        if (OBJ_VISIBLE(THROWER(barrel)) == HIDDEN) {
            OBJ_STATE(o) = BOMB_HOPS;
            OBJ_MOVEMENT(o) = 0x44;
            OBJ_XSPEED(o) = minus(OBJ_5E(o)) ? -0x80 : OBJ_5E(o) == 0 ? 0 : 0x80;
            OBJ_XTARGET(o) = 0;
            OBJ_YSPEED(o) = 0;
            OBJ_6C(o) = random_below(10, 1) + 0x51;         /* $50 and the carry flag */
            start_animation(0x26A);
        }
        run_animation();
        return;
    case 1: {                                               /* it is thrown: his animation has set +58, +59, where his hand is */
        OBJ_STATE(o)++;
        OBJ_62(o) = OBJ_X(o) += (s8)W8(o + 0x58);
        OBJ_64(o) = OBJ_Y(o) += (s8)W8(o + 0x59);
        if (W8(barrel + 0x67) != 0) {
            OBJ_62(o) = OBJ_5E(o) + OBJ_X(ActiveKong);
            OBJ_64(o) = OBJ_Y(ActiveKong);
            distance_to(o, ActiveKong);
            u16 far = Tmp1C >= Tmp1A ? Tmp1C : Tmp1A;
            if (far >= 0x100) far = 0xFF;
            u16 frames = OBJ_6A(o) = hw_divide(far << 7, W8(barrel + 0x68), 0) >> 1;
            reg16(0x4204, OBJ_6A(barrel));                  /* a divisor above 255 becomes 255 */
            reg8(0x4206, frames);
            if (frames >= 0x100) reg8(0x4206, frames = 0xFF);
            OBJ_66(o) = frames ? OBJ_6A(barrel) / frames : 0xFFFF;
        } else {
            u32 x = OBJ_62(o) + OBJ_68(barrel);
            OBJ_62(o) = (u16)x + OBJ_5E(o) + (x >> 16);     /* the carry flag of the first addition: 1 too much when it is thrown to the left */
            OBJ_64(o) += OBJ_6A(barrel);
            OBJ_6A(o) = W8(barrel + 0x32) + OBJ_60(o);
            OBJ_66(o) = W8(barrel + 0x33);
        }
        bomb_flies(barrel);
        return;
    }
    case 2:
        bomb_flies(o);
        return;
    case BOMB_HOPS: {
        if (--OBJ_6C(o) == 0) { bomb_bursts(); return; }
        u16 speed = OBJ_YSPEED(o);
        run_movement();
        if (on_ground_now(o)) {
            speed = negate(speed >> 1);
            OBJ_YSPEED(o) = speed >= 0xFF80 ? 0 : speed;    /* below $80 it stays down */
            play_sound(0x74B);
        }
        return;
    }
    default: NO_SUCH_STATE;                                 /* 3 has the address 0 in the table */
    }
}
NATIVE(0xB6B240, bomb, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    known_object(ActiveKong);
    if (state <= 1) known_object(OBJ_5C(o));
    if (state == 0) known_object(THROWER(OBJ_5C(o)));
    bomb(o, state);
}
NATIVE(0xB6B404, bomb_burst, OBJ, 0)
{
    u16 o = entered_object();
    if (remove_if_away()) return;
    bomb_touches_kong(o);
    run_movement();
    run_animation();
}

/* ---- $B6B417: type 428, an enemy that flies or walks; when a Kong jumps on it, it lies there and can be carried ----
 * +5C, +5E frames until it goes up or down, +60 the other Y, +62 as it goes there: half the distance (else its speed), +64, +66, +68 for the way there ($B6AFB9);
 * +64 also frames that it lies, +6A its movement program meanwhile */
enum { CARRIER_LIES = 6, CARRIER_WAKES, CARRIER_BEATEN };
enum { CARRIER_HUM = 0x53F };

static bool carrier_beaten(u16 o)                           /* $B6B4C6 */
{
    forget_place();
    be_beaten(CARRIER_BEATEN, 0x230);
    return true;
}
static bool carrier_beaten_sound(u16 o, u16 sound) { play_sound(sound); return carrier_beaten(o); }
static void carrier_beaten_in_hands(u16 o) { leaves_hands(o); carrier_beaten(o); }          /* $B6B4BB */

/* $B6B6CB, $B6B6C2: true = its routine is over */
static bool carrier_contact(u16 o, u16 how)
{
    if (kong_contact(how) >= KONG_BOUNCED) {
        if (KongRequest != REQUEST_BOUNCE_ON || OBJ_STATE(o) == CARRIER_LIES || OBJ_STATE(o) == CARRIER_WAKES) return carrier_beaten_sound(o, 0x63B);
        can_be_carried(o);
        OBJ_64(o) = 0x64;
        OBJ_XTARGET(o) = 0;
        OBJ_STATE(o) = CARRIER_LIES;
        start_animation(0x22F);
        play_sound(0x63A);
        return true;
    }
    if (was_struck(0x38) != NOT_STRUCK) return carrier_beaten_sound(o, 0x63C);
    return false;
}
static bool carrier_touched(u16 o)       { load_hit_box(); KeepPlace++; return carrier_contact(o, 0x08A8); }
static bool carrier_touched_lying(u16 o) { load_hit_box(); return carrier_contact(o, 0x08AB); }
/* $B6B72C: while it flies */
static bool carrier_touched_flying(u16 o)
{
    if (was_struck(0x38) != NOT_STRUCK || touch_kong(0x0888) >= KONG_BOUNCED) return carrier_beaten_sound(o, 0x63B);
    return false;
}
static bool strikes_with_box(u16 message) { load_hit_box(); return strike(0x40, message); }           /* $B6B6A4, $B6B6B3 */
NATIVE(0xB6B6A4, strikes_in_hands, RTS, C) { this_object(); cpu.c = strikes_with_box(8); }
NATIVE(0xB6B6B3, strikes_in_flight, RTS, X | C) { this_object(); cpu.c = strikes_with_box(0x10); cpu.x = CurObject; }

/* the way to the other height: `height` pixels in +5E frames, faster and faster in the first half, then slower */
static void carrier_plans_way(u16 o, u16 height)
{
    OBJ_5C(o) = OBJ_5E(o);
    OBJ_62(o) = height >> 1;
    OBJ_66(o) = square(OBJ_5E(o)) >> 1;
    OBJ_64(o) = 0;
    OBJ_68(o) = 0;
}
static void carrier_turns_state(u16 o)                      /* $B6B4D5 */
{
    OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));
    target_follows_facing(o);
    OBJ_62(o) = OBJ_XTARGET(o);
    OBJ_6A(o) = OBJ_MOVEMENT(o);
    leave_or_animate();
}
static void carrier_goes(void) { run_movement(); leave_or_animate(); }

static void carrier(u16 o, u16 state)
{
    switch (state) {
    case 0:                                                 /* walks */
        if (!carrier_touched(o)) carrier_goes();
        return;
    case 2:                                                 /* is put down */
        OBJ_64(o) = 0x3C;
        /* fall through */
    case 1: case 3:                                         /* in the Kong's hands */
        stay_in_hands();
        run_animation();
        if (strikes_with_box(8)) carrier_beaten_in_hands(o);
        return;
    case 4:                                                 /* thrown */
        if (strikes_with_box(0x10) || (OBJ_CONTACT_WORD(o) & 2)) { carrier_beaten_in_hands(o); return; }
        if (OBJ_CONTACT_WORD(o) & 1) { can_be_carried(o); OBJ_64(o) = 0x46; OBJ_STATE(o) = CARRIER_LIES; OBJ_XTARGET(o) = 0; }
        carrier_goes();
        return;
    case 5:
        carrier_turns_state(o);
        return;
    case CARRIER_LIES:
        if (is_stunned() || carrier_touched_lying(o)) return;
        if (--OBJ_64(o) == 0) { OBJ_STATE(o)++; OBJ_64(o) = 0x3C; start_animation(0x231); }
        run_movement_program(0x44);
        leave_or_animate();
        return;
    case CARRIER_WAKES:                                     /* then it is half as fast again */
        if (is_stunned() || carrier_touched_lying(o)) return;
        if (--OBJ_64(o) == 0) {
            cannot_be_carried(o);
            OBJ_STATE(o) = 0;
            OBJ_MOVEMENT(o) = OBJ_6A(o) & 0xFF;
            if (facing_differs(OBJ_62(o), OBJ_ATTR(o))) OBJ_62(o) = negate(OBJ_62(o));
            OBJ_XTARGET(o) = OBJ_62(o) += half(OBJ_62(o));
            start_animation(0x232);
        }
        leave_or_animate();
        return;
    case CARRIER_BEATEN:
        beaten_flies();
        return;
    case 9: case 12:                                        /* flies */
        loop_sound(CARRIER_HUM);
        if (!carrier_touched_flying(o)) carrier_goes();
        return;
    case 10:                                                /* flies for +5C frames, then down */
        loop_sound(CARRIER_HUM);
        if (carrier_touched_flying(o)) return;
        if (--OBJ_5C(o) == 0) { carrier_plans_way(o, OBJ_60(o) - OBJ_Y(o)); OBJ_STATE(o)++; }
        carrier_goes();
        return;
    case 11:
        loop_sound(CARRIER_HUM);
        if (carrier_touched_flying(o)) return;
        if (!goes_way(o, 1)) { carrier_goes(); return; }
        OBJ_STATE(o) = 0;
        OBJ_MOVEMENT(o) = 0x4C;
        start_animation(0x238);
        carrier_turns_state(o);
        return;
    case 15: OBJ_STATE(o) = 0x0E0D; goto walks_then_up;     /* the high byte: what comes after it */
    case 16: OBJ_STATE(o) = 0x110D;
    walks_then_up:
        /* fall through */
    case 13:                                                /* walks for +5C frames, then up */
        if (carrier_touched(o)) return;
        if (--OBJ_5C(o) == 0) {
            carrier_plans_way(o, OBJ_Y(o) - OBJ_60(o));
            OBJ_MOVEMENT(o) = 0x4D;
            OBJ_YSPEED(o) = 0;
            OBJ_CONTACT_WORD(o) = 0;
            OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));
            start_animation(0x22E);
        }
        carrier_goes();
        return;
    case 14:                                                /* up, and then it flies on a wave */
        loop_sound(CARRIER_HUM);
        /* fall through */
    case 17:                                                /* ... or straight on */
        if (carrier_touched_flying(o)) return;
        if (!goes_way(o, -1)) { OBJ_YSPEED(o) = 0; OBJ_CONTACT_WORD(o) = 0; carrier_goes(); return; }
        if (state == 14) {
            OBJ_STATE(o) = 12;
            OBJ_MOVEMENT(o) = 7;
            OBJ_60(o) = 0x202;
            OBJ_64(o) = 0x201;
            OBJ_XTARGET(o) = 0x40;
            OBJ_YTARGET(o) = 0x60;
            OBJ_CONSTANTS(o) = rom16(0xFF1BC4);
            start_animation(0x239);
        } else {
            OBJ_STATE(o) = 9;
            OBJ_MOVEMENT(o) = 0x4D;
            OBJ_62(o) = OBJ_XTARGET(o);
        }
        leave_if_away();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6B417, carrier, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    bool broken;
    state = thrown_state(o, state, &broken);
    if (broken) { leaves_hands(o); carrier_beaten_sound(o, 0x63B); return; }
    carrier(o, state);
}
