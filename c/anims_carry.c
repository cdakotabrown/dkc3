/* Routines of the animation scripts, part 3: what a Kong carries: setting it down, throwing it, throwing the partner.
 * $B9AD6C-$B9AD9D, $B9ADD2-$B9AF9B, $B9B0C3-$B9B1B2, $B9B372-$B9B3B2, $B9B533-$B9B546, $B9B9D2-$B9BA22. docs/anims.md
 * The carried object is Carried ($186B); the numbers of its kind (bank $FF, OBJ_CONSTANTS) say which state, movement and animation it
 * gets when it is set down (words $0E, $10), dropped ($12; under the swordfish $26), thrown ($14, $16, $18), let go by an animal
 * ($22, $24; $28, $2A, $2C) or has landed (6, 8). The Kong's own numbers say how fast it flies. */
#include "anims.h"

enum { UP = 0x0800, AIRBORNE = 0x0800 /* OBJ_ANIM_FLAGS of a Kong: the action began in the air */, NO_JUMP = 0x0001 };

static u16 carried(void) { ASSUME(has_block(Carried)); return Carried; }
static void forget_way(u16 c) { OBJ_X_BEFORE(c) = OBJ_X(c); OBJ_Y_BEFORE(c) = OBJ_Y(c); }
/* the end of being carried: it collides and is drawn as before it was taken up */
static void give_back(u16 c) { OBJ_COLLIDES(c) = CarriedCollides; OBJ_ORDER(c) = CarriedOrder; }
/* state and animation from two numbers of its kind that follow each other; the pointer in $42-$44 is on its kind already */
static void new_animation_of(u16 c, u16 animation) { NewObject = c; set_animation_of_new(animation); }

/* $B9AF4B: the carried thing is moved out of walls (engine's $B9F7CA, which looks from the active Kong) as if that Kong were as high
 * as the thing, or as its ground if that is higher. */
static void put_carried_beside(void)
{
    u16 c = carried(), kong = active_kong();
    u16 y = OBJ_Y(kong);
    OBJ_Y(kong) = OBJ_Y(c) < OBJ_GROUND_Y(kong) ? OBJ_Y(c) : OBJ_GROUND_Y(kong);
    out_of_walls(c);
    OBJ_Y(active_kong()) = y;
}
NATIVE(0xB9AF4B, put_carried_beside, RTS, X) { put_carried_beside(); }

/* $B9AD6C: the thing is set down: it stands still, state and animation of its kind ($0E, $10), out of the walls */
static void set_down(void)
{
    if (Carried == 0) return;
    u16 c = carried();
    OBJ_XSPEED(c) = 0;
    OBJ_XTARGET(c) = 0;
    OBJ_STATE(c) = kind_number(c, 0x0E);
    new_animation_of(c, kind_number_again(0x10));
    out_of_walls(Carried);
    forget_way(carried());
}
NATIVE(0xB9AD6C, set_down, RTS, 0) { set_down(); }

/* $B9AF6E: the same from an animal ($22, $24) */
static void set_down_riding(void)
{
    if (Carried == 0) return;
    u16 c = carried();
    OBJ_XSPEED(c) = 0;
    OBJ_XTARGET(c) = 0;
    OBJ_STATE(c) = kind_number(c, 0x22);
    new_animation_of(c, kind_number_again(0x24));
    put_carried_beside();
    forget_way(carried());
}
NATIVE(0xB9AF6E, set_down_riding, RTS, 0) { set_down_riding(); }

/* $B9AEAD: the thing gets the state of being dropped ($12; under the swordfish $26) */
static void drop_state(void)
{
    if (Carried == 0) return;
    u16 c = carried();
    OBJ_STATE(c) = kind_number(c, MountType == TYPE_SWORDFISH ? 0x26 : 0x12);
}
NATIVE(0xB9AEAD, drop_state, RTS, 0) { drop_state(); }

/* $B9ADD2: and the Kong brakes: its speeds in x are halved, it falls at most a pixel a frame */
static void drop_and_brake(void)
{
    if (Carried == 0) return;
    drop_state();
    halve_x_speeds();
    u16 o = object_left_in_x();                               /* the object being run */
    if (!(OBJ_YSPEED(o) & 0x8000) && OBJ_YSPEED(o) >= 0x0100) OBJ_YSPEED(o) = 0x0100;
}
NATIVE(0xB9ADD2, drop_and_brake, RTS, 0) { drop_and_brake(); }

/* the thing flies off with the speed `x` in the direction of the object being run */
static void let_fly(u16 c, u16 x)
{
    OBJ_XSPEED(c) = x;
    OBJ_XTARGET(c) = x;
    look_along(c, x);
    forget_way(c);
    OBJ_CONTACT_WORD(c) = 0;
    OBJ_COLLIDES(c) = CarriedCollides & 0xFFDE;
    OBJ_ORDER(c) = CarriedOrder;
    Carried = 0;
}

/* $B9ADFB: the Kong throws the thing: movement, state and animation of its kind ($14, $16, $18); the speeds are the Kong's numbers
 * $130/$138 (x, y), with up held $140/$148, on an animal $250/$258 and $260/$268. Thrown in the air, the Kong's action is marked so. */
static void throw_carried(void)
{
    u16 o = run_object();
    if (!(OBJ_CONTACT_WORD(o) & STANDS)) OBJ_ANIM_FLAGS(o) |= AIRBORNE;
    if (Carried == 0) return;                                 /* never seen running */
    u16 c = carried();
    OBJ_MOVEMENT(c) = kind_number(c, 0x14);
    OBJ_STATE(c) = kind_number_again(0x16);
    new_animation_of(c, kind_number_again(0x18));
    out_of_walls(Carried);
    bool up = KD_HELD(this_data()) & UP;
    u16 x_speed = MountType != 0 ? (up ? 0x0260 : 0x0250) : (up ? 0x0140 : 0x0130);
    OBJ_YSPEED(carried()) = constant(x_speed + 8);
    u16 x = constant(x_speed);
    let_fly(carried(), mirrored(run_object(), x));
}
NATIVE(0xB9ADFB, throw_carried, RTS, 0) { throw_carried(); }

/* $B9AEC5: an animal lets the thing go ($28, $2A, $2C): half a pixel a frame upwards, and a pixel a frame faster than the Kong in the
 * direction it looks, but at least a pixel a frame that way. Looking left the limit is on the wrong side: a Kong slower than a pixel
 * a frame to the left gives the thing more than $FF00, which is cut down to $FF00, as it should be; one that goes right faster than a
 * pixel gives a small speed to the right, and that is kept. */
static void let_go_riding(void)
{
    if (Carried == 0) return;
    u16 c = carried();
    OBJ_MOVEMENT(c) = kind_number(c, 0x28);
    OBJ_STATE(c) = kind_number_again(0x2A);
    new_animation_of(c, kind_number_again(0x2C));
    put_carried_beside();
    u16 o = run_object();
    c = carried();
    OBJ_YSPEED(c) = 0xFF80;
    u16 x;
    if (looks_left(o)) { x = 0xFF00 + OBJ_XSPEED(o); if (x >= 0xFF00) x = 0xFF00; }
    else               { x = 0x0100 + OBJ_XSPEED(o); if (x < 0x0100) x = 0x0100; }
    let_fly(c, x);
}
NATIVE(0xB9AEC5, let_go_riding, RTS, 0) { let_go_riding(); }

/* $B9B9D2: CarryFlags = $8000 (the thing has been taken up; the wait $B9B9C4 counts on from there) */
static void carry_begins(void) { CarryFlags = 0x8000; }
NATIVE(0xB9B9D2, carry_begins, RTS, 0) { carry_begins(); }

/* $B9B9D9, in the animation of a thing itself: it has been put down or has landed: out of the walls, collides and is drawn as before,
 * state and animation of its kind (6, 8; the object being run is the thing, so Constants are its own). Under the swordfish it is
 * moved out of the walls as the carried thing; then the original goes on with the carried thing in X, which is this one (probably). */
static void put_down(u16 o)
{
    if (MountType != TYPE_SWORDFISH) out_of_walls(o);
    else { put_carried_beside(); o = Carried; }               /* never seen running */
    give_back(o);
    OBJ_STATE(o) = constant(6);
    begin_animation(constant(8));
    Carried = 0;
}
NATIVE(0xB9B9D9, put_down, RTS, 0) { put_down(script_object()); }

/* ---- how the carried thing is held ---- */

/* $B9B372: it is drawn before the Kong and looks the other way; the Kong may jump again (bit 0 of OBJ_ANIM_FLAGS).
 * With nothing carried the original does this to the word at $1E (X = 0). */
static void hold_reversed(void)
{
    CarryOrder = 1;
    CarryFlags |= 0x4000;
    u16 c = Carried, o = CurObject;
    ASSUME(c == 0 || has_block(c));
    ASSUME(has_block(o));
    W16(c + 0x1E) = ((((OBJ_ATTR(o) ^ W16(c + 0x1E)) & ATTR_FLIP_X) ^ W16(c + 0x1E))) ^ ATTR_FLIP_X;
    OBJ_ANIM_FLAGS(o) &= ~NO_JUMP;
}
NATIVE(0xB9B372, hold_reversed, RTS, 0) { hold_reversed(); }

/* $B9B533: it looks right; the Kong may jump again. $B9B399: and it is drawn behind the Kong. */
static void hold_looking_right(void)
{
    u16 c = Carried;
    ASSUME(c == 0 || has_block(c));
    W16(c + 0x1E) &= ~ATTR_FLIP_X;
    OBJ_ANIM_FLAGS(run_object()) &= ~NO_JUMP;
}
NATIVE(0xB9B533, hold_looking_right, RTS, 0) { hold_looking_right(); }
static void hold_behind(void) { CarryOrder = 0xFFFF; hold_looking_right(); }
NATIVE(0xB9B399, hold_behind, RTS, 0) { hold_behind(); }

/* ---- the partner is thrown ---- */

/* $B9B0C3: the Kong that is run throws the partner from its shoulders. Forwards: the partner flies with the thrower's numbers $58
 * (x) and $60 (y); Kong 1 as thrower makes it state $50 with that speed wanted, Kong 2 state $47 with none. With up held ($B9B150,
 * never seen running): number $70 upwards; x: number $68 if the partner is not Kong 1, else 0. */
static void fling_partner(void)
{
    u16 o = run_object();
    if (!(OBJ_CONTACT_WORD(o) & STANDS)) OBJ_ANIM_FLAGS(o) |= AIRBORNE;
    OBJ_ORDER(other_kong()) = ORDER_OTHER;
    if (PadHeld & UP) {
        set_other_kong_animation(0x33);
        u16 thrower = active_kong(), partner = other_kong();
        OBJ_STATE(thrower) = STATE_THROWER_WAITS;
        OBJ_STATE(partner) = thrower == Kong1Object ? STATE_THROWN_HEAVY : STATE_THROWN;
        OBJ_YSPEED(other_kong()) = constant(0x70);
        u16 x = 0;
        if (other_kong() != Kong1Object) x = mirrored(thrower, constant(0x68));
        partner = other_kong();
        OBJ_XSPEED(partner) = x;
        OBJ_XTARGET(partner) = 0;
        OBJ_CONTACT_WORD(partner) = 0;
        OBJ_COLLIDES(partner) |= 0x00B4;
        out_of_walls(Carried);
        Carried = 0;
        return;
    }
    set_other_kong_animation(0x35);
    u16 thrower = active_kong(), partner = other_kong();
    OBJ_STATE(thrower) = STATE_46;
    OBJ_CONTACT_WORD(partner) = 0;
    OBJ_COLLIDES(partner) |= 0x0024;
    out_of_walls(Carried);
    Carried = 0;
    OBJ_YSPEED(other_kong()) = constant(0x60);
    u16 x = constant(0x58);
    partner = other_kong();
    o = run_object();
    OBJ_XSPEED(partner) = mirrored(o, x);
    if (o == Kong1Object) { OBJ_STATE(partner) = STATE_THROWN_FELL; OBJ_XTARGET(partner) = OBJ_XSPEED(partner); }
    else                  { OBJ_STATE(partner) = STATE_THROWN_AWAY; OBJ_XTARGET(partner) = 0; }      /* never seen running */
}
NATIVE(0xB9B0C3, fling_partner, RTS, 0) { fling_partner(); }
