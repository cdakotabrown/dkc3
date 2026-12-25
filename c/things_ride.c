/* What both Kongs ride on (type $220, levels 45, 64, 112, 113 and 123; probably a sled that also goes over water), the dust behind it (type $224) and a floating
 * platform (type $228, level 64). $B2B122-$B2BF99. docs/things.md
 * The ride's place is kept twice: +$12, +$16 is the middle that is drawn, +$64, +$66 the point that slides over the ground; for a move they are exchanged. */
#include "things_map.h"

#define FrontKong(o)    OBJ_5E(o)               /* who sits in it: 0 nobody, bit 15: he cannot get in for now (probably) */
#define BackKong(o)     OBJ_60(o)
#define Picture2(o)     OBJ_5C(o)               /* the object with its second half */
#define SurfaceList(o)  OBJ_4C(o)               /* where the water is: place in a list of 6 bytes each: X, height (0 = none), kind */
#define SurfaceY(o)     OBJ_4E(o)               /* 0 = no water here */
#define SurfaceKind(o)  OBJ_50(o)
#define Spray(o)        OBJ_52(o)
#define TILT(o)         OBJ_ANIMATION(o)        /* own use: 0..12, bit 15 = not set yet */
#define TILT_WAIT(o)    OBJ_ANIM_SPEED(o)
#define TILT_TO(o)      OBJ_ANIM_FLAGS(o)
#define RIDE_FLAGS(o)   OBJ_ANIM_SCRIPT(o)
enum { ABOVE_WATER = 1, OUT = 2, BOUNCED = 4, REPLACED = 8, CRASHED = 0x10, AT_END = 0x20 };       /* RIDE_FLAGS, probably */
#define SPEED_LIMIT(o)  OBJ_2C(o)               /* 32: the least one */
#define PUSH(o)         OBJ_XPUSH(o)
#define GAINED(o)       OBJ_58(o)
#define GROUND_X(o)     OBJ_64(o)
#define GROUND_Y(o)     OBJ_66(o)
#define SLOPE_BEGAN(o)  OBJ_VISIBLE(o)          /* own use: Y when the speed was last set */
#define DustLeft        W16(0x051F)
#define SUB(o)          W8((o) + 0x39)
#define SUB_WORD(o)     W16((o) + 0x39)         /* the original counts it up with 16 bits */
/* the data of the Kong that is steered: one of two blocks, $1480 and the other Kong's; never beyond $2000, where the original would write to nothing */
static u16 kong_data(void) { ASSUME(ActiveKongData < 0x1F00); return ActiveKongData; }
#define KongJumpFrame   W16(kong_data() + 0x22)                /* when the jump button was pressed last */
enum { SECOND_KONG = 0x4000 };                  /* GameFlags: both are there */

static bool nobody(u16 kong) { return minus(kong - 1); }
static void call_level_sound(u16 n) { play_level_sound(n); }

/* ---- tilt ---- */

static u16 slope_index(u16 o) { return (OBJ_GROUND(o) & 7) << 1 | OBJ_GROUND(o) >> 15; }
static void show_tilt(void)                     /* $B2B9C1 */
{
    u16 o = this_object();
    ASSUME(TILT(o) < 0x100);
    OBJ_FRAME(o) = TILT(o) * 5 + 0x27D8;
    OBJ_FRAME(held(Picture2(o))) = OBJ_FRAME(o) + 0x41;
}
static void step_tilt(void)                     /* $B2B9A0 */
{
    u16 o = this_object();
    if (TILT(o) != TILT_TO(o)) {
        TILT(o) += TILT(o) >= TILT_TO(o) ? -1 : 1;
        TILT_WAIT(o) = OBJ_GROUND_BELOW(o) >= 0x30 ? 8 : 3;
    }
    show_tilt();
}
NATIVE(0xB2B9A0, step_tilt, RTS, X | Y | C) { ASSUME(cpu.x == CurObject); step_tilt(); cpu.x = CurObject; cpu.y = Picture2(cpu.x); cpu.c = 0; }
/* $B2B94F: turns to the slope below, one step after the other; on the ground small steps wait */
static void tilt(void)
{
    u16 o = this_object();
    cpu.db = 0xB2;
    u16 to = b2b(0xB9D9 + slope_index(o));
    if (minus(TILT(o))) {
        TILT(o) = to;
        TILT_WAIT(o) = OBJ_GROUND_BELOW(o) >= 0x30 ? 8 : 3;
        show_tilt();
        return;
    }
    Tmp1A = to;
    if (OBJ_GROUND_BELOW(o) != 0) {
        TILT_WAIT(o) = 0;
        if (!minus(OBJ_YSPEED(o))) {
            if (OBJ_GROUND_BELOW(o) >= 0x20) { show_tilt(); return; }
            TILT_TO(o) = to;
            if ((u16)(to - TILT(o)) >= 0xFFFC) { show_tilt(); return; }
        }
        step_tilt();
        step_tilt();
        return;
    }
    TILT_TO(o) = to;
    u16 way = to - TILT(o);
    if ((way < 3 || way >= 0xFFFD) && !minus(--TILT_WAIT(o))) show_tilt();
    else step_tilt();
}
NATIVE(0xB2B94F, ride_tilt, RTS, X | Y | C) { tilt(); cpu.x = CurObject; cpu.y = Picture2(cpu.x); cpu.c = 0; }

/* ---- the way over the ground ---- */

/* $B2BAE4: how much of the speed goes sideways on this slope: * 16/16 .. 8/16. $40 = its sign; the carry flag it leaves goes on into an addition */
static u16 speed_on_slope(bool *carry)
{
    u16 o = this_object(), speed = OBJ_XSPEED(o), kind = OBJ_GROUND(o) & 7;
    W16(0x40) = 0;
    if (minus(speed)) { speed = -speed; if (speed >= 0x10) W16(0x40) = 0xFFFF; }
    W16(0x3E) = speed >> 4;
    bool steep_up = kind == 5 && minus(OBJ_YSPEED(o)) && !(OBJ_GROUND(o) & 0x8000);
    if (kind == 0 || kind > 5 || steep_up) {
        W16(0x40) = minus(OBJ_XSPEED(o)) ? 0xFFFF : 0;
        *carry = false;
        return OBJ_XSPEED(o);
    }
    cpu.db = 0xB2;
    u16 part = hw_multiply(b2b(0xBB3D + kind), W8(0x3E));
    *carry = W8(0x40) >> 7;
    return *carry ? ~part : part;
}
NATIVE(0xB2BAE4, ride_speed_on_slope, RTS, A | X | C) { ASSUME(cpu.x == CurObject); bool c; cpu.a = speed_on_slope(&c); cpu.c = c; }

static void exchange_places(u16 o)
{
    u16 x = OBJ_X(o), y = OBJ_Y(o);
    OBJ_X(o) = GROUND_X(o); GROUND_X(o) = x;
    OBJ_Y(o) = GROUND_Y(o); GROUND_Y(o) = y;
}
/* $B2BAAC: a move with ground; true = it stands, and stood before */
static bool slide(void)
{
    u16 o = this_object(), target = OBJ_YTARGET(o), speed = OBJ_XSPEED(o);
    bool c;
    ground_is_ready();
    ASSUME(GROUND_Y(o) < 0x4000);         /* inside the level: far below it the ground's routine reads the map out of other memory, even the stack */
    OBJ_X(o) = GROUND_X(o);
    OBJ_Y(o) = GROUND_Y(o);
    OBJ_XSPEED(o) = speed_on_slope(&c);
    original(0xB9E006, RTL);
    ASSUME(cpu.x == o);                         /* the original goes on with this X */
    OBJ_XSPEED(o) = speed;
    OBJ_YTARGET(o) = target;
    exchange_places(o);
    return (OBJ_CONTACT_WORD(o) & 0x0101) >= 0x0101;
}
NATIVE(0xB2BAAC, ride_slide, RTS, C | X) { cpu.c = slide(); cpu.x = CurObject; }

/* $B2BD77: height of the water here, from the list */
static void find_surface(void)
{
    u16 o = this_object(), x = OBJ_X(o);
    u32 bank = (u32)W8(0x6C) << 16;
    W16(0x42) = SurfaceList(o);
    W16(0x46) = SurfaceList(o) + 6;
    W16(0x44) = W16(0x48) = W16(0x6C);
    u16 list = W16(0x42), at = 0;
    if (x < mem16(bank | list)) { SurfaceY(o) = SurfaceKind(o) = 0; return; }
    while (x >= mem16((bank | W16(0x46)) + at)) at += 6;
    SurfaceList(o) = at + list;
    Tmp1A = x - mem16((bank | list) + at);
    Tmp1C = mem16((bank | list) + at + 2);
    if (Tmp1C == 0) { SurfaceY(o) = SurfaceKind(o) = 0; return; }
    SurfaceKind(o) = mem16((bank | list) + at + 4);
    u16 kind = SurfaceKind(o) & 0x7FFF, along = SurfaceKind(o) & 0x8000 ? Tmp1A : negate(Tmp1A);
    ASSUME(kind <= 2);
    /* 0 a level one, 1 a slope of a quarter, 2 of a half: it goes up to the right, with bit 15 down */
    u16 rise = kind == 0 ? 0 : kind == 1 ? half(half(along)) : half(along);
    SurfaceY(o) = rise + Tmp1C + 0x30;
}
NATIVE(0xB2BD77, ride_find_surface, RTS, X) { ASSUME(SurfaceList(CurObject) >= 0x8000); find_surface(); cpu.x = CurObject; }

/* $B2BE08: false = it has just gone below the surface */
static bool stays_above(void)
{
    u16 o = this_object();
    if (OBJ_Y(o) < SurfaceY(o)) { RIDE_FLAGS(o) |= ABOVE_WATER; return true; }
    bool was_above = RIDE_FLAGS(o) & ABOVE_WATER;
    RIDE_FLAGS(o) &= ~ABOVE_WATER;
    return !was_above;
}
NATIVE(0xB2BE08, ride_stays_above, RTS, C | X) { cpu.c = stays_above(); cpu.x = CurObject; }

/* $B2BE26: a move on the water; false = the water ends */
static bool glide(void)
{
    u16 o = this_object();
    bool c;
    OBJ_X(o) = GROUND_X(o);
    OBJ_Y(o) = GROUND_Y(o);
    OBJ_CONTACT_WORD(o) = 0;
    u32 sum = speed_on_slope(&c);
    sum += OBJ_X_FINE(o) + c;
    OBJ_X_FINE(o) = sum;
    W8(o + 0x13) += W8(0x40) + (sum >> 16);
    find_surface();
    bool water = SurfaceY(o) != 0;
    if (water) {
        OBJ_Y(o) = SurfaceY(o);
        OBJ_GROUND_BELOW(o) = 0;
        OBJ_CONTACT_WORD(o) |= 1;
        OBJ_YSPEED(o) = 0x100;
        OBJ_GROUND(o) = SurfaceKind(o);
    } else { OBJ_GROUND_Y(o) = 0; OBJ_GROUND_BELOW(o) = 0x8090; OBJ_GROUND(o) = 0; }
    exchange_places(o);
    return water;
}
NATIVE(0xB2BE26, ride_glide, RTS, C | X) { ASSUME(SurfaceList(CurObject) >= 0x8000); cpu.c = glide(); cpu.x = CurObject; }

/* ---- speed ---- */

/* $B2BC71: falls; own(4) = gravity, own(2) while the button is held */
static void fall(u16 gravity)
{
    u16 o = this_object(), speed = OBJ_YSPEED(o) + own(gravity);
    if (!minus(speed) && speed >= own(6)) speed = own(6);
    OBJ_YSPEED(o) = speed;
}
/* $B2BC86: how fast it wants to be: it gains three times the height that it goes down, within its limits; then 1/2^`slowness` of the way there */
static void set_speed(u16 slowness)
{
    u16 o = this_object();
    cpu.db = 0xB2;
    Tmp1E = slowness;
    Tmp1A = (u16)(OBJ_Y(o) - SLOPE_BEGAN(o)) * 3;
    if (PUSH(o) != 0 && minus(PUSH(o) ^ GAINED(o))) PUSH(o) += GAINED(o);
    else OBJ_YTARGET(o) += GAINED(o);
    u16 v = OBJ_YTARGET(o) + PUSH(o);
    Tmp1C = minus(v) ? v - Tmp1A : v + Tmp1A;
    bool begin = true;
    if (Tmp1C < 0x80 || Tmp1C >= 0xFF80)        /* it stands nearly: the slope pulls */
        Tmp1C = b2w(0xBD5F + slope_index(o) * 2) + OBJ_XTARGET(o) + GAINED(o);
    else {
        bool left = minus(Tmp1C);
        u16 a = OBJ_2C(o) + PUSH(o), b = OBJ_32(o) + PUSH(o);
        /* seen from 0, `a` is the one limit and `b` the other */
        bool first = left ? !minus(a) || a >= Tmp1C : !minus(a) && a >= Tmp1C;
        bool within = left ? !minus(b) || b >= Tmp1C : !minus(b) && b >= Tmp1C;
        if (first) Tmp1C = a;
        else if (!within) Tmp1C = b;
        else if (!minus(Tmp1C ^ OBJ_XTARGET(o))) begin = false;
        else { Tmp1A <<= 1; Tmp1C = minus(Tmp1C) ? Tmp1C + Tmp1A : Tmp1C - Tmp1A; }
    }
    if (begin && OBJ_GROUND_BELOW(o) == 0) { OBJ_YTARGET(o) = Tmp1C - PUSH(o); SLOPE_BEGAN(o) = OBJ_Y(o); }
    GAINED(o) = 0;
    OBJ_XTARGET(o) = Tmp1C;
    u16 speed = Tmp1C;
    if (slowness != 0) {
        u16 step = Tmp1C - OBJ_XSPEED(o);
        for (u16 i = 0; i < slowness; i++) step = half(step);
        speed = step + OBJ_XSPEED(o);
        if (speed == OBJ_XSPEED(o)) speed = Tmp1C;
    }
    OBJ_XSPEED(o) = speed;
}
NATIVE(0xB2BC86, ride_set_speed, RTS, X) { ASSUME(cpu.y == 2 || cpu.y == 5); set_speed(cpu.y); cpu.x = CurObject; }
static void speed_in_air(void)                  /* $B2BC39 */
{
    u16 o = this_object();
    if (!minus(OBJ_YSPEED(o))) set_speed(5);
    bool held_up = minus(OBJ_YSPEED(o)) && ((RIDE_FLAGS(o) & BOUNCED) || (W16(kong_data() + 4) & 0x8000));
    fall(held_up ? 2 : 4);
}
static void speed_on_ground(void)               /* $B2BC5E */
{
    set_speed(2);
    if (!(W16(CurObject + 0x29) & 1)) fall(4);
}
NATIVE(0xB2BC39, ride_speed_in_air, RTS, X) { ASSUME(cpu.x == CurObject); speed_in_air(); cpu.x = CurObject; }
NATIVE(0xB2BC5E, ride_speed_on_ground, RTS, X) { speed_on_ground(); cpu.x = CurObject; }

/* ---- the Kongs in it ---- */

static void seat(u16 o, u16 kong)               /* $B2BBA9 */
{
    OBJ_X(kong) = OBJ_X(o);
    OBJ_Y(kong) = OBJ_Y(o);
    OBJ_ATTR(kong) = merge(OBJ_ATTR(kong), OBJ_ATTR(o), ATTR_FLIP_X);
    OBJ_GROUND_Y(kong) = OBJ_GROUND_Y(o);
    OBJ_GROUND_BELOW(kong) = OBJ_GROUND_BELOW(o);
}
/* $B2BB62: takes its second half and the Kongs along. The result is X at the end: the ride, or, with a second Kong in it, an index into the tables.
 * Bug: the callers go on with it as if it were the ride, see leave_when_away() */
static u16 carry_all(void)
{
    u16 o = this_object(), second = held(Picture2(o)), x = o;
    OBJ_X(second) = OBJ_X(o);
    OBJ_Y(second) = OBJ_Y(o);
    if (!nobody(FrontKong(o))) seat(o, held(FrontKong(o)));
    if (!nobody(BackKong(o))) {
        u16 kong = held(BackKong(o));
        ASSUME(TILT(o) <= 12);
        seat(o, kong);
        x = (TILT(o) + (kong == Kong1Object ? 0 : 13)) * 2;
        OBJ_X(kong) += b2w(0xBBD1 + x);
        OBJ_Y(kong) += b2w(0xBC05 + x);
    }
    return x;
}
NATIVE(0xB2BB62, ride_carry_all, RTS, X) { cpu.x = carry_all(); }

static void order_all(void) { OBJ_ORDER(held(ActiveKong)) = 0xD8; OBJ_ORDER(held(OtherKong)) = 0xE4; OBJ_ORDER(this_object()) = 0xE5; }       /* $B2B7F5 */

/* $B2B715: does a Kong get in? (The carry flag at the beginning is that of the routine before; load_own_hit_box() gets it, probably without effect.) */
static bool kong_gets_in(bool carry)
{
    if (FreezeFlags & 4) return false;
    cpu.c = carry;
    u16 o = this_object();
    if (nobody(FrontKong(o))) {
        load_own_hit_box();
        boxes_ready();
        cpu.a = 0x10; original((u32)W8(0x1866) << 16 | W16(0x1864), RTL);                       /* a Kong in the box? */
        if (!cpu.c) return false;
        u16 kong = held(OtherObject);
        if (minus(OBJ_YSPEED(kong))) return false;
        if (!(FrontKong(o) | BackKong(o)) && OBJ_Y(o) < OBJ_Y(kong)) return false;
        cpu.x = o; cpu.y = kong;
        if (!ask_kong(0x18)) return false;
        AskKongValue0 = o;
        AskKongValue1 = kong;
        if (kong == ActiveKong) {
            FrontKong(o) = kong;
            KongJumpFrame = FrameCount - 0x10;
            OBJ_68(o) = OBJ_X(o);
            OBJ_6A(o) = OBJ_Y(o);
        } else BackKong(o) = kong;
        order_all();
        return true;
    }
    if (!(GameFlags & SECOND_KONG) || !nobody(BackKong(o))) return false;
    u16 kong = held(OtherKong);
    if (!minus(BackKong(o))) {                  /* the second one comes along beside it until he is in */
        OBJ_X(kong) += OBJ_X(o) - OBJ_68(o);
        OBJ_Y(kong) += OBJ_Y(o) - OBJ_6A(o);
    }
    if (!touches(kong)) return false;
    u16 x = held(cpu.x);
    if (!ask_kong(0x18)) return false;
    AskKongValue0 = x;
    AskKongValue1 = OtherKong;
    BackKong(x) = OtherKong;
    return true;
}
NATIVE(0xB2B715, ride_kong_gets_in, RTS, C) { cpu.c = kong_gets_in(cpu.c); }

/* The next three run one after the other in most states. Each takes the carry flag that the one before leaves: it is the borrow of a subtraction (one frame). */

/* $B2B813: far below the picture: the Kongs are lost */
static bool falls_out(void)
{
    u16 o = this_object(), y = OBJ_Y(o) - 0x120;
    if (OBJ_Y(o) < 0x120 || y < CameraY) return false;
    if (nobody(FrontKong(o))) return true;
    cpu.a = 0x40; original(0xB8807B, RTL);
    if (cpu.c) return true;
    if (!ask_kong(LevelKind == 2 ? 0x27 : 0x2C)) return true;
    OBJ_STATE(o) = 4;
    FreezeFlags = 3;
    return false;
}
NATIVE(0xB2B813, ride_falls_out, RTS, C) { cpu.c = falls_out(); }
static bool forget_jump(bool carry) { u32 v = (u32)FrameCount - 0x10 - !carry; KongJumpFrame = v; return !(v >> 16); }
/* $B2B8D1: the front Kong has left it */
static bool front_kong_leaves(bool carry)
{
    u16 o = this_object();
    if (!(RIDE_FLAGS(o) & OUT)) {
        original(0xB880A5, RTL);
        if (cpu.c) return true;
        carry = false;
    }
    FrontKong(o) = 0;
    carry = forget_jump(carry);
    OBJ_COLLIDES(o) = 0;
    return carry;
}
NATIVE(0xB2B8D1, ride_front_kong_leaves, RTS, C) { cpu.c = front_kong_leaves(cpu.c); }
/* $B2B8F9: has the second Kong come or gone? -1 = no; 0 = gone, it is empty; 1 = come */
static int second_kong_changes(bool carry)
{
    u16 o = this_object(), change = (OBJ_6C(o) ^ GameFlags) & SECOND_KONG;
    if (!change) return -1;
    OBJ_6C(o) ^= change;
    if (OBJ_6C(o) & SECOND_KONG) { OBJ_68(o) = OBJ_X(o); OBJ_6A(o) = OBJ_Y(o); return 1; }
    FrontKong(o) = BackKong(o) = 0;
    forget_jump(carry);
    return 0;
}
NATIVE(0xB2B8F9, ride_second_kong_changes, RTS, A | X | C | Z) { int r = second_kong_changes(cpu.c); cpu.c = r >= 0; cpu.a = r > 0; cpu.z = r <= 0; cpu.x = CurObject; }

static void look_for_jump(void) { if (PadNew & PAD_B) KongJumpFrame = FrameCount; }            /* $B2B852 */
NATIVE(0xB2B852, ride_look_for_jump, RTS, 0) { look_for_jump(); }
static int watch_kongs(void) { look_for_jump(); return second_kong_changes(front_kong_leaves(falls_out())); }

static void kong_animates(u16 speed) { u16 kong = held(FrontKong(CurObject)); if (kong != 0) OBJ_ANIM_FLAGS(kong) = speed; }
static void lands(void) { kong_animates(0x700); RIDE_FLAGS(CurObject) &= ~BOUNCED; }           /* $B2B93D */
NATIVE(0xB2B93D, ride_lands, RTS, X) { ASSUME(cpu.x == CurObject); lands(); }

/* $B2B863: jumps when the button was pressed less than 16 frames ago; false = it leaves the ground (but true also when it jumps without a Kong) */
static bool stays_down(void)
{
    u16 o = this_object();
    if (!(OBJ_CONTACT_WORD(o) & 0x0101)) {
        if (FrontKong(o) == 0) return true;
        kong_animates(0xF00);
        SUB_WORD(o)++;
        OBJ_YSPEED(o) = 0;
        return false;
    }
    u16 ago = FrameCount - KongJumpFrame;
    if (!minus(ago - 0x10)) return true;
    OBJ_CONTACT_WORD(o) &= 0xFFFE;
    forget_jump(ago >= 0x10);
    SUB_WORD(o)++;
    OBJ_YSPEED(o) = own(0);
    if (TILT_TO(o) < 10) TILT_TO(o) = 10;
    if (FrontKong(o) == 0) return true;
    kong_animates(0xF00);
    call_level_sound(W16(o + 0x37) < 0x300 ? 4 : 1);
    return false;
}
NATIVE(0xB2B863, ride_stays_down, RTS, X | C) { cpu.c = stays_down(); cpu.x = CurObject; }

/* ---- walls and the end ---- */

/* $B2BA4E: what is it that it ran into? Looks at the ground beyond it: 0 = no higher than 16 pixels, 1 = up to 72, 2 = higher */
static u16 height_of_wall(void)
{
    u16 o = this_object(), y;
    ground_is_ready();
    W16(0x3E) = (W16(o + 0x2B) & 0xF) + OBJ_X(o) + 1 - 0x100;
    W16(0x40) = OBJ_Y(o);
    for (;;) {
        Tmp1A = W16(0x3E);
        Tmp1C = W16(0x40);
        cpu.x = o;                              /* it leaves X in $6E */
        original(0xB7C766, RTL);                /* the ground at this place (area world) */
        y = ~cpu.a;
        if (!minus(y)) { y = W16(0x40); break; }
        y += 0x6301;
        if (y == W16(0x40)) break;
        W16(0x40) = y;
        if ((u16)(y + 0x48) < OBJ_Y(o)) break;
        if (TileHere & 7) W16(0x3E) += 7;
    }
    y -= OBJ_Y(o);
    return y >= 0xFFF0 ? 0 : y >= 0xFFB8 ? 1 : 2;
}
NATIVE(0xB2BA4E, ride_height_of_wall, RTS, A | X) { ASSUME(cpu.x == CurObject); cpu.a = height_of_wall(); cpu.x = CurObject; }

/* $B2B9E7: against a wall. Gets and returns the carry flag, see kong_gets_in() */
static bool look_at_wall(bool carry)
{
    u16 o = this_object();
    if (!(OBJ_CONTACT_WORD(o) & 2)) return carry;
    if (OBJ_X(o) >= 0x42C0) {
        RIDE_FLAGS(o) |= AT_END;
        return KongsVehicle == 0 || !ask_kong(0x26);
    }
    if (KongsVehicle == 0) { RIDE_FLAGS(o) |= CRASHED; return false; }
    u16 height = height_of_wall();
    if (height == 0 || (height == 1 && (RIDE_FLAGS(o) & BOUNCED) && minus(OBJ_YSPEED(o) - 0x100))) {
        RIDE_FLAGS(o) |= CRASHED;
        return height != 0 && OBJ_YSPEED(o) >= 0x100;
    }
    if (!ask_kong(0x24)) return true;
    AskKongValue0 = height - 1;
    return false;
}
NATIVE(0xB2B9E7, ride_look_at_wall, RTS, C) { cpu.c = look_at_wall(cpu.c); }

/* ---- dust and spray ---- */

/* $B2BEF8: at the back of the runner */
static void place_dust(u16 dust)
{
    cpu.db = 0xB2;
    u16 o = held(OBJ_5C(dust));
    if (OBJ_GROUND_BELOW(o) != 0) return;
    u16 at = TILT(o) & 0xFF;
    ASSUME(at <= 12);
    Tmp1A = sign_extend(b2w(0xBF38 + at));
    Tmp1C = sign_extend(b2w(0xBF45 + at));
    OBJ_X(dust) = OBJ_X(o) + Tmp1A;
    OBJ_Y(dust) = OBJ_Y(o) + Tmp1C;
}
/* $B2BE7C. Gets X and returns it as the original leaves it: the ride, or the new dust (the same bug as in carry_all()) */
static u16 make_dust(u16 x)
{
    if (FreezeFlags & 4) return x;
    u16 o = this_object();
    if (OBJ_XSPEED(o) == 0 || nobody(DustLeft)) return o;
    u16 contact = OBJ_CONTACT_WORD(o) & 0x0101, kind = OBJ_STATE(o) & 0xFF;
    if (contact != 1) {                         /* 1 = it has just come down: always */
        if (contact != 0x0101) return o;
        if (next_random() >> (kind == 2 ? 2 : 1) >= OBJ_XSPEED(o)) return o;
    }
    if (!spawn(kind == 2 ? 0x38 : 0x3A)) return cpu.x;
    DustLeft--;
    u16 dust = NewObject;
    OBJ_5C(dust) = o;
    OBJ_5E(dust) = 0;
    OBJ_STATE(dust)++;
    place_dust(dust);
    return dust;
}
NATIVE(0xB2BE7C, ride_make_dust, RTS, X) { cpu.x = make_dust(cpu.x); }

/* type $224, $B2BEE4 */
static void dust(void)
{
    animate();
    if (OBJ_TYPE(CurObject) == 0 || gone_when_away()) DustLeft++;
}
NATIVE(0xB2BEE4, ride_dust, OBJ, 0) { enter_state(); dust(); }

/* $B2B6A7: the spray while it goes over water; the result is the carry flag, see kong_gets_in() */
static bool show_spray(void)
{
    u16 o = this_object();
    if (Spray(o) == 0) {
        if (!spawn(0x7A)) return true;
        ASSUME(NewObject != o);                 /* the object being run has a type, so its block is not free */
        u16 s = Spray(o) = NewObject;
        OBJ_5C(s) = o;
        OBJ_5E(s) = OBJ_FRAME(s);
    }
    u16 s = held(Spray(o));
    ASSUME(TILT(o) < 0x100);
    OBJ_X(s) = OBJ_X(o);
    OBJ_Y(s) = SurfaceY(o);
    OBJ_FRAME(s) = TILT(o) * 5 + OBJ_5E(s);
    return OBJ_FRAME(s) < OBJ_5E(s);
}
NATIVE(0xB2B6A7, ride_show_spray, RTS, C) { cpu.c = show_spray(); }
/* $B2B6DC; -> X, with which a state goes on: see over_water() */
static u16 end_spray(void)
{
    u16 o = this_object(), s = held(Spray(o));
    if (s == 0) return 0;
    Spray(o) = 0;
    remove_other(s);
    return cpu.x;
}
NATIVE(0xB2B6DC, ride_end_spray, RTS, X) { cpu.x = end_spray(); }

/* ---- the states: +$38 what it is (0 begins, 2 on land, 3 also on water, 4 lost), +$39 what it does ---- */

static void remove_one_slot(void) { original(0xBB948D, RTL); }
static void remove_one_slot_of(u16 object) { CurObject = object; remove_one_slot(); }
/* $B2B6EE: how the states end: without a Kong it is removed when it is far away.
 * Bug: whether somebody sits in it is read at x + $5E, but x is not always the ride: with two Kongs it is a small number (the word is somewhere in $5E-$90), after new
 * dust it is the dust (always 0). Then the ride can be removed with the Kongs in it if it is far enough away; they are always near it, so nothing happens. */
static void leave_when_away(u16 x)
{
    u16 o = this_object();
    if (OBJ_5E(x) != 0 || !remove_if_away()) return;
    u16 second = held(Picture2(o));
    if (Spray(o) != 0) remove_one_slot_of(held(Spray(o)));
    remove_one_slot_of(second);
    CurObject = o;
}

static void ride_begins(void)                   /* $B2B13E */
{
    if (!spawn(0x58)) return;
    u16 o = this_object(), second = NewObject;
    Picture2(second) = o;
    Picture2(o) = second;
    OBJ_STATE(o) = OBJ_5E(o);                   /* from the spawn script: 2 or 3 */
    FrontKong(o) = BackKong(o) = 0;
    SLOPE_BEGAN(o) = OBJ_Y(o);
    OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0;
    OBJ_YSPEED(o) = 0x100;
    GROUND_X(o) = OBJ_X(o);
    GROUND_Y(o) = OBJ_Y(o);
    TILT(o) = 0x8000;
    OBJ_6C(o) = GameFlags & SECOND_KONG;
    RIDE_FLAGS(o) = Spray(o) = 0;
}
static void set_sub(u8 sub) { SUB(this_object()) = sub; }                                      /* $B2B933 */

/* both have got in (or the only one) */
static bool all_are_in(void)
{
    u16 o = CurObject;
    return kong_gets_in(false) && (!(GameFlags & SECOND_KONG) || (!nobody(FrontKong(o)) && !nobody(BackKong(o))));
}
static void waits_for_kongs(bool water)         /* $B2B1C2, $B2B394 */
{
    u16 o = this_object();
    look_for_jump();
    tilt();
    if (all_are_in()) {
        KongsVehicle = o;
        if (!water) SUB_WORD(o)++;
        else set_sub(Spray(o) != 0 ? 7 : 2);
        call_level_sound(3);
    }
    leave_when_away(carry_all());
}
static void slides(bool water)                  /* $B2B1F3, $B2B3D0: on the ground */
{
    int change = watch_kongs();
    if (change >= 0) { set_sub(change + 1); return; }
    speed_on_ground();
    if (water) find_surface();
    slide();
    tilt();
    kong_gets_in(look_at_wall(false));
    carry_all();
    stays_down();
    leave_when_away(make_dust(CurObject));
}
static void end_in_air(bool with_dust)
{
    tilt();
    look_at_wall(false);
    u16 x = carry_all();
    if (with_dust) x = make_dust(x);
    leave_when_away(x);
}
static void lands_on_ground(void) { lands(); call_level_sound(0); make_dust(CurObject); end_in_air(false); }            /* $B2B43A, $B2B59A, $B2B68E */
static void flies(void)                         /* $B2B223 */
{
    int change = watch_kongs();
    if (change >= 0) { set_sub(change + 1); return; }
    speed_in_air();
    if (slide()) { SUB_WORD(CurObject)--; lands(); call_level_sound(2); }
    end_in_air(true);
}
static void falls_on_water(void)                /* $B2B455, $B2B5B3 */
{
    set_sub(7);
    kong_animates(0x700);
    end_in_air(false);
}
static void flies_over_water(void)              /* $B2B403 */
{
    int change = watch_kongs();
    if (change >= 0) { set_sub(change + 1); return; }
    speed_in_air();
    find_surface();
    if (slide()) { SUB_WORD(CurObject)--; lands_on_ground(); return; }
    if (stays_above()) { end_in_air(true); return; }
    show_spray();
    falls_on_water();
}
/* $B2B25B, $B2B473: the ride goes on without the Kong in front (bit 3), or it is thrown up */
static void is_hit(bool water)
{
    u16 o = this_object(), flags = RIDE_FLAGS(o);
    if (water && (flags & AT_END)) {            /* it breaks into pieces */
        remove_one_slot_of(held(Picture2(o)));
        CurObject = o;
        remove_one_slot();
        OBJ_TYPE(o)++;
        play_sound(0x60C);
        burst();
        OBJ_TYPE(CurObject) = 0;
        W16(0x9DD4) |= 0x20;
        return;
    }
    RIDE_FLAGS(o) = flags & ~(REPLACED | CRASHED);
    if (flags & REPLACED) {
        OBJ_6C(o) = GameFlags & SECOND_KONG;
        FrontKong(o) = BackKong(o);
        BackKong(o) = 0;
    }
    OBJ_CONTACT_WORD(o) = 0x300;
    KongJumpFrame = FrameCount;
    stays_down();
    if (flags & REPLACED) { OBJ_YSPEED(o) = own(10); slide(); OBJ_YSPEED(o) = own(10); }
    else OBJ_YSPEED(o) = 0xFC00;
}
static void comes_free(void)                    /* $B2B2B5, $B2B503 */
{
    watch_kongs();
    u16 o = this_object(), speed = OBJ_YSPEED(o);
    slide();
    OBJ_YSPEED(o) = speed;
    bool free = OBJ_GROUND_Y(o) == 0x7F00;
    if (!free && !(OBJ_CONTACT_WORD(o) & 0x0202)) {
        if ((u16)(OBJ_GROUND_BELOW(o) + 0x200) >= 0x210) free = true;
        else OBJ_CONTACT_WORD(o) = (OBJ_CONTACT_WORD(o) & 0xFFFE) | 2;
    }
    if (free) SUB_WORD(o)++;
    else if (TILT_TO(o) < 10) TILT_TO(o) = 10;
    tilt();
    leave_when_away(carry_all());
}
static void leaves_wall(void)                   /* $B2B30D */
{
    u16 o = this_object();
    if (!(OBJ_CONTACT_WORD(o) & 0x0202)) { OBJ_STATE(o) = 0x302; flies(); return; }
    watch_kongs();
    speed_in_air();
    if (slide()) { OBJ_STATE(o) = 0x202; lands(); call_level_sound(2); make_dust(CurObject); }
    tilt();
    leave_when_away(carry_all());
}
static void leaves_wall_over_water(void)        /* $B2B55B */
{
    if (!(OBJ_CONTACT_WORD(this_object()) & 0x0202)) { set_sub(3); flies_over_water(); return; }
    watch_kongs();
    speed_in_air();
    if (slide()) { set_sub(3); lands_on_ground(); }
    else if (stays_above()) end_in_air(true);
    else falls_on_water();
}
static void over_water(void)                    /* $B2B5CF */
{
    u16 o = this_object();
    if (watch_kongs() == 0) { set_sub(1); return; }
    speed_on_ground();
    if (glide()) {
        tilt();
        kong_gets_in(show_spray());
        u16 x = carry_all();
        if (PadHeld & PAD_DOWN) {
            x = o;
            if (!stays_down()) { TILT_TO(o) = 11; OBJ_YSPEED(o) = 0; x = end_spray(); }
        }
        leave_when_away(x);
        return;
    }
    set_sub(3);                                 /* the water ends */
    /* bug: X is no longer the ride but what the removal of the spray leaves (0 when there was none): these go to another place */
    u16 x = end_spray();
    bool carry = TILT_TO(x) >= 10;
    if (!carry) TILT_TO(x) = 10;
    OBJ_YSPEED(x) = 0;
    u16 kong = OBJ_5E(x);
    if (kong != 0) { OBJ_ANIM_FLAGS(kong) = 0xF00; W16(kong + 0x22) = FrameCount - 0x10 - !carry; }        /* bug: +$22 of the Kong, not of its data (probably) */
    tilt();
    kong_gets_in(false);
    leave_when_away(carry_all());
}
static void jumps_from_water(void)              /* $B2B64B */
{
    if (minus(OBJ_YSPEED(this_object()))) { set_sub(3); flies_over_water(); return; }
    int change = watch_kongs();
    if (change >= 0) { set_sub(change + 1); return; }
    speed_in_air();
    find_surface();
    if (slide()) { set_sub(3); lands_on_ground(); }
    else end_in_air(true);
}

#define RIDE_READY ASSUME(is_object(Picture2(CurObject)) && FrontKong(CurObject) < 0x1480 && (nobody(BackKong(CurObject)) || is_object(BackKong(CurObject))))

static void ride(u16 state)
{
    u16 o = this_object();
    switch (state) {
    case 0:
        ASSUME(SUB(o) <= 1);
        if (SUB(o) == 0 || Picture2(o) == Entrance) ride_begins(); else remove_one_slot();      /* +$5C is still from the spawn script: at which entrance it waits */
        break;
    case 1: case 4: break;
    case 2:
        RIDE_READY;
        if (RIDE_FLAGS(o) & (REPLACED | CRASHED)) OBJ_STATE(o) = 0x402;
        switch (SUB(o)) {
        case 0: SUB_WORD(o)++; slide(); waits_for_kongs(false); break;
        case 1: waits_for_kongs(false); break;
        case 2: slides(false); break;
        case 3: flies(); break;
        case 4: is_hit(false); break;
        case 5: comes_free(); break;
        case 6: leaves_wall(); break;
        default: ASSUME(!"a sub-state on land: 0-6");
        }
        break;
    case 3:
        RIDE_READY;
        ASSUME(SurfaceList(o) >= 0x8000);
        if (RIDE_FLAGS(o) & (REPLACED | CRASHED | AT_END)) OBJ_STATE(o) = 0x403;
        switch (SUB(o)) {
        case 0:
            SUB_WORD(o)++;
            find_surface();
            slide();
            if (SurfaceY(o) == OBJ_Y(o)) { GROUND_Y(o) = SurfaceY(o); glide(); tilt(); show_spray(); }
            waits_for_kongs(true);
            break;
        case 1: waits_for_kongs(true); break;
        case 2: slides(true); break;
        case 3: flies_over_water(); break;
        case 4: is_hit(true); break;
        case 5: comes_free(); break;
        case 6: leaves_wall_over_water(); break;
        case 7: over_water(); break;
        case 8: jumps_from_water(); break;
        default: ASSUME(!"a sub-state with water: 0-8");
        }
        break;
    default: ASSUME(!"a state of the ride: 0-4");
    }
}
NATIVE(0xB2B122, ride, OBJ, 0) { enter_state(); ride(state_index()); }

/* ---- type $228: a platform that floats: the ground routines find it at Platform1, Platform2 ---- */
static void floating_platform(void)             /* $B2BF52 */
{
    u16 o = this_object();
    if (remove_if_away()) {
        if (Platform1 == CurObject) Platform1 = 0;
        if (Platform2 == CurObject) Platform2 = 0;
        return;
    }
    if (o == Platform1 || (o != Platform2 && Platform1 == 0)) Platform1 = o; else Platform2 = o;
    load_own_hit_box();
    OBJ_4C(o) = W16(0x1840);                    /* left, right, upper, lower edge */
    OBJ_4E(o) = W16(0x1844);
    OBJ_50(o) = W16(0x1842);
    OBJ_52(o) = W16(0x1846);
}
NATIVE(0xB2BF52, floating_platform, OBJ, 0) { enter_state(); floating_platform(); }
