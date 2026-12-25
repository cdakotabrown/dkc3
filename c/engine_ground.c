/* The object engine, part 6: moving an object over the ground ($B9EEA0-$B9F25F). docs/objects.md
 * The ground itself is area world's (ground_below(), c/world_ground.c): it gives the height below a place and what kind of ground it is. */
#include "game.h"
#include "ram.h"
#include "object.h"
#include "engine.h"
#include "world.h"
#include "engine_ground.h"

enum { NO_GROUND_Y = 0x7F00, FAR_ABOVE = 0x8050, LANDING_SPEEDS = 0xB9F126 };
enum { ON_SOMETHING = 0x10 /* in the byte +29: it stood on another object in the frame before */ };
#define FoundY       W16(0x008A)      /* the ground's y of the last question */
#define StepHeight   W16(0x00AA)      /* set by the caller: how high a step the object walks up */
#define MaxSlope     W16(0x00AC)      /* ... and from which steepness (0-7) a slope is a wall */
#define SavedXTarget W16(0x00AE)
#define SavedXSpeed  W16(0x00B0)
#define WaterY       W16(0x050F)      /* below this y nothing lands with a speed of its own (probably the water's surface) */
#define CONTACT(o)   W16((o) + 0x28)

static bool plus(u16 difference) { return !(difference & 0x8000); }      /* `cmp` and `bpl` */

static u16 height_at(u16 object, u16 y)         /* $B9F165 */
{
    u8 db = cpu.db;
    u16 height = ground_below(OBJ_X(object), y, object);
    cpu.db = db;
    return height;
}

/* $B9F13A: y of the ground below the object, or NO_GROUND_Y */
static u16 ground_y(u16 object, bool *none)
{
    u16 height = height_at(object, OBJ_Y(object));
    *none = (height & 0x8000) != 0;
    return *none ? NO_GROUND_Y : 0x6300 - height;
}

/* The same question where the original's Y afterwards is part of MoveWithGround's answer (ask_ground() of area world gives all that the
 * ground's routine leaves). y_register: what the original has in Y then. *y_left: Y afterwards. */
static u16 ground_y_and_register(u16 object, u16 y_register, bool *none, u16 *y_left)
{
    u8 db = cpu.db;
    GroundAnswer g = ask_ground(OBJ_X(object), OBJ_Y(object), object, y_register);
    cpu.db = db;
    *y_left = g.y;
    *none = (g.height & 0x8000) != 0;
    return *none ? NO_GROUND_Y : 0x6300 - g.height;
}

static void add_24(u16 at, u16 speed)            /* a place of 24 bits, a speed in 1/256 pixels */
{
    u32 v = (W16(at) | (u32)W8(at + 2) << 16) + (u32)(s32)(s16)speed;
    W16(at) = v; W8(at + 2) = v >> 16;
}

/* $B9F1E0: the step in x. Standing on another object without rising: y is the ground's, and the object is carried along by +52. */
static void move_x(u16 o)
{
    if ((W8(o + 0x29) & ON_SOMETHING) && plus(OBJ_YSPEED(o))) {
        OBJ_Y(o) = OBJ_GROUND_Y(o);
        OBJ_X(o) += W16(o + 0x52);
    }
    add_24(o + 0x11, OBJ_XSPEED(o));
}

/* $B9F226: the step in y. Standing on another object (+4C) and not rising faster than it: it stays 3 below the ground's y. */
static u16 move_y(u16 o)                         /* the result: what the original has in Y afterwards */
{
    if (W8(o + 0x29) & ON_SOMETHING) {
        u16 carrier = W16(o + 0x4C);
        ASSUME(carrier < 0x1F00);
        if (plus(OBJ_YSPEED(o) - OBJ_YSPEED(carrier))) {
            OBJ_Y(o) = OBJ_GROUND_Y(o) + 3;
            OBJ_GROUND_BELOW(o) = 0;
            W16(o + 0x14) = 0xFFFF;
            return carrier;
        }
    }
    add_24(o + 0x15, OBJ_YSPEED(o));
    return OBJ_YSPEED(o) & 0x8000 ? 0xFFFF : 0;
}

/* $B9F181: a wall: x is the one before, the speeds in x are put aside and cleared, contact bit 2. With contact bit $1000 the y is taken back as well
 * if the object is now inside the ground. */
static void stop_at_wall(u16 o)
{
    bool none;
    OBJ_X(o) = OBJ_X_BEFORE(o);
    W16(o + 0x10) = 0;
    SavedXTarget = OBJ_XTARGET(o); OBJ_XTARGET(o) = 0;
    SavedXSpeed = OBJ_XSPEED(o); OBJ_XSPEED(o) = 0;
    CONTACT(o) |= 0x0002;
    if (!(CONTACT(o) & 0x1000)) return;
    FoundY = ground_y(o, &none);
    if (!plus(FoundY - OBJ_Y(o))) OBJ_Y(o) = OBJ_Y_BEFORE(o);
}

static bool wall_ahead(u16 o)                    /* the block's side that the object moves against is closed */
{
    u16 sides = (OBJ_XSPEED(o) & 0x8000) ^ GroundKindFirst;
    return plus(sides) && (sides & 0x0080);
}

/* $B9EEA0: one frame of movement for the object being run: x by its speed, then y, each checked against the ground.
 * Contact (+28): the low nibble of the frame before goes to +29, then 1 = on the ground (or hit a ceiling), 2 = wall, 4 = inside the ground,
 * $80 = wall of a certain kind. +18 = y of the ground, +1A = distance to it (0 on it, $8050 none), +1C = kind of ground.
 * Y and the carry afterwards are left over from the last thing done on each way (left_y, carry below): the movement programs that end here
 * hand them to their callers as their answer. Y is the ground's y on most ways, the carry mostly the last comparison. */
void move_with_ground(void)
{
    u16 o = this_object(), y, d, speed, left_y;
    bool none, carry;
    u8 before = W8(o + 0x28);
    W8(o + 0x29) = before; W8(o + 0x28) = before >> 4;
    OBJ_X_BEFORE(o) = OBJ_X(o); OBJ_Y_BEFORE(o) = OBJ_Y(o);

    /* ---- x ---- */
    if (W8(o + 0x29) & 0x04) {                   /* it was inside the ground */
        move_x(o);
        FoundY = ground_y(o, &none);
        d = FoundY - OBJ_Y(o);
        if (plus(d)) goto vertical;
        if (plus(d - 0xFFFD)) goto onto_it;      /* up to 3 pixels */
        if (!(GroundKindFirst & 0x4000)) stop_at_wall(o);
        goto inside;
    }
    move_x(o);
    UndersideY = 0;
    FoundY = ground_y(o, &none);
    d = FoundY - OBJ_Y(o);
    if (plus(d)) goto vertical;
    if (UndersideY != 0 && (UndersideY < OBJ_Y_BEFORE(o) || UndersideY - OBJ_Y_BEFORE(o) < 0x10)) {       /* under something */
        FoundY = UndersideY;
        if (plus(OBJ_Y(o) - UndersideY - StepHeight) && !plus((UndersideKind & 7) - MaxSlope)) goto onto_it;
        goto wall;
    }
    if (!plus(d - StepHeight)) {                 /* higher than a step */
        if (GroundKindFirst & 0x3800) goto inside;
    } else if (!plus((GroundKind & 7) - MaxSlope)) {
        if (!(GroundKindFirst & 0x1800)) goto onto_it;
        goto vertical;
    }
    if (wall_ahead(o)) goto inside;
    height_at(o, OBJ_Y(o) - 1);                  /* the same one pixel higher */
    if (wall_ahead(o)) goto inside;
wall:
    stop_at_wall(o);
    if ((GroundKindFirst & 0x4100) == 0x0100) CONTACT(o) |= 0x0080;
    goto vertical;
onto_it:
    OBJ_Y(o) = FoundY;

    /* ---- y ---- */
vertical:
    y = OBJ_Y(o);
    move_y(o);
    if (y != OBJ_Y(o) ? y >= OBJ_Y(o) : (OBJ_YSPEED(o) & 0x8000) != 0) {       /* upwards */
        UndersideY = 0;
        y = ground_y(o, &none);
        d = none ? FAR_ABOVE : y - OBJ_Y(o);
        left_y = y; carry = y >= OBJ_Y(o);
        if (none || plus(d)) {
            OBJ_GROUND_BELOW(o) = d;
            carry = (CONTACT(o) & 0x1101) == 0x1101;
            if ((CONTACT(o) & 0x1101) == 0x1101) OBJ_GROUND_BELOW(o) = 0;
            else OBJ_GROUND_Y(o) = y;
            goto done;
        }
        if (GroundKindFirst & 0x4000) {
            OBJ_GROUND_BELOW(o) = 0x4000; OBJ_GROUND_Y(o) = y; CONTACT(o) |= 0x0004;
            goto done;
        }
        if (UndersideY == 0) {                   /* a ceiling: down to below the block */
            UndersideKind = 0;
            OBJ_Y(o) = ((OBJ_Y(o) + 0x1F) & 0xFFE0) + 1;
            ground_y_and_register(o, y, &none, &left_y);
            carry = none;
        }
        if (UndersideY != 0) OBJ_Y(o) = UndersideY;
        OBJ_YSPEED(o) = 0; OBJ_YTARGET(o) = 0;
        OBJ_GROUND_Y(o) = NO_GROUND_Y; OBJ_GROUND_BELOW(o) = FAR_ABOVE;
        CONTACT(o) |= 0x0001;
        GroundKind = UndersideKind | 0x0008;
        goto done;
    }
    y = ground_y(o, &none);                      /* downwards or level */
    left_y = y;
    if (none) goto in_the_air;
    d = y - OBJ_Y(o);
    if (d != 0 && plus(d)) {                     /* above the ground */
        OBJ_GROUND_BELOW(o) = d;
        if (GroundKind & 0x1800) goto in_the_air;
        if (!(CONTACT(o) & 0x1100)) goto falling;
        if ((GroundKind & 7 ? 4 : 1) < d) goto falling;          /* it keeps to the ground down a slope */
    }
    if (GroundKindFirst & 0x1800) goto in_the_air;
    if (OBJ_Y(o) >= WaterY) {
        OBJ_GROUND_Y(o) = y;
        d = y - OBJ_Y(o);
        carry = y >= OBJ_Y(o);
        if (plus(d)) { OBJ_GROUND_BELOW(o) = d; goto done; }
        speed = 0;
    } else { speed = rom16(LANDING_SPEEDS + (GroundKind & 7) * 2); carry = false; }
    OBJ_YSPEED(o) = speed;
    OBJ_Y(o) = y; W16(o + 0x14) = 0;
    OBJ_GROUND_Y(o) = y; OBJ_GROUND_BELOW(o) = 0;
    CONTACT(o) |= 0x0001;
    goto done;
in_the_air:
    OBJ_GROUND_BELOW(o) = FAR_ABOVE;
falling:
    carry = (CONTACT(o) & 0x1101) >= 0x0100;
    if ((CONTACT(o) & 0x1101) == 0x1101) { OBJ_GROUND_BELOW(o) = 0; goto done; }
    OBJ_GROUND_Y(o) = y;
    if ((CONTACT(o) & 0x1101) == 0x0100) OBJ_YSPEED(o) = 1;
    goto done;

    /* ---- the step in x ended inside the ground ---- */
inside:
    y = ground_y_and_register(o, move_y(o), &none, &left_y);
    carry = none || y >= OBJ_Y(o);
    OBJ_GROUND_Y(o) = y;
    if (!none) {
        OBJ_GROUND_BELOW(o) = d = y - OBJ_Y(o);
        if (!plus(d)) {
            CONTACT(o) |= 0x0004;
            if (!(GroundKindFirst & 0x4000)) {
                CONTACT(o) |= 0x0001;
                if (plus(OBJ_YSPEED(o))) {       /* pushed up onto the block */
                    W16(o + 0x14) = 0;
                    OBJ_GROUND_Y(o) = OBJ_Y(o) &= 0xFFE0;
                    OBJ_GROUND_BELOW(o) = 0;
                    OBJ_YSPEED(o) = 0x0200;
                } else {                         /* pushed down below it */
                    carry = (OBJ_Y(o) & 0xFFE0) > 0xFFDE;
                    OBJ_Y(o) = (OBJ_Y(o) & 0xFFE0) + 0x21;
                    OBJ_GROUND_Y(o) = NO_GROUND_Y; OBJ_GROUND_BELOW(o) = FAR_ABOVE;
                    OBJ_YSPEED(o) = 0; OBJ_YTARGET(o) = 0;
                }
                goto done;
            }
            if (!(GroundKindFirst & 0x1800)) goto done;
        }
    }
    if (W8(o + 0x29) & ON_SOMETHING) { OBJ_GROUND_Y(o) = OBJ_Y(o); OBJ_GROUND_BELOW(o) = 0; }
    else { OBJ_GROUND_Y(o) = NO_GROUND_Y; OBJ_GROUND_BELOW(o) = FAR_ABOVE; }
done:
    OBJ_GROUND(o) = (GroundKind & ~0x1E00) | (GroundKindFirst & 0x1E00);
    cpu.y = left_y; cpu.c = carry;
}
NATIVE(0xB9EEA0, move_with_ground, RTL, X | Y | C) { move_with_ground(); cpu.x = CurObject; }

/* Are GroundRoutine ($1963) and MapGroundRoutine ($1965) routines? The level's loading ($B7F28B) takes them from the 21 layouts of the table
 * $B7B01B (4 bytes each, the routine in the second word); GroundRoutine may also be $C840 (ground by priority) or $C76D (with platforms). */
bool ground_routines_exist(void)
{
    enum { LAYOUTS = 0xB7B01B, LAYOUT_COUNT = 21, GROUND_BY_PRIORITY = 0xC840, GROUND_WITH_PLATFORMS = 0xC76D };
    u16 all = W16(0x1963), map = W16(0x1965);
    bool all_is = all == GROUND_BY_PRIORITY || all == GROUND_WITH_PLATFORMS, map_is = false;
    for (int i = 0; i < LAYOUT_COUNT; i++) {
        u16 routine = rom16(LAYOUTS + 4 * i + 2);
        if (routine == all) all_is = true;
        if (routine == map) map_is = true;
    }
    return all_is && map_is;
}

/* $B9F136 (others call $B9E027): y of the ground below the object in X, or NO_GROUND_Y with the carry set. It is $B9F13A for other banks,
 * and nobody saves the data bank here as MoveWithGround does: the ground's routine leaves it at $B7. */
NATIVE(0xB9F136, ground_below_object, RTL, A | X | Y | C)
{
    u16 object = cpu.x;
    ASSUME(object >= 0x0100 && object < 0x1F00);    /* below: the direct page's words, where the question itself is written ($1A, $1C) */
    GroundAnswer g = ask_ground(OBJ_X(object), OBJ_Y(object), object, cpu.y);
    bool none = (g.height & 0x8000) != 0;
    cpu.a = none ? NO_GROUND_Y : 0x6300 - g.height; cpu.y = g.y; cpu.c = none;
}

/* ---- a place beside the active Kong ---- */
#define AskedX       W16(0x0088)      /* the place that is tried */
#define AskedY       W16(0x008A)
#define WalkX        W16(0x00D0)      /* the x that walks from the Kong to the place */
#define WalkRose     W16(0x00D2)      /* counts the rises on the way */
#define WalkStep     W16(0x00D4)      /* pixels a step, signed; 0 = arrived */
#define PutObject    W16(0x00E0)
#define LevelWidth   W16(0x04BC)      /* the camera's largest x */

/* $B9F8E9: y of the ground at a place, for an object that asks. False: none, or a rope ($1800 in both of the map's answers). */
static bool ground_at(u16 object, u16 x, u16 y, u16 *ground)
{
    GroundAnswer g = ask_ground(x, y, object, y);            /* leaves the data bank at $B7, and so does put_beside_kong() */
    if (g.height & 0x8000) return false;
    if (GroundKind & GroundKindFirst & (GROUND_ROPE | GROUND_ROPE_ACROSS)) return false;
    *ground = 0x6300 - g.height;
    return true;
}

/* one step of the walk; at the goal the step becomes 0 */
static void walk_on(u16 goal)
{
    WalkX += WalkStep;
    if ((WalkX >= goal) != ((WalkStep & 0x8000) != 0)) { WalkX = goal; WalkStep = 0; }
}

/* $B9F7CA (others call $B9E021): the object is put where it is, if the active Kong could have walked there, and else as near to that as the
 * ground allows: a thing that a Kong sets down or throws must not end up inside a wall or behind one.
 * 1. The place tried: the object's x kept between $100 and the level's width + $100; the higher one of the object's y and the Kong's. If
 *    the ground there is more than 16 pixels above the Kong's feet, the place is tried a tile row lower (y to the next multiple of 32 plus
 *    $21), as long as that is not below the Kong; then the object's own y again. Inside a shape with an underside: that underside.
 * 2. From the Kong's x towards the place in steps of 8: every rise of the ground above the place's y is counted; one of 8 pixels or more
 *    ends the walk. No rise at all: the object gets the place.
 * 3. Otherwise back from where the walk stopped towards the Kong in steps of 2, until the ground is no longer 8 or more above: there the
 *    object is put, onto the ground if that is less than 8 away (one pixel lower when the ground is above: the original adds with the
 *    carry of its comparison), else at the place's y. If the walk gets back to the Kong: at the Kong's own place.
 * The data bank is $B7 afterwards (the ground's routine sets it, nobody puts the caller's back): the callers go on with it. */
void put_beside_kong(u16 o)
{
    /* A block, or 0: the routine $B9AF4B of the animations (c/anims_carry.c) puts "the carried thing" ($186B) beside the Kong also when
     * nothing is carried (replay an_kong37, animations $32 and $B9 of the Kong, logic frame 5105). The original then works on the direct
     * page: the "thing's" x and y are the words at $12 and $16, and they are written. The C below does the same with o = 0. */
    ASSUME(o == 0 || (o >= 0x0200 && o < 0x1F00));
    PutObject = o;
    u16 kong = ActiveKong, ground;
    ASSUME(kong < 0x1F00);
    u16 x = 0x0100;
    if (OBJ_X(o) > 0x0100) { x = 0x0100 + LevelWidth; if (x >= OBJ_X(o)) x = OBJ_X(o); }
    AskedX = x;
    u16 y = OBJ_Y(o) < OBJ_Y(kong) ? OBJ_Y(o) : OBJ_Y(kong);
    for (;;) {
        AskedY = y;
        UndersideY = 0;
        if (!ground_at(o, AskedX, AskedY, &ground)) break;
        if (UndersideY != 0) { AskedY = UndersideY; break; }
        kong = ActiveKong;
        u16 above = ground - OBJ_Y(kong);
        if (!(above & 0x8000) || above >= 0xFFF0) break;
        y = (AskedY & 0xFFE0) + 0x0021;
        if (y <= OBJ_Y(kong)) continue;
        AskedY = OBJ_Y(o) < OBJ_Y(kong) ? OBJ_Y(o) : OBJ_Y(kong);
        break;
    }
    kong = ActiveKong;
    WalkX = OBJ_X(kong);
    WalkStep = WalkX >= AskedX ? 0xFFF8 : 0x0008;
    WalkRose = 0;
    bool blocked = false;
    while (WalkStep != 0) {
        walk_on(AskedX);
        if (!ground_at(o, WalkX, AskedY, &ground)) continue;
        u16 above = ground - AskedY;
        if (!(above & 0x8000)) continue;
        WalkRose++;
        if (above < 0xFFF8) { blocked = true; break; }
    }
    if (!blocked && WalkRose == 0) { OBJ_X(o) = AskedX; OBJ_Y(o) = AskedY; return; }
    kong = ActiveKong;
    AskedX = OBJ_X(kong);
    WalkStep = AskedX >= WalkX ? 0x0002 : 0xFFFE;
    for (;;) {
        walk_on(AskedX);
        u16 lift = 0;
        if (ground_at(o, WalkX, AskedY, &ground)) {
            u16 above = ground - AskedY;
            if ((above & 0x8000) && above < 0xFFF8) {             /* still 8 or more above */
                if (WalkStep != 0) continue;
                kong = ActiveKong;
                OBJ_X(o) = OBJ_X(kong); OBJ_Y(o) = OBJ_Y(kong);
                return;
            }
            if (above < 0x0008) lift = above;
            else if (above >= 0xFFF8) lift = above + 1;
        }
        OBJ_Y(o) = AskedY + lift;
        OBJ_X(o) = WalkX;
        return;
    }
}
NATIVE(0xB9F7CA, put_beside_kong, RTL, X) { u16 o = cpu.x; put_beside_kong(o); cpu.x = o; }      /* X: the object again, callers go on with it */
