/* The barrel with a gauge (type $2EC) and what belongs to it, $BEDD61-$BEE17A. docs/items.md
 * The Kong gets into the barrel and stays in it; the barrel then follows the Kong, which flies it. GaugeLevel and GaugeRefill are what is left
 * to burn and what was collected (probably the fuel of a rocket: the names say only what the code does with them). Parts hang on the barrel at
 * a signed byte offset each (+58: x, +59: y): two side flames (type $05C), the main flame (type $2F0), a picture that follows the Kong's
 * speed (type $2F4). Type $2E4 is a barrel that adds to GaugeRefill. */
#include "items_barrels.h"

#define OWNER(o)         OBJ_5C(o)            /* of a part: the barrel. Of the barrel: its first part */
#define OFFSETS(o)       OBJ_58(o)            /* of a part: x and y from its owner, signed bytes */
#define SHOWN(o)         OBJ_5E(o)            /* of a flame: how far it is out (0: not there, and it does not hurt) */
#define BURNS(o)         OBJ_5E(o)            /* of the barrel: frames that the main flame still burns at full strength */
#define LEFT_BURNS(o)    OBJ_62(o)            /* of the barrel: frames for the side flame that looks right ... */
#define RIGHT_BURNS(o)   OBJ_66(o)            /* ... and for the one that looks left */
#define FLAME_MIN(o)     OBJ_60(o)
#define FLAME_MAX(o)     OBJ_62(o)
#define FLAME_BASE(o)    OBJ_64(o)
#define SUBSTATE(o)      W8((o) + 0x39)
enum { SPAWN_SEAT = 0x004E, SPAWN_MAIN_FLAME = 0x0050, SPAWN_SIDE_FLAME = 0x0052, SPAWN_SIDE_FLAME_2 = 0x0054, SPAWN_SPEED_PICTURE = 0x0056,
       SPEED_PICTURES = 0xBEE0CD, FIRST_SPEED_PICTURE = 0xB9B743, KONG_IN_BARREL = 0x003C, KONG_FALLS_OUT = 0x001C, KONG_WAITS_INSIDE = 0x0035 };

/* $BEE05D: a part goes to its place at its owner. The original does not ask whether there is a part: with 0 the "part" is the zero page,
 * and the place goes to $12 and $16 */
static void place_part(u16 owner, u16 part)
{
    /* blocks, or 0 where none was made. Not the stack page: what the original would read there is what its own calls have pushed */
    ASSUME(owner < 0x1F00 && part < 0x1F00 && (owner < 0x00A0 || owner >= 0x0200) && (part < 0x00A0 || part >= 0x0200));
    W16(part + 0x12) = W16(owner + 0x12) + sign_extended(W8(part + 0x58));
    W16(part + 0x16) = W16(owner + 0x16) + sign_extended(W8(part + 0x59));
}

/* the barrel has a Kong: that one is the active one now and stays inside (state $3C); the picture that shows its speed is made.
 * -> what the original has in Y afterwards (the caller in state 2 goes on with it) */
static u16 kong_is_in(void)
{
    u16 kong = cpu.x;                                   /* as select_active_kong() leaves it */
    ASSUME(kong < 0x1F00);
    W16(kong + 0x38) = KONG_IN_BARREL;
    W16(kong + 0x5A) = 0;
    return kong;
}
static u16 make_speed_picture(void)
{
    spawn(SPAWN_SPEED_PICTURE);                         /* not asked whether it worked */
    u16 o = CurObject, new = NewObject;
    ASSUME(o < 0x1F00);
    W16(new + 0x5C) = o;
    W16(o + 0x68) = new;
    cpu.y = new;
    push_picture(o);                                    /* by +58 the registers stay; by the angle Y is what the wave leaves */
    return cpu.y;
}
/* $BEDECA: called by the Kong that takes the request of state 1 */
static void kong_gets_into_gauge_barrel(void)
{
    u16 o = this_object();
    kong_to_barrel(o);
    OBJ_STATE(o) = 2;
    select_active_kong();
    u16 kong = kong_is_in();
    W16(kong + 0x5C) = RequestObject;
    CurObject = RequestObject;
    make_speed_picture();
}
NATIVE(0xBEDECA, kong_gets_into_gauge_barrel, RTL, 0) { kong_gets_into_gauge_barrel(); }

/* $BEDEF7: the same when the Kong falls into it without a request (its state $1C) */
static u16 kong_falls_into_gauge_barrel(void)
{
    u16 o = this_object();
    OBJ_5C(active_kong()) = o;
    kong_to_barrel(o);
    select_active_kong();
    u16 kong = kong_is_in();
    CurObject = W16(kong + 0x5C);
    return make_speed_picture();
}

static void gauge_barrel(u16 o, u16 state)
{
    switch (state) {
    case 0:                                                             /* $BEDD76: only when the level is entered by +5C */
        if (OBJ_5C(o) != Entrance) { remove_object(); return; }
        if (!spawn(SPAWN_SEAT)) return;
        OWNER(NewObject) = this_object();
        OWNER(CurObject) = NewObject;
        OBJ_STATE(CurObject)++;
        return;
    case 1:                                                             /* $BEDD9B: waits for a Kong, as the shooting barrel does */
        if (!kong_enters()) return;
        if (OtherObject != OtherKong) { RequestRoutine = 0xDECA; RequestBank = 0x00BE; }
        return;
    case 2: {                                                           /* $BEDDB9: until the Kong is inside (and the other one, too) */
        u16 kong = active_kong(), y = o;
        if (OBJ_STATE(kong) == KONG_IN_BARREL) {
            if ((GameFlags & 0x4000) && OBJ_STATE(other_kong()) != KONG_WAITS_INSIDE) return;
        } else if (OBJ_STATE(kong) == KONG_FALLS_OUT) y = kong_falls_into_gauge_barrel();
        else return;
        /* The original goes on with Y, which is the barrel only on the first way. After $BEDEF7 it is the new picture (or what the wave
         * routine leaves): then that one's state and +6A are used. Kept; this way was never played. */
        ASSUME(y < 0x1F00 && W16(y + 0x5C) < 0x1F00);
        W16(W16(y + 0x5C) + 0x5E) += 1;                                 /* the seat (type $2B0, probably) shows its next picture: open */
        W16(y + 0x38) += 1;
        u16 fill = W16(y + 0x6A);
        if (minus(fill)) { GaugeLevel = swapped(fill & 0x7FFF); GaugeRefill = 0; }
        else { GaugeRefill = fill; GaugeLevel = 1; }
        return;
    }
    case 3: {                                                           /* $BEDE03: the seat is gone (+5C cleared): the flames are made */
        if (OBJ_5C(o) != 0) return;
        spawn(SPAWN_MAIN_FLAME);                                        /* none of the three is asked whether it worked */
        o = CurObject;
        ASSUME(o < 0x1F00);
        W16(NewObject + 0x5C) = o; W16(o + 0x5C) = NewObject;
        spawn_no_slot(SPAWN_SIDE_FLAME);
        o = CurObject;
        ASSUME(o < 0x1F00);
        W16(NewObject + 0x5C) = o; W16(o + 0x60) = NewObject;
        spawn_no_slot(SPAWN_SIDE_FLAME_2);
        o = CurObject;
        ASSUME(o < 0x1F00);
        W16(NewObject + 0x5C) = o; W16(o + 0x64) = NewObject;
        W16(o + 0x38) += 1;
        W16(active_kong() + 0x5A) += 1;
        return;
    }
    case 4: {                                                           /* $BEDE40: it flies: the barrel is where the Kong is */
        u16 kong = active_kong();
        OBJ_X(o) = OBJ_X(kong);
        OBJ_Y(o) = OBJ_Y(kong);
        o = this_object();
        place_part(o, OBJ_5C(o));
        place_part(o, OBJ_60(o));
        place_part(o, OBJ_64(o));
        place_part(o, OBJ_68(o));
        return;
    }
    case 5: {                                                           /* $BEDE6C: (not played) after +6A frames the parts go */
        if (!minus(--OBJ_6A(o))) return;
        cpu.x = OBJ_5C(o); original(0xBB85E8, RTL);
        cpu.x = OBJ_60(this_object()); original(0xBB85E8, RTL);
        cpu.x = OBJ_64(this_object()); original(0xBB85E8, RTL);
        cpu.x = OBJ_68(this_object()); original(0xBB85E8, RTL);
        u16 x = cpu.x;                                                  /* what the removing leaves: the barrel */
        ASSUME(x < 0x1F00);
        W16(x + 0x6A) = 7;
        W16(x + 0x38) += 1;
        return;
    }
    case 6:                                                             /* $BEDE99: (not played) then a new seat, and the Kong is asked to leave */
        if (!minus(--OBJ_6A(o))) return;
        if (!spawn(SPAWN_SEAT)) return;
        o = CurObject;
        ASSUME(o < 0x1F00);
        W16(NewObject + 0x5C) = o;
        W16(o + 0x5C) = NewObject;
        ask_kong(0x001C);
        GaugeLevel = 0;
        OBJ_STATE(this_object())++;
        return;
    case 7: return;
    case 8: animate(); return;
    default: ASSUME(!"type $2EC has states 0 to 8");
    }
}
NATIVE(0xBEDD61, gauge_barrel, OBJ, 0) { u16 o = entered_object(); gauge_barrel(o, entered_state()); }

/* ---- type $05C: a side flame. It burns while its owner's count for its side runs (+62 for the one that looks right, +66 for the other);
 * the sound comes when it begins. While it burns it strikes (mask $40, message $120). ---- */
static void side_flame(u16 o)
{
    u16 owner = OWNER(o);
    ASSUME(owner < 0x1F00);
    u16 left;
    if (!(OBJ_ATTR(o) & ATTR_FLIP_X)) { left = W16(owner + 0x62); if (left != 0) W16(owner + 0x62) -= 1; }
    else { left = W16(owner + 0x66); if (left != 0) W16(owner + 0x66) -= 1; }
    if (left != 0 && SHOWN(o) == 0) play_sound(0x0769);
    SHOWN(o) = left;
    animate();
    o = CurObject;
    ASSUME(o < 0x1F00);
    place_part(W16(o + 0x5C), o);
    o = this_object();
    if (SHOWN(o) == 0) return;
    load_hit_box();
    strike(0x0040, 0x0120);
}
NATIVE(0xBEDF23, side_flame, OBJ, 0) { side_flame(entered_object()); }

/* ---- type $2F0: the main flame. +5E is how far it is out: it grows by $80 a frame up to +62 while it burns, and shrinks to +60 (or to
 * nothing when the gauge is at 1) when not; the upper byte goes into the y offset. State 1 is the same thing on another owner (+4A), which
 * says in its +68 whether it burns. ---- */
static void set_flame(u16 o, u16 shown)
{
    SHOWN(o) = shown;
    OFFSETS(o) = (shown & 0xFF00) + FLAME_BASE(o);
}
/* $BEDFC2 */
static void flame_by_gauge(u16 owner, u16 o)
{
    if (W16(owner + 0x5E) != 0) {
        W16(owner + 0x5E) -= 1;
        hold_sound(0x056A);
        u16 shown = SHOWN(o) + 0x0080;
        set_flame(o, shown < FLAME_MAX(o) ? shown : FLAME_MAX(o));
        return;
    }
    u16 least = 0;
    if (GaugeLevel != 1) { hold_sound(0x056B); least = FLAME_MIN(o); }
    Check1 = least;
    set_flame(o, SHOWN(o) < 0x0080 || (u16)(SHOWN(o) - 0x0080) < least ? least : SHOWN(o) - 0x0080);
}
/* $BEE02B */
static void flame_by_owner(u16 o, bool burns)
{
    if (burns) { u16 shown = SHOWN(o) + 0x0080; set_flame(o, shown < FLAME_MAX(o) ? shown : FLAME_MAX(o)); }
    else set_flame(o, SHOWN(o) < 0x0080 || (u16)(SHOWN(o) - 0x0080) < FLAME_MIN(o) ? FLAME_MIN(o) : SHOWN(o) - 0x0080);
}
static void main_flame(u16 o, u16 state)
{
    switch (state) {
    case 0: {                                                           /* $BEDF79 */
        animate();
        o = CurObject;
        ASSUME(o < 0x1F00 && OWNER(o) < 0x1F00);
        u16 owner = OWNER(o);
        flame_by_gauge(owner, o);
        place_part(owner, o);
        o = this_object();
        if (SHOWN(o) == 0) return;
        load_hit_box();
        if (!strike(0x0040, 0x0120)) return;
        /* (not played) what it strikes pushes the barrel: more frames of fire, at most $5A, and it stops falling */
        owner = OWNER(this_object());
        ASSUME(owner < 0x1F00);
        u16 burns = W16(owner + 0x5E) + 0x003C;
        W16(owner + 0x5E) = burns < 0x005A ? burns : 0x005A;
        if (!minus(W16(owner + 0x2E))) W16(owner + 0x2E) = 0;
        return;
    }
    case 1: {                                                           /* $BEE00D */
        animate();
        o = CurObject;
        ASSUME(o < 0x1F00);
        u16 owner = W16(o + 0x4A);
        if (owner == 0) { remove_object_one_slot(); return; }
        ASSUME(owner < 0x1F00);
        bool burns = W16(owner + 0x68) != 0;
        W16(owner + 0x68) = 0;
        flame_by_owner(o, burns);
        place_part(owner, o);
        return;
    }
    default: ASSUME(!"type $2F0 has states 0 and 1");
    }
}
NATIVE(0xBEDF72, main_flame, OBJ, 0) { u16 o = entered_object(); main_flame(o, entered_state()); }

/* ---- type $2F4: a picture at its owner that shows where the active Kong moves: one of nine (table $BEE0CD, by the y speed and the
 * x speed: below -$30, up to $30, above), counted from the picture whose number is at $B9B743 ---- */
/* $BEE0B6 */
static u16 speed_column(u16 speed)
{
    speed += 0x0030;
    return minus(speed) ? 0 : speed < 0x0060 ? 1 : 2;
}
static void speed_picture(u16 o)
{
    o = this_object();
    place_part(OWNER(o), o);
    u16 kong = active_kong();
    TextAt = speed_column(OBJ_XSPEED(kong));
    u16 at = ((speed_column(OBJ_YSPEED(kong)) << 2) | TextAt) << 1;
    OBJ_FRAME(this_object()) = rom16(SPEED_PICTURES + at) + rom16(FIRST_SPEED_PICTURE);
}
NATIVE(0xBEE086, speed_picture, OBJ, 0) { speed_picture(entered_object()); }

/* ---- type $2E4: a barrel for the gauge. State 1: the Kong that touches it gets +5C added to GaugeRefill (at most $FFFF), and it is gone.
 * State 0 (not played): it makes a part from the script at +4A, then waits for a Kong in a fixed box and bursts. ---- */
static void gauge_refill(u16 o, u16 state)
{
    switch (state) {
    case 0:
        switch (SUBSTATE(o)) {
        case 0:                                                         /* $BEE0F9 */
            if (!spawn_script(W16(o + 0x4A))) return;
            o = CurObject;
            ASSUME(o < 0x1F00);
            W16(o + 0x39) += 1;                                         /* a word is counted up: the carry would go into +3A */
            W16(o + 0x4A) = NewObject;
            W16(NewObject + 0x4A) = o;
            return;
        case 1:                                                         /* $BEE10F */
            fixed_hit_box(0x0014);
            if (!kong_in_box(0x0020)) return;
            cpu.x = W16(CurObject + 0x4A); original(0xBB85E8, RTL);     /* the part goes */
            remove_object();
            ASSUME(CurObject < 0x1F00);
            OBJ_TYPE(CurObject)++;                                      /* the block is kept while the pieces are made, as in burst_barrel() */
            barrel_pieces();
            OBJ_TYPE(CurObject) = 0;
            play_sound(0x076C);
            W16(active_kong() + 0x5A) += 1;
            return;
        default: ASSUME(!"type $2E4, state 0: +39 is 0 or 1");
        }
        return;
    case 1: {                                                           /* $BEE14A */
        load_hit_box();
        if (!kong_in_box(0x0020)) { gone_when_away(); return; }
        u32 sum = (u32)OBJ_5C(this_object()) + GaugeRefill;
        GaugeRefill = sum > 0xFFFF ? 0xFFFF : sum;
        play_sound(0x0767);
        remove_object();
        return;
    }
    default: ASSUME(!"type $2E4 has states 0 and 1");
    }
}
NATIVE(0xBEE0E3, gauge_refill, OBJ, 0) { u16 o = entered_object(); gauge_refill(o, entered_state()); }
