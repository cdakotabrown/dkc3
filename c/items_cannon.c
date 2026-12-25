/* The barrel that shoots the Kongs (type $2B4), $BEC8E0-$BED0EC, and the thing that leads a partner (type $030, $BEC873). docs/items.md
 * The barrel has no animation and no numbers of a kind: +06 holds flags (the loop copies them to $6A like the pointer of other types), +40 the
 * first of its 16 pictures, +48 its angle. A Kong that touches it asks to get in (requests $19, $1A); the Kong's code then calls $BED09F or
 * $BED0C6. The barrel waits, turns or travels as its two movement kinds say (+5A: low byte with a Kong inside, high byte after the shot). */
#include "items_barrels.h"

#define BarrelFlags      Constants            /* $6A: the object's +06 */
enum { BARREL_STAYS = 0x0008 /* does not move while it is empty */, BARREL_FIXED_BOX = 0x0010, BARREL_SHOOTS_ITSELF = 0x0100, BARREL_AT_ONCE = 0x2000,
       BARREL_OF_ENTRANCE = 0x0400 /* only when the level is entered by +1C */, BARREL_HOLDS_KONG = 0x0800 /* the level begins inside of it */ };
#define ENTRANCE(o)      OBJ_GROUND(o)        /* +1C */
#define PART(o)          W16((o) + 0x4A)      /* its arrow or number: the script's address, then the object (which has the barrel here) */
#define FIRST_PICTURE(o) OBJ_ANIMATION(o)     /* +40 */
#define TIMER(o)         OBJ_ANIM_TIME(o)     /* +42 */
#define TURN(o)          OBJ_ANIM_SPEED(o)    /* +44: added to the angle each frame */
#define LIMITS(o)        OBJ_ANIM_SCRIPT(o)   /* +46: the upper byte is the angle it turns to; the bytes change places at each end */
#define LIMIT(o)         W8((o) + 0x47)
#define ANGLE(o)         OBJ_ANIM_ROUTINE(o)  /* +48: $10000 is a full turn; the upper byte chooses the picture */
#define ANIMAL_AND_EXIT(o) OBJ_4C(o)          /* upper byte: the animal it turns the Kongs into (0 none); lower byte: how the level is left by it (0: it only shoots) */
#define KINDS(o)         OBJ_MOVEMENT(o)      /* +5A; $8000: the movement has come to its end */
#define SHOT_SPEED(o)    OBJ_XPUSH(o)         /* +36; 0: it does not shoot but leaves the level or changes the Kongs */
#define WAITS(o)         OBJ_6C(o)            /* lower byte: frames to wait at each end; upper byte: those left */
enum { MOVE_DONE = 0x8000 };
enum { DIRECTION_PICTURES = 0xB9B598, FLIPS = 0xBECFD0, FLIPS_SECOND = 0xBECFF0, PART_PICTURES = 0xB9B658, DIRECTIONS_LEFT = 0xBECE7D };

/* an address of bank 0 that is an object's field in the game, but may be anything when a spawn has failed (see carry_part()) */
static u16 word_at(u16 a) { return a < 0x1FFF ? W16(a) : mem16(a); }
static void set_word_at(u16 a, u16 v) { if (a < 0x1FFF) W16(a) = v; else reg16(a, v); }
/* `lda f:table,x`: the last byte on the bus before the read is the operand's bank; where nothing answers, that is what is read */
static u16 far_word(u32 table, u16 x) { return word_after(table >> 16, table + x); }

/* ---- type $030: makes a partner from the script at +6C, moves by its program and gives the partner its place ---- */
#define PARTNER(o)  OBJ_6C(o)
static void pair_leader(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (!spawn_script_no_slot(PARTNER(o))) return;
        o = this_object();                      /* read again, as the original does: a script can run with another object in CurObject
                                                 * (seen once in 37530 invented calls; probably why this type differed when first written) */
        PARTNER(NewObject) = o;
        PARTNER(o) = NewObject;
        OBJ_ATTR(NewObject) = OBJ_ATTR(o) + 6;
        OBJ_STATE(o)++;
        return;
    case 1: {
        move_by_program();
        o = this_object();
        u16 partner = named_object(PARTNER(o));
        OBJ_X(partner) = OBJ_X(o);
        OBJ_Y(partner) = OBJ_Y(o);
        if (leave_if_away()) PARTNER(named_object(PARTNER(this_object()))) = 0;
        return;
    }
    case 2:
        if (PARTNER(o) == 0) remove_object();
        return;
    default: ASSUME(!"type $030 has states 0 to 2");
    }
}
NATIVE(0xBEC873, pair_leader, OBJ, 0) { pair_leader(entered_object(), entered_state()); }

/* $BECF8F: the picture for the angle, one of 16; the plain rows of pictures (+40 = 0 or $80) also set the flips */
static void show_direction(u16 o)
{
    u16 direction = ((W16(o + 0x49) + 8) >> 3) & 0x001E, row = FIRST_PICTURE(o);
    if (!(row & 0x007F)) OBJ_ATTR(o) ^= (rom16((row >= 0x0080 ? FLIPS_SECOND : FLIPS) + direction) ^ OBJ_ATTR(o)) & 0xC000;
    OBJ_FRAME(o) = far_word(DIRECTION_PICTURES, direction + row);     /* a row that is none reads past the bank's end: no ROM there */
}
NATIVE(0xBECF8F, show_direction, RTS, Y) { show_direction(this_object()); cpu.y = CurObject; }

/* $BECEF0: the active Kong is where the barrel is */
void kong_to_barrel(u16 o)
{
    u16 kong = active_kong();
    OBJ_X(kong) = OBJ_X(o);
    OBJ_Y(kong) = OBJ_Y(o);
}
NATIVE(0xBECEF0, kong_to_barrel, RTS, X | Y) { kong_to_barrel(this_object()); cpu.x = CurObject; cpu.y = ActiveKong; }

/* $BECF85 */
static void look_ahead(void) { CameraFlags |= 0xC000; }

/* $BECF1F: the picture runs ahead by the two bytes of `shift`. The original reads the first one from below the stack pointer (`lda $00,s`
 * after `pha`), so that it is the lower byte that counts for x */
static void push_picture_by(u16 shift)
{
    PushX = (u16)(shift << 8) + 0x4000 - (PlaceLeft >> 1);
    Tmp1A = PlaceY >> 1;
    PushY = (shift & 0xFF00) + 0x3C00 - Tmp1A;
}
NATIVE(0xBECF1F, push_picture_by, RTL, X | Y) { push_picture_by(cpu.a); }      /* neither is touched; type $2EC goes on with Y */

/* $BECF4A: ... or in the direction `angle` */
static void push_picture_along(u16 angle)
{
    angle &= 0x00FF;
    PushX = asr((u16)(wave_x(angle) << 6) + 0x8000 - PlaceLeft);
    PushY = asr(0x7800 - (u16)(wave_y(angle) << 6) - PlaceY);
}
/* $BECF10 */
void push_picture(u16 o)
{
    if (OBJ_58(o) != 0) push_picture_by(OBJ_58(o)); else push_picture_along(LIMIT(o) | W8(o + 0x48) << 8);
}

/* $BECEDA: the other way round */
static void turn_back(u16 o)
{
    W8(o + 0x6D) = W8(o + 0x6C);
    TURN(o) = negate(TURN(o));
    LIMITS(o) = swapped(LIMITS(o));
}

/* $BECE8D: turns to and fro between the two angles of LIMITS, with a wait at each. True: it has just come to one. */
static bool swing(u16 o)
{
    u16 limit = Tmp1A = LIMITS(o) & 0xFF00;
    if (WAITS(o) >= 0x0100) { WAITS(o) -= 0x0100; show_direction(o); return false; }
    u16 before = Tmp1C = ANGLE(o);
    ANGLE(o) += TURN(o);
    bool reached = minus(TURN(o)) ? minus(limit - before - 1) && minus(ANGLE(o) - limit)
                                  : !minus(limit - before) && !minus(ANGLE(o) - limit - 1);
    if (!reached) { show_direction(o); return false; }
    ANGLE(o) = limit;
    turn_back(o);
    show_direction(o);
    return true;
}

/* $BECDB1: |speed| / 16 * (|speed| / |by| + 1) / 32, by the console's divider and multiplier (bytes only): how far something still goes that
 * loses `by` of its speed in each frame, in pixels (probably) */
static u16 way_to_stop(u16 speed, u16 by)
{
    if (speed >= 0x8000) speed = negate(speed);
    reg16(0x4204, speed);
    if (minus(by)) by = negate(by);
    reg8(0x4206, by);
    reg8(0x4202, speed >> 4);
    reg8(0x4203, regr8(0x4214) + 1);
    wait_read();
    return read_word_reg(0x4216) >> 5;
}
NATIVE(0xBECDB1, way_to_stop, RTS, A | X | Y) { cpu.a = way_to_stop(cpu.a, cpu.y); }
NATIVE(0xBECDAD, way_to_stop_far, RTL, A | X | Y) { cpu.a = way_to_stop(cpu.a, cpu.y); }

/* $BECCE8: bit 0 of the flags follows the side the Kong steers to */
static void side_of_kong(u16 o)
{
    u16 wanted = OBJ_XTARGET(active_kong());
    if (wanted != 0) OBJ_CONSTANTS(o) = (OBJ_CONSTANTS(o) & 0xFFFE) | wanted >> 15;
}

/* kind 7: it follows the Kong's x between +5C and +5E (the Kong outside: state $1C, or standing on ground for two frames, ends it) */
static bool follow_kong_x(u16 o)
{
    u16 kong = active_kong();
    if (OBJ_STATE(kong) == 0x001C) return true;
    if ((OBJ_CONTACT_WORD(kong) & 0x0101) == 0x0101) return true;
    u16 x = OBJ_X(kong);
    if (x < OBJ_5C(o)) x = OBJ_5C(o);
    else if (x >= OBJ_5E(o)) x = OBJ_5E(o);
    OBJ_X(o) = x;
    side_of_kong(o);
    return false;
}

/* kind 8: a rocket upwards: +62 is added to the speed until the way left to the height +5C is the braking distance, then +60 brakes
 * (+34 is the least speed). +68 says whether it brakes; the sound is held while it does. True: it is at +5C. */
static bool rise_to_height(u16 o)
{
    u16 way = way_to_stop(OBJ_YSPEED(o), OBJ_62(o)), speed;
    if (minus(OBJ_YSPEED(o))) way = negate(way);
    if ((u16)(way + OBJ_Y(o)) >= OBJ_5C(o)) {
        OBJ_68(o) = 0xFFFF;
        hold_sound(0x056B);
        speed = OBJ_YSPEED(o) + OBJ_60(o);
        if (minus(speed) && speed < OBJ_YTARGET(o)) speed = OBJ_YTARGET(o);
    } else {
        OBJ_68(o) = 0;
        speed = OBJ_YSPEED(o) + OBJ_62(o);
    }
    OBJ_YSPEED(o) = speed;
    move_by(3);
    kong_to_barrel(o);
    if (OBJ_5C(o) < OBJ_Y(o)) return false;
    OBJ_Y(o) = OBJ_5C(o);
    OBJ_YSPEED(o) = 0;
    return true;
}
/* kind 9: the same downwards to the height +5E: +62 is added (at most +64) and +66 brakes */
static bool sink_to_height(u16 o)
{
    u16 way = way_to_stop(OBJ_YSPEED(o), OBJ_66(o)), speed;
    if ((u16)(way + OBJ_Y(o)) < OBJ_5E(o)) {
        OBJ_68(o) = 0;
        speed = OBJ_YSPEED(o) + OBJ_62(o);
        if (speed >= OBJ_64(o)) speed = OBJ_64(o);
    } else {
        OBJ_68(o) = 0xFFFF;
        hold_sound(0x056B);
        speed = OBJ_YSPEED(o) - OBJ_66(o);
    }
    OBJ_YSPEED(o) = speed;
    move_by(3);
    if (OBJ_Y(o) < OBJ_5E(o)) return false;
    OBJ_Y(o) = OBJ_5E(o);
    OBJ_YSPEED(o) = 0;
    return true;
}

/* kind 10: it points to one of eight directions after the other, each of the set in the byte +46 once, in an order drawn anew; between
 * two of them it points upwards for a moment ($F000) and blinks before it turns. +68 counts the frames, the two bytes of +6C are the two
 * lengths, +6A the direction, the byte +47 the directions that are left. With a Kong inside (state 2 and more) it stays. */
static bool point_by_chance(u16 o)
{
    if (OBJ_STATE(o) >= 2) {
        OBJ_VISIBLE(o) = 0;
        if (minus(--OBJ_68(o))) OBJ_68(o) = 0;
        return true;
    }
    bool long_enough = false;
    if (!(ANGLE(o) & 0x1000) && (OBJ_68(o) < 6 || !(long_enough = (u16)((OBJ_6C(o) & 0x00FF) - OBJ_68(o)) >= 6)))
        OBJ_VISIBLE(o) ^= HIDDEN;
    else
        OBJ_VISIBLE(o) = 0;
    if (!minus(--OBJ_68(o))) return true;
    OBJ_6C(o) = swapped(OBJ_6C(o));
    OBJ_68(o) = OBJ_6C(o) & 0x00FF;
    /* quirk: the carry of the comparison above is added to the angle; only an angle of $EFFF would notice */
    u16 angle = 0xF000;
    if ((u32)ANGLE(o) + 0x1000 + long_enough > 0xFFFF) {
        original(0x808018, RTL);                                /* the next random number */
        u16 direction = (cpu.a + OBJ_6A(o)) & 0x0007;
        if (LIMIT(o) == 0) LIMIT(o) = W8(o + 0x46);
        ASSUME(LIMIT(o) != 0);                                  /* a set of no direction: the original would look for a bit behind the table for ever */
        while (!(rom8(DIRECTIONS_LEFT + direction) & LIMIT(o))) direction++;      /* the table has the eight bits twice */
        LIMIT(o) ^= rom8(DIRECTIONS_LEFT + direction) & LIMIT(o);
        OBJ_6A(o) = direction & 0x0007;
        angle = (direction & 0x0007) << 13;
    }
    ANGLE(o) = angle;
    if (angle != 0xF000) play_sound(0x066E);
    show_direction(o);
    return true;
}

/* $BECC0B (kind = lower byte of +5A), $BECC01 (upper byte): what the barrel does by itself. True: nothing more to wait for. */
static bool barrel_moves(u16 o, u16 kinds)
{
    if (minus(KINDS(o))) return true;
    switch (kinds & 0x007F) {
    case 0: return true;
    case 1:                                             /* swings; done at an end. Turns back first when the two limits differ from +6A */
        if (LIMITS(o) != OBJ_6A(o)) turn_back(o);
        if (!swing(o)) return false;
        KINDS(o) |= MOVE_DONE;
        return true;
    case 2:
        if (LIMITS(o) == OBJ_6A(o)) turn_back(o);
        if (!swing(o)) return false;
        KINDS(o) |= MOVE_DONE;
        return true;
    case 3: swing(o); return true;                      /* swings for ever */
    case 4:                                             /* turns for ever */
        ANGLE(o) += TURN(o);
        show_direction(o);
        return true;
    case 5:                                             /* turns back until it points to the angle in +46 */
        if (!((ANGLE(o) ^ LIMITS(o)) & 0xF800)) { KINDS(o) |= MOVE_DONE; return true; }
        ANGLE(o) -= TURN(o);
        show_direction(o);
        return false;
    case 6:                                             /* follows the Kong's x, but not in the moment of the shot (states 6 and 7) */
        if (OBJ_STATE(o) >= 6 && OBJ_STATE(o) < 8) return follow_kong_x(o);
        side_of_kong(o);
        return true;
    case 7: return follow_kong_x(o);
    case 8: return rise_to_height(o);
    case 9: return sink_to_height(o);
    case 10: return point_by_chance(o);
    default: ASSUME(!"eleven kinds of movement, table $BECC1A"); return true;
    }
}
static bool moves_with_kong(u16 o) { return barrel_moves(o, KINDS(o)); }
static bool moves_after_shot(u16 o) { return barrel_moves(o, KINDS(o) >> 8); }
/* $BECBF9 */
static void moves_while_empty(u16 o) { if (!(BarrelFlags & BARREL_STAYS)) moves_with_kong(o); }

/* $BED010: does a Kong get in? It asks the Kong, which then calls $BED09F (the active one) or $BED0C6 at the place of the contact */
bool kong_enters(void)
{
    if (BarrelFlags & BARREL_FIXED_BOX) fixed_hit_box(0x0013); else load_hit_box();
    if (!kong_in_box(0x0010)) return false;
    if (!(FoundFlags & 0x0406)) return false;
    bool active = OtherObject == ActiveKong;
    if (!ask_kong(active ? 0x001A : 0x0019)) return false;
    RequestRoutine = active ? 0xD09F : 0xD0C6;
    RequestBank = 0x00BE;
    found_is_kongs_box();
    want_own_box();
    contact_point();
    RequestArg(0) = FoundX;
    RequestArg(1) = FoundY;
    return true;
}

/* the barrel has a Kong: both are drawn in front (when the barrel has priority bits), state 2, and the picture runs ahead */
static void barrel_is_full(u16 o)
{
    if (OBJ_ATTR(o) & ATTR_PRIORITY) {
        OBJ_VISIBLE(o) &= 0x3FFF;
        u16 part = PART(o);
        if (part != 0) OBJ_VISIBLE(named_object(part)) &= 0x3FFF;
    }
    OBJ_STATE(o) = 2;
    push_picture(o);
}
/* $BED09F: called by the active Kong when it gets in, and by the barrel in which a level begins */
static void active_kong_gets_in(u16 o) { kong_to_barrel(o); barrel_is_full(o); }
NATIVE(0xBED09F, active_kong_gets_in, RTL, 0) { active_kong_gets_in(this_object()); }
/* $BED0C6: called by the other Kong ($BECF00 puts it into the barrel) */
static void other_kong_gets_in(u16 o)
{
    u16 kong = other_kong();
    OBJ_X(kong) = OBJ_X(o);
    OBJ_Y(kong) = OBJ_Y(o);
    barrel_is_full(o);
}
NATIVE(0xBED0C6, other_kong_gets_in, RTL, 0) { other_kong_gets_in(this_object()); }

/* $BEDD39: it trembles before the shot: every other frame the x changes by a bit that grows as the time runs out */
void shake_before_shot(u16 o, u16 time)
{
    if (FrameCount & 1) return;
    u16 bit;
    if (minus(time - 0x0006)) bit = 8;
    else if (minus(time - 0x0012)) bit = 4;
    else if (minus(time - 0x0030)) bit = 1;
    else return;
    OBJ_X(o) ^= bit;
}

/* $BECA67: the shot, when the barrel points to one of the eight directions (within $400). The Kong is asked to fly (request $1B); with no
 * speed the barrel leaves the level (lower byte of +4C) or turns the Kongs into an animal, and its state is set for that.
 * True: no shot (not aligned, or the Kong did not take the request); the callers add 1 to the state otherwise, also to the states set here. */
static bool shoot(u16 o)
{
    u16 aligned = Tmp1A = (u16)(0x0FFF + ANGLE(o)) & 0xE000;
    if ((u16)(aligned - ANGLE(o) + 0x0400) >= 0x0800) return true;
    ANGLE(o) = aligned;
    show_direction(o);
    if (SHOT_SPEED(o) != 0) {
        if (!(OBJ_ATTR(o) & ATTR_PRIORITY)) {
            ask_kong(0x001B);
            original(0xBB8597, RTL);                    /* remove_object_one_slot(): the carry it leaves is this routine's answer */
            return cpu.c;
        }
        if (KINDS(o) != 0x0706) KINDS(o) |= MOVE_DONE;
        TIMER(o) = 0x000C;
        return !ask_kong(0x001B);
    }
    if (ANIMAL_AND_EXIT(o) & 0x00FF) {
        freeze(3, 0x0280);
        OBJ_STATE(o) = 10;                              /* 11 with the caller's step: the level is left */
        OBJ_5C(o) = 0x002D;
    } else
        OBJ_STATE(o) = 11;                              /* 12: the Kongs become the animal */
    play_sound(0x065E);
    play_sound(0x075F);
    return false;
}

/* $BECBDF: the part goes where the barrel is, unless it is of type $2F0. The original does not ask whether +4A is an object yet: when the
 * part could not be made in state 0, the script's address is still there, and its "fields" are read and written in bank 0.
 * The barrel is read from CurObject again, as the original does: the test for a Kong and the one for being away can leave another object there
 * (seen in level 47 with invented flags: the test by regions), and then that one's part is moved. */
static void carry_part(void)
{
    u16 o = CurObject, part = word_at(o + 0x4A);
    if (part == 0 || word_at(part) == 0x02F0) return;
    set_word_at(part + 0x12, word_at(o + 0x12));
    set_word_at(part + 0x16, word_at(o + 0x16));
}
/* $BECBCE: gone when it is away, and the part learns of it */
static void cannon_gone_when_away(void)
{
    if (!leave_if_away()) { carry_part(); return; }
    u16 part = word_at(CurObject + 0x4A);
    if (part != 0) set_word_at(part + 0x4A, 0);
}

static void cannon(u16 o, u16 state)
{
    switch (state) {
    case 0: {                                                           /* $BEC8FD */
        if ((OBJ_CONSTANTS(o) & BARREL_OF_ENTRANCE) && ENTRANCE(o) != Entrance) { remove_object(); return; }
        u8 animal = ANIMAL_AND_EXIT(o) >> 8;
        /* not needed when the Kongs are that animal already: types $230 + 4 * n (the carry of the shifts gets into the sum) */
        if ((LevelFlags2 & 0x0200) && Mount == 0 && animal != 0 && (u16)((u8)(animal << 2) + 0x0230 + (animal >> 6 & 1)) == MountType) { remove_object(); return; }
        if (PART(o) != 0) {
            if (!spawn_script(PART(o))) { carry_part(); return; }
            o = this_object();                          /* read again, as the original does (see pair_leader()) */
            u16 part = NewObject;
            PART(o) = part;
            PART(part) = o;
            OBJ_VISIBLE(part) = OBJ_VISIBLE(o);
            if (OBJ_ANIMATION(part) == 0) OBJ_FRAME(part) = far_word(PART_PICTURES, OBJ_FRAME(part));
            OBJ_ATTR(part) ^= (OBJ_ATTR(o) ^ OBJ_ATTR(part)) & ATTR_PRIORITY;
            OBJ_ORDER(part) ^= (OBJ_ORDER(o) ^ OBJ_ORDER(part)) & 0x0040;
        }
        OBJ_STATE(o)++;
        show_direction(o);
        if (BarrelFlags & BARREL_HOLDS_KONG) {
            o = this_object();
            if (OBJ_ATTR(o) & ATTR_PRIORITY) freeze(3, 0x0080);
            enter_barrel_at_once();
            active_kong_gets_in(this_object());
        }
        carry_part();
        return;
    }
    case 1:                                                             /* $BEC9AA: empty */
        moves_while_empty(o);
        bool en = kong_enters();
        if (en) carry_part(); else cannon_gone_when_away();
        return;
    case 2: {                                                           /* $BEC9B8: the Kong gets in; wait until it is inside (and the other one, too) */
        look_ahead();
        moves_while_empty(o);
        if (OBJ_STATE(active_kong()) == 0x004E) { carry_part(); return; }
        if ((GameFlags & 0x4000) && !(MountType != 0 && Mount == 0) && OBJ_STATE(other_kong()) != 0x0035) { carry_part(); return; }
        KINDS(o) &= 0x7FFF;
        if (ANIMAL_AND_EXIT(o) & 0xFF00) { TIMER(o) = 0x0040; OBJ_STATE(o) = 9; }
        else { OBJ_STATE(o) = 3; TIMER(o) = 0x0010; }
        carry_part();
        return;
    }
    case 3:                                                             /* $BECA0C: it moves until that is done */
        look_ahead();
        if (moves_with_kong(o)) {
            OBJ_STATE(o)++;
            if (BarrelFlags & BARREL_SHOOTS_ITSELF) {
                OBJ_STATE(o)++;
                TIMER(o) = BarrelFlags & BARREL_AT_ONCE ? 0 : 0x0010;
            }
        }
        carry_part();
        return;
    case 4:                                                             /* $BECA31: waits for the button */
        look_ahead();
        moves_with_kong(o);
        /* `lda $0002,y` through the data bank with Y = ActiveKongData: with an address that is none (invented $FFxx) that is the next
         * bank's low memory, not the Kong's data */
        if (word_after(0x00, ((u32)cpu.db << 16 | 0x0002) + ActiveKongData) & 0x8000) { o = this_object(); OBJ_STATE(o)++; TIMER(o) = 2; }
        carry_part();
        return;
    case 5:                                                             /* $BECA4E: the shot, as soon as it is aligned */
        look_ahead();
        if (minus(--TIMER(o)) && !shoot(o)) { OBJ_STATE(this_object())++; carry_part(); return; }
        moves_with_kong(o);
        carry_part();
        return;
    case 6:                                                             /* $BECB01 */
        moves_with_kong(o);
        if (minus(--TIMER(o))) { OBJ_STATE(o)++; TIMER(o) = 0x0014; }
        carry_part();
        return;
    case 7:                                                             /* $BECB14: for a while it does not take the Kong back */
        moves_with_kong(o);
        if (minus(--TIMER(o))) { OBJ_STATE(o)++; KINDS(o) &= 0x7FFF; }
        if (kong_enters() || FIRST_PICTURE(o) == 0x0060) carry_part(); else cannon_gone_when_away();
        return;
    case 8:                                                             /* $BECB3A: back to where it waits */
        if (moves_after_shot(o)) { OBJ_STATE(o) = 1; KINDS(o) &= 0x7F7F; }
        if (kong_enters() || FIRST_PICTURE(o) == 0x0060) carry_part(); else cannon_gone_when_away();
        return;
    case 9:                                                             /* $BECB61: it trembles, then shoots whatever comes of it */
        look_ahead();
        if (!(FrameCount & 1) && minus(--TIMER(o))) {
            shoot(o);
            OBJ_STATE(this_object())++;
            carry_part();
            return;
        }
        shake_before_shot(o, TIMER(o));
        kong_to_barrel(o);
        carry_part();
        return;
    case 10: {                                                          /* $BECB81: it bursts */
        play_sound(0x060C);
        barrel_pieces();
        u16 part = PART(o);
        if (part != 0) PART(named_object(part)) = 0;
        remove_object_one_slot();
        return;
    }
    case 11:                                                            /* $BECB9B: the level is left */
        if (minus(--OBJ_5C(o))) {
            LeaveReason = ANIMAL_AND_EXIT(o) & 0x00FF;
            leave_at_once();
        }
        return;
    case 12:                                                            /* $BECBAF: the Kongs are shot out as the animal */
        SHOT_SPEED(o) = OBJ_YTARGET(o) != 0 ? OBJ_YTARGET(o) : 1;
        TIMER(o) = 0x0020;
        OBJ_STATE(o) = 9;
        freeze(3, 0x0048);
        return;
    default: ASSUME(!"type $2B4 has states 0 to 12");
    }
}
NATIVE(0xBEC8E0, cannon, OBJ, 0) { cannon(entered_object(), entered_state()); }
