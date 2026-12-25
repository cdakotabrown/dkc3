/* What a Kong carries and throws, $BED326-$BEDC06: the barrel (type $2C0), the barrel with the partner inside that can be thrown ($2CC), the
 * one that explodes ($2D0), the steel keg that rolls ($2D4) and the one that swims and sinks ($2D8); then the barrel in which a level begins
 * ($2BC, $BEDC07), the thing that sinks under a Kong ($280, $BED0ED) and the maker of things around a place ($164, $BED1CC). docs/items.md
 *
 * The Kongs' code picks a thing up and throws it by messages (+3C): 1 = picked up, 2 = thrown or dropped, $0C00 = broken by somebody.
 * The states and animations for that are numbers of the thing's kind (+06): +$0A state and animation when picked up (+$1E on the animal
 * $23C), +$14 the movement when thrown, +$1A state and animation when thrown (+$32 when it was only standing), +$36 how it bobs in water. */
#include "items_barrels.h"

#define RIDERS(o)        OBJ_6A(o)            /* who stands on a swimming thing: 0 nobody, 1 as before, 3 somebody new (set by a deferred call) */
#define HitXSpeed        W16(0x00B0)          /* the speeds the thing had when the ground stopped it (probably; set by the movement with ground) */
#define HitXTarget       W16(0x00AE)
#define Song             W16(0x0008)
enum { THROWN = 0x0002, BROKEN = 0x0C00, SWIM_PROGRAM = 0x004B };

/* ---- shared steps ---- */

/* $BED920: it leaves the hands: movement, state and animation from the numbers of its kind; it flies to the side the Kong looked to */
static void leaves_hands(void)
{
    u16 o = this_object();
    u32 numbers = (u32)W8(0x006C) << 16 | OBJ_CONSTANTS(o);
    TextAt = OBJ_CONSTANTS(o);
    TextBank = W16(0x006C);
    OBJ_MOVEMENT(o) = mem16(numbers + 0x14);
    u16 at = OBJ_STATE(o) >= 1 ? 0x1A : 0x32;
    OBJ_STATE(o) = mem16(numbers + at);
    set_animation(mem16(numbers + at + 2));
    if ((OBJ_VISIBLE(o) & 0x8002) == 0x8002) {                  /* drawn with two palettes: back to one, and the two palettes change places */
        OBJ_VISIBLE(o) ^= 0x8002;
        u16 palettes = (OBJ_VISIBLE(o) ^ OBJ_ATTR(o)) & ATTR_PALETTE;
        OBJ_VISIBLE(o) ^= palettes;
        OBJ_ATTR(o) ^= palettes;
    }
    OBJ_YSPEED(o) = 0xFF00;
    OBJ_XSPEED(o) = OBJ_XTARGET(o) = OBJ_58(o) & ATTR_FLIP_X ? 0xFE00 : 0x0200;        /* +58: the Kong's OBJ_ATTR while it was carried */
    OBJ_CONTACT_WORD(o) = 0;
    OBJ_COLLIDES(o) = CarriedCollides & 0xFFFE;
    OBJ_ORDER(o) = CarriedOrder;
    if (o == Carried) Carried = 0;
}

/* $BED907: what the Kongs have told it. BROKEN: it shall break. Otherwise the state to go on with: thrown, it has got a new one. */
enum { IS_BROKEN = -1 };
static int carried_message(u16 o, u16 state)
{
    u16 message = OBJ_MESSAGE(o) & (BROKEN | THROWN);
    if (message == 0) return state;
    OBJ_MESSAGE(o) = 0;
    if (message & BROKEN) return IS_BROKEN;
    leaves_hands();
    return OBJ_STATE(CurObject) & 0x7FFF;
}
NATIVE(0xBED903, carried_message_far, RTL, X | Y | C)
{
    u16 o = entered_object();
    bool any = OBJ_MESSAGE(o) & (BROKEN | THROWN);
    cpu.c = carried_message(o, 0) == IS_BROKEN;
    cpu.y = CurObject;
    if (any) cpu.x = OBJ_STATE(CurObject) << 1;         /* the state to go on with, as the types' own tables want it */
}

/* $BEDB77: true = it was picked up (message 1: state and animation of its kind) or struck by a message with bits $38 */
static bool picked_up(u16 o)
{
    u16 message = OBJ_MESSAGE(o);
    if (message == 0) return false;
    OBJ_MESSAGE(o) = 0;
    if (message != 1) return (message & 0x0038) != 0;
    OBJ_COLLIDES(o) &= 0xFFFA;
    OBJ_XSPEED(o) = 0;
    OBJ_CONTACT_WORD(o) &= 0x0001;
    u16 at = MountType == 0x023C ? 0x1E : 0x0A;
    OBJ_STATE(o) = constant(at);
    set_animation(constant(at + 2));
    return true;
}
NATIVE(0xBEDB73, picked_up_far, RTL, C) { cpu.c = picked_up(this_object()); }

/* $BEDBBC: in the hands it is where the Kong is, shifted by CarryX, CarryY, and drawn before or behind it */
static void follow_hands(u16 o)
{
    if (o != Carried) return;
    u16 kong = active_kong();
    OBJ_58(o) = OBJ_ATTR(kong);
    OBJ_ORDER(o) = OBJ_ORDER(kong) + CarryOrder;
    OBJ_Y(o) = OBJ_Y(kong) + CarryY;
    OBJ_X(o) = OBJ_ATTR(kong) & ATTR_FLIP_X ? OBJ_X(kong) - CarryX : OBJ_X(kong) + CarryX;
    if (LevelFlags & 0x0004) OBJ_ATTR(o) ^= (OBJ_ATTR(kong) ^ OBJ_ATTR(o)) & ATTR_PRIORITY;
}
NATIVE(0xBEDBB8, follow_hands_far, RTL, 0) { follow_hands(this_object()); }

/* $BEDB1F (message 8), $BEDB3B ($10), $BEDB57 ($38; struck itself by $200 it says yes at once): does it hit something? */
static bool hits(u16 message)
{
    load_hit_box();
    NoContactEffect = LevelFlags2 & 0x0100;
    return strike(0x0040, message);
}
static bool hits_in_hands(void) { return hits(0x0008); }
static bool hits_in_flight(void) { return hits(0x0010); }
static bool explosive_hits(u16 o)
{
    if (OBJ_MESSAGE(o) & 0x0200) return true;
    load_hit_box();
    return strike(0x0040, 0x0038);
}
/* for others ($BEC039, $BEC03C: both end in $BEDB1F); X and Y are what the search leaves */
static void hits_in_hands_far(void) { load_hit_box(); NoContactEffect = LevelFlags2 & 0x0100; cpu.a = 0x0040; cpu.y = 0x0008; original(0xBEC000, RTL); }
NATIVE(0xBEDB1B, carried_hits_far, RTL, X | Y | C) { hits_in_hands_far(); }
NATIVE(0xBEDB37, carried_hits_far_2, RTL, X | Y | C) { hits_in_hands_far(); }

/* $BED99E: while nothing is carried, the height where this thing stands or rises is kept: the surface it will swim on */
static void note_ground(u16 o)
{
    if (Carried != 0) return;
    if ((OBJ_CONTACT_WORD(o) & 0x0101) || minus(OBJ_YSPEED(o))) CarriedGroundY = OBJ_Y(o);
}

/* $BED8E7: false = it is in the water (20 pixels below the surface): it stops and its speed is halved */
static bool above_water(u16 o)
{
    if ((u16)(WaterY + WaterRise + 0x0014) >= OBJ_Y(o)) return true;
    OBJ_XTARGET(o) = 0;
    OBJ_XSPEED(o) = asr(OBJ_XSPEED(o));
    return false;
}

/* it swims from now on: movement $4B, the bobbing of `kind` on the surface, and a splash */
static void begins_to_swim(u16 o, u16 state, u16 kind, u16 surface)
{
    OBJ_STATE(o) = state;
    OBJ_MOVEMENT(o) = SWIM_PROGRAM;
    set_animation(start_bob(kind, surface));
    play_sound_at_once(0x0766);                         /* $BEE83D */
}
static void falls_into_water(u16 o)                     /* $BED43D and its copies */
{
    OBJ_ATTR(o) &= ~ATTR_FLIP_X;
    begin_own_place(o);
    begins_to_swim(o, 6, constant(0x36), CarriedGroundY);
}
static void sinks_into_water(u16 o)                     /* $BED4DE: from above, without a ground: the surface is 96 pixels higher */
{
    begin_own_place(o);
    OBJ_ATTR(o) &= ~ATTR_FLIP_X;
    begins_to_swim(o, 6, constant(0x36), OBJ_Y(o) - 0x0060);
}

/* the deferred calls of the swimming things ($BED4B9, $BED7C3, $BED843, $BEDABC): who stands on it, for the next frame */
static void note_riders(u16 box)
{
    int riders = stand_on_fixed_box(box);
    RIDERS(this_object()) = riders == RIDER_NONE ? 0 : riders == RIDER_FIRM ? 1 : 3;
}
NATIVE(0xBED4B9, note_riders_barrel, RTL, 0) { note_riders(0x0018); }
NATIVE(0xBED7C3, note_riders_rolling_keg, RTL, 0) { note_riders(0x0017); }
NATIVE(0xBED843, note_riders_keg, RTL, 0) { note_riders(0x0018); }
NATIVE(0xBEDABC, note_riders_sinking, RTL, 0) { note_riders(0x0019); }

/* state 0 ($BED3B5, $BED6AE): it stands and waits to be picked up; without ground under it, it falls as if dropped, half as fast */
static void stands(u16 o)
{
    if (picked_up(o)) return;
    animate();
    move_by_program();
    if (OBJ_GROUND_BELOW(o) < 0x0020) { gone_when_away(); return; }
    leaves_hands();
    OBJ_XSPEED(o) = OBJ_XTARGET(o) = asr(OBJ_XSPEED(o));
}
/* state 5 ($BED46A, $BED7F7): made in the water */
static void begins_in_water(u16 o, u16 state, u16 kind)
{
    begin_own_place(o);
    OBJ_STATE(o) = state;
    start_bob(kind, OBJ_Y(o));
    bob(false);                                         /* the carry is still that of carried_message(): clear */
    o = this_object();
    OBJ_YSPEED(o) = 0;
    OBJ_62(o) = 4;
    OBJ_66(o) = 0;
}
/* states 6 and 8 ($BED491, $BED81B): it swims and carries who stands on it */
static void swims(u16 o, u16 deferred)
{
    animate();
    u16 riders = RIDERS(o) & 3;
    if (riders >= 2) end_bob(o);
    cpu.a = riders;
    bob(riders >= 1);
    defer_call(deferred, 0xBE);
    move_own_place(this_object());
    gone_when_away();
}

/* $BED516: a barrel breaks. The one with the partner inside sets it free, drawn as the barrel was */
static void breaks(void)
{
    u16 o = this_object();
    if (o == Carried) Carried = 0;
    if (OBJ_TYPE(o) == 0x02CC) {
        u16 partner = other_kong();
        OBJ_ATTR(partner) ^= (OBJ_ATTR(o) ^ OBJ_ATTR(partner)) & ATTR_PRIORITY;
        OBJ_ORDER(partner) ^= (OBJ_ORDER(o) ^ OBJ_ORDER(partner)) & 0x0040;
        free_partner_too();
    }
    burst_barrel();
}

/* the states that types $2C0, $2CC, $2D8 and (three of them) $2D0 share, table $BED3A5 */
static void barrel_state(u16 o, u16 state)
{
    switch (state) {
    case 0: stands(o); return;
    case 1: case 2: case 3:                                             /* $BED3DF: in the hands */
        follow_hands(o);
        animate();
        if (hits_in_hands()) breaks();
        return;
    case 5: begins_in_water(o, 6, constant(0x36)); return;
    case 6: swims(o, 0xD4B9); return;
    default: ASSUME(!"a state the types share");
    }
}

/* ---- type $2C0: the barrel ---- */
static void thrown_barrel(u16 o, int state)
{
    switch (state) {
    case IS_BROKEN: breaks(); return;
    case 4:                                                             /* $BED415: thrown: it breaks on what it hits and on a wall */
        note_ground(o);
        if (hits_in_flight() || (OBJ_CONTACT_WORD(this_object()) & 0x0002)) { breaks(); return; }
        animate();
        move_by_program();
        if (above_water(o)) gone_when_away(); else falls_into_water(o);
        return;
    case 7:                                                             /* $BED4C6: it falls from above (and can be caught) */
        if (picked_up(o)) return;
        animate();
        move_by_program();
        if (above_water(o)) gone_when_away(); else sinks_into_water(o);
        return;
    default:
        ASSUME(state < 8);
        barrel_state(o, state);
    }
}
NATIVE(0xBED39A, thrown_barrel, OBJ, 0) { u16 o = entered_object(); thrown_barrel(o, carried_message(o, entered_state())); }

/* ---- type $2CC: the barrel with the partner, thrown: it also breaks when it leaves the picture ---- */
static void thrown_partner_barrel(u16 o, int state)
{
    switch (state) {
    case IS_BROKEN: breaks(); return;
    case 4:                                                             /* $BED33F */
        note_ground(o);
        if (hits_in_flight() || (OBJ_CONTACT_WORD(this_object()) & 0x0002)) { breaks(); return; }
        animate();
        move_by_program();
        if (is_away()) { breaks(); return; }
        if (above_water(o)) gone_when_away(); else falls_into_water(o);
        return;
    default:
        ASSUME(state < 7);
        barrel_state(o, state);
    }
}
NATIVE(0xBED326, thrown_partner_barrel, OBJ, 0) { u16 o = entered_object(); thrown_partner_barrel(o, carried_message(o, entered_state())); }

/* ---- type $2D0: the barrel that explodes: in the hands and in flight it can be struck itself (bit $400 of OBJ_COLLIDES) ---- */
/* $BED65A */
static void explodes(void)
{
    if (this_object() == Carried) Carried = 0;
    play_sound_at_once(0x060E);
    play_sound_at_once(0x070F);
    spawn_hidden(0x001E);
    spawn_hidden(0x0020);
    forget_place();
    remove_object_one_slot();
}
static void explosive_barrel(u16 o, int state)
{
    switch (state) {
    case IS_BROKEN: explodes(); return;
    case 0: case 5: case 6:                                             /* $BED573 */
        OBJ_COLLIDES(o) &= ~0x0400;
        barrel_state(o, state);
        return;
    case 1: case 2: case 3:                                             /* $BED579 */
        OBJ_COLLIDES(o) |= 0x0400;
        follow_hands(o);
        animate();
        if (explosive_hits(this_object())) explodes();
        return;
    case 4:                                                             /* $BED58E */
        OBJ_COLLIDES(o) |= 0x0400;
        note_ground(o);
        if (explosive_hits(o) || (OBJ_CONTACT_WORD(this_object()) & 0x0303)) { explodes(); return; }
        animate();
        move_by_program();
        if (above_water(o)) gone_when_away(); else falls_into_water(o);
        return;
    case 7:                                                             /* $BED5E6 */
        OBJ_COLLIDES(o) &= ~0x0400;
        if (explosive_hits(o) || (OBJ_CONTACT_WORD(this_object()) & 0x0303)) { explodes(); return; }
        animate();
        move_by_program();
        if (above_water(o)) gone_when_away(); else sinks_into_water(o);
        return;
    default: ASSUME(!"type $2D0 has states 0 to 7");
    }
}
NATIVE(0xBED558, explosive_barrel, OBJ, 0) { u16 o = entered_object(); explosive_barrel(o, carried_message(o, entered_state())); }

/* ---- type $2D4: the steel keg: thrown, it rolls on, comes back from a wall and can be ridden; what it hits may send it away ---- */
/* $BED8D7: the one that was hit learns of it */
static void tell_hit(u16 who) { if (who != CurObject) OBJ_MESSAGE(named_object(who)) |= 0x0400; }
/* $BED8A1: it flies off, away from `by`, and is good for nothing any more (state 6) */
static void knocked_away(u16 o, u16 by)
{
    OBJ_YSPEED(o) = 0xFF00;
    OBJ_XSPEED(o) = OBJ_X(named_object(by)) >= OBJ_X(o) ? 0xFC00 : 0x0400;
    OBJ_XTARGET(o) = 0;
    OBJ_ATTR(o) |= ATTR_PRIORITY;
    OBJ_COLLIDES(o) = 0;
    OBJ_STATE(o) = 6;
    set_animation(0x0167);
    if (CurObject == Carried) Carried = 0;
    tell_hit(by);
}
static void steel_keg(u16 o, int state)
{
    switch (state) {
    case IS_BROKEN: knocked_away(this_object(), o); return;
    case 0: stands(o); return;
    case 1: case 2: case 3:                                             /* $BED6D8 */
        follow_hands(o);
        animate();
        if (hits_in_hands()) knocked_away(this_object(), OtherObject);
        return;
    case 4:                                                             /* $BED70E: thrown */
        note_ground(o);
        begin_own_place(this_object());
        o = CurObject;
        OBJ_STATE(o)++;
        RIDERS(o) = 0;
        /* and on */
    case 5:                                                             /* $BED719: it rolls; it can be struck only while nobody rides it */
        if (RIDERS(o) == 0) OBJ_COLLIDES(o) |= 0x0001; else OBJ_COLLIDES(o) &= 0xFFFE;
        note_ground(o);
        if (picked_up(this_object())) return;
        if (hits_in_flight()) {
            if (OBJ_COLLIDES(named_object(OtherObject)) & 0x0800) knocked_away(this_object(), OtherObject); else tell_hit(OtherObject);
            return;
        }
        animate();
        defer_call(0xD7C3, 0xBE);
        move_own_place(this_object());
        o = CurObject;
        if (OBJ_CONTACT_WORD(o) & 0x0002) {                             /* a wall: back with the speed it came with */
            OBJ_ATTR(o) ^= ATTR_FLIP_X;
            OBJ_XTARGET(o) = negate(HitXTarget);
            OBJ_XSPEED(o) = negate(HitXSpeed);
            return;
        }
        if ((OBJ_CONTACT_WORD(o) & 0x0101) == 0x0001 && Song != 0x0010 && Song != 0x0026) {      /* it has just come down */
            u16 sound = level_sound(0x0021);
            if (cpu.db != 0) play_sound(sound);         /* quirk: meant "if there is one", but the flags are those of the data bank (c/items_sound.c) */
        }
        if (above_water(o)) { gone_when_away(); return; }
        OBJ_ATTR(o) &= ~ATTR_FLIP_X;
        begins_to_swim(o, 8, 2, CarriedGroundY);
        return;
    case 10:                                                            /* $BED7D0 */
        OBJ_COLLIDES(o) = 0;
        OBJ_ATTR(o) |= ATTR_PRIORITY;
        OBJ_STATE(o) = 6;
        /* and on */
    case 6:                                                             /* $BED7DF: it falls out of the level */
        animate();
        move_by(4);
        if (remove_if_away()) forget_place();
        return;
    case 7: begins_in_water(o, 8, 2); return;
    case 8: swims(o, 0xD843); return;
    case 9:                                                             /* $BED850 */
        if (picked_up(o)) return;
        animate();
        move_by_program();
        if (above_water(o)) { gone_when_away(); return; }
        begin_own_place(o);
        OBJ_ATTR(o) &= ~ATTR_FLIP_X;
        begins_to_swim(o, 8, 2, OBJ_Y(o) - 0x0060);
        return;
    default: ASSUME(!"type $2D4 has states 0 to 10");
    }
}
NATIVE(0xBED68B, steel_keg, OBJ, 0) { u16 o = entered_object(); steel_keg(o, carried_message(o, entered_state())); }

/* ---- type $2D8: a barrel that sinks under a rider: the upper byte of +6C counts down from the lower one while somebody stands on it ---- */
/* $BEDAC9 */
static void sinking_barrel_breaks(void)
{
    if (this_object() == Carried) Carried = 0;
    burst_barrel();
}
static void sinking_barrel(u16 o, int state)
{
    switch (state) {
    case IS_BROKEN: sinking_barrel_breaks(); return;
    case 4:                                                             /* $BED9D3: thrown: any contact breaks it */
        note_ground(o);
        if (hits_in_flight() || OBJ_CONTACT_WORD(this_object()) != 0) { sinking_barrel_breaks(); return; }
        animate();
        move_by_program();
        if (above_water(o)) gone_when_away(); else falls_into_water(o);
        return;
    case 6:                                                             /* $BEDA25 */
        W8(o + 0x6D) = W8(o + 0x6C);
        OBJ_STATE(o) = 7;
        /* and on */
    case 7: {                                                           /* $BEDA35: it swims */
        animate();
        if (RIDERS(o) & 3) {
            if (OBJ_6C(o) >= 0x0100) OBJ_6C(o) -= 0x0100;
            else {
                OBJ_66(o) = 0;
                if ((u16)(OBJ_Y(o) - WaterY) >= 0x0022) { OBJ_STATE(o)++; OBJ_MOVEMENT(o) = 3; }
            }
        } else
            W8(o + 0x6D) = W8(o + 0x6C);
        if ((RIDERS(o) & 3) >= 2) end_bob(o);
        cpu.x = o = this_object();
        cpu.a = OBJ_6C(o) & 0xFF00;
        bob(!(OBJ_6C(o) & 0xFF00));
        defer_call(0xDABC, 0xBE);
        move_own_place(this_object());
        gone_when_away();
        return;
    }
    case 8:                                                             /* $BEDA93: it sinks, faster and faster; near the surface it still carries */
        animate();
        if ((u16)(OBJ_YSPEED(o) + 0x0010) < 0x0200) OBJ_YSPEED(o) += 0x0010;
        if ((u16)(OBJ_Y(o) - WaterY) < 0x0040) defer_call(0xDABC, 0xBE);
        move_own_place(this_object());
        gone_when_away();
        return;
    default:
        ASSUME(state < 9);
        barrel_state(o, state);
    }
}
NATIVE(0xBED9B6, sinking_barrel, OBJ, 0) { u16 o = entered_object(); sinking_barrel(o, carried_message(o, entered_state())); }

/* ---- type $2BC: the barrel in which a level begins. With entrance 1 (the half-way point) the Kongs wait inside (states 6) for 60 frames and
 * are thrown out; otherwise it is a barrel of the half-way point that is taken (state 1). State 3 is where type $2C8 goes on (c/items_barrels.c). ---- */
#define BOTH_KONGS(o)   OBJ_62(o)
#define KONG_STATE(o)   OBJ_5E(o)            /* the states the two Kongs had */
#define PARTNER_STATE(o) OBJ_60(o)
/* $BEDCDA: a Kong is put inside: state 6, no speed, no picture. -> the state it had */
static u16 put_inside(u16 o, u16 kong)
{
    OBJ_X(kong) = OBJ_X(o);
    OBJ_Y(kong) = OBJ_Y(o) + 8;
    OBJ_XSPEED(kong) = OBJ_YSPEED(kong) = OBJ_FRAME(kong) = OBJ_FRAME_SHOWN(kong) = OBJ_ANIM_TIME(kong) = 0;
    u16 before = OBJ_STATE(kong);
    OBJ_STATE(kong) = 6;
    return before;
}
/* $BEDD06: they come out: the active Kong lands (as the animal $238 it only gets its state back), the other one gets its state back */
static void let_out(u16 o)
{
    if (MountType != 0x0238) {
        push16(o);
        u16 kong = select_active_kong();
        ASSUME(kong < 0x1F00);
        OBJ_CONTACT_WORD(kong) = 0;
        original(0xB9A595, RTL);                        /* area engine/anims: state and animation that fit the ground */
        CurObject = o = pull16();
    } else
        OBJ_STATE(active_kong()) = KONG_STATE(o);
    if (GameFlags & 0x4000) OBJ_STATE(other_kong()) = PARTNER_STATE(o);
}
void start_barrel(u16 o, u16 state)
{
    switch (state) {
    case 0:
        BOTH_KONGS(o) = 0;
        if (Entrance != 1) { OBJ_STATE(o)++; gone_when_away(); return; }
        break;
    case 3:
        BOTH_KONGS(o) = 1;
        break;
    case 1:                                                             /* $BEDC3F: taken: the half-way point is saved */
        load_hit_box();
        if (!kong_takes(0)) { animate(); gone_when_away(); return; }
        save_checkpoint();
        play_sound(0x0754);
        remove_object_one_slot();
        OBJ_TYPE(this_object())++;                      /* the block is free already; this keeps it from being taken */
        spawn(0x007C);
        spawn(0x0014);
        spawn_no_slot(0x0016);
        spawn_no_slot(0x0018);
        OBJ_TYPE(this_object()) = 0;
        return;
    case 2:                                                             /* $BEDC8A */
        if (!minus(--OBJ_5C(o))) { shake_before_shot(o, OBJ_5C(o)); return; }
        let_out(o);
        if (BOTH_KONGS(this_object()) != 0 && !(GameFlags & 0x4000)) free_partner_too();
        play_sound(0x060C);
        barrel_pieces();
        remove_object_one_slot();
        return;
    default: ASSUME(!"type $2BC has states 0 to 3"); return;
    }
    /* $BEDC2A: the Kongs are inside */
    OBJ_ORDER(o) = 0x00EC;
    OBJ_STATE(o) = 2;
    OBJ_5C(o) = 0x003C;
    KONG_STATE(o) = put_inside(o, active_kong());
    if (GameFlags & 0x4000) PARTNER_STATE(o) = put_inside(o, other_kong());
}
NATIVE(0xBEDC07, start_barrel, OBJ, 0) { start_barrel(entered_object(), entered_state()); }

/* ---- type $280: something that sinks while a Kong holds on to it (message $40 each frame), and rises again ---- */
#define REST_Y(o)   OBJ_5C(o)
#define LOWEST_Y(o) OBJ_5E(o)            /* from the level: how far it sinks; made a height in state 0 */
#define DRAWN_Y(o)  OBJ_32(o)
/* $BED17F */
static bool is_held(u16 o) { bool held = OBJ_MESSAGE(o) & 0x0040; OBJ_MESSAGE(o) = 0; return held; }
/* $BED189 */
static void show_at_drawn_place(u16 o) { OBJ_X(o) = OBJ_2C(o); OBJ_Y(o) = DRAWN_Y(o); }
static void sinking_hold(u16 o, u16 state)
{
    switch (state) {
    case 0:
        OBJ_STATE(o)++;
        OBJ_2C(o) = OBJ_X(o);
        DRAWN_Y(o) = REST_Y(o) = OBJ_Y(o);
        LOWEST_Y(o) += OBJ_Y(o);
        /* and on */
    case 1:                                                             /* at rest */
        if (is_held(this_object())) { OBJ_STATE(CurObject)++; return; }
        if (!hand_box_to_kong(2)) gone_when_away();
        return;
    case 2:                                                             /* sinks */
        show_at_drawn_place(o);
        if (!is_held(this_object())) { OBJ_STATE(CurObject) = 4; return; }
        o = CurObject;
        if (DRAWN_Y(o) < LOWEST_Y(o)) DRAWN_Y(o)++; else OBJ_STATE(o)++;
        return;
    case 3:                                                             /* at the bottom */
        if (!is_held(this_object())) OBJ_STATE(CurObject) = 4;
        return;
    case 4:                                                             /* rises */
        show_at_drawn_place(o);
        if (is_held(this_object())) { OBJ_STATE(CurObject) = 2; return; }
        hand_box_to_kong(2);
        o = this_object();
        if (REST_Y(o) >= DRAWN_Y(o)) OBJ_STATE(o) = 1; else DRAWN_Y(o)--;
        return;
    default: ASSUME(!"type $280 has states 0 to 4");
    }
}
NATIVE(0xBED0ED, sinking_hold, OBJ, 0) { sinking_hold(entered_object(), entered_state()); }

/* ---- type $164: every +5E frames it makes a thing (script at +64) at the next of eight places around it (table $BED229: x, y), +62 - 1 times;
 * a thing made at a place to the left looks left; with an odd count left its y speed is halved ---- */
enum { PLACES_AROUND = 0xBED229 };
static void maker_around(u16 o)
{
    move_by_program();
    o = this_object();
    if (!minus(--OBJ_5C(o))) return;
    if (--OBJ_62(o) == 0) { remove_object(); return; }
    OBJ_5C(o) = OBJ_5E(o);
    if (!spawn_script(OBJ_64(o))) return;
    o = this_object();
    u16 place = OBJ_60(o) = (OBJ_60(o) + 1) & 7, made = NewObject;
    ASSUME(made < 0x1F00);
    /* the table is read through the data bank, and move_by_program() can leave another one than $BE (seen: $B9, with invented values of the
     * program's fields; probably this is why the type looked wrong when it was first written): then other words are added */
    u32 places = (u32)cpu.db << 16 | (PLACES_AROUND & 0xFFFF);
    u16 x = mem16(places + place * 4);
    OBJ_X(made) += x;
    OBJ_ATTR(made) ^= ((x >> 1) ^ OBJ_ATTR(made)) & ATTR_FLIP_X;
    OBJ_Y(made) += mem16(places + 2 + place * 4);
    if (OBJ_62(this_object()) & 1) OBJ_YSPEED(made) = asr(OBJ_YSPEED(made));
}
NATIVE(0xBED1CC, maker_around, OBJ, 0) { entered_object(); maker_around(CurObject); }
