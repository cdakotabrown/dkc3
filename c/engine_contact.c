/* The object engine, part 3: messages between objects and the search for an object in a box ($BEC2A3, $BCE8EA). docs/objects.md
 * The hit boxes are in c/engine_boxes.c. The contact with a Kong is at the end. */
#include "game.h"
#include "object.h"
#include "engine.h"
#include "engine_boxes.h"
#include "engine_spawn.h"
#include "engine_contact.h"

#define MessageTaken  W16(0x003E)      /* scratch: the message and the mask of the last was_struck() */
#define MessageMask   W16(0x0040)

/* $BEC2A3: takes the message of the object being run (OBJ_MESSAGE is cleared) and finds the sender (OtherObject).
 * NOT_STRUCK: there was none. STRUCK: one of the kinds in `mask`: the object will not come back (forget_place()), unless $1862 is not 0.
 * STRUCK_OTHERWISE: a message of another kind. */
int was_struck(u16 mask)
{
    u16 object = this_object();
    MessageMask = mask;
    MessageTaken = OBJ_MESSAGE(object);
    if (MessageTaken == 0) return NOT_STRUCK;
    OBJ_MESSAGE(object) = 0;
    OtherObject = (OBJ_SENDER(object) & 0x3FFF) + OBJECTS_FIRST - OBJECT_SIZE;
    if (!(MessageTaken & mask)) return STRUCK_OTHERWISE;
    if (W16(0x1862) == 0) forget_place();
    return STRUCK;
}
NATIVE(0xBEC2A3, was_struck, RTL, A | X | Y | C | Z)
{
    int result = was_struck(cpu.a);
    cpu.x = CurObject;
    cpu.c = result != NOT_STRUCK;
    cpu.a = result == STRUCK_OTHERWISE; set_nz(cpu.a);
    if (result != NOT_STRUCK) cpu.y = 0;
}

/* The box that is searched: left, top, right, bottom at $D0-$D6, the kinds at $E2 */
#define BoxLeft    W16(0x00D0)
#define BoxTop     W16(0x00D2)
#define BoxRight   W16(0x00D4)
#define BoxBottom  W16(0x00D6)
#define SearchMask W16(0x00E2)

/* $BCE905: goes on below OtherObject: the next block that has a type, is not the object being run, has one of the kinds in OBJ_COLLIDES and whose point
 * lies in the box (left <= x <= right, top <= y < bottom). The block before the first object ($080A, no object) is looked at as well.
 * False: none; OtherObject is then $080A. *last = the last block that was looked at. */
bool find_next_object_in_box(u16 *last)
{
    ASSUME(OtherObject < 0x2000);       /* a block, or the end of the blocks; above the low memory the original reads the ROM (seen invented: $FE78) */
    while (OtherObject >= OBJECTS_FIRST) {
        u16 object = OtherObject -= OBJECT_SIZE;
        if (object == CurObject) continue;
        *last = object;
        if (OBJ_TYPE(object) == 0 || !(OBJ_COLLIDES(object) & SearchMask)) continue;
        if (OBJ_Y(object) < BoxTop || OBJ_Y(object) >= BoxBottom) continue;
        if (OBJ_X(object) < BoxLeft || (u16)(OBJ_X(object) - 1) >= BoxRight) continue;
        return true;
    }
    return false;
}
NATIVE(0xBCE905, find_next_object_in_box, RTL, X | C) { u16 last = cpu.x; cpu.c = find_next_object_in_box(&last); cpu.x = last; }

/* $BCE8EA: the first object, from the last block down, of the kinds in `mask` inside the box at $1840-$1846 -> OtherObject */
bool find_object_in_box(u16 mask, u16 *last)
{
    SearchMask = mask;
    OtherObject = OBJECTS_END;
    BoxLeft = W16(0x1840); BoxRight = W16(0x1844); BoxBottom = W16(0x1846); BoxTop = W16(0x1842);
    return find_next_object_in_box(last);
}
NATIVE(0xBCE8EA, find_object_in_box, RTL, X | C) { u16 last = cpu.x; cpu.c = find_object_in_box(cpu.a, &last); cpu.x = last; }

/* ---- contact between objects ($BEC04E-$BEC2A2) ---- */

enum { OWN_BOX = 0x1830, SEARCH_BOX = 0x1840, WANTED_BOX = 0x00D0, FOUND_BOX = 0x00D8, SPAWN_PUFF = 0x000C };
#define LEFT(b)    W16(b)
#define TOP(b)     W16((b) + 2)
#define RIGHT(b)   W16((b) + 4)
#define BOTTOM(b)  W16((b) + 6)
#define Touched       W16(0x1852)
#define KongTest      W16(0x1864)      /* 24-bit address of the test with the Kongs (c/engine_boxes.c) */
#define ContactX      W16(0x1867)      /* the middle of where two boxes meet */
#define ContactY      W16(0x1869)
#define Message       W16(0x003E)

/* jml [$1864]: the test with the Kongs that is in force */
static bool touches_kongs(u16 mask)
{
    ASSUME(W8(0x1866) == 0xBC && (KongTest == KONG_TEST_ACTIVE || KongTest == KONG_TEST_OTHER));      /* only c/engine_boxes.c writes it */
    return KongTest == KONG_TEST_ACTIVE ? touches_active_kong(mask) : touches_a_kong(mask);
}

/* $BEC237: the middle of the overlap of the wanted box and the found one -> ContactX, ContactY */
void contact_point(void)
{
    ContactX = (u16)(LEFT(WANTED_BOX) < LEFT(FOUND_BOX) ? RIGHT(WANTED_BOX) + LEFT(FOUND_BOX) : LEFT(WANTED_BOX) + RIGHT(FOUND_BOX)) >> 1;
    ContactY = (u16)(TOP(WANTED_BOX) < TOP(FOUND_BOX) ? BOTTOM(WANTED_BOX) + TOP(FOUND_BOX) : TOP(WANTED_BOX) + BOTTOM(FOUND_BOX)) >> 1;
}
NATIVE(0xBEC237, contact_point, RTL, 0) { contact_point(); }

/* $BEC1E4: a puff (spawn $0C) where the search box and OtherObject meet, unless $1860 is not 0. It gets the priority of the object being run
 * and bit $40 of its drawing order. */
void native_spawn(void);
static bool contact_puff_left(u16 *y)               /* true: there is a puff, NewObject. *y: what the original has in Y afterwards */
{
    *y = SEARCH_BOX;                                /* without a puff: the box that was copied last, or what the spawning leaves */
    if (want_search_box() == BOX_EMPTY) return false;
    if (OtherObject == ActiveKong && (OBJ_ANIM_FLAGS(OtherObject) & 0x4000)) { found_is_kongs_box(); *y = 0x1800; }
    else {
        found_is_kongs_whole_box();
        *y = OtherObject == ActiveKong ? 0x1810 : OtherObject == OtherKong ? 0x1828 : OtherObject == W16(0x007C) || OtherObject == W16(0x007A) ? 0x1848 : 0x1810;
    }
    contact_point();
    if (W16(0x1860) != 0) return false;
    u16 x = cpu.x;
    cpu.y = SPAWN_PUFF; native_spawn();             /* with what it leaves in Y when nothing is made */
    *y = cpu.y; cpu.x = x;
    if (cpu.c) return false;
    u16 o = this_object(), new = *y = NewObject;
    OBJ_ATTR(new) = (OBJ_ATTR(new) & ~ATTR_PRIORITY) | (OBJ_ATTR(o) & ATTR_PRIORITY);
    OBJ_ORDER(new) = (OBJ_ORDER(new) & ~0x0040) | (OBJ_ORDER(o) & 0x0040);
    return true;
}
static bool contact_puff_made(void) { u16 y; return contact_puff_left(&y); }
void contact_puff(void) { contact_puff_made(); }
NATIVE(0xBEC1E4, contact_puff, RTS, X) { contact_puff(); cpu.x = CurObject; }
NATIVE(0xBEC1E0, contact_puff_far, RTL, X) { native_contact_puff(); }       /* `jsr ContactPuff; rtl` (others call $BEC021) */

/* $BEC1B1: the object being run strikes the first object of the kinds in `mask` that its search box touches: that one gets `message` (bits are
 * added to OBJ_MESSAGE) and, in OBJ_SENDER, who it was: the block as (address - $080A), bit 14 = the striker looks left, bit 15 = it moves left.
 * True: one was struck (OtherObject). */
static void strike_found(void)
{
    contact_puff();
    u16 o = this_object(), other = OtherObject;
    OBJ_MESSAGE(other) |= Message;
    OBJ_SENDER(other) = ((((OBJ_ATTR(o) ^ OBJ_XSPEED(o)) & 0x4000) ^ OBJ_XSPEED(o)) & 0xC000) + o - STATUS_BLOCK;
}
bool strike(u16 mask, u16 message)
{
    Message = message;
    if (!find_touching(mask)) return false;
    strike_found();
    return true;
}
void native_find_touching(void);
NATIVE(0xBEC1B1, strike, RTL, X | Y | C)
{
    Message = cpu.y;
    native_find_touching();                    /* with what the search leaves in Y when nothing is found */
    cpu.x = CurObject;
    if (!cpu.c) return;
    strike_found();
    cpu.x = CurObject; cpu.y = OtherObject; cpu.c = 1;      /* set afterwards: the puff's script may call the original */
}

/* $BEC25E: does the picture's box of the object being run touch that of `other`? If so the overlap's edges are at $D8-$DE for contact_point().
 * OtherObject = other; the own box is loaded as by load_hit_box(). */
bool touches_object(u16 other)
{
    u16 o = CurObject;
    CurObject = OtherObject = other;
    load_hit_box();
    want_own_box();
    CurObject = o;
    load_hit_box();
    if (RIGHT(WANTED_BOX) < LEFT(OWN_BOX) || RIGHT(OWN_BOX) < LEFT(WANTED_BOX)) return false;
    RIGHT(FOUND_BOX) = RIGHT(OWN_BOX);
    if (BOTTOM(OWN_BOX) < TOP(WANTED_BOX)) return false;
    BOTTOM(FOUND_BOX) = BOTTOM(OWN_BOX);
    if (BOTTOM(WANTED_BOX) < TOP(OWN_BOX)) return false;
    LEFT(FOUND_BOX) = LEFT(OWN_BOX);
    TOP(FOUND_BOX) = TOP(OWN_BOX);
    return true;
}
NATIVE(0xBEC25E, touches_object, RTL, X | Y | C) { cpu.c = touches_object(cpu.y); cpu.x = CurObject; cpu.y = OtherObject; }

/* $BEC0CF: `rider` stands on the object being run (a platform), whose box's top is at $D2. If it came from above (its old y was not more than 3
 * below the platform's top a frame ago) or has contact bit $1000: its ground is the platform's top (kept in +32 of the platform), it is carried
 * (+52 = how far the platform moved, from its +2C; +4E/+50 = the platform's edges relative to it; +4C = the platform), contact bit $10.
 * $FFFF: it does not stand on it; otherwise bit $1000 of the rider's contact. */
static u16 carry_rider(u16 platform, u16 rider)
{
    ASSUME(rider < 0x1F00);
    u16 above = TOP(WANTED_BOX) + OBJ_Y_BEFORE(platform) - OBJ_Y(platform) - OBJ_Y_BEFORE(rider) + 3;
    if ((above & 0x8000) && !(W16(rider + 0x28) & 0x1000)) return 0xFFFF;
    OBJ_GROUND_Y(rider) = TOP(WANTED_BOX) + W16(platform + 0x32) - OBJ_Y(platform);
    W16(rider + 0x52) = W16(platform + 0x2C) - OBJ_X(platform);
    W16(rider + 0x50) = W16(rider + 0x52) + RIGHT(WANTED_BOX);
    W16(rider + 0x4E) = W16(rider + 0x52) + LEFT(WANTED_BOX);
    W16(rider + 0x4C) = platform;
    W16(rider + 0x28) |= 0x0010;
    return W16(rider + 0x28) & 0x1000;
}
NATIVE(0xBEC0CF, carry_rider, RTS, A | X | Y | Z | N)
{
    u16 platform = this_object(), rider = OtherObject;      /* taken first: an invented rider's fields can lie on these words */
    cpu.a = carry_rider(platform, rider); cpu.x = platform; cpu.y = rider; set_nz(cpu.a);
}
NATIVE(0xBEC0CB, carry_rider_far, RTL, A | X | Y | Z | N) { native_carry_rider(); }      /* `jsr CarryRider; rtl` (others call $BEC042) */

/* $BEC066: the object being run is a platform: its box, moved by the picture's shift in y less 3, is searched for objects of kind 4, and each
 * that stands on it is carried. RIDER_NONE: nobody. RIDER_FIRM: only riders with contact bit $1000. RIDER_NEW: one without it: NewObject. */
static int carry_riders(void)
{
    u16 o = this_object(), last, shift = (u16)(s8)W8(o + 0x59) - 3;
    TOP(SEARCH_BOX) = TOP(OWN_BOX) += shift;
    BOTTOM(SEARCH_BOX) = BOTTOM(OWN_BOX) += shift;
    if (!find_object_in_box(4, &last)) return RIDER_NONE;
    u16 kind;
    while ((kind = carry_rider(o, OtherObject)) == 0xFFFF)
        if (!find_next_object_in_box(&last)) return RIDER_NONE;
    while (kind != 0) {
        if (!find_next_object_in_box(&last)) return RIDER_FIRM;
        kind = carry_rider(o, OtherObject);
    }
    NewObject = OtherObject;
    while (find_next_object_in_box(&last)) carry_rider(o, OtherObject);
    return RIDER_NEW;
}
static void leave_riders(int riders) { cpu.c = riders != RIDER_NONE; cpu.a = riders == RIDER_NEW; set_nz(cpu.a); }

/* $BEC04E: with the picture's box; types $128-$20F take the fixed box `number` instead (whatever the caller has in A) */
int stand_on_box(u16 number)
{
    u16 type = OBJ_TYPE(this_object());
    if (type >= 0x0210 || type < 0x0128) load_hit_box(); else fixed_hit_box(number);
    return carry_riders();
}
NATIVE(0xBEC04E, stand_on_box, RTL, A | C | Z) { leave_riders(stand_on_box(cpu.a)); }

/* $BEC05C: with a fixed box */
int stand_on_fixed_box(u16 number) { this_object(); fixed_hit_box(number); return carry_riders(); }
NATIVE(0xBEC05C, stand_on_fixed_box, RTL, A | C | Z) { leave_riders(stand_on_fixed_box(cpu.a)); }

/* $BEC161: the box of an object's picture at the place in its +2C/+32 -> $D8 */
void box_at_own_point(u16 object)
{
    ASSUME(object < 0x1F00);
    box_at(OBJ_FRAME(object), W16(object + 0x2C), W16(object + 0x32), (OBJ_ATTR(object) & ATTR_FLIP_X) != 0);
}
NATIVE(0xBEC161, box_at_own_point, RTL, 0) { box_at_own_point(cpu.x); }

/* $BEC122: the object being run, with the fixed box `number`, against the Kongs (mask $80). The Kong that touches it gets a routine to call
 * (in its data, +28..+2C: object, $BEC161; what was there moves to +2E..+32). True: touched. */
bool hand_box_to_kong(u16 number)
{
    fixed_hit_box(number);
    if (!touches_a_kong(0x0080)) return false;
    u16 data = OtherObject == ActiveKong ? ActiveKongData : W16(0x04FF);
    ASSUME(data < 0x1F00);
    W16(data + 0x2E) = W16(data + 0x28); W16(data + 0x30) = W16(data + 0x2A); W16(data + 0x32) = W16(data + 0x2C);
    W16(data + 0x28) = CurObject;
    W16(data + 0x2A) = 0xC161; W16(data + 0x2C) = 0x00BE;
    return true;
}
NATIVE(0xBEC122, hand_box_to_kong, RTL, C) { cpu.c = hand_box_to_kong(cpu.a); }

/* $BEC176: does a Kong touch the search box (mask $20) with its picture's box or what it carries, or with its second box while its flag $4000
 * is clear? Then the place is forgotten (unless $1862). `message` is only kept in $3E. */
bool kong_takes(u16 message)
{
    Message = message;
    if (!touches_kongs(0x0020)) return false;
    if (!(Touched & 0x0404)) {
        if (!(Touched & 0x0001)) return false;
        ASSUME(OtherObject < 0x1F00);
        if (OBJ_ANIM_FLAGS(OtherObject) & 0x4000) return false;
    }
    if (W16(0x1862) == 0) forget_place();
    return true;
}
NATIVE(0xBEC176, kong_takes, RTL, X | Y | C)
{
    cpu.c = kong_takes(cpu.a);
    cpu.x = CurObject; cpu.y = cpu.c ? OtherObject : CurObject;
    if (cpu.c) cpu.a = 0;
}

/* ---- contact with a Kong ($BEC2F9-$BEC872) ---- */

#define AnswersFirst   W16(0x1854)     /* the three arguments: answers by attack, see kong_contact_3() */
#define AnswersSecond  W16(0x1856)
#define AnswersOthers  W16(0x1858)
#define Answer         W16(0x185A)     /* what was decided: 2 nothing, 4 hurt, 6 beaten, 8 bounce, $A message, $C taken, $E special */
#define Reading        W16(0x185C)
#define Attack         W16(0x185E)
#define ShockTime      W16(0x00CA)     /* area kongs: frames that the Kong flashes */
#define KongsVehicle      W16(0x1B63)     /* area kongs: the vehicle the Kongs are in (type $220), or 0 */
#define RequestObject  W16(0x17C8)     /* area kongs: what goes with a request to the Kong */
#define RequestArg0    W16(0x17CA)
#define RequestArg1    W16(0x17CC)
#define RequestArg2    W16(0x17CE)
enum { ANSWER_NONE = 2, ANSWER_HURT = 4, ANSWER_BEATEN = 6, ANSWER_BOUNCE = 8, ANSWER_MESSAGE = 10, ANSWER_TAKEN = 12, ANSWER_SPECIAL = 14 };

/* the Kongs' routines (area kongs), still the original's */
static bool kong_cannot_be_touched(void) { cpu.a = 1; original(0xB8807B, RTL); return cpu.c; }

/* $BEC2DD (others call $BEC04B; never seen running): true = nothing can touch the active Kong now: its OBJ_COLLIDES has bit $0100, or has
 * not bit $0020, or area kongs says so. */
static bool active_kong_is_out_of_reach(void)
{
    u16 kong = ActiveKong;
    ASSUME(kong < 0x1F00);
    cpu.x = kong;
    if ((OBJ_COLLIDES(kong) & 0x0100) || !(OBJ_COLLIDES(kong) & 0x0020)) return true;
    return kong_cannot_be_touched();
}
NATIVE(0xBEC2DD, active_kong_is_out_of_reach, RTL, C) { cpu.c = active_kong_is_out_of_reach(); }
static bool ask_kong(u16 action) { cpu.a = action; original(0xB88069, RTL); return !cpu.c; }      /* false: the request was not taken */

/* The answer for one kind of attack. Message holds the two bits for it (already masked): 0 the object hurts the Kong, `one` they bounce apart,
 * `two` the Kong beats it, `all` nothing happens. A Kong that flashes beats everything that can hurt it. Touched only with the second box: a Kong
 * with flag $4000 passes a message on; otherwise only an object with bits is looked at. */
static u16 answer_for(u16 kong, u16 all, u16 two, u16 one)
{
    if ((Touched & 7) == 1) {
        if (OBJ_ANIM_FLAGS(kong) & 0x4000) return ANSWER_MESSAGE;
        if (Message == 0) return ANSWER_NONE;
    } else if (!(Touched & 4)) {
        if (!(Touched & 2) || ShockTime != 0) return ANSWER_NONE;
        return Message == 0 ? ANSWER_HURT : ANSWER_NONE;
    }
    if (Message == all) return ANSWER_NONE;
    if (ShockTime != 0 || Message == two) return ANSWER_BEATEN;
    return Message == one ? ANSWER_BOUNCE : ANSWER_HURT;
}

/* $BEC4BB: attack 0: bits 0-1 of the argument */
static u16 answer_plain(u16 kong) { Message &= 0x0003; return answer_for(kong, 3, 2, 1); }

/* $BEC59C: is the Kong not coming down on the object? On the ground, rising, or its box's lower edge ($DE) not below the middle of the object's
 * box; the last test is on how far the boxes overlap sideways. */
static bool not_from_above(u16 kong)
{
    if ((W16(kong + 0x28) & 0x0101) || (OBJ_YSPEED(kong) & 0x8000)) return true;
    if ((u16)(BOTTOM(WANTED_BOX) + TOP(WANTED_BOX)) >> 1 >= BOTTOM(FOUND_BOX)) return false;
    u16 gap = LEFT(WANTED_BOX) >= RIGHT(FOUND_BOX) ? LEFT(FOUND_BOX) - RIGHT(WANTED_BOX) : LEFT(WANTED_BOX) - RIGHT(FOUND_BOX);
    return gap >= 0xFFF4;
}

/* $BEC51D: attack 2: from above bits 4-5 of the argument; otherwise bits 2-3 if both look the same way, bits 6-7 if not */
static u16 answer_by_side(u16 kong)
{
    if (!not_from_above(kong)) Message <<= 2;
    else if (!((OBJ_ATTR(CurObject) ^ OBJ_ATTR(kong)) & ATTR_FLIP_X)) Message >>= 2;
    Message &= 0x0030;
    return answer_for(kong, 0x30, 0x20, 0x10);
}

/* $BEC5DA: attack 4: bits 8-9; $BEC5C4 (reading 3, attack 2): bits 6-7 if both look the same way, bits 4-5 if not */
static u16 answer_high(u16 kong) { Message &= 0x0300; return answer_for(kong, 0x300, 0x200, 0x100); }
static u16 answer_by_facing(u16 kong)
{
    Message <<= (OBJ_ATTR(CurObject) ^ OBJ_ATTR(kong)) & ATTR_FLIP_X ? 4 : 2;
    return answer_high(kong);
}

/* $BEC63C: attack 3: bits 10-11 */
static u16 answer_higher(u16 kong) { Message &= 0x0C00; return answer_for(kong, 0xC00, 0x800, 0x400); }

/* $BEC69E: attack 1: bits 2-3 if the Kong's lower edge is less than $20 below the object's top and it does not rise faster than $140;
 * otherwise as attack 0 */
static u16 answer_from_above(u16 kong)
{
    if (!((u16)(BOTTOM(FOUND_BOX) - TOP(WANTED_BOX) - 0x20) & 0x8000) || ((u16)(OBJ_YSPEED(kong) + 0x0140) & 0x8000)) return answer_plain(kong);
    Message &= 0x000C;
    return answer_for(kong, 0x0C, 0x08, 0x04);
}

/* the Kong's attack: bits 3-5 of the byte +4B (0-4) */
static u16 answer_by_attack(u16 kong, bool facing)
{
    Attack = (W16(kong + 0x4B) & 0x0038) >> 2;
    ASSUME(Attack <= 8);                       /* the table has five entries */
    switch (Attack) {
    case 0: return answer_plain(kong);
    case 2: return answer_from_above(kong);
    case 4: return facing ? answer_by_facing(kong) : answer_by_side(kong);
    case 6: return answer_higher(kong);
    default: return answer_high(kong);
    }
}

/* $BEC460: reading 7: the low 4 bits of the third argument; a Kong whose flags' bits $3800 are $0800 and that is held by something */
static u16 answer_held(u16 kong)
{
    if (Touched & 1) Touched |= 4;
    Message = MessageMask = AnswersOthers & 0x000F;
    if ((OBJ_ANIM_FLAGS(kong) & 0x3800) != 0x0800) return answer_plain(kong);
    u16 holder = KongsVehicle;
    ASSUME(holder < 0x1F00);
    u16 depth = BOTTOM(FOUND_BOX) - TOP(WANTED_BOX);
    if (depth >= 0x20) return answer_plain(kong);
    W16(0x3A) = depth;
    if (!((u16)(OBJ_YSPEED(holder) + 0x0180) & 0x8000)) return ANSWER_BEATEN;
    u16 height = BOTTOM(WANTED_BOX) - TOP(WANTED_BOX);
    W16(0x3A) <<= 2;
    if (height < W16(0x3A)) return answer_plain(kong);
    W16(0x3A) <<= 1;
    return height < W16(0x3A) ? ANSWER_BEATEN : ANSWER_NONE;
}

/* table $BEC369: how the arguments are read, by bits 0-2 of the Kong's byte +4B */
static u16 read_answers(u16 kong)
{
    Reading = (W16(kong + 0x4B) & 0x0007) * 2;
    switch (Reading >> 1) {
    case 0: Message = MessageMask = OBJ_TYPE(kong) == TYPE_KONG_2 ? AnswersSecond : AnswersFirst; return answer_by_attack(kong, false);
    case 1: Message = MessageMask = AnswersOthers; return answer_by_attack(kong, false);
    case 2: found_is_kongs_box(); Message = MessageMask = AnswersOthers; return answer_by_attack(kong, false);
    case 3: found_is_kongs_box(); Message = MessageMask = AnswersOthers; return answer_by_attack(kong, true);
    case 4: case 5: Message = MessageMask = AnswersOthers & 0x000F; return answer_by_attack(kong, false);
    case 6: return (AnswersFirst & 0x0300) == 0x0200 ? ANSWER_TAKEN : ANSWER_SPECIAL;
    default: return answer_held(kong);
    }
}

/* $BEC7FD: the two bounce apart: the Kong is asked (action $13, $14 for the other Kong) and gets a speed away from the object: half the sum of
 * both speeds in x, at least half of $180 ($500 on the mount of type $238), and $F900 upwards */
static int bounce(u16 o, u16 kong, u16 *left)
{
    if (OBJ_COLLIDES(kong) & 0x0100) { *left = OBJ_COLLIDES(kong); return KONG_NOT_TOUCHED; }
    if (ask_kong(kong == ActiveKong ? 0x13 : 0x14)) {
        u16 least = W16(0x3A) = W16(0x007E) == 0x0238 ? 0x0500 : 0x0180;
        RequestArg2 = OBJ_X(kong) - OBJ_X(o);
        u16 own = OBJ_XSPEED(kong) & 0x8000 ? -OBJ_XSPEED(kong) : OBJ_XSPEED(kong);
        RequestArg0 = own;
        u16 speed = (OBJ_XSPEED(o) & 0x8000 ? -OBJ_XSPEED(o) : OBJ_XSPEED(o)) + own;
        if (speed < least) speed = least;
        speed >>= 1;
        RequestArg0 = RequestArg2 & 0x8000 ? -speed : speed;
        RequestArg1 = 0xF900;
    }
    contact_puff();
    return KONG_BOUNCED;
}

/* $BEC774: the Kong beat the object */
static int beaten(u16 kong)
{
    if (kong == OtherKong) {
        contact_puff();
        if (W16(0x1862) == 0) forget_place();
        ask_kong(0x10);
    } else if (KongsVehicle != 0) {
        contact_puff();
        if (W16(0x1862) == 0) forget_place();
        u16 holder = KongsVehicle;
        ASSUME(holder < 0x1F00);
        W16(0x44) = W16(0x006C); W16(0x42) = OBJ_CONSTANTS(holder);      /* the pointer to its constants, as the loop sets it */
        ASSUME(W16(0x42) < 0xFFF7);
        OBJ_YSPEED(holder) = mem16(((u32)W8(0x44) << 16 | W16(0x42)) + 8);       /* constant 8 of the holder's kind */
        if (OBJ_ANIM_FLAGS(holder) < 0x000A) OBJ_ANIM_FLAGS(holder) = 0x000A;
        W16(holder + 0x46) |= 0x0004;
    } else {
        ask_kong(Attack == 2 ? 0x11 : 0x12);
        contact_puff();
        if (W16(0x1862) == 0) forget_place();
    }
    return KONG_BEAT_IT;
}

/* the next Kong to ask; *left = what the original then has in A */
static bool next_kong(u16 *left)
{
    bool asked = W16(0x00E2) != 0, touched = touches_next_kong();
    *left = asked ? Touched : 0;
    return touched;
}

/* $BEC379: what follows from the answer about the Kong in OtherObject; ANSWER_MESSAGE is not for here (kong_touched). *left: A when the answer is
 * KONG_NOT_TOUCHED; ANSWER_NONE leaves it as it is. */
static int answer_follows(u16 *left)
{
    u16 o = this_object(), kong = OtherObject;
    ASSUME(kong < 0x1F00);
    switch (Answer) {
    case ANSWER_HURT:
        if (OBJ_COLLIDES(kong) & 0x0100) { *left = OBJ_COLLIDES(kong); return KONG_NOT_TOUCHED; }
        contact_puff();
        if (!ask_kong(0x23)) { *left = cpu.a; return KONG_NOT_TOUCHED; }
        RequestObject = OtherObject;
        return KONG_HURT;
    case ANSWER_BEATEN: return beaten(kong);
    case ANSWER_BOUNCE: return bounce(o, kong, left);
    case ANSWER_TAKEN:
        contact_puff();
        if (W16(0x1862) == 0) forget_place();
        return KONG_BEAT_IT;
    case ANSWER_SPECIAL:
    {
        /* never seen run. *left = what the original leaves in Y: the active Kong; else what the puff left there (contact_puff_left()) */
        contact_puff_left(left);
        if (W16(0x075C) == 2) {
            cpu.y = *left;                  /* the Kongs' routine hands Y on */
            if (ask_kong(0x23)) { RequestObject = *left = ActiveKong; return KONG_HURT; }
            *left = cpu.y;
        }
        W16(0x007A) = 0;
        return KONG_HURT;
    }
    default: return KONG_NOT_TOUCHED;
    }
}

/* $BEC317: the Kong passes it on: it gets message $80 from the object being run. True: the other Kong touches it, too. */
static bool pass_message_on(u16 *left)
{
    if ((MessageMask & 0x0300) != 0x0300) {
        ASSUME(OtherObject < 0x1F00);
        OBJ_MESSAGE(OtherObject) |= 0x0080;
        OBJ_SENDER(OtherObject) = CurObject;
    }
    return next_kong(left);
}

/* $BEC338: a Kong (OtherObject) touches the object being run: what follows. *left: A when the answer is KONG_NOT_TOUCHED. */
static int kong_touched(u16 *left)
{
    do {
        while (kong_cannot_be_touched()) if (!next_kong(left)) return KONG_NOT_TOUCHED;
        found_is_kongs_whole_box();
        want_search_box();
        ASSUME(OtherObject < 0x1F00);
        Answer = read_answers(OtherObject);
        if (MessageMask & 0x8000) return KONG_ASKED_ONLY;
        *left = 0;
        if (Answer != ANSWER_MESSAGE) return answer_follows(left);
    } while (pass_message_on(left));
    return KONG_NOT_TOUCHED;
}

/* $BEC2FB: does a Kong touch the object being run (mask $20), and what happens? The arguments say it for each kind of attack, two bits each
 * (0 the Kong is hurt, 1 they bounce apart, 2 the Kong beats it, 3 nothing): bits 0-1 plain, 2-3 from above or from the side while both look the
 * same way, 4-5 coming down, 6-7 from the side face to face, 8-9 and 10-11 two more attacks; bit 15: only say whether.
 * `first` is for Kong 1, `second` for Kong 2, `others` for everything else (a mount, a thrown thing). */
static int kong_contact_left(u16 first, u16 second, u16 others, u16 *left)
{
    AnswersFirst = first; AnswersSecond = second; AnswersOthers = others;
    Answer = 0;
    if (!touches_kongs(0x0020)) { *left = Touched; return KONG_NOT_TOUCHED; }
    return kong_touched(left);
}
int kong_contact_3(u16 first, u16 second, u16 others) { u16 left; return kong_contact_left(first, second, others, &left); }
int kong_contact_2(u16 first, u16 others) { return kong_contact_3(first, others, others); }
int kong_contact(u16 how) { return kong_contact_3(how, how, how); }
static void leave_contact(int result, u16 left)
{
    cpu.x = CurObject;
    cpu.c = result != KONG_NOT_TOUCHED;
    cpu.y = !cpu.c ? CurObject : result == KONG_HURT && Answer == ANSWER_SPECIAL ? left : OtherObject;
    cpu.a = cpu.c ? result : left;
    cpu.z = !cpu.c ? CurObject == 0 : result == KONG_ASKED_ONLY ? OtherObject == 0 : result == KONG_HURT;      /* from the last register loaded */
}
static void leave_kong_contact(u16 first, u16 second, u16 others)
{
    u16 left;
    int result = kong_contact_left(first, second, others, &left);
    leave_contact(result, left);
}
NATIVE(0xBEC2FB, kong_contact_3, RTL, A | X | Y | C | Z) { leave_kong_contact(cpu.a, cpu.x, cpu.y); }
NATIVE(0xBEC2FA, kong_contact_2, RTL, A | X | Y | C | Z) { leave_kong_contact(cpu.a, cpu.x, cpu.x); }
NATIVE(0xBEC2F9, kong_contact, RTL, A | X | Y | C | Z) { leave_kong_contact(cpu.a, cpu.a, cpu.a); }
/* $BEC379 (others call $BEC027): for a caller that only asked (bit 15 of the arguments): now what follows from the answer that was given */
NATIVE(0xBEC379, contact_follows, RTL, A | X | Y | C | Z)
{
    ASSUME(Answer <= 0x000E && !(Answer & 1));             /* an entry of the table $BEC37F; read_answers() gives no other */
    u16 left = cpu.a;
    int result = Answer != ANSWER_MESSAGE ? answer_follows(&left) : pass_message_on(&left) ? kong_touched(&left) : KONG_NOT_TOUCHED;
    leave_contact(result, left);
}
NATIVE(0xBEC027, enter_contact_follows, RTL, A | X | Y | C | Z) { native_contact_follows(); }
