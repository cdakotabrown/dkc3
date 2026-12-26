/* The boss of level $23 (type $118) and its second fight in another level. $B5D210-$B5F0BF. docs/things.md
 * It flies on a jet, swings up and down (begin_swing) and is hurt by barrels. Machines of the room work for it: columns of lightning (first fight, second fight), a
 * gun, a beam that goes through the room and takes the barrel along. Each hit takes one of 9 (second fight: 10) stages; choose_next() is the list of them.
 * What the names say of the pictures is probably right; what the code does is read from the code. */
#include "things.h"

#define FIRST_FIGHT   (LevelNumber == 0x23)
#define Timer         W16(0x1B7D)
#define TurnRate      W16(0x1B87)
#define BlinkTime     W16(0x1B93)
#define Bounces       W16(0x1BAF)
#define Barrel        W16(0x1BB1)
#define BarrelWait    W16(0x1BB3)
#define LabBoss       W16(0x1BBD)
#define Jet           W16(0x1BBF)
#define WhenReady     W16(0x1BC1)               /* address of a routine: state 5 calls it ($B5E9C1...) */
#define Holder1       W16(0x1BC3)               /* what brings the barrels */
#define Holder2       W16(0x1BC5)
#define BringBarrel   W16(0x1BC7)               /* address of a routine that brings the next barrel ($B5EAA7...) */
#define Current       W16(0x1BC9)               /* first fight: state * 2 of the lightning below; second: state of the beam */
#define HolderA       W16(0x1BCB)
#define SmokeState    W16(0x1BCD)               /* * 2 */
#define HolderB       W16(0x1BD1)
#define HolderC       W16(0x1BD3)
#define HolderD       W16(0x1BD5)
#define CurrentTime   W16(0x1BD7)
#define CurrentLight  W16(0x1BD9)               /* 0..$FF */
#define Lightning1    W16(0x1BDB)
#define Lightning2    W16(0x1BF9)
#define GunState      W16(0x1BDD)
#define GunRounds     W16(0x1BDF)
#define GunShots      W16(0x1BE1)
#define GunStep       W16(0x1BE3)
#define GunTo         W16(0x1BE5)
#define GunFrom       W16(0x1BEF)
#define GunWait       W16(0x1BA9)
#define Gun           W16(0x1BED)
#define SuctionTime   W16(0x1BE7)
#define Suction       W16(0x1BE9)
#define SuctionState  W16(0x1BEB)               /* * 2 */
#define BeltState     W16(0x1BF1)
#define BeltTime      W16(0x1BF3)
#define CrackleWait   W16(0x1BF7)
#define BeamMark1     W16(0x1C0B)
#define BeamMark2     W16(0x1C0D)
#define ColumnState   W16(0x1C0F)               /* * 2 */
#define RoomFlags     W16(0x15E6)               /* 01 columns, 02 current, 04 the beam goes from right to left, 08 beam, 10 second fight */
#define BeltSpeed     W16(0x15E8)
#define BeamLeft      W16(0xA21C)
#define BeamRight     W16(0xA21E)
#define BeamGoal      W16(0xA21A)
#define JetPicture    W16(0xA214)
enum { COLUMNS = 1, CURRENT = 2, FROM_RIGHT = 4, BEAM = 8 };
enum { HURTABLE = 0x10, SIDE = 0x40 };          /* BossFlags */
enum { TYPE_BARREL = 0x2C0, TYPE_BARREL_2 = 0x2D4, IN_BEAM = 0x2C9 /* animation */ };
enum { OPEN_1 = 0x2C4, OPEN_2 = 0x2C6 };        /* animations after a hit: the state waits until they are through */
#define IS_LEFT(o)    (OBJ_ATTR(o) & ATTR_FLIP_X)
#define RANGES ASSUME(HitsLeft <= 10 && (!FIRST_FIGHT || HitsLeft <= 9))    /* 9 or 10 at the beginning, only counted down */

static u16 stage(void)       { return b5w((FIRST_FIGHT ? 0xEBF1 : 0xEC03) + HitsLeft * 2); }   /* $B5EBDD: the numbers of this stage */
static u16 stage_gun(void)   { return b5w(0xF048 + HitsLeft * 2); }                            /* $B5F040 */
static u16 stage_belt(void)  { return b5w(0xF0AE + HitsLeft * 2); }                            /* $B5F0A6 */
static u16 stage_beam(void)  { return b5w(0xF0CE + HitsLeft * 2); }                            /* $B5F0C6 */
NATIVE(0xB5EBDD, lab_stage, RTS, A | X | Y) { RANGES; cpu.y = stage(); cpu.a = cpu.y; }
NATIVE(0xB5F040, lab_stage_gun, RTS, A | X | Y) { RANGES; cpu.y = stage_gun(); cpu.a = cpu.y; }
NATIVE(0xB5F0A6, lab_stage_belt, RTS, A | X | Y | C) { RANGES; cpu.y = stage_belt(); cpu.a = cpu.y; cpu.c = 0; }
NATIVE(0xB5F0C6, lab_stage_beam, RTS, A | X | Y | C) { RANGES; cpu.y = stage_beam(); cpu.a = cpu.y; cpu.c = 0; }

static u16 size_of(u16 v) { return minus(v) ? negate(v) : v; }
static u16 toward(u16 o, u16 speed) { return IS_LEFT(o) ? negate(speed) : speed; }             /* the way it looks */
static u16 random_between(u16 least, u16 most) { return random_below(most - least, most >= least) + least; }
static void set_state_of(u16 object, u16 state) { OBJ_STATE(held(object)) = state; }

/* ---- flying ---- */

/* $B5DD92: speed to the way it looks, left and right end, rate */
static void set_course(u16 record)
{
    u16 o = this_object();
    OBJ_XTARGET(o) = toward(o, rec16(record, 0));
    OBJ_5E(o) = rec16(record, 2);
    OBJ_6A(o) = rec16(record, 4);
    TurnRate = rec16(record, 6);
}
NATIVE(0xB5DD92, lab_set_course, RTS, X | Y) { ASSUME(cpu.x == CurObject && cpu.y >= 0x8000); set_course(cpu.y); }
/* $B5DE08: the same from the end of the stage's record, without the rate */
static void set_course_of_stage(void)
{
    u16 o = this_object(), record = stage();
    OBJ_5E(o) = rec16(record, 9);
    OBJ_6A(o) = rec16(record, 11);
    OBJ_XTARGET(o) = toward(o, rec16(record, 7));
}
NATIVE(0xB5DE08, lab_set_course_of_stage, RTS, X | Y) { ASSUME(cpu.x == CurObject); RANGES; set_course_of_stage(); cpu.y = stage(); }
/* $B5DDB0: to and fro between the two ends */
static void turn_at_ends(void)
{
    u16 o = this_object(), end = minus(OBJ_XTARGET(o)) ? OBJ_5E(o) : OBJ_6A(o);
    if (minus((end - OBJ_X(o)) ^ OBJ_XTARGET(o))) OBJ_XTARGET(o) = -OBJ_XTARGET(o);
}
NATIVE(0xB5DDB0, lab_turn_at_ends, RTS, X | Y) { ASSUME(cpu.x == CurObject); turn_at_ends(); }
/* $B5EEBA: with this speed to the middle of the room (X = $200) */
static void head_for_middle(u16 speed)
{
    u16 o = this_object();
    OBJ_XTARGET(o) = minus((OBJ_X(o) - 0x200) ^ speed) ? speed : negate(speed);
}
NATIVE(0xB5EEBA, lab_head_for_middle, RTS, X | Y) { ASSUME(cpu.x == CurObject); head_for_middle(cpu.a); }

static bool swing_ended(void) { return SWING_WAY(this_object()) == 0 || boss_swings(); }
/* $B5DDC8: is it still on its way to +$5E, or still swinging? */
static bool still_moving(void)
{
    u16 o = this_object();
    if (!minus((OBJ_X(o) - OBJ_5E(o)) ^ OBJ_XTARGET(o))) OBJ_XTARGET(o) = 0;
    if (swing_ended()) SWING_WAY(o) = 0;
    return SWING_WAY(o) | OBJ_XTARGET(o);
}
NATIVE(0xB5DDC8, lab_still_moving, RTS, X | Y | C | Z)
{
    ASSUME(cpu.x == CurObject);
    u16 o = CurObject, way = SWING_WAY(o);
    bool to_the_right = OBJ_X(o) >= OBJ_5E(o);
    cpu.z = !still_moving();
    cpu.x = o;
    cpu.y = way;
    cpu.c = way ? SWING_WAY(o) == 0 : to_the_right;             /* the swing is over; without one it is the comparison's */
}

/* $B5DE92: prepares the swing to the height `y` at $1C15 (there for begin_swing); false = it is there already */
static bool prepare_swing_to(u16 y)
{
    u16 o = this_object(), way = y - OBJ_Y(o);
    SWING_WAY(o) = minus(way) ? 1 : -1;
    way = size_of(way);
    W16(0x1C17) = way < 6 ? 0 : way;            /* speed */
    W16(0x1C18) = W16(0x1C1A) = y;
    return way >= 6;
}
NATIVE(0xB5DE92, lab_prepare_swing_to, RTS, X | Y | C) { ASSUME(cpu.x == CurObject); cpu.c = prepare_swing_to(cpu.a); }

/* $B5DD64: slows down so that it stops in the middle; -> how far that is, $FFFF = it stands */
static u16 slow_at_middle(void)
{
    u16 o = this_object();
    if (OBJ_XSPEED(o) == 0) return 0xFFFF;
    Tmp1A = OBJ_X(o) - 0x200;
    u16 way = size_of(Tmp1A);
    if (minus(Tmp1A ^ OBJ_XSPEED(o))) limit_x_speed(way << 3);
    else OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0;
    return way;
}
NATIVE(0xB5DD64, lab_slow_at_middle, RTS, A | X) { ASSUME(cpu.x == CurObject); cpu.a = slow_at_middle(); cpu.x = CurObject; }

/* $B5DE4E: comes to rest after a hit; false = it rests. (~v for -v; and a speed below $70 becomes 0, but still counts in this frame) */
static bool comes_to_rest(void)
{
    u16 o = this_object();
    OBJ_XTARGET(o) = OBJ_YTARGET(o) = 0;
    TurnRate = 4;
    approach_y_target(5);
    if (OBJ_Y(o) > 0x1D2) { OBJ_Y(o) = 0x1D1; OBJ_YSPEED(o) = -OBJ_YSPEED(o); }
    u16 v = OBJ_XSPEED(o);
    if ((u16)(minus(v) ? ~v : v) < 0x60) OBJ_XSPEED(o) = 0;
    v = OBJ_YSPEED(o);
    v = minus(v) ? ~v : v;
    if (v < 0x70) OBJ_YSPEED(o) = 0;
    return v | OBJ_XSPEED(o);
}
NATIVE(0xB5DE4E, lab_comes_to_rest, RTS, X | C | Z) { cpu.z = !comes_to_rest(); cpu.x = CurObject; u16 v = OBJ_YSPEED(cpu.x); cpu.c = (u16)(minus(v) ? ~v : v) >= 0x70; }

/* $B5DE23: thrown back by the walls */
static bool bounces_off_wall(void)
{
    u16 o = this_object();
    if (minus(OBJ_XSPEED(o))) { if (OBJ_X(o) > 0x131) return false; OBJ_X(o) = 0x132; }
    else                      { if (OBJ_X(o) <= 0x2C9) return false; OBJ_X(o) = 0x2C9; }
    OBJ_XSPEED(o) = -OBJ_XSPEED(o);
    OBJ_XTARGET(o) = -OBJ_XTARGET(o);
    return true;
}
NATIVE(0xB5DE23, lab_bounces_off_wall, RTS, X | Y | C) { ASSUME(cpu.x == CurObject); cpu.c = bounces_off_wall(); }

static void animation_if_other(u16 number) { if (OBJ_ANIMATION(this_object()) != number) set_animation(number); }

/* $B5DCE9, $B5DD10, $B5DD4D: flies to and fro over the Kong and swoops down at each end (stages 9 and 10 at the beginning) */
static void begin_swooping(void)
{
    u16 o = this_object(), record = stage();
    bool right_of_kong = OBJ_X(o) >= OBJ_X(held(ActiveKong));
    OBJ_XTARGET(o) = right_of_kong ? negate(rec16(record, 0)) : rec16(record, 0);
    TurnRate = rec16(record, 14);
    SWING_WAY(o) = 0;
    animation_if_other(0x2A9);
}
NATIVE(0xB5DCE9, lab_begin_swooping, RTS, X) { ASSUME(cpu.x == CurObject); RANGES; begin_swooping(); cpu.x = CurObject; }
/* the result is the carry flag at the end: it goes on into random numbers */
static bool swoop(void)
{
    u16 o = this_object(), record = stage();
    if (SWING_WAY(o) == 0) {
        bool at_end = minus(OBJ_XTARGET(o)) ? OBJ_X(o) < rec16(record, 10) : OBJ_X(o) >= rec16(record, 12);
        if (!at_end) return minus(OBJ_XTARGET(o));
        SWING_WAY(o) = 1;
        boss_begin_swing(record);
    }
    if (!boss_swings()) return false;
    if (!minus(SWING_WAY(o))) { SWING_WAY(o) = 0; return true; }
    TurnRate = rec16(record, 14);                /* turns round and comes up */
    OBJ_XTARGET(o) = minus(OBJ_XTARGET(o)) ? rec16(record, 0) : negate(rec16(record, 0));
    return boss_begin_swing(record + 3);
}
NATIVE(0xB5DD10, lab_swoop, RTS, X | C) { ASSUME(cpu.x == CurObject); RANGES; cpu.c = swoop(); cpu.x = CurObject; }

/* $B5DDE4: trembles: a random shift of its picture (+$58), -6..5 and -5..4. The carry flag of the caller goes into the first number. */
static void tremble(bool carry)
{
    u16 x = random_below(12, carry);
    Tmp1A = (x - 6) & 0xFF;
    u16 y = random_below(10, x >= 6);
    OBJ_58(this_object()) = swap_bytes((y - 5) & 0xFF) | Tmp1A;
}
NATIVE(0xB5DDE4, lab_tremble, RTS, X | Y) { ASSUME(cpu.x == CurObject); u16 y = cpu.y; tremble(cpu.c); cpu.x = CurObject; cpu.y = y; }

/* $B5DCCE */
static bool looks_other_way(void) { u16 o = this_object(); return (OBJ_XTARGET(o) ^ OBJ_ATTR(o)) & 0x4000; }
static void go_to_middle(u16 speed, u16 turn_animation)
{
    head_for_middle(speed);
    TurnRate = 5;
    if (looks_other_way()) set_animation(turn_animation);
}
NATIVE(0xB5DCCE, lab_go_to_middle, RTS, X | C)
{
    ASSUME(cpu.x == CurObject);
    go_to_middle(0x100, 0x2C5);
    cpu.x = CurObject;
    if (!looks_other_way()) cpu.c = (OBJ_XTARGET(cpu.x) ^ OBJ_ATTR(cpu.x)) >> 15;             /* else it is that of set_animation() */
}

/* $B5DFF4: high up it is behind the front layer */
static void priority_by_height(void) { u16 o = this_object(); put_priority(o, OBJ_Y(o) < 0x169 ? 0x2000 : 0x3000); }
NATIVE(0xB5DFF4, lab_priority_by_height, RTS, X | C) { priority_by_height(); cpu.x = CurObject; cpu.c = OBJ_Y(cpu.x) >= 0x169; }

/* $B5E98A: another palette, but it goes on counting as a user of the old one, not of the new (probably) */
static void swap_palette(u16 palette)
{
    u16 o = this_object();
    W16(0x074C + (W16(o + 0x1F) & 0x0E))--;
    give_palette(o, palette);
    W16(0x074C + (W16(o + 0x1F) & 0x0E))++;
}
NATIVE(0xB5E98A, lab_swap_palette, RTL, X | Y) { ASSUME(cpu.x == CurObject); swap_palette(cpu.a); cpu.x = cpu.y = CurObject; }
static void end_smoking(void) { SmokeState = 0; swap_palette(0x81); }                          /* $B5EBD0 */
NATIVE(0xB5EBD0, lab_end_smoking, RTS, X) { end_smoking(); cpu.x = CurObject; }

/* $B5F003, $B5F020: it and its jet before or behind the others; behind, they can be touched (+$3A) */
static void set_layer(u16 order, u16 collides, u16 jet_state, u16 jet_animation)
{
    u16 o = this_object(), jet = held(Jet);
    OBJ_COLLIDES(o) = OBJ_COLLIDES(jet) = collides;
    OBJ_ORDER(o) = OBJ_ORDER(jet) = order;
    OBJ_STATE(jet) = jet_state;
    set_animation_of(jet, jet_animation);
}
static void go_behind(void) { set_layer(0xD4, 0, 4, 0x2C0); }
static void go_before(void) { set_layer(0xE0, 0x800, 2, 0x2C1); }
NATIVE(0xB5F003, lab_go_behind, RTS, X | C) { ASSUME(cpu.x == CurObject); go_behind(); cpu.x = CurObject; }
NATIVE(0xB5F020, lab_go_before, RTS, X | C) { ASSUME(cpu.x == CurObject); go_before(); cpu.x = CurObject; }

/* ---- who brings the barrels ---- */

/* spawn numbers in pairs: the thing and its second, hidden picture */
static void same_picture(u16 from, u16 to) { OBJ_ATTR(to) = OBJ_ATTR(from); OBJ_FRAME(to) = OBJ_FRAME(from); }
static u16 spawn_first(u16 number) { spawn(number); OBJ_68(NewObject)++; return NewObject; }
static u16 spawn_same(u16 number, u16 from) { spawn_hidden(number); same_picture(from, NewObject); return NewObject; }

/* the routines behind BringBarrel. The carry flag they leave goes on into a random number (see smoke()). */
static bool bring_by_turns(bool carry)          /* $B5EAA7 */
{
    u16 who = BossFlags & SIDE ? Holder2 : Holder1;
    BossFlags ^= SIDE;
    OBJ_5E(held(who))++;
    return carry;
}
static bool bring_third(bool carry)             /* $B5EABB; from the second time on $B5EB25 */
{
    if (Holder2 != 0) return carry;
    if (Holder1 == 0) {
        u16 first = Holder2 = spawn_first(0x1AC);
        HolderB = spawn_same(0x1AE, first);
        HolderC = spawn_same(0x1B0, first);
        spawn_no_slot(0x196);
        HolderA = NewObject;
        Holder1 = spawn_same(0x198, first);
        carry = cpu.c;
        BringBarrel = 0xEB25;
    }
    OBJ_5E(held(Holder1))++;
    return carry;
}
static bool bring_fourth(bool carry)            /* $B5EB2B */
{
    if (Holder2 != 0) return carry;
    if (Holder1 == 0) {
        spawn_no_slot(0x1A0);
        HolderD = NewObject;
        Holder1 = spawn_first(0x19E);
        carry = cpu.c;
        Holder2 = HolderB = HolderC = 0;
    }
    OBJ_5E(held(Holder1))++;
    return carry;
}
static bool bring_last(bool carry)              /* $B5EB5B */
{
    if (Holder1 != 0) return carry;
    u16 first = Holder1 = spawn_first(0x1A4);
    Holder2 = spawn_same(0x1A6, first);
    carry = cpu.c;
    BringBarrel = 0xEAA7;
    Current = 4;
    return carry;
}
static bool drop_barrel_at(u16 x)               /* $B5EBAD: second fight */
{
    Barrel = NewObject;
    OBJ_X(Barrel) = x;
    spawn(0x1EC);
    OBJ_X(NewObject) = x;
    return cpu.c;
}
static bool drop_barrel_at_side(void)           /* $B5EB93 */
{
    spawn(0x1C0);
    u16 x = BossFlags & SIDE ? 0x280 : 0x1B0;
    BossFlags ^= SIDE;
    return drop_barrel_at(x);
}
static bool drop_barrel_in_middle(void) { spawn(0x1C0); return drop_barrel_at(0x200); }        /* $B5EBC2 */
static bool bring_barrel(bool carry)            /* jsr ($1BC7,x) */
{
    switch (BringBarrel) {
    case 0xEAA7: return bring_by_turns(carry);
    case 0xEABB: return bring_third(carry);
    case 0xEB25: OBJ_5E(held(Holder1))++; return carry;
    case 0xEB2B: return bring_fourth(carry);
    case 0xEB5B: return bring_last(carry);
    case 0xEB93: return drop_barrel_at_side();
    case 0xEBC2: return drop_barrel_in_middle();
    default: ASSUME(!"one of the routines above"); return carry;
    }
}
NATIVE(0xB5EAA7, lab_bring_by_turns, RTS, C) { cpu.c = bring_by_turns(cpu.c); }
NATIVE(0xB5EABB, lab_bring_third, RTS, C) { cpu.c = bring_third(cpu.c); }
NATIVE(0xB5EB2B, lab_bring_fourth, RTS, C) { ASSUME(cpu.x == 0); cpu.c = bring_fourth(cpu.c); }
NATIVE(0xB5EB5B, lab_bring_last, RTS, C) { cpu.c = bring_last(cpu.c); }
NATIVE(0xB5EB93, lab_drop_barrel_at_side, RTS, 0) { drop_barrel_at_side(); }
NATIVE(0xB5EBC2, lab_drop_barrel_in_middle, RTS, 0) { drop_barrel_in_middle(); }

/* the routines behind WhenReady */
static void machines_begin(void)                /* $B5E9C1 */
{
    Holder1 = spawn_first(0x192);
    Holder2 = spawn_same(0x194, Holder1);
    BringBarrel = 0xEAA7;
}
static void machines_change_2(void)             /* $B5E9F5 */
{
    set_state_of(Holder1, 5);
    set_state_of(Holder2, 5);
    BringBarrel = 0xEABB;
    BossFlags |= HURTABLE;
}
static void machines_change_3(void)             /* $B5EA0F */
{
    set_state_of(Holder1, 5);
    set_state_of(Holder2, 5);
    set_state_of(HolderB, 5);
    set_state_of(HolderC, 5);
    BringBarrel = 0xEB2B;
    set_state_of(HolderA, 3);
    BossFlags |= HURTABLE;
}
static void machines_change_4(void)             /* $B5EA3B */
{
    set_state_of(Holder1, 5);
    BringBarrel = 0xEB5B;
    set_state_of(HolderA, 6);
    set_state_of(HolderD, 7);
    BossFlags |= HURTABLE;
}
static void gun_and_columns(void) { ColumnState = 2; GunState = 1; BossFlags |= HURTABLE; }    /* $B5EA60 */
static void when_ready(void)                    /* jsr ($1BC1,x) */
{
    switch (WhenReady) {
    case 0xE9C1: machines_begin(); break;
    case 0xE9F5: machines_change_2(); break;
    case 0xEA0F: machines_change_3(); break;
    case 0xEA3B: machines_change_4(); break;
    case 0xEA60: gun_and_columns(); break;
    case 0xEA73: BeltState = 1; gun_and_columns(); break;
    case 0xEA8C: ColumnState = 2; break;
    case 0xEA93: Current = 1; BossFlags |= HURTABLE; break;
    case 0xEAA0: BeltState = 1; break;
    default: ASSUME(!"one of the routines above");
    }
}
#define WHEN_READY(address) ASSUME(WhenReady == (address)); when_ready()
NATIVE(0xB5E9C1, lab_machines_begin, RTS, 0) { machines_begin(); }
NATIVE(0xB5E9F5, lab_machines_change_2, RTS, 0) { machines_change_2(); }
NATIVE(0xB5EA0F, lab_machines_change_3, RTS, 0) { machines_change_3(); }
NATIVE(0xB5EA3B, lab_machines_change_4, RTS, 0) { machines_change_4(); }
NATIVE(0xB5EA60, lab_gun_and_columns, RTS, X | Y) { gun_and_columns(); }
NATIVE(0xB5EA73, lab_gun_columns_belt, RTS, 0) { WHEN_READY(0xEA73); }
NATIVE(0xB5EA8C, lab_columns_start, RTS, 0) { WHEN_READY(0xEA8C); }
NATIVE(0xB5EA93, lab_beam_starts, RTS, 0) { WHEN_READY(0xEA93); }
NATIVE(0xB5EAA0, lab_belt_starts, RTS, 0) { WHEN_READY(0xEAA0); }

/* ---- contact ---- */

/* a box set by hand (both sets of the engine's words, area engine) against the Kongs: true = contact */
static bool room_box_touches(u16 left, u16 top, u16 right, u16 bottom)
{
    W16(0x1830) = W16(0x1840) = left;
    W16(0x1834) = W16(0x1844) = right;
    W16(0x1836) = W16(0x1846) = bottom;
    W16(0x1832) = W16(0x1842) = top;
    W16(0x183C) = 0;
    W16(0x1860)++;
    return kong_contact(0, NULL);
}
static void burn(bool touched) { if (touched && ask_kong(0x25)) AskKongBy = OtherObject; }     /* $B5E1F8 */
static bool own_box_touches(u16 object, u16 box) { cpu.a = box; cpu.y = object; original(0xB6803F, RTL); return cpu.c; }

/* the first fight ($B5DEB7) */
static void hit_1(u16 state) { u16 o = this_object(); OBJ_STATE(o) = state; SWING_WAY(o) = 0; set_animation(0x2AB); }
static void look_for_contact_1(void)
{
    if (HitsLeft == 0) return;
    u16 o = this_object();
    load_own_hit_box();
    kong_contact(0x455, NULL);
    load_hit_box(0x2D);
    kong_contact(0, NULL);
    if (RoomFlags & CURRENT) burn(room_box_touches(0x128, 0x1AE, 0x2CE, 0x1D3));               /* the ground */
    if (!struck_by(0x18)) return;
    play_sound(0x476);
    BossFlags &= ~HURTABLE;
    OBJ_XSPEED(o) = IS_LEFT(o) ? 0xFC80 : 0x380;
    OBJ_XTARGET(o) = OBJ_YSPEED(o) = 0;
    Timer = 30;
    OBJ_MOVEMENT(o) = 2;
    if (HitsLeft >= 8) { Bounces = rec16(stage(), 0x18); hit_1(9); }
    else hit_1(HitsLeft >= 4 ? 0x13 : 0x1C);
}
NATIVE(0xB5DEB7, lab_look_for_contact_1, RTS, 0) { RANGES; look_for_contact_1(); }

/* the second fight ($B5E019) */
static void look_for_contact_2(void)
{
    u16 o = this_object(), jet = held(Jet);
    if (OBJ_STATE(jet) != 0 && OBJ_STATE(jet) != 4) { load_hit_box(0x2D); kong_contact(0, NULL); }
    if (RoomFlags & COLUMNS) {
        room_box_touches(0x127, 0x16C, 0x2D8, 0x182);
        burn(room_box_touches(0x2C6, 0x16B, 0x2DF, 0x1C0));
        burn(room_box_touches(0x100, 0x16C, 0x139, 0x1C0));
        u16 barrel = held(Barrel);
        if (barrel != 0 && OBJ_COLLIDES(barrel) != 0 && (u16)(OBJ_Y(barrel) - 0x166) < 0x28) { OBJ_MESSAGE(barrel) = 0x800; OBJ_COLLIDES(barrel) = 0; }
    }
    if (RoomFlags & BEAM) {
        room_box_touches(BeamLeft, 0x19B, BeamRight, 0x1C0);
        u16 barrel = held(Barrel);
        if (barrel != 0 && OBJ_ANIMATION(barrel) == IN_BEAM) {
            CurObject = barrel;
            load_own_hit_box();
            kong_contact(0, NULL);
            CurObject = o;
        }
    }
    if (!struck_by(0x18)) return;
    ASSUME(HitsLeft != 0 && HitsLeft <= 10);    /* the first fight tests for 0, this one does not: a hit on the beaten boss would give -1 and wild jumps (docs/things.md, open) */
    play_sound(0x476);
    BossFlags &= ~HURTABLE;
    SuctionTime = GunState = 0;
    u16 stage_now = HitsLeft--;
    if (stage_now == 10) { push_boss(0x20, 0x300); OBJ_STATE(o) = 0x2D; set_animation(OPEN_1); }
    else if (stage_now >= 8) {
        push_boss(0x40, 0x400);
        if (HitsLeft == 7) OBJ_STATE(o) = 0x2F; else BossFlags |= HURTABLE;
        set_animation(OPEN_2);
    } else if (stage_now >= 5) { push_boss(0x20, 0x300); OBJ_STATE(o) = 0x33; set_animation(OPEN_1); }
    else { push_boss(0x40, 0x400); OBJ_STATE(o) = 0x33; set_animation(OPEN_2); }
}
NATIVE(0xB5E019, lab_look_for_contact_2, RTS, 0) { look_for_contact_2(); }

/* ---- the machines of the first fight ---- */

/* $B5DF8E: when there is no barrel the next one is brought. Returns the carry flag, see smoke(). While Barrel is 0 the type of "object 0" is looked at: that is
 * FrameCount; every 65536 frames it is $2C0 for one frame, and then $0C and perhaps $3C are written (bug, probably without effect). */
static bool keep_barrel_1(bool carry)
{
    if ((BossFlags & HURTABLE) && Barrel == 0) {
        bool ready = Holder1 == 0 || (OBJ_5E(held(Holder1)) == 0 && (Holder2 == 0 || OBJ_5E(held(Holder2)) == 0));
        return ready ? bring_barrel(carry) : carry;
    }
    u16 barrel = held(Barrel);
    if (OBJ_TYPE(barrel) != TYPE_BARREL) { carry = OBJ_TYPE(barrel) > TYPE_BARREL; Barrel = 0; return carry; }
    OBJ_AWAY_TIME(barrel) = 0x1010;
    if ((RoomFlags & CURRENT) && OBJ_Y(barrel) > 0x1AD) { OBJ_MESSAGE(barrel) = 0x800; return false; }      /* the lightning on the ground breaks it */
    if (OBJ_CONTACT_WORD(barrel) != 0) return true;
    if (!own_box_touches(barrel, 0x2D)) return false;
    OBJ_MESSAGE(barrel) = 0x800;
    return true;
}
NATIVE(0xB5DF8E, lab_keep_barrel_1, RTS, C) { cpu.c = keep_barrel_1(cpu.c); }

/* $B5E81D: the lightning on the ground: gets brighter; on and off with random times */
static u16 current_step(void) { return b5b(0xED2E + HitsLeft); }
static void set_current_time(u16 record) { CurrentTime = random_between(rec16(record, 8), rec16(record, 10)); }                  /* $B5E911 */
static bool current_on(bool carry)              /* $B5E845 */
{
    u16 light = current_step() + CurrentLight;
    if (!(light & 0xFF00)) { CurrentLight = light; return false; }
    cpu.c = light < CurrentLight;               /* a sound that is not taken leaves the carry flag as it is */
    if (minus(--CrackleWait)) { CrackleWait = random_below(0x1E, cpu.c); cpu.c = 1; play_sound(0x66C); }
    hold_sound(0x56D);
    carry = cpu.c;
    RoomFlags |= CURRENT;
    CurrentLight = 0xFF;
    return carry;
}
static bool current_pause(void)                 /* $B5E898 */
{
    if (--CurrentTime == 0) { Current += 2; CrackleWait = 1; set_current_time(stage()); }
    u16 less = negate(current_step()), light = less + CurrentLight;
    bool carry = light < less;
    CurrentLight = light & 0xFF00 ? 0 : light;
    RoomFlags &= ~CURRENT;
    return carry;
}
static bool run_current(bool carry)
{
    switch (Current) {
    case 0: CurrentLight = 0; RoomFlags &= ~CURRENT; return carry;
    case 2: Current = 10; CrackleWait = 1; return current_on(carry);
    case 10: return current_on(carry);
    case 4: Current += 2; CurrentTime = 1; CrackleWait = 1; return current_pause();
    case 6: return current_pause();
    case 8: {
        if (--CurrentTime == 0) { Current -= 2; set_current_time(stage() + 4); }
        u16 light = current_step() + CurrentLight;
        carry = light < CurrentLight;
        if (light & 0xFF00) {
            cpu.c = carry;
            hold_sound(0x56D);
            carry = cpu.c;
            if (--CrackleWait == 0) { play_sound(0x66C); carry = cpu.c; }
            RoomFlags |= CURRENT;
            light = 0xFF;
        }
        CurrentLight = light;
        return carry;
    }
    default: ASSUME(!"a state of the current: 0, 2, ... 10"); return carry;
    }
}
NATIVE(0xB5E81D, lab_run_current, RTS, C) { RANGES; cpu.c = run_current(cpu.c); }

/* $B5E924: after a hit: smoke, one of three random pictures (list $B5E9A9: picture, palette, least and most frames). The carry flag that goes into the first
 * random number is what the routines before happened to leave. */
static void smoke(bool carry)
{
    u16 o = this_object();
    switch (SmokeState) {
    case 0: return;
    case 2: BlinkTime = 0; animation_if_other(0x2B5); return;
    case 4: SmokeState += 2; cpu.c = carry; play_level_sound(0x3C); play_sound(0x476); carry = cpu.c; break;
    case 6: break;
    default: ASSUME(!"a state of the smoke: 0, 2, 4, 6");
    }
    if (!minus(--BlinkTime)) return;
    OBJ_ANIMATION(o) = 0;
    u16 record = 0xE9A9 + random_below(3, carry) * 8;
    OBJ_FRAME(o) = rec16(record, 0);
    BlinkTime = random_between(rec16(record, 4), rec16(record, 6));
    swap_palette(rec16(record, 2));
}
NATIVE(0xB5E924, lab_smoke, RTS, 0) { smoke(cpu.c); }

static bool move_with_bob(void)                 /* boss_bobs() and $B5C2EC; -> the carry flag of the addition */
{
    u16 o = this_object();
    boss_bobs();
    OBJ_Y(o) += Bob;
    return OBJ_Y(o) < Bob;
}
/* $B5DF7E */
static void run_machines_1(void) { smoke(run_current(keep_barrel_1(move_with_bob()))); }
NATIVE(0xB5DF7E, lab_run_machines_1, RTS, 0) { RANGES; run_machines_1(); }

/* ---- the machines of the second fight ---- */

/* $B5E22C: sucks: SuctionTime frames; it holds the barrel under the opening */
static void run_suction(void)
{
    if (SuctionState == 0) return;
    ASSUME(SuctionState == 2 || SuctionState == 4);
    if (SuctionState == 2) {
        spawn(0x1C6);
        Suction = NewObject;
        SuctionTime = rec16(stage_gun(), 0x10);
        SuctionState = 4;
    }
    if (!minus(--SuctionTime)) { hold_sound(0x46F); return; }
    if (Suction != 0) { remove_object_y(held(Suction)); Suction = 0; }
    if (Barrel == 0 || OBJ_TYPE(held(Barrel)) != 0x4B8) SuctionState = 0;
}
NATIVE(0xB5E22C, lab_run_suction, RTS, 0) { RANGES; run_suction(); }

/* the gun turns: list $B5E4CD: up to which X it shoots with this picture, the picture, where the shot comes out */
enum { AIMS = 0xE4CD, AIM_SIZE = 6, AIM_COUNT = 4 };
static u16 aim_record(void) { u16 r = AIMS; while (GunTo >= b5w(r)) { r += AIM_SIZE; ASSUME(r < AIMS + AIM_COUNT * AIM_SIZE); } return r; }    /* $B5E3B8 */
static void gun_shoots(void)                    /* $B5E32A */
{
    u16 record = stage_gun();
    if (!minus(--GunWait)) {
        if (rec16(record, 4) >> 1 == GunWait) {  /* halfway to the next shot it turns */
            u16 aim = aim_record();
            OBJ_FRAME(held(Gun)) = b5w(aim + 2);
            GunFrom = b5w(aim + 4);
        }
        return;
    }
    spawn(0x1C2);
    play_sound(0x60C);
    u16 shot = NewObject;
    OBJ_X(shot) = GunFrom;
    OBJ_66(shot) = rec16(record, 10);
    OBJ_6A(shot) = rec16(record, 12);
    OBJ_ANIM_SPEED(shot) = hw_divide(0x1D00, rec16(record, 12), NULL);
    OBJ_62(shot) = GunTo;
    if (--GunShots == 0) {                      /* and back the other way */
        GunStep = -GunStep;
        if (--GunRounds == 0) { GunState = 0; return; }
        GunShots = rec16(record, 2) - 1;
    }
    GunTo += GunStep;
    GunWait = rec16(record, 4);
}
static void run_gun(void);
static void gun_turns(void)                     /* $B5E2DF */
{
    u16 gun = held(Gun), aim = aim_record(), wanted = b5w(aim + 2);
    if (wanted == OBJ_FRAME(gun)) { GunFrom = b5w(aim + 4); GunState = 4; gun_shoots(); return; }
    Tmp1A = wanted >= OBJ_FRAME(gun) ? AIM_SIZE : -AIM_SIZE;
    u16 now = AIMS + 2;
    while (b5w(now) != OBJ_FRAME(gun)) { now += AIM_SIZE; ASSUME(now < AIMS + AIM_COUNT * AIM_SIZE); }
    OBJ_FRAME(gun) = b5w(now + Tmp1A);
    GunWait = 10;
    GunState++;
    run_gun();
}
static void run_gun(void)                       /* $B5E27E */
{
    switch (GunState) {
    case 0: return;
    case 1: {
        u16 record = stage_gun();
        GunRounds = rec16(record, 0);
        W8(0x1BE1) = rec8(record, 2);
        GunStep = hw_divide(rec16(record, 8) - rec16(record, 6), rec8(record, 2) - 1, NULL);
        if (OBJ_X(held(ActiveKong)) <= 0x200) { GunStep = -GunStep; GunTo = rec16(record, 8); } else GunTo = rec16(record, 6);
        GunWait = rec16(record, 14);
        GunState++;
        gun_turns();
        return;
    }
    case 2: gun_turns(); return;
    case 3: if (--GunWait == 0) GunState--; return;
    case 4: gun_shoots(); return;
    default: ASSUME(!"a state of the gun: 0-4");
    }
}
NATIVE(0xB5E27E, lab_run_gun, RTS, 0) { RANGES; run_gun(); }

/* $B5E40B, also for other banks (jump list) */
static void set_barrel_wait(void) { BarrelWait = b5w(0xE4B7 + HitsLeft * 2); }
NATIVE(0xB5E40B, lab_set_barrel_wait, RTL, 0) { RANGES; set_barrel_wait(); }

/* $B5E3D0 */
static void keep_barrel_2(void)
{
    if (BossFlags & HURTABLE) {
        if (!minus(--BarrelWait)) return;
        BarrelWait++;
        if (Barrel == 0) { if (RoomFlags & BEAM) BarrelWait = 5; else bring_barrel(false); return; }
        if (OBJ_TYPE(held(Barrel)) != TYPE_BARREL_2) { Barrel = 0; set_barrel_wait(); return; }
    }
    u16 barrel = held(Barrel);
    if (barrel == 0) return;
    OBJ_AWAY_TIME(barrel) = 0x1010;
    if (OBJ_Y(barrel) < 0x142 && (u16)(OBJ_X(barrel) - 0x1E1) < 0x3E) {        /* under the opening */
        put_priority(barrel, 0x2000);
        if (Suction != 0) {
            if (OBJ_Y(barrel) < 0x120) {        /* it is sucked in: a new one flies at the boss (probably) */
                if (barrel == W16(0x186B)) return;                             /* a Kong holds it */
                remove_object_y(barrel);
                Barrel = 0;
                BossFlags &= ~HURTABLE;
                spawn(0x1CA);
                Barrel = NewObject;
                return;
            }
            if (OBJ_Y(barrel) < 0x130) {
                OBJ_XSPEED(barrel) = 0;
                if (OBJ_YSPEED(barrel) >= 0xFE80) OBJ_YSPEED(barrel) = 0xFE80;
            }
        }
    } else put_priority(barrel, 0x3000);
    if (OBJ_STATE(held(Jet)) == 4 || OBJ_COLLIDES(barrel) == 0 || !own_box_touches(barrel, 0x2D) || OBJ_STATE(barrel) == 0) return;
    OBJ_MESSAGE(barrel) = 0x800;
    OBJ_COLLIDES(barrel) = 0;
}
NATIVE(0xB5E3D0, lab_keep_barrel_2, RTS, 0) { RANGES; keep_barrel_2(); }

/* $B5E4E5: the columns of lightning at both sides */
static void show_columns(u16 visible) { OBJ_VISIBLE(held(Lightning1)) = visible; OBJ_VISIBLE(held(Lightning2)) = visible; }
static u16 column_step(void) { return mem8(0xB5E57D + HitsLeft); }     /* not b5b(): a boss hit once more when he is beaten has -1, and the original then reads in bank $B6 */
static void run_columns(void)
{
    ASSUME(ColumnState <= 6 && !(ColumnState & 1));
    if (ColumnState == 0) { CurrentLight = 0; RoomFlags &= ~COLUMNS; show_columns(HIDDEN); return; }
    if (ColumnState == 6) {
        RoomFlags &= ~COLUMNS;
        Tmp1A = column_step();
        u16 light = CurrentLight - Tmp1A;
        if (minus(light)) { ColumnState = 0; light = 0; }
        CurrentLight = light;
        return;
    }
    if (ColumnState == 2) { ColumnState = 4; CrackleWait = 1; show_columns(0); }
    u16 light = column_step() + CurrentLight;
    if (light & 0xFF00) {
        if (minus(--CrackleWait)) { CrackleWait = random_below(0x1E, light < CurrentLight); play_sound(0x663); }
        hold_sound(0x56E);
        RoomFlags |= COLUMNS;
        light = 0xFF;
    }
    CurrentLight = light;
}
NATIVE(0xB5E4E5, lab_run_columns, RTS, 0) { RANGES; run_columns(); }

/* ---- the beam that goes through the room ---- */

/* $B5E689: from the right or from the left; -> the numbers of the stage */
static u16 start_beam(bool from_right)
{
    if (from_right) RoomFlags |= FROM_RIGHT; else RoomFlags &= ~FROM_RIGHT;
    W16(0xA256) = from_right ? 1 : 2;
    BeamGoal = from_right ? 0x120 : 0x2D0;
    u16 record = stage_beam();
    W16(0x1BF5) = rec8(record, 1);
    Current = 2;
    return record;
}
NATIVE(0xB5E689, lab_start_beam, RTS, Y) { RANGES; cpu.y = start_beam(cpu.c); }

/* $B5E6C2: Tmp1C = its front, Tmp1A 14 pixels behind; when it meets the barrel it takes it along, or breaks it when the Kong does not hold it... (probably) */
static void beam_meets_barrel(void)
{
    bool from_right = RoomFlags & FROM_RIGHT;
    if (BeamMark1 != 0 && (from_right ? BeamLeft : BeamRight) == BeamGoal) { u16 mark = held(BeamMark1); BeamMark1 = 0; remove_object_y(mark); }
    u16 barrel = held(Barrel);
    if (barrel != 0 && OBJ_ANIMATION(barrel) == IN_BEAM) {
        Tmp1C = OBJ_X(barrel);
        Tmp1A = from_right ? Tmp1C - 14 : Tmp1C + 14;
    } else {
        Tmp1C = from_right ? BeamLeft : BeamRight;                             /* $B5E7AB */
        Tmp1A = from_right ? Tmp1C - 14 : Tmp1C + 14;
        if (barrel == 0) return;
    }
    NewObject = barrel;
    if (from_right != (Tmp1A < OBJ_X(barrel))) return;
    if (barrel == W16(0x186B)) ask_kong_23();
    if (OBJ_STATE(barrel) == 0) {
        BeamGoal = Tmp1C;
        OBJ_ATTR(barrel) = merge(OBJ_ATTR(barrel), from_right ? 0 : ATTR_FLIP_X, ATTR_FLIP_X);
        hold_sound(0x46B);
        hold_sound(0x66C);
        if (OBJ_ANIMATION(barrel) == IN_BEAM) return;
        set_animation_of_new(IN_BEAM);
        OBJ_COLLIDES(barrel) = 0;
        give_palette(barrel, 0x42);
    } else {
        if (OBJ_COLLIDES(barrel) == 0) return;
        OBJ_MESSAGE(barrel) = 0x800;
        OBJ_COLLIDES(barrel) = 0;
        BeamGoal = from_right ? 0x120 : 0x2D0;
        if (OBJ_ANIMATION(barrel) == 0x165) return;
        set_animation_of_new(0x165);
        give_palette(barrel, 0x1D);
    }
}
NATIVE(0xB5E6C2, lab_beam_meets_barrel, RTS, 0) { beam_meets_barrel(); }

static void next_beam(void)                     /* $B5E677 */
{
    u16 record = start_beam(random_below(2, false) & 1);
    CurrentTime = rec16(record, 4);
}
static void run_beam(void)                      /* $B5E588 */
{
    switch (Current) {
    case 0: return;
    case 1:
        CurrentTime = 1;
        GunShots = rec8(start_beam(Barrel != 0 && OBJ_X(held(Barrel)) >= 0x200), 0);
        return;
    case 2:
        if (--CurrentTime != 0) return;
        RoomFlags |= 2;
        CurrentTime = rec16(stage_beam(), 2);
        Current++;
        spawn(0x1E4);
        BeamMark1 = NewObject;
        return;
    case 3:
        beam_meets_barrel();
        if (--CurrentTime != 0) return;
        RoomFlags &= ~2;
        Current++;
        spawn(0x1E6);
        BeamMark2 = NewObject;
        return;
    case 4: {
        beam_meets_barrel();
        if (RoomFlags & BEAM) return;           /* it is not out yet */
        W16(0xA256) = 0;
        if (BeamMark2 != 0) { u16 mark = held(BeamMark2); BeamMark2 = 0; remove_object_y(mark); }
        if (Barrel != 0) {
            u16 barrel = NewObject = held(Barrel);
            if (OBJ_ANIMATION(barrel) == IN_BEAM) {
                set_animation_of_new(0x164);
                OBJ_COLLIDES(barrel) = 1;
                give_palette(barrel, 0x1D);
            }
        }
        u16 record = stage_beam();
        if (--GunShots != 0) { next_beam(); return; }
        GunShots = rec8(record, 0);
        CurrentTime = rec16(record, 6);
        ColumnState = 6;
        Current++;
        return;
    }
    case 5:
        if (--CurrentTime != 0) return;
        Current++;
        ColumnState = 2;
        BossFlags |= HURTABLE;
        return;
    case 6: next_beam(); return;
    default: ASSUME(!"a state of the beam: 0-6");
    }
}
NATIVE(0xB5E588, lab_run_beam, RTS, 0) { RANGES; run_beam(); }

/* $B5E7CC: the ground moves the Kong to and fro (probably) */
static void run_belt(void)
{
    switch (BeltState) {
    case 0: return;
    case 1: {
        u16 record = stage_belt();
        BeltSpeed = BossFlags & SIDE ? rec16(record, 0) : negate(rec16(record, 0));
        BeltTime = rec16(record, 2);
        BeltState++;
        return;
    }
    case 2:
        if (!minus(--BeltTime)) return;
        BeltSpeed = -BeltSpeed;
        BeltTime = rec16(stage_belt(), 2);
        return;
    case 3: BeltSpeed = BeltState = 0; return;
    default: ASSUME(!"a state of the belt: 0-3");
    }
}
NATIVE(0xB5E7CC, lab_run_belt, RTS, 0) { RANGES; run_belt(); }

/* $B5E210 */
static void run_machines_2(void)
{
    move_with_bob();
    run_gun();
    run_suction();
    keep_barrel_2();
    run_columns();
    run_beam();
    run_belt();
    smoke(false);                               /* run_belt() always leaves the carry flag clear */
}
NATIVE(0xB5E210, lab_run_machines_2, RTS, 0) { RANGES; run_machines_2(); }

/* ---- how nearly all states end: $B5D39E and $B5D838 ---- */

static void end_frame_2(void)
{
    look_for_contact_2();
    approach_x_target(TurnRate);
    run_movement();
    run_machines_2();
    if (OBJ_ANIMATION(this_object()) != 0) animate();
}
static void end_frame(void)                     /* $B5D394 */
{
    if (!FIRST_FIGHT) { end_frame_2(); return; }
    look_for_contact_1();
    if (TurnRate != 0) approach_x_target(TurnRate);
    run_movement();
    run_machines_1();
    if (OBJ_ANIMATION(this_object()) != 0) animate();
}
static void follow_and_end(void) { run_machines_1(); animate_and_end(); }                      /* $B5DB16 */

/* ---- the first fight ---- */

/* the states that wait for an animation have the state after it in their high byte: the animation's last command exchanges them (probably) */
static void do_when_ready(u16 routine, u16 then, u16 animation) { WhenReady = routine; OBJ_STATE(this_object()) = then << 8 | 4; set_animation(animation); }
static void start_swing(u16 way, u16 record) { SWING_WAY(this_object()) = way; boss_begin_swing(record); }
static void set_state(u16 state) { OBJ_STATE(this_object()) = state; }

static void flies_between(void)                 /* $B5D51E, state $12 */
{
    u16 o = this_object();
    if (SWING_WAY(o) != 0 && boss_swings()) SWING_WAY(o) = 0;
    turn_at_ends();
    end_frame();
}
static void flies_home(void)                    /* $B5D612, state $1A */
{
    if (!still_moving()) do_when_ready(0xEA3B, 0x1B, 0x2B7);
    end_frame();
}
static void swoops_at_first(void);              /* $B5D87B */
static void begins_with_gun(void);              /* $B5D81D */
static void begins_with_beam(void);             /* $B5DA70 */
static void begins_with_belt(void);             /* $B5DAA6 */

static void choose_next_1(void)                 /* table $B5ED62 */
{
    u16 o = this_object();
    switch (HitsLeft) {
    case 9: {
        bool known = W16(0x05B7) != 0 || OBJ_FRAME(o) == 0x3804;
        set_state(known ? 0x45 : 0x44);
        set_animation(known ? 0x2CE : 0x2CD);
        break;
    }
    case 8: set_state(0x0B); set_animation(0x2B0); break;
    case 7: set_state(0x0D); break;
    case 6:
        start_swing(1, stage());
        BossFlags |= HURTABLE;
        set_state(0x12);
        set_course_of_stage();
        TurnRate = rec16(stage(), 5);
        end_smoking();
        set_animation(0x2B6);
        break;
    case 5:
        start_swing(1, 0xEECF);
        TurnRate = 5;
        OBJ_XTARGET(o) = 0xFE00;
        OBJ_5E(o) = 0x158;
        set_state(0x17);
        end_smoking();
        set_animation(0x2B6);
        break;
    case 4:
        end_smoking();
        start_swing(1, 0xEEDA);
        BossFlags |= HURTABLE;
        set_course(stage());
        set_state(0x12);
        set_animation(0x2B6);
        break;
    case 3:
        set_animation(0x2B6);
        end_smoking();
        start_swing(1, 0xEEDD);
        head_for_middle(0x100);
        OBJ_5E(o) = 0x200;
        TurnRate = 5;
        set_state(0x1A);
        flies_home();
        return;
    case 2: case 1:
        end_smoking();
        start_swing(1, stage() + 14);
        set_course(stage());
        Timer = rec16(stage(), 0x13);
        set_state(0x1F);
        set_animation(0x2B6);
        BossFlags |= HURTABLE;
        break;
    case 0:
        set_state(0x20);
        Current = 0;
        set_state_of(Holder1, 5);
        set_state_of(Holder2, 5);
        break;
    default: ASSUME(!"stages 0-9: whoever counts down has at least 1 left, the fight is over at 0");
    }
    end_frame();
}
static void choose_next_2(void)                 /* table $B5ED49 */
{
    u16 o = this_object();
    switch (HitsLeft) {
    case 10:
        set_state(0x25);
        BarrelWait = 250;
        set_course(stage());
        OBJ_5E(o) = 0x1F0;
        SWING_WAY(o) = 0;
        go_behind();
        BringBarrel = 0xEB93;
        JetPicture = 2;
        end_frame_2();
        break;
    case 9: set_state(0x29); BringBarrel = 0xEBC2; swoops_at_first(); break;
    case 7: BringBarrel = 0xEB93; set_state(0x26); begins_with_gun(); break;
    case 6: set_state(0x26); gun_and_columns(); begins_with_gun(); break;
    case 5: BringBarrel = 0xEB93; set_state(0x34); end_frame_2(); break;
    case 4: BringBarrel = 0xEBC2; set_state(0x35); BeltState = 3; end_frame_2(); break;
    case 3: case 1: BringBarrel = 0xEBC2; set_state(0x3A); begins_with_beam(); break;
    case 2: BringBarrel = 0xEBC2; set_state(0x3C); begins_with_belt(); break;
    case 0: Current = 0; ColumnState = 6; BeltState = 3; set_state(0x4A); end_frame(); break;
    default: ASSUME(!"stage 8 does not come here: its table entry is 0");
    }
}
static void choose_next(void) { if (FIRST_FIGHT) choose_next_1(); else choose_next_2(); }      /* $B5ED38 */

/* $B5D300 */
static void make_jet(void)
{
    u16 o = LabBoss = this_object();
    OBJ_STATE(o)++;
    spawn(0x190);
    Jet = NewObject;
    clear_boss_flags();
}
static void make_lightning(u16 number, u16 hidden)
{
    spawn(number);
    Lightning1 = NewObject;
    u16 attr = OBJ_ATTR(Lightning1);
    spawn_hidden(hidden);
    Lightning2 = NewObject;
    OBJ_ATTR(Lightning2) = attr;
}
static void first_begins(void)                  /* $B5D2BB, state 0 */
{
    HitsLeft = 9;
    make_jet();
    Barrel = 0;
    make_lightning(0x1A2, 0x1B2);
    spawn_no_slot(0x1A8); W16(0x1C11) = NewObject;
    spawn_no_slot(0x1AA); W16(0x1C13) = NewObject;
    choose_next();
}
static void slows_after_swing(void)             /* $B5D319, state 3 */
{
    u16 o = this_object();
    if (SWING_WAY(o) != 0) {
        if (!boss_swings()) { end_frame(); return; }
        boss_push_after_up();
        SWING_WAY(o) = 0;
    }
    if (size_of(OBJ_XSPEED(o)) < 0x30) { OBJ_XSPEED(o) = 0; OBJ_STATE(o)++; set_animation(0x2A6); }
    end_frame();
}
static void presses_button(void) { OBJ_STATE(this_object())--; when_ready(); play_sound(0x678); end_frame(); }                 /* $B5D348, state 5 */
static void first_starts(void)                  /* $B5D35B, state 6 */
{
    start_swing(1, 0xED99);
    WhenReady = 0xE9C1;
    set_state(0x703);
    set_animation(0x2A7);
    end_frame();
}
static void is_thrown(void)                     /* $B5D3BE, state 9 */
{
    u16 o = this_object();
    if (bounces_off_wall()) set_animation(0x2AC);
    else if (--Timer == 0) set_animation(0x2AE);
    else { end_frame(); return; }
    TurnRate = 5;
    OBJ_STATE(o)++;
    u16 speed = rec16(stage(), 0x10);
    OBJ_XTARGET(o) = minus(OBJ_XSPEED(o)) ? negate(speed) : speed;
    OBJ_MOVEMENT(o) = 1;
    end_frame();
}
static void bounces_about(void)                 /* $B5D3FD, state 10 */
{
    u16 o = this_object(), record = stage();
    if (OBJ_Y(o) >= 0x1D2) OBJ_YSPEED(o) = -random_between(rec16(record, 0x14), rec16(record, 0x16));
    OBJ_YSPEED(o) += rec16(record, 0x12);
    if (bounces_off_wall()) { Bounces--; set_animation(0x2AF); }
    if (Bounces == 0 && !minus((OBJ_X(o) - 0x200) ^ OBJ_XSPEED(o))) { HitsLeft--; choose_next(); return; }
    end_frame();
}
static void rests_then_rises(void)              /* $B5D44E, state 11 */
{
    if (!comes_to_rest()) {
        if (prepare_swing_to(rec16(stage(), 8))) { boss_begin_swing(0x1C15); set_state(12); } else set_state(7);
    }
    end_frame();
}
static void rises(void) { if (swing_ended()) set_state(7); end_frame(); }                      /* $B5D473, state 12 */
static void rests_then_calls(void)              /* $B5D486, state 13 */
{
    u16 o = this_object();
    if (!comes_to_rest()) {
        WhenReady = 0xE9F5;
        set_state(0xE04);
        SWING_WAY(o) = 0;
        set_animation(((OBJ_X(o) - 0x200) ^ OBJ_ATTR(o)) & 0x4000 ? 0x2B2 : 0x2B1);
    }
    end_frame();
}
static void goes_up_to_middle(void)             /* $B5D4D8, state 15 */
{
    if (!still_moving()) { OBJ_STATE(this_object())++; Timer = 50; set_animation(0x2B3); }
    end_frame();
}
static void starts_to_middle(void)              /* $B5D4B1, state 14 */
{
    u16 record = stage();
    head_for_middle(rec16(record, 0));
    TurnRate = rec16(record, 5);
    prepare_swing_to(rec16(record, 3));
    boss_begin_swing(0x1C15);
    set_state(15);
    OBJ_5E(this_object()) = 0x200;
    goes_up_to_middle();
}
static void waits_16(void) { if (--Timer == 0) { OBJ_STATE(this_object())++; Timer = 50; Current = 2; } end_frame(); }         /* $B5D4F0 */
static void waits_17(void)                      /* $B5D507 */
{
    if (--Timer == 0) { set_course_of_stage(); OBJ_STATE(this_object())++; SWING_WAY(this_object()) = 0; set_animation(0x2A9); }
    end_frame();
}
static void hangs_after_hit(void)               /* $B5D532, states $13 and $1C */
{
    u16 o = this_object();
    if (--Timer == 0) { OBJ_STATE(o)++; OBJ_MOVEMENT(o)--; set_animation(0x2AE); }
    end_frame();
}
static void falls_faster(void) { OBJ_YSPEED(this_object()) += 10; limit_y_speed(0x500); }
static void falls_into_current(void)            /* $B5D546, state $14 */
{
    u16 o = this_object();
    if (OBJ_Y(o) >= 0x1B2) { tremble(true); if (SmokeState == 0) SmokeState = 2; }
    if (OBJ_Y(o) >= 0x1D2) { SmokeState = 4; OBJ_STATE(o)++; Timer = 5; OBJ_YSPEED(o) = 0; }
    else falls_faster();
    end_frame();
}
static void lies_in_current(bool carry)         /* $B5D587, state $15 */
{
    u16 o = this_object();
    if (--Timer == 0) { OBJ_YSPEED(o) = 0xFFA0; OBJ_MOVEMENT(o) = 3; OBJ_STATE(o)++; }
    tremble(carry);
    end_frame();
}
static void rises_from_current(void)            /* $B5D59F, state $16 */
{
    u16 o = this_object();
    if (OBJ_Y(o) < 0x1B2) { OBJ_58(o) = 0; HitsLeft--; choose_next(); return; }
    tremble(true);
    end_frame();
}
static void flies_to_left(void)                 /* $B5D5B5, state $17 */
{
    u16 o = this_object();
    if (!still_moving()) {
        OBJ_XTARGET(o) = 0x180;
        SWING_WAY(o)++;
        boss_begin_swing(0xEED2);
        set_state(0x18);
        OBJ_5E(o) = 0x260;
    }
    end_frame();
}
static void flies_to_right(void) { if (!still_moving()) do_when_ready(0xEA0F, 0x19, 0x2B7); end_frame(); }                     /* $B5D5D5, state $18 */
static void goes_down_again(u16 record)         /* $B5D5F0, $B5D62C, states $19 and $1B */
{
    start_swing(0xFFFF, record);
    set_course(stage());
    set_state(0x12);
    set_animation(0x2A9);
    end_frame();
}
static void falls_and_bounces(void)             /* $B5D654, state $1D */
{
    u16 o = this_object();
    if (OBJ_Y(o) >= 0x1B2) {
        if (RoomFlags & CURRENT) {
            tremble(true);
            if (SmokeState == 0) { BlinkTime = 0; SmokeState = 4; CurrentTime = 60; }
        }
        if (OBJ_Y(o) >= 0x1D2) {
            if (SmokeState != 0) { OBJ_STATE(o)++; OBJ_YSPEED(o) = 0; end_frame(); return; }
            OBJ_YSPEED(o) = 0xFE80;
        }
    }
    falls_faster();
    end_frame();
}
static void lies_until_current_ends(bool carry) /* $B5D6A4, state $1E */
{
    tremble(carry);
    if (!(RoomFlags & CURRENT)) { HitsLeft--; choose_next(); return; }
    end_frame();
}
static void waits_then_flies(void)              /* $B5D6B9, state $1F */
{
    u16 o = this_object();
    if (--Timer == 0) { OBJ_XTARGET(o) = toward(o, rec16(stage(), 0x15)); set_state(0x12); }
    flies_between();
}
static void first_is_beaten(void)               /* $B5D6D8, state $20 */
{
    u16 o = this_object();
    OBJ_MOVEMENT(o) = 0x1A;
    OBJ_62(o) = IS_LEFT(o) ? 0x210 : 0x1FE;
    OBJ_64(o) = 0xD5;
    OBJ_66(o) = 0x3C;
    OBJ_6A(o) = 0x46;
    OBJ_XTARGET(o) = 0;
    TurnRate = 0;
    set_state(0x3E);
    end_smoking();
    set_animation(0x2B6);
    end_frame();
}
static void waits_33(void)                      /* $B5D710 */
{
    u16 o = this_object();
    if (--OBJ_5C(o) == 0) { OBJ_STATE(o)++; set_animation(0x2BA); }
    end_frame();
}
static void comes_in(void)                      /* $B5D747, state $3F */
{
    u16 o = this_object();
    if (W16(0xA168) != 0) return;
    if (run_movement()) {
        play_sound(0x638);
        put_priority(o, 0x3000);
        RoomFlags = 0x11;
        OBJ_XSPEED(o) = OBJ_YSPEED(o) = 0;
        OBJ_MOVEMENT(o) = 0;
        OBJ_STATE(o)++;
        OBJ_5C(o) = spawn_counter(3);
    }
    follow_and_end();
}
static void starts_coming_in(void)              /* $B5D721, state $23 */
{
    u16 o = this_object();
    OBJ_62(o) = 0x254;
    OBJ_64(o) = 0x1D2;
    OBJ_66(o) = 0x35;
    OBJ_6A(o) = 0x1E;
    OBJ_MOVEMENT(o) = 0x1A;
    set_state(0x3F);
    W16(0xA168) = 1;
    comes_in();
}
static bool counter_is_gone(void)
{
    if (OBJ_TYPE(held(OBJ_5C(this_object()))) != 0) return false;
    return true;
}
static void waits_64(void)                      /* $B5D781, state $40 */
{
    if (counter_is_gone()) { set_state(0); W16(0x194F) |= 1; }
    end_frame();
}
static void leaves_picture(void)                /* $B5DADB, state $3E */
{
    u16 o = this_object();
    if (run_movement()) {
        RoomFlags = 0;
        put_priority(o, 0x2000);
        OBJ_ORDER(o) = 0xC0;
        OBJ_XSPEED(o) = 0;
        OBJ_MOVEMENT(o) = 4;
        set_state(0x46);
        remove_object_y(held(Lightning1));
        OBJ_TYPE(held(Lightning2)) = 0;
        set_state_of(BossObject, 0x14);
        set_animation(0x2CF);
    }
    follow_and_end();
}
static void falls_behind(void)                  /* $B5DB1C, state $46 */
{
    u16 o = this_object();
    run_movement();
    if (OBJ_Y(o) >= 0x1B0) { OBJ_STATE(o)++; W16(0xA15E) = 2; play_sound(0x60C); }
    follow_and_end();
}
static u16 spawn_splinter(u16 number, u16 x) { spawn_no_slot(number); OBJ_X(NewObject) = x; return NewObject; }                /* $B5DC12 */
static void crashes(void)                       /* $B5DB3A, state $47 */
{
    run_movement();
    OBJ_STATE(this_object())++;
    spawn_splinter(0x16, 0x1EE);
    spawn_splinter(0x18, 0x1FD);
    spawn_splinter(0x1A, 0x207);
    spawn_splinter(0x1C, 0x20D);
    u16 s = spawn_splinter(0x16, 0x1F3); OBJ_YSPEED(s) = 0xFBC0; OBJ_XSPEED(s) = 0xFF80; turn_x(s);
    s = spawn_splinter(0x18, 0x20A);     OBJ_YSPEED(s) = 0xFB00; turn_x(s);
    s = spawn_splinter(0x1A, 0x200);     OBJ_YSPEED(s) = 0xFB80; turn_y(s); turn_x(s);
    s = spawn_splinter(0x1C, 0x1F2);     OBJ_YSPEED(s) = 0xFC80; turn_y(s);
    follow_and_end();
}
static void leaves_prize(void)                  /* $B5DBB3, state $48 */
{
    u16 o = this_object();
    run_movement();
    if (OBJ_Y(o) >= 0x200) {
        play_sound(0x775);
        remove_object_y(held(Jet));
        OBJ_STATE(o)++;
        OBJ_VISIBLE(o) = HIDDEN;
        W16(0xA16A) = 2;
        spawn_level_prize_slot(0x1B4);
        u16 prize = NewObject;
        OBJ_X(prize) = 0x200;
        OBJ_Y(prize) = 0x19C;
        OBJ_62(prize) = 0x200;
        OBJ_64(prize) = 0x1D2;
    }
    follow_and_end();
}
static void waits_for_kong(void)                /* $B5DBF9, state $49: then the machine of $B5BAA9 takes the Kong along (probably) */
{
    original(0xB880B4, RTL);
    if (!cpu.c || !minus(W16(0x194F))) return;
    set_state_of(BossObject, 0x25);
    remove_and_end();
}

/* ---- the second fight ---- */

static void second_begins(void)                 /* $B5D793, state $24 */
{
    u16 o = this_object();
    HitsLeft = 10;
    make_jet();
    make_lightning(0x1E8, 0x1EA);
    spawn(0x1C8);
    Gun = NewObject;
    RoomFlags |= 0x10;
    u16 counter = OBJ_5C(o) = spawn_counter(4);
    if (W16(0x05B7) != 0) remove_object_y(counter);
    set_state(0x41);
    go_behind();
    spawn_by_kind(OBJ_GROUND_Y(o));
    OBJ_X(NewObject) = 0x200;
    OBJ_Y(NewObject) = 0x1C0;
    end_frame_2();
}
static void waits_for_counter(void)             /* $B5DC1D, state $41 */
{
    if (!counter_is_gone()) { end_frame_2(); return; }
    W16(0x194F) |= 1;
    choose_next();
}
static void second_flies_to_button(void) { if (!still_moving()) do_when_ready(0xEA60, 0x26, 0x2BD); end_frame_2(); }           /* $B5D802, state $25 */
static void begins_with_gun(void)               /* state $26 */
{
    if (OBJ_ANIMATION(this_object()) != OPEN_1) { set_course(stage()); set_state(0x27); set_animation(0x2BE); }
    end_frame_2();
}
static void while_gun_shoots(void)              /* $B5D856, state $27 */
{
    if (GunState == 0) { SuctionState = 2; ColumnState = 6; OBJ_STATE(this_object())++; }
    flies_between();
}
static void while_suction_runs(void)            /* $B5D86D, state $28 */
{
    if (SuctionState == 0) { OBJ_STATE(this_object())--; gun_and_columns(); }
    flies_between();
}
static void swoops_at_first(void)               /* state $29 */
{
    if (!comes_to_rest() && OBJ_ANIMATION(this_object()) != OPEN_1) { OBJ_STATE(this_object())++; go_to_middle(0x100, 0x2C5); }
    end_frame_2();
}
static void near_middle(u16 distance_max, u16 record, u16 state, u16 jet_picture)
{
    if (slow_at_middle() < distance_max) {
        start_swing(1, record);
        set_state(state);
        if (jet_picture) JetPicture = jet_picture;
    }
    end_frame_2();
}
static void stop_x(void) { u16 o = this_object(); OBJ_XSPEED(o) = OBJ_XTARGET(o) = 0; }
/* the middle states of going up through the opening and coming out before or behind it */
static void changes_to_front(u16 record, u16 state)                            /* $B5D8AE, $B5DA1D, states $2B and $38 */
{
    slow_at_middle();
    if (swing_ended()) {
        stop_x();
        boss_begin_swing(record);
        set_state(state);
        go_before();
        set_animation(0x2A9);
        JetPicture = 2;
    }
    priority_by_height();
    end_frame_2();
}
static void comes_down_swooping(void)           /* $B5D8DE, state $2C */
{
    if (swing_ended()) { OBJ_STATE(this_object()) += 2; begin_swooping(); BossFlags |= HURTABLE; }
    priority_by_height();
    end_frame_2();
}
static void rests_then_goes_back(u16 speed, u16 state)                         /* $B5D90B, $B5DC2F, states $2F and $4A */
{
    if (!comes_to_rest() && OBJ_ANIMATION(this_object()) != OPEN_2) { if (state == 0x30) OBJ_STATE(CurObject)++; else set_state(state); go_to_middle(speed, 0x2C7); }
    end_frame_2();
}
static void changes_to_back(void)               /* $B5D952, state $31 */
{
    slow_at_middle();
    if (swing_ended()) {
        stop_x();
        boss_begin_swing(0xECEB);
        set_state(0x32);
        go_behind();
        set_animation(0x2BE);
        JetPicture = 1;
    }
    priority_by_height();
    end_frame_2();
}
static void comes_down_behind(void)             /* $B5D982, state $32 */
{
    if (swing_ended()) { do_when_ready(0xEA60, 0x2D, 0x2BD); JetPicture = 2; BossFlags |= HURTABLE; }
    priority_by_height();
    end_frame_2();
}
static void rests_then_next(void) { if (comes_to_rest()) end_frame_2(); else choose_next(); }                                  /* $B5D9AE, state $33 */
static void presses_for_belt(void)              /* $B5D9B9, state $34 */
{
    if (OBJ_ANIMATION(this_object()) != OPEN_1) do_when_ready(0xEA73, 0x26, 0x2C8);
    end_frame_2();
}
static void presses_for_columns(void)           /* $B5D9D6, state $35 */
{
    if (!comes_to_rest() && OBJ_ANIMATION(this_object()) != OPEN_1) do_when_ready(0xEA8C, 0x36, 0x2C8);
    end_frame_2();
}
static void comes_down_for_beam(void)           /* $B5DA4D, state $39 */
{
    if (swing_ended()) do_when_ready(0xEA93, 0x3A, 0x2B7);
    priority_by_height();
    end_frame_2();
}
static void begins_with_beam(void)              /* state $3A */
{
    if (OBJ_ANIMATION(this_object()) != OPEN_2) { set_course(stage()); OBJ_STATE(this_object())++; animation_if_other(0x2A9); }
    end_frame_2();
}
static void while_beam_runs(void) { if (Current == 5) { ColumnState = 6; set_state(0x3D); } flies_between(); }                 /* $B5DA8F, state $3B */
static void begins_with_belt(void)              /* state $3C */
{
    if (OBJ_ANIMATION(this_object()) != OPEN_2) do_when_ready(0xEAA0, 0x3A, 0x2A6);
    end_frame_2();
}
static void between_beams(void) { if (Current != 5) { set_state(0x3B); BossFlags |= HURTABLE; } flies_between(); }             /* $B5DAC4, state $3D */
static void second_goes_down(void)              /* $B5EF7D, state $43 */
{
    u16 o = this_object();
    slow_at_middle();
    if (swing_ended()) {
        stop_x();
        boss_begin_swing(0xECEB);
        set_state(0x4B);
        OBJ_YSPEED(o) = 0x100;
        OBJ_MOVEMENT(o) = 4;
        go_behind();
        set_animation(0x2D1);
        OBJ_VISIBLE(held(Jet)) = HIDDEN;
        JetPicture = 1;
    }
    priority_by_height();
    end_frame_2();
}
static void second_is_beaten(void)              /* $B5DC8C, state $4C */
{
    W16(0xA210) = 10;
    if (!minus(Timer) && --Timer == 0) {
        spawn_level_prize_slot(0x1DE);
        u16 prize = NewObject;
        OBJ_X(prize) = 0x200;
        OBJ_Y(prize) = 0x116;
        OBJ_66(prize) = 0x1E;
        OBJ_6A(prize) = 0x28;
        OBJ_62(prize) = 0x200;
        OBJ_64(prize) = 0x1C0;
    }
    end_frame_2();
}
static void second_falls(void)                  /* $B5DC5D, state $4B */
{
    u16 o = this_object();
    if (OBJ_Y(o) >= 0x14C) {
        OBJ_STATE(o)++;
        OBJ_MOVEMENT(o) = 0;
        push_boss(0x100, 0x400);
        W16(0xA20E) = 0xFF80;
        JetPicture = 2;
        Timer = 60;
        set_animation(0x2CB);
    }
    second_is_beaten();
}

static void lab_state(u16 state, bool carry)
{
    switch (state) {
    case 0x00: first_begins(); break;
    case 0x02: case 0x04: case 0x22: case 0x44: end_frame(); break;
    case 0x03: slows_after_swing(); break;
    case 0x05: presses_button(); break;
    case 0x06: first_starts(); break;
    case 0x07: OBJ_STATE(this_object())++; begin_swooping(); BossFlags |= HURTABLE; end_frame(); break;
    case 0x08: swoop(); set_state(8); end_frame(); break;
    case 0x09: is_thrown(); break;
    case 0x0A: bounces_about(); break;
    case 0x0B: rests_then_rises(); break;
    case 0x0C: rises(); break;
    case 0x0D: rests_then_calls(); break;
    case 0x0E: starts_to_middle(); break;
    case 0x0F: goes_up_to_middle(); break;
    case 0x10: waits_16(); break;
    case 0x11: waits_17(); break;
    case 0x12: flies_between(); break;
    case 0x13: case 0x1C: hangs_after_hit(); break;
    case 0x14: falls_into_current(); break;
    case 0x15: lies_in_current(carry); break;
    case 0x16: rises_from_current(); break;
    case 0x17: flies_to_left(); break;
    case 0x18: flies_to_right(); break;
    case 0x19: goes_down_again(0xEED5); break;
    case 0x1A: flies_home(); break;
    case 0x1B: goes_down_again(stage() + 14); break;
    case 0x1D: falls_and_bounces(); break;
    case 0x1E: lies_until_current_ends(carry); break;
    case 0x1F: waits_then_flies(); break;
    case 0x20: first_is_beaten(); break;
    case 0x21: waits_33(); break;
    case 0x23: starts_coming_in(); break;
    case 0x24: second_begins(); break;
    case 0x25: second_flies_to_button(); break;
    case 0x26: begins_with_gun(); break;
    case 0x27: while_gun_shoots(); break;
    case 0x28: while_suction_runs(); break;
    case 0x29: swoops_at_first(); break;
    case 0x2A: near_middle(10, 0xECD0, 0x2B, 1); break;
    case 0x2B: changes_to_front(0xECD3, 0x2C); break;
    case 0x2C: comes_down_swooping(); break;
    case 0x2D: choose_next(); break;
    case 0x2E: swoop(); set_state(0x2E); end_frame_2(); break;
    case 0x2F: rests_then_goes_back(0x200, 0x30); break;
    case 0x30: near_middle(15, 0xECE8, 0x31, 0); break;
    case 0x31: changes_to_back(); break;
    case 0x32: comes_down_behind(); break;
    case 0x33: rests_then_next(); break;
    case 0x34: presses_for_belt(); break;
    case 0x35: presses_for_columns(); break;
    case 0x36: go_to_middle(0x100, 0x2C5); OBJ_STATE(this_object())++; near_middle(10, 0xECD0, 0x38, 1); break;
    case 0x37: near_middle(10, 0xECD0, 0x38, 1); break;
    case 0x38: changes_to_front(0xED08, 0x39); break;
    case 0x39: comes_down_for_beam(); break;
    case 0x3A: begins_with_beam(); break;
    case 0x3B: while_beam_runs(); break;
    case 0x3C: begins_with_belt(); break;
    case 0x3D: between_beams(); break;
    case 0x3E: leaves_picture(); break;
    case 0x3F: comes_in(); break;
    case 0x40: waits_64(); break;
    case 0x41: waits_for_counter(); break;
    case 0x42: near_middle(15, 0xECE8, 0x43, 2); break;
    case 0x43: second_goes_down(); break;
    case 0x45: OBJ_STATE(this_object())--; set_state_of(Jet, 1); end_frame(); break;
    case 0x46: falls_behind(); break;
    case 0x47: crashes(); break;
    case 0x48: leaves_prize(); break;
    case 0x49: waits_for_kong(); break;
    case 0x4A: rests_then_goes_back(0x100, 0x42); break;
    case 0x4B: second_falls(); break;
    case 0x4C: second_is_beaten(); break;
    default: ASSUME(!"a state of the boss: 0-$4C without 1");
    }
}
/* $B5D210: the bobbing is taken off first; its carry flag goes into the trembling of two states */
static void lab_boss(u16 state)
{
    u16 o = this_object();
    bool carry = OBJ_Y(o) >= Bob;
    OBJ_Y(o) -= Bob;
    lab_state(state, carry);
}
static void ranges_in(u16 state) { if (state != 0 && state != 0x24) RANGES; }      /* these two set HitsLeft and do not look at it before */
NATIVE(0xB5D210, lab_boss, OBJ, 0) { enter_state(); ranges_in(state_index()); lab_boss(state_index()); }
#define STATE(n) enter_state(); ranges_in(n); lab_state(n, cpu.c)
#define STATE_70(n) enter_state_70(); RANGES; lab_state(n, cpu.c)     /* for the states that others go on into, with another Y */
NATIVE(0xB5D2BB, lab_state_00, OBJ, 0) { STATE(0x00); }
NATIVE(0xB5D316, lab_state_02, OBJ, 0) { STATE_70(0x02); }
NATIVE(0xB5D319, lab_state_03, OBJ, 0) { STATE(0x03); }
NATIVE(0xB5D345, lab_state_04, OBJ, 0) { STATE(0x04); }
NATIVE(0xB5D348, lab_state_05, OBJ, 0) { STATE(0x05); }
NATIVE(0xB5D35B, lab_state_06, OBJ, 0) { STATE(0x06); }
NATIVE(0xB5D37C, lab_state_07, OBJ, 0) { STATE(0x07); }
NATIVE(0xB5D38B, lab_state_08, OBJ, 0) { STATE(0x08); }
NATIVE(0xB5D3BE, lab_state_09, OBJ, 0) { STATE(0x09); }
NATIVE(0xB5D3FD, lab_state_0a, OBJ, 0) { STATE(0x0A); }
NATIVE(0xB5D44E, lab_state_0b, OBJ, 0) { STATE(0x0B); }
NATIVE(0xB5D473, lab_state_0c, OBJ, 0) { STATE(0x0C); }
NATIVE(0xB5D486, lab_state_0d, OBJ, 0) { STATE(0x0D); }
NATIVE(0xB5D4B1, lab_state_0e, OBJ, 0) { STATE(0x0E); }
NATIVE(0xB5D4D8, lab_state_0f, OBJ, 0) { STATE(0x0F); }
NATIVE(0xB5D4F0, lab_state_10, OBJ, 0) { STATE(0x10); }
NATIVE(0xB5D507, lab_state_11, OBJ, 0) { STATE(0x11); }
NATIVE(0xB5D51E, lab_state_12, OBJ, 0) { STATE_70(0x12); }
NATIVE(0xB5D532, lab_state_13, OBJ, 0) { STATE(0x13); }
NATIVE(0xB5D546, lab_state_14, OBJ, 0) { STATE(0x14); }
NATIVE(0xB5D587, lab_state_15, OBJ, 0) { STATE(0x15); }
NATIVE(0xB5D59F, lab_state_16, OBJ, 0) { STATE(0x16); }
NATIVE(0xB5D5B5, lab_state_17, OBJ, 0) { STATE(0x17); }
NATIVE(0xB5D5D5, lab_state_18, OBJ, 0) { STATE(0x18); }
NATIVE(0xB5D5F0, lab_state_19, OBJ, 0) { STATE(0x19); }
NATIVE(0xB5D611, lab_state_1a, OBJ, 0) { STATE(0x1A); }
NATIVE(0xB5D62C, lab_state_1b, OBJ, 0) { STATE(0x1B); }
NATIVE(0xB5D651, lab_state_1c, OBJ, 0) { STATE(0x1C); }
NATIVE(0xB5D654, lab_state_1d, OBJ, 0) { STATE(0x1D); }
NATIVE(0xB5D6A4, lab_state_1e, OBJ, 0) { STATE(0x1E); }
NATIVE(0xB5D6B9, lab_state_1f, OBJ, 0) { STATE(0x1F); }
NATIVE(0xB5D6D8, lab_state_20, OBJ, 0) { STATE(0x20); }
NATIVE(0xB5D710, lab_state_21, OBJ, 0) { STATE(0x21); }
NATIVE(0xB5D71E, lab_state_22, OBJ, 0) { STATE_70(0x22); }
NATIVE(0xB5D721, lab_state_23, OBJ, 0) { STATE(0x23); }
NATIVE(0xB5D793, lab_state_24, OBJ, 0) { STATE(0x24); }
NATIVE(0xB5D802, lab_state_25, OBJ, 0) { STATE(0x25); }
NATIVE(0xB5D81D, lab_state_26, OBJ, 0) { STATE(0x26); }
NATIVE(0xB5D856, lab_state_27, OBJ, 0) { STATE(0x27); }
NATIVE(0xB5D86D, lab_state_28, OBJ, 0) { STATE(0x28); }
NATIVE(0xB5D87B, lab_state_29, OBJ, 0) { STATE_70(0x29); }
NATIVE(0xB5D88F, lab_state_2a, OBJ, 0) { STATE(0x2A); }
NATIVE(0xB5D8AE, lab_state_2b, OBJ, 0) { STATE(0x2B); }
NATIVE(0xB5D8DE, lab_state_2c, OBJ, 0) { STATE(0x2C); }
NATIVE(0xB5D8FC, lab_state_2d, OBJ, 0) { STATE(0x2D); }
NATIVE(0xB5D8FF, lab_state_2e, OBJ, 0) { STATE(0x2E); }
NATIVE(0xB5D90B, lab_state_2f, OBJ, 0) { STATE(0x2F); }
NATIVE(0xB5D936, lab_state_30, OBJ, 0) { STATE(0x30); }
NATIVE(0xB5D952, lab_state_31, OBJ, 0) { STATE(0x31); }
NATIVE(0xB5D982, lab_state_32, OBJ, 0) { STATE(0x32); }
NATIVE(0xB5D9AE, lab_state_33, OBJ, 0) { STATE(0x33); }
NATIVE(0xB5D9B9, lab_state_34, OBJ, 0) { STATE(0x34); }
NATIVE(0xB5D9D6, lab_state_35, OBJ, 0) { STATE(0x35); }
NATIVE(0xB5D9F7, lab_state_36, OBJ, 0) { STATE(0x36); }
NATIVE(0xB5D9FE, lab_state_37, OBJ, 0) { STATE(0x37); }
NATIVE(0xB5DA1D, lab_state_38, OBJ, 0) { STATE(0x38); }
NATIVE(0xB5DA4D, lab_state_39, OBJ, 0) { STATE(0x39); }
NATIVE(0xB5DA70, lab_state_3a, OBJ, 0) { STATE(0x3A); }
NATIVE(0xB5DA8F, lab_state_3b, OBJ, 0) { STATE(0x3B); }
NATIVE(0xB5DAA6, lab_state_3c, OBJ, 0) { STATE(0x3C); }
NATIVE(0xB5DAC4, lab_state_3d, OBJ, 0) { STATE(0x3D); }
NATIVE(0xB5DADB, lab_state_3e, OBJ, 0) { STATE(0x3E); }
NATIVE(0xB5D747, lab_state_3f, OBJ, 0) { STATE_70(0x3F); }
NATIVE(0xB5D781, lab_state_40, OBJ, 0) { STATE(0x40); }
NATIVE(0xB5DC1D, lab_state_41, OBJ, 0) { STATE(0x41); }
NATIVE(0xB5EF5E, lab_state_42, OBJ, 0) { STATE(0x42); }
NATIVE(0xB5EF7D, lab_state_43, OBJ, 0) { STATE(0x43); }
NATIVE(0xB5EFC0, lab_state_44, OBJ, 0) { STATE_70(0x44); }
NATIVE(0xB5EFC3, lab_state_45, OBJ, 0) { STATE(0x45); }
NATIVE(0xB5DB1C, lab_state_46, OBJ, 0) { STATE(0x46); }
NATIVE(0xB5DB3A, lab_state_47, OBJ, 0) { STATE(0x47); }
NATIVE(0xB5DBB3, lab_state_48, OBJ, 0) { STATE(0x48); }
NATIVE(0xB5DBF9, lab_state_49, OBJ, 0) { STATE(0x49); }
NATIVE(0xB5DC2F, lab_state_4a, OBJ, 0) { STATE(0x4A); }
NATIVE(0xB5DC5D, lab_state_4b, OBJ, 0) { STATE(0x4B); }
NATIVE(0xB5DC8C, lab_state_4c, OBJ, 0) { STATE_70(0x4C); }
/* $B5ED38: the next stage, after a hit */
NATIVE(0xB5ED38, lab_choose_next, OBJ, 0) { ASSUME(is_object(CurObject)); RANGES; choose_next(); }
