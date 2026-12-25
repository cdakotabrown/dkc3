/* Enemies that hop, and things that fly by ($B69735-$B69944, $B69F47-$B6A05B). docs/enemies.md */
#include "enemies.h"

/* ---- $B69735: type 188, only in level $2E: sends things through the picture and sets the haze of each part of the level (probably) ----
 * +5C frames until it looks again, +5E a list of X in this bank, ends with a negative word */
#define HazeNumbers W16(0x1D85)
enum { LEVEL_OF_SKY = 0x2E, SPAWN_FLYER = 0xBC, SPAWN_FLYER_2 = 0xBE };
static void sky_thing_maker(u16 o)
{
    if (LevelNumber == LEVEL_OF_SKY) {
        u16 now = FrameCount * 12 & 0x1F0;                                  /* each of the two comes once in 43 frames or so */
        if (OBJ_5C(o) != 0) OBJ_5C(o)--;
        else if (now == 0x1A0 || now == 0xA0) {
            Tmp1E = now == 0x1A0 ? SPAWN_FLYER : SPAWN_FLYER_2;
            OBJ_5C(o) = 4;
            Tmp1A = CameraX - 0x18;
            Tmp1C = Tmp1A + 0x130 + (CameraX >= 0x18);                      /* the carry flag of the subtraction */
            for (u16 list = OBJ_5E(o); !minus(b6w(list)); list += 2) {
                u16 x = b6w(list);
                if (x < Tmp1A || x >= Tmp1C) continue;
                spawn(Tmp1E);
                OBJ_X(NewObject) = x;
            }
        }
    }
    u16 x = OBJ_X(ActiveKong);
    HazeNumbers = (x >= 0x150 && x < 0x230) || (x >= 0x2D0 && x < 0x3B0) ? 0x2000 : 0x3000;
}
NATIVE(0xB69735, sky_thing_maker, OBJ, 0)
{
    known_object(ActiveKong); ASSUME(OBJ_5E(entered_object()) >= 0x8000);
    sky_thing_maker(CurObject);
}

/* $B697CC: type 3AC, what it sends: up and down on a wave, the same for all */
#define WAVE 0xB9F278                  /* 256 words */
static void flyer(u16 o)
{
    u16 wave = mem16(WAVE + ((FrameCount * 24 + 0x1A0) & 0x1FE)) + 0x100;
    OBJ_Y(o) = (u16)~(wave >> 6) + CameraY + 0xD2 + ((u16)~(wave >> 6) + CameraY > 0xFFFF);
    remove_or_animate();
}
NATIVE(0xB697CC, flyer, OBJ, 0) { flyer(entered_object()); }

/* ---- $B697FB: types 3B0 and 3BC, an enemy that hops: so many hops one way, then as many back ----
 * +5C the whole way, then the length of a hop; +5E hops left, +5F hops in one direction; +62, +64 where the hop ends. Its animation begins each hop. */
#define HOPS_LEFT(o) W8((o) + 0x5E)
#define HOPS(o)      W8((o) + 0x5F)
enum { HOPPER_BEATEN = 3 };

/* $B69911 */
static void hopper_measures(u16 o)
{
    HOPS(o) = HOPS_LEFT(o);
    u16 hop = hw_divide(OBJ_5C(o), HOPS_LEFT(o), 0);
    OBJ_5C(o) = looks_left(o) ? negate(hop) : hop;
}
NATIVE(0xB69911, hopper_measures, RTS, 0) { hopper_measures(known_object(cpu.x)); }
/* $B69939 */
static void hopper_aims(u16 o) { OBJ_62(o) = OBJ_X(o) + OBJ_5C(o); OBJ_64(o) = OBJ_Y(o); }
NATIVE(0xB69939, hopper_aims, RTS, X) { hopper_aims(known_object(cpu.x)); }

/* what $B698E1 and $B69F65 do when nothing has struck it: true = a Kong has beaten it */
static bool kong_beats(void) { return touch_kong(0x08A8) >= KONG_BOUNCED; }

/* $B698E1: true = beaten, its routine is over. It cannot bear a steep ground, either (bit 8 of the ground: probably) */
static bool hopper_contact(u16 o)
{
    if (was_struck(0x38) == NOT_STRUCK && !((OBJ_CONTACT_WORD(o) & 0x0101) && (OBJ_GROUND(o) & 0x0100)) && !kong_beats()) return false;
    be_beaten(HOPPER_BEATEN, 0x1F1);
    return true;
}
static void hopper_turns(u16 o) { OBJ_5C(o) = negate(OBJ_5C(o)); }

static void hopper(u16 o, u16 state)
{
    switch (state) {
    case 0:
        OBJ_STATE(o)++;
        hopper_measures(o);
        return;
    case 1:                                                 /* the next hop */
        hopper_aims(o);
        OBJ_STATE(o) = 2;
        /* fall through */
    case 2:
        if (hopper_contact(o)) return;
        run_movement();
        if (on_ground_now(o)) {
            OBJ_STATE(o) = 1;
            OBJ_CONTACT_BEFORE(o)++;
            W8(o + 0x5A) = 0;
            if (--HOPS_LEFT(o) == 0) { HOPS_LEFT(o) = HOPS(o); hopper_turns(o); }
        }
        leave_or_animate();
        return;
    case HOPPER_BEATEN:
        beaten_flies();
        return;
    case 4:                                                 /* hops on one spot */
        OBJ_STATE(o)++;
        OBJ_62(o) = OBJ_X(o);
        OBJ_64(o) = OBJ_Y(o);
        look_at_kong(o);
        /* fall through */
    case 5:
        if (hopper_contact(o)) return;
        run_movement();
        if (on_ground_now(o)) { OBJ_CONTACT_BEFORE(o)++; W8(o + 0x5A) = 0; }
        leave_or_animate();
        return;
    case 6:                                                 /* only stands */
        OBJ_STATE(o)++;
        look_at_kong(o);
        /* fall through */
    case 7:
        if (hopper_contact(o)) return;
        leave_or_animate();
        return;
    case 8:                                                 /* hops on, until a wall turns it */
        if (facing_differs(OBJ_5C(o), OBJ_ATTR(o))) hopper_turns(o);
        OBJ_STATE(o)++;
        /* fall through */
    case 9:
        OBJ_STATE(o)++;
        hopper_aims(o);
        /* fall through */
    case 10:
        if (hopper_contact(o)) return;
        run_movement();
        if (on_ground_now(o)) {
            OBJ_STATE(o)--;
            W16(o + 0x29)++;
            OBJ_MOVEMENT(o) = 0;
        } else if (OBJ_CONTACT_WORD(o) & 2) {
            OBJ_XSPEED(o) = 0;
            if (OBJ_ANIMATION(o) == 0x1EE) hopper_turns(o);
        }
        leave_or_animate();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB697FB, hopper, OBJ, 0) { hopper(entered_object(), entered_state()); }

/* ---- $B69F47: type 3C8, an enemy that walks between two places ----
 * +60, +61 how far to the right and to the left, then +64, +66 left and right end, +68 the width (movement and animation steps 20 and 21 use them) */
enum { PACER_BEATEN = 2 };
static void pacer(u16 o, u16 state)
{
    switch (state) {
    case 3:
        OBJ_64(o) = OBJ_X(o) - W8(o + 0x61);
        OBJ_66(o) = OBJ_X(o) + W8(o + 0x60);
        OBJ_68(o) = OBJ_66(o) - OBJ_64(o);
        OBJ_STATE(o) = 0;
        /* fall through */
    case 0:
        target_follows_facing(o);
        OBJ_STATE(o)++;
        return;
    case 1:
        if (was_struck(0x38) != NOT_STRUCK || kong_beats()) { be_beaten(PACER_BEATEN, 0x205); return; }       /* $B69F65 */
        run_movement();
        leave_or_animate();
        return;
    case PACER_BEATEN:
        beaten_flies();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB69F47, pacer, OBJ, 0) { pacer(entered_object(), entered_state()); }

/* ---- $B69FAC: type 0D0: starts its animation again and again: +5C frames left and (high byte) between, +5E how fast ---- */
static void repeater(u16 o, u16 state)
{
    ASSUME(state == 0);                                     /* NO_SUCH_STATE */
    if ((--OBJ_5C(o) & 0xFF) == 0) {
        OBJ_5C(o) |= swap_bytes(OBJ_5C(o));
        OBJ_ANIM_SPEED(o) = OBJ_5E(o);
        start_animation(0x20D);
    }
    leave_or_animate();
}
NATIVE(0xB69FAC, repeater, OBJ, 0) { repeater(entered_object(), entered_state()); }

/* ---- $B69FD0: type 040, something thrown: flies $84 pixels at most, or until it hits something; then it bounces back and falls ---- */
static void missile(u16 o, u16 state)
{
    switch (state) {
    case 2:
        OBJ_5C(o) = minus(OBJ_XTARGET(o)) ? OBJ_X(o) - 0x84 : OBJ_X(o) + 0x84;
        OBJ_STATE(o) = 0;
        /* fall through */
    case 0: {
        bool far_enough = minus(OBJ_XTARGET(o)) ? OBJ_X(o) < OBJ_5C(o) : OBJ_X(o) >= OBJ_5C(o);
        if (far_enough || touch_kong(0) != KONG_NOT_TOUCHED) play_level_sound(0x27);
        else {
            NoContactEffect++;
            if (!strike(0x20, 0)) break;
            play_level_sound(0x26);
        }
        OBJ_COLLIDES(o) = 0;
        u16 speed = negate(half(OBJ_XSPEED(o)));
        OBJ_XSPEED(o) = OBJ_XTARGET(o) = speed;
        OBJ_ATTR(o) &= 0x3FFF;
        if (!minus(speed)) OBJ_ATTR(o) |= 0x8000;
        OBJ_STATE(o)++;
        start_animation(0x210);
        break;
    }
    case 1:
        break;
    default: NO_SUCH_STATE;
    }
    run_movement();
    remove_or_animate();
}
NATIVE(0xB69FD0, missile, OBJ, 0) { missile(entered_object(), entered_state()); }
