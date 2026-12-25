/* The flying machine: boss of level $20 and, with other numbers, of a second level (type $204), with its parts: what hangs below it ($46C), the piece on top
 * ($470), who comes out of that at the end of the second fight ($494). $B5BAA9-$B5D20F. docs/things.md
 * The machine is a background picture that goes up, down and sideways. What it does is a list of commands (run_script); in between it flies at the Kong. */
#include "things.h"

#define Below         W16(0x1B6D)               /* the part of type $46C; in the second level something else, too */
#define Top           W16(0x1B6F)
#define Third         W16(0x1B7B)
#define Timer         W16(0x1B7D)
#define Script        W16(0x1B81)
#define StepX         W16(0x1B83)
#define StepY         W16(0x1B85)
#define TurnRate      W16(0x1B87)
#define BorderLeft    W16(0x1B89)               /* not read in this file */
#define BorderRight   W16(0x1B8B)
#define BeamTime      W16(0x1B8D)
#define Jet1          W16(0x1B8F)
#define Jet2          W16(0x1B91)
#define TouchPause    W16(0x1B93)
#define Flame1        W16(0x1B9D)
#define Flame2        W16(0x1B9F)
#define BeamFrom      W16(0x1BA1)
#define BeamTo        W16(0x1BA3)
#define ShotRate      W16(0x1BA5)
#define ShotTime      W16(0x1BA7)
#define ShotClock     W16(0x1BA9)               /* low byte counts down, the high byte is what it starts from again; level $20: frames until the beam strikes */
#define Turns         W16(0x1BAF)               /* or shots left */
#define Weapon        W16(0x1BB1)               /* the barrel of the second level */
#define WeaponWait    W16(0x1BB3)
#define Rider         W16(0x1BB5)
#define ShotStep      W16(0x1BB7)
#define ShotAt        W16(0x1BBB)
#define Hidden1       W16(0x1BFB)
#define PaletteKind   W16(0x1C07)
#define Late          W16(0x1C09)
#define FIRST_LEVEL   (LevelNumber == 0x20)
enum { TOP_OPEN = 0x10 /* a hit on top counts, probably */, HAS_BOBBED = 0x20, SIDE = 0x40, CAME_ONCE = 0x80 };      /* BossFlags */
enum { TYPE_BARREL = 0x2C0 };

/* 6 or 2 at the beginning, only counted down; in the last state (31) the count belongs to the laboratory's boss, whom the machine leaves behind */
#define RANGES ASSUME((HitsLeft <= 6 && (FIRST_LEVEL || HitsLeft <= 2)) || OBJ_STATE(CurObject) == 31)

/* the numbers for this stage: $B5CE8E for what hangs below, $B5CE93 for the machine */
static u16 stage_below(void)   { return b5w(0xD026 + (HitsLeft - 1) * 2); }
static u16 stage(void)         { return b5w((FIRST_LEVEL ? 0xD03A : 0xD1EF) + (HitsLeft - 1) * 2); }
NATIVE(0xB5CE8E, stage_below, RTS, X | Y) { RANGES; cpu.y = stage_below(); }
NATIVE(0xB5CE93, stage, RTS, X | Y) { RANGES; cpu.y = stage(); }

/* ---- moving ---- */

/* the swing up or down of area enemies ($B68033): true = done */
bool boss_swings(void) { u16 o = this_object(); cpu.x = o; cpu.y = SWING_WAY(o); original(0xB68033, RTL); return cpu.c; }

void push_boss(u16 force, u16 limit) { BobForce = force; BobLimit = limit; }
void boss_push_after_up(void) { if (minus(SWING_WAY(this_object()))) push_boss(0x20, 0x300); }        /* $B5C0E9 */
NATIVE(0xB5C0E9, push_after_up, RTS, X | Y) { ASSUME(cpu.x == CurObject); boss_push_after_up(); }
NATIVE(0xB5C0ED, push_little, RTS, X | Y) { push_boss(0x20, 0x300); }
NATIVE(0xB5C59F, push_much, RTS, 0) { push_boss(0x60, 0x400); }

/* $B5C535: to and fro, each time by a quarter less, until it is less than $B0 */
void boss_bobs(void)
{
    if (BobLimit != 0) {
        BobAt += BobForce;
        bool turn = minus(BobAt) ? minus(BobForce) && BobAt < BobLimit : !minus(BobForce) && BobAt >= BobLimit;
        if (turn) {
            BobLimit = half(half(BobLimit)) - BobLimit;
            if (minus(BobLimit) ? BobLimit >= 0xFF51 : BobLimit < 0xB0) BobAt = BobLimit = 0;
            else BobForce = -BobForce;
        }
    }
    Bob = sign_extend(BobAt >> 8);
}
NATIVE(0xB5C535, machine_bob, RTS, 0) { boss_bobs(); }

/* $B5C4CC: +$5E = random between the words +7 and +9 of the record */
static void choose_wait(u16 record)
{
    u16 least = b5w(record + 7), most = b5w(record + 9);
    OBJ_5E(this_object()) = random_below(most - least, most >= least) + least;
}
/* how fast: +$5C = h, +$66 = h * h / 2 (for $B68033) */
static void set_swing_speed(u8 speed)
{
    u16 o = this_object(), h = speed >> 1;
    OBJ_5C(o) = h;
    OBJ_66(o) = hw_multiply_halves(h << 8 | h) >> 1;
}
/* $B5C5AC: the next swing, the other way than the last; state 9 */
/* the result is the carry flag at the end (it goes on into random numbers) */
bool boss_begin_swing(u16 record)
{
    u16 o = this_object();
    set_swing_speed(b5b(record + 2));
    SWING_WAY(o) = -SWING_WAY(o);
    u16 way;
    if (minus(SWING_WAY(o))) { choose_wait(record); way = OBJ_Y(o) - b5w(record + 3); }
    else { choose_wait(record + 4); way = b5w(record + 5) - OBJ_Y(o); }
    OBJ_62(o) = way >> 1;
    OBJ_64(o) = OBJ_68(o) = 0;
    OBJ_MOVEMENT(o) = 2;
    OBJ_STATE(o) = 9;
    cpu.c = way & 1;                            /* a sound that is not taken leaves it as it is */
    if (W16(0x1BBD) == 0 && !minus(SWING_WAY(o))) play_sound(0x665);
    return cpu.c;
}
NATIVE(0xB5C5AC, begin_swing, RTS, X | Y | C)
{
    ASSUME(cpu.x == CurObject && ((cpu.y >= 0x8000 && cpu.y < 0xFF00) || cpu.y == 0x1C15));       /* a record in bank $B5, whole in it */
    u16 record = cpu.y;
    cpu.c = boss_begin_swing(record);
    cpu.x = CurObject;
    cpu.y = record;
}

/* ---- the picture and what follows it ---- */

/* $B5C2C9: both second subtractions take the borrow of the first along */
static void place_picture(void)
{
    u16 o = this_object();
    BossPictureX = negate(OBJ_X(o) - CameraX - 0x80 - (OBJ_X(o) < CameraX));
    BossPictureY = negate(OBJ_Y(o) - CameraY - 0x40 - (OBJ_Y(o) < CameraY));
}
NATIVE(0xB5C2C9, machine_place_picture, RTS, 0) { place_picture(); }

/* $B5C1BA: the Kong is pushed away; 20 frames pause between two touches */
static void touch_kong(void)
{
    u16 o = this_object();
    if (TouchPause != 0) { TouchPause--; return; }
    load_hit_box(0x2A);
    if (!kong_contact(0x8000, NULL)) return;
    u16 kong = held(cpu.y);
    if (!ask_kong(kong == OtherKong ? 0x14 : 0x13)) return;
    AskKongValue0 = OBJ_X(o) >= OBJ_X(kong) ? 0xFE00 : 0x0200;
    AskKongValue1 = OBJ_YSPEED(held(OtherObject));
    AskKongValue2 = 0;
    TouchPause = 20;
}
NATIVE(0xB5C1BA, machine_touch_kong, RTS, 0) { touch_kong(); }

/* $B5C2F7 */
static void note_step(void)
{
    u16 o = this_object();
    StepX = OBJ_X(o) - OBJ_X_BEFORE(o);
    OBJ_X_BEFORE(o) = OBJ_X(o);
    StepY = OBJ_Y(o) - OBJ_Y_BEFORE(o);
    OBJ_Y_BEFORE(o) = OBJ_Y(o);
}
NATIVE(0xB5C2F7, note_step, RTS, 0) { ASSUME(cpu.x == CurObject); note_step(); }

/* $B5C30E: the first two stages of the first level: the part below glows on and off */
static void glow_below(void)
{
    if (!FIRST_LEVEL || HitsLeft < 4 || !minus(--BeamTime)) return;
    OBJ_4C(held(Below)) ^= 1;
    BeamTime = 10;
}
NATIVE(0xB5C30E, glow_below, RTS, 0) { glow_below(); }

/* $B5C333: a word of an HDMA table: $40, $C0, 0 */
static void set_hdma_word(void) { ASSUME(PaletteKind <= 2); W16(0xA166) = PaletteKind == 0 ? 0x40 : PaletteKind == 1 ? 0xC0 : 0; }
NATIVE(0xB5C333, set_hdma_word, RTS, 0) { set_hdma_word(); }

#define AT_X(x, field) W16((u16)((x) + (field)))               /* as `sta $12,x`: the sum stays within 64 KiB */
/* $B5C355: the second level: while its top is open there is a barrel, by turns at the left and at the right */
static void keep_barrel(void)
{
    if (FIRST_LEVEL || !(BossFlags & TOP_OPEN)) return;
    if (Weapon == 0) {
        if (--WeaponWait != 0) return;
        spawn(0x18C);                           /* nobody looks whether it was made: what stands in NewObject is written to, object or not */
        Weapon = NewObject;
        AT_X(Weapon, 0x12) = BossFlags & SIDE ? 0x2D1 : 0x13B;         /* OBJ_X */
        BossFlags ^= SIDE;
    } else if (OBJ_TYPE(held(Weapon)) != TYPE_BARREL) { Weapon = 0; WeaponWait = 20; return; }
    AT_X(Weapon, 0x0C) = 0x1010;                /* OBJ_AWAY_TIME: it never counts as away */
}
NATIVE(0xB5C355, machine_keep_barrel, RTS, 0) { keep_barrel(); }

/* the beam of the first level, from BeamFrom to BeamTo: is the Kong in its way? */
static void beam_touches_kong(void)
{
    if (BeamTime == 0) return;
    BeamTime--;
    u16 kong = held(ActiveKong), way = BeamTo - BeamFrom;
    u16 slope = hw_divide(swap_bytes(minus(way) ? negate(way) : way), 0x79, NULL), height = OBJ_Y(kong) - 0x1E0;
    if (minus(height)) return;
    cpu.x = slope; cpu.a = height; original(0xB3800F, RTL);              /* slope * height: the product's second byte is at $1B */
    u16 aside = W16(0x001B) & 0xFF;
    if (minus(way)) aside = -aside;
    if ((u16)(aside + BeamFrom + 9 - OBJ_X(kong)) >= 0x11) return;
    original(0xBEC04B, RTL);
    if (cpu.c) return;
    if (ask_kong(0x25)) AskKongBy = ActiveKong;
}
/* $B5C210 */
static void follow(void)
{
    keep_barrel();
    boss_bobs();
    OBJ_Y(this_object()) += Bob;
    note_step();
    glow_below();
    set_hdma_word();
    if (W16(0xA166) != 0) hold_sound(0x564);
    place_picture();
    if (!FIRST_LEVEL || ShotClock == 0) return;
    if (--ShotClock == 0) {                     /* it has reached the ground */
        spawn(0x182);
        OBJ_X(NewObject) = BeamTo;
        OBJ_Y(NewObject) = 0x25D;
    }
    beam_touches_kong();
}
NATIVE(0xB5C210, follow, RTS, 0) { follow(); }

/* $B5BB7D: how nearly all states end */
static void end_frame(void)
{
    touch_kong();
    approach_x_target(TurnRate);
    run_movement();
    follow();
}

/* ---- the parts are made ---- */

static u16 spawn_part(u16 number) { spawn(number); return NewObject; }
static void spawn_top(void)                     /* $B5C640 */
{
    Top = spawn_part(0x166);
    OBJ_Y(Top) -= 0x24;
    Third = spawn_part(0x168);
}
static void spawn_parts(void)                   /* $B5C60A */
{
    Jet1 = spawn_part(0x16A);
    OBJ_60(Jet1) = 0xFFFF;
    Jet2 = spawn_part(0x16C);
    OBJ_60(Jet2) = 0x34;
    Below = spawn_part(0x164);
    OBJ_Y(Below) -= 0x36;
    spawn_top();
}
NATIVE(0xB5C60A, spawn_parts, RTS, 0) { spawn_parts(); }
NATIVE(0xB5C640, spawn_top, RTS, X) { spawn_top(); cpu.x = NewObject; }
u16 spawn_counter(u16 kind) { spawn_hidden(0x35C); OBJ_5C(NewObject) = kind; return NewObject; }       /* $B5C08D */
NATIVE(0xB5C08D, spawn_counter, RTS, X) { cpu.x = spawn_counter(cpu.a); }

/* $B5C3A7: the level's second thing; not when $05AF bit 14 is set */
static bool spawn_other_kind(void)
{
    if (GameFlags & 0x4000) return false;
    spawn_by_kind(OBJ_GROUND_Y(this_object()));
    return true;
}
NATIVE(0xB5C3A7, spawn_other_kind, RTS, X | C) { u16 x = cpu.x; cpu.c = spawn_other_kind(); cpu.x = cpu.c ? NewObject : x; }

/* ---- what it does next ---- */

static void run_script(void);
static void fly_at_kong(void);
u16 boss_from_kong(void) { return OBJ_X(this_object()) - OBJ_X(held(ActiveKong)); }          /* $B5C4C2 */
NATIVE(0xB5C4C2, from_kong, RTS, A | X | C | N) { ASSUME(cpu.x == CurObject); cpu.a = boss_from_kong(); cpu.n = cpu.a >> 15; cpu.c = OBJ_X(cpu.x) >= OBJ_X(held(ActiveKong)); }

/* $B5C661: both jets start; the machine waits in `state` until they are done */
static void start_jets(u16 state)
{
    u16 o = this_object();
    ASSUME(HitsLeft >= 1);                      /* a beaten machine does not start again; the table begins with 1 */
    ASSUME(is_object(Jet1) && is_object(Jet2) && Jet1 != Jet2);      /* made with it, gone with it */
    OBJ_STATE(o) = state;
    OBJ_XTARGET(o) = 0;
    Tmp1A = HitsLeft - 1;
    u16 record = 0xD09A + Tmp1A * 3;
    u16 jet = held(Jet1);
    OBJ_5C(jet) = b5b(record);
    OBJ_ANIM_SPEED(jet) = b5w(record + 1);
    OBJ_STATE(jet) = 0x102;
    jet = held(Jet2);
    OBJ_STATE(jet) = 0x102;
    OBJ_ANIM_SPEED(jet) = b5w(record + 1);
    OBJ_5C(jet) = b5b(record);
    Script++;
    TurnRate = 8;
    if (Flame1 == 0) OBJ_STATE(held(Below)) = 1;
}
NATIVE(0xB5C661, start_jets, RTS, 0) { RANGES; start_jets(cpu.a); }

static void wait_then_swing(void);              /* $B5BFC5 */
static void falls_down(void);                   /* $B5BC59 */
static void waits_to_fly(void);                 /* $B5BC4E */
static void start_script(u16 script) { Script = script; run_script(); }

/* $B5C3BD, tables $B5C3CE and $B5C3D7: by level and hits */
static void choose_next(void)
{
    u16 o = this_object();
    if (!FIRST_LEVEL) {
        ASSUME(HitsLeft <= 2);                  /* the table has three entries */
        if (HitsLeft != 1) { fly_at_kong(); return; }
        OBJ_STATE(held(Top)) = 7;               /* $B5C4AA: the one inside comes out */
        OBJ_STATE(o) = 20;
        OBJ_XTARGET(o) = 0;
        end_frame();
        return;
    }
    switch (HitsLeft) {
    case 6:
        if (!(BossFlags & CAME_ONCE)) { BossFlags |= CAME_ONCE; start_script(0xD0B6); }
        else start_script(minus(boss_from_kong()) ? 0xD10A : 0xD0BD);
        break;
    case 5: start_script(minus(boss_from_kong()) ? 0xD157 : 0xD1A4); break;
    case 4: fly_at_kong(); break;
    case 3:                                     /* $B5C4DE: the part below comes off and flies by itself */
        if (Flame1 != 0) { fly_at_kong(); break; }
        OBJ_STATE(o) = 14;
        Timer = 180;
        spawn_no_slot(0x17E); Flame1 = NewObject;
        spawn_no_slot(0x180); Flame2 = NewObject;
        {
            u16 below = held(Below);
            OBJ_5E(below) = 0x23;
            OBJ_STATE(below) = 7;
            OBJ_64(below) = 0x1CB;
            OBJ_CONSTANTS(below) = rom16(0xFF1BCC);
            OBJ_STATE(held(Top)) = 1;
            OBJ_4C(below) = 0;
        }
        BeamTime = 0;
        waits_to_fly();
        break;
    case 2: case 1: {                           /* $B5C459 */
        u16 record = stage();
        Timer = b5w(record + 7);
        SWING_WAY(o) = 1;
        boss_begin_swing(record);
        OBJ_STATE(o) = 35;
        wait_then_swing();
        break;
    }
    default:                                    /* $B5C474: the end */
        OBJ_STATE(held(Third))++;
        OBJ_XTARGET(held(Below)) = 0;
        OBJ_STATE(Below) = 12;
        OBJ_STATE(held(Top)) = 6;
        OBJ_STATE(o) = 15;
        OBJ_XTARGET(o) = 0;
        Timer = 180;
        {
            u16 counter = spawn_counter(1);
            OBJ_MESSAGE(counter) = 0x40;
            OBJ_64(counter) = 0x40;
        }
        falls_down();
    }
}
NATIVE(0xB5C3BD, machine_choose_next, OBJ, 0) { ASSUME(is_object(CurObject)); RANGES; choose_next(); }

/* $B5C6AB: runs commands until one takes time. $B5C6B9: the ten commands; the first byte is the number */
static void go_on_at(u16 script) { Script = script; }
static void head_for(u16 speed, u16 to)
{
    u16 o = this_object();
    OBJ_XTARGET(o) = speed;
    OBJ_5E(o) = to;
}
static void run_script(void)
{
    u16 o = this_object();
    for (;;) {
        u16 at = Script;
        ASSUME(at >= 0xD026 && at < 0xD210);
        switch (b5b(at)) {
        case 0: {                               /* swing to a height, with a speed to the side: speed, Y, X speed, X */
            set_swing_speed(b5b(at + 1));
            u16 way = b5w(at + 2) - OBJ_Y(o);
            SWING_WAY(o) = minus(way) ? -1 : 1;
            OBJ_62(o) = (u16)(minus(way) ? -way : way) >> 1;
            OBJ_64(o) = OBJ_68(o) = 0;
            head_for(b5w(at + 4), b5w(at + 6));
            OBJ_MOVEMENT(o) = 2;
            OBJ_STATE(o) = 2;
            go_on_at(at + 8);
            if (!minus(SWING_WAY(o))) play_sound(0x665);
            end_frame();
            return;
        }
        case 1: TurnRate = b5b(at + 1); go_on_at(at + 2); break;
        case 2:
            if (b5w(at + 1) != 0) BorderLeft = b5w(at + 1);
            if (b5w(at + 3) != 0) BorderRight = b5w(at + 3);
            go_on_at(at + 5);
            break;
        case 3: go_on_at(at + 1); choose_next(); return;
        case 4: head_for(b5w(at + 1), b5w(at + 3)); OBJ_STATE(o) = 3; go_on_at(at + 5); end_frame(); return;
        case 5: start_jets(4); end_frame(); return;
        case 6: OBJ_STATE(held(Below)) = 3; go_on_at(at + 1); break;
        case 7: {                               /* like 4, but to a random place. It adds the larger number: always beyond the range that is given */
            u16 a = b5w(at + 3), b = b5w(at + 5);
            OBJ_XTARGET(o) = b5w(at + 1);
            OBJ_5E(o) = random_below(b - a, b >= a) + b;
            OBJ_STATE(o) = 3;
            go_on_at(at + 7);
            end_frame();
            return;
        }
        case 8: Timer = b5w(at + 1); OBJ_STATE(o) = 6; go_on_at(at + 3); end_frame(); return;
        case 9: ShotRate = b5w(at + 1); ShotTime = b5w(at + 3); go_on_at(at + 5); break;
        default: ASSUME(!"a command: 0-9"); return;
        }
    }
}
NATIVE(0xB5C6AB, machine_run_script, OBJ, 0) { ASSUME(is_object(CurObject)); RANGES; run_script(); }

/* ---- it flies at the Kong: states 9 to 13 ---- */

static void jets_run(void)                      /* $B5BC2F, state 13: until both are done */
{
    if (OBJ_STATE(held(Jet1)) | OBJ_STATE(held(Jet2))) { end_frame(); return; }
    if (Flame1 == 0) OBJ_STATE(held(Below)) = 3;
    choose_next();
}
static void slows_down(void)                    /* $B5BC0B, state 11 */
{
    if (OBJ_XSPEED(this_object()) >= 0x20) end_frame();        /* (to the left the speed counts as large, too: until it has turned round to 0) */
    else { start_jets(13); jets_run(); }
}
static void swings_to_end(void)                 /* $B5BC17, state 12 */
{
    if (!boss_swings()) { end_frame(); return; }
    boss_push_after_up();
    start_jets(13);
    jets_run();
}
/* $B5C12B: at the borders it turns round, Turns times; then it stops at a place on the Kong's side. True = another state has taken over. */
static bool at_border(void)
{
    u16 o = this_object(), record = stage();
    bool left = minus(OBJ_XTARGET(o));
    if (Turns != 0) {
        u16 border = left ? b5b(record + 0x11) + b5w(record + 0x13) : b5w(record + 0x15) - b5b(record + 0x11);
        if (!(((border - OBJ_X(o)) ^ OBJ_XTARGET(o)) & 0x4000)) return false;
        OBJ_XTARGET(o) = -OBJ_XTARGET(o);
        if (!minus(Turns)) Turns--;             /* negative: without end */
        return false;
    }
    u16 border = (left ? b5b(record + 0x12) : -b5b(record + 0x12)) + b5w(record + 0x17);
    if (!(((border - OBJ_X(o)) ^ OBJ_XTARGET(o)) & 0x4000)) return false;
    OBJ_XTARGET(o) = 0;
    BorderLeft = b5w(record + 0x1D);
    BorderRight = b5w(record + 0x1F);
    bool stops = false;
    if (minus(SWING_WAY(o))) boss_begin_swing(record);
    else if (OBJ_STATE(o) == 10) stops = true;
    if (!stops) {
        OBJ_STATE(o) = 12;
        if (OBJ_62(o) < 0xFF) { swings_to_end(); return true; }
    }
    OBJ_STATE(o) = 11;
    slows_down();
    return true;
}
static void swings(void)                        /* $B5BB6E, state 2 */
{
    if (boss_swings()) { OBJ_STATE(this_object())++; boss_push_after_up(); }
    end_frame();
}
static void flies_swinging(void) { if (!at_border()) swings(); }                               /* $B5BBF5, state 9 */
static void flies_level(void)                   /* $B5BBFB, state 10 */
{
    if (at_border()) return;
    if (--OBJ_5E(this_object()) != 0) { end_frame(); return; }
    boss_begin_swing(stage());
    flies_swinging();
}
static void fly_at_kong(void)                   /* $B5C419 */
{
    u16 o = this_object(), record = stage();
    SWING_WAY(o) = 1;
    W8(0x1BAF) = b5b(record + 15);
    W8(0x1B87) = b5b(record + 16);
    BorderLeft = b5w(record + 0x19);
    BorderRight = b5w(record + 0x1B);
    OBJ_XTARGET(o) = minus(boss_from_kong()) ? b5w(record) : negate(b5w(record));
    boss_begin_swing(record);
    flies_swinging();
}

/* ---- the other states of the first level ---- */

static void swing_from(u16 record, u16 state) { SWING_WAY(this_object()) = 0xFFFF; boss_begin_swing(record); OBJ_STATE(this_object()) = state; }

static void machine_starts(void)                /* $B5BB39, state 1 */
{
    swing_from(0xD0AF, 34);
    BorderLeft = 0x1EA;
    BorderRight = 0x221;
    Timer = 80;
    Hidden1 = spawn_counter(0);
    OBJ_64(Hidden1) = 0x140;
    end_frame();
}
static void remember_place(u16 o) { OBJ_X_BEFORE(o) = OBJ_X(o); OBJ_Y_BEFORE(o) = OBJ_Y(o); }
static void machine_begins(void)                /* $B5BB1C, state 0 */
{
    u16 o = BossObject = this_object();
    OBJ_STATE(o)++;
    HitsLeft = 6;
    remember_place(o);
    spawn_parts();
    clear_boss_flags();
    BeamTime = 0;
    machine_starts();
}
static void flies_to_place(void)                /* $B5BB91, state 3 */
{
    u16 o = this_object();
    if (minus((OBJ_X(o) - OBJ_5E(o)) ^ OBJ_XTARGET(o))) end_frame(); else run_script();
}
static void waits_for_jets(void) { if (OBJ_STATE(held(Jet1)) | OBJ_STATE(held(Jet2))) end_frame(); else run_script(); }        /* $B5BBA1, state 4 */
/* states 5 and 7: hit below or on top; when the part is back in its place the next stage begins */
static void part_was_hit(bool part_is_back)
{
    if (!part_is_back) { end_frame(); return; }
    HitsLeft--;
    PaletteKind = 0;
    choose_next();
}
static void below_was_hit(void) { PaletteKind = 1; part_was_hit(OBJ_STATE(held(Below)) == 0); }                                /* $B5BBB3 */
static void top_was_hit(void)   { PaletteKind = 1; part_was_hit(OBJ_STATE(held(Top)) == 4); }                                  /* $B5BBD8 */
static void waits(void)        { if (--Timer != 0) end_frame(); else run_script(); }                                           /* $B5BBCD, state 6 */
static void waits_to_fly(void) { if (--Timer != 0) end_frame(); else fly_at_kong(); }                                          /* state 14 */
static void flies_out(void)                     /* $B5BC73, state 16 */
{
    u16 o = this_object();
    OBJ_YSPEED(o) -= 5;
    if (OBJ_Y(o) < 0x140) OBJ_STATE(o)++; else end_frame();
}
static void falls_down(void)                    /* state 15 */
{
    u16 o = this_object();
    if (--Timer != 0) { end_frame(); return; }
    OBJ_STATE(o)++;
    OBJ_MOVEMENT(o) = 1;
    play_sound(0x665);
    flies_out();
}
static void waits_for_swing(bool second_level)  /* $B5BF5C and $B5BFA2, states 32 and 34 */
{
    u16 o = this_object();
    if (minus(--Timer) && boss_swings()) {
        push_boss(0x40, 0x500);
        if (second_level) { W16(0xA15A) = 1; OBJ_STATE(o)++; } else OBJ_STATE(o) = 40;
    }
    end_frame();
}
static void waits_for_counter(void)             /* $B5C04C, state 40 */
{
    if (OBJ_TYPE(held(Hidden1)) != 0) { end_frame(); return; }
    W16(0x194F) |= 1;
    choose_next();
}
static void wait_then_swing(void)               /* state 35 */
{
    u16 o = this_object();
    if (SWING_WAY(o) != 0) {
        if (!boss_swings()) { end_frame(); return; }
        SWING_WAY(o) = 0;
        push_boss(0x20, 0x300);
        OBJ_5E(held(Below)) = b5w(stage() + 9);
    }
    if (--Timer == 0) {
        swing_from(stage(), 36);
        OBJ_5E(held(Below)) = 0;
        OBJ_4C(Below) = 0;
    }
    end_frame();
}
static void swings_up_then_jets(void)           /* $B5C002, state 36 */
{
    if (SWING_WAY(this_object()) != 0) {
        if (!boss_swings()) { end_frame(); return; }
        push_boss(0x20, 0x300);
    }
    start_jets(13);
    end_frame();
}

/* ---- the second level ---- */

/* $B5C05F: falls and bounces; true = the last bounce */
static bool bounces(void)
{
    u16 o = this_object();
    OBJ_YSPEED(o) += 0x1E;
    if (OBJ_Y(o) <= 0x1A0) return false;
    OBJ_Y(o) = 0x19F;
    play_sound(0x669);
    OBJ_YSPEED(o) = -(OBJ_YSPEED(o) >> 1);
    return OBJ_YSPEED(o) >= 0xFF80;
}
NATIVE(0xB5C05F, bounces, RTS, Y | C) { ASSUME(cpu.y == CurObject); cpu.c = bounces(); cpu.y = CurObject; }

/* $B5C0FA: from it to the place $136 or $2C6, whichever is on its side */
static u16 way_to_side(void) { u16 x = OBJ_X(this_object()); return (x < 0x200 ? 0x136 : 0x2C6) - x; }
NATIVE(0xB5C0FA, way_to_side, RTS, A | X | N) { ASSUME(cpu.x == CurObject); cpu.a = way_to_side(); cpu.n = cpu.a >> 15; }

/* $B5C10B */
static bool shot_is_due(void)
{
    ShotClock--;
    if (ShotClock & 0xFF) return false;
    ShotClock |= swap_bytes(ShotClock);
    return true;
}
NATIVE(0xB5C10B, shot_is_due, RTS, C | X) { cpu.c = shot_is_due(); cpu.x = CurObject; }

/* $B5C09B: the one on top throws; each time ShotStep further to the side */
static void throws(void)
{
    u16 rider = held(Rider);
    OBJ_STATE(rider) = 3;
    spawn(0xA0);
    u16 shot = NewObject;
    OBJ_Y(shot) = OBJ_Y(rider) - 10;
    ShotAt += ShotStep;
    OBJ_62(shot) = ShotAt + OBJ_X(rider);
    OBJ_64(shot) = 0x1D2;
    OBJ_66(shot) = ShotRate;
    OBJ_6A(shot) = ShotTime;
    if (OBJ_X(shot) >= 0x200) turn_x(shot);
}
NATIVE(0xB5C09B, throws, RTS, X) { throws(); cpu.x = CurObject; }

static u16 spawn_exit(void) { spawn_slots(3, 0x18E); return NewObject; }                       /* $B5BF3E */
static void spawn_behind_exit(u16 exit)         /* $B5BF49 */
{
    spawn_by_kind(OBJ_GROUND_Y(exit));
    OBJ_X(NewObject) = 0x1FA;
    OBJ_Y(NewObject) = 0x1D2;
}
NATIVE(0xB5BF3E, spawn_exit, RTS, 0) { spawn_exit(); }
NATIVE(0xB5BF49, spawn_behind_exit, RTS, 0) { spawn_behind_exit(held(cpu.x)); }

static void second_starts(void)                 /* $B5BD21, state 19 */
{
    swing_from(0xD0AA, 32);
    Below = spawn_counter(2);
    OBJ_64(Below) = 0x100;
    Timer = 100;
    end_frame();
}
static void second_begins(void)                 /* $B5BC8E, state 18 */
{
    u16 o = BossObject = this_object();
    if (W16(0x05B7) != 0) {                     /* it was beaten before: only the open exit */
        OBJ_STATE(o) = 31;
        W16(0xA15C) = 2;
        W16(0xA15A) = 1;
        W16(0x15E6) |= 0x11;
        u16 exit = spawn_exit();
        put_priority(exit, 0x3000);
        OBJ_X(exit) = 0x253;
        OBJ_Y(exit) = 0x1D2;
        OBJ_STATE(exit) = 0;
        set_animation_of_new(0x2BC);
        spawn_behind_exit(exit);
        return;
    }
    OBJ_STATE(o)++;
    HitsLeft = 2;
    remember_place(o);
    spawn_top();
    BorderLeft = 0x168;
    BorderRight = 0x18C;
    if (spawn_other_kind()) { OBJ_X(NewObject) = 0x1C0; OBJ_Y(NewObject) = 0x1D2; }
    OBJ_STATE(held(Top)) = 4;
    OBJ_Y(Top) += OBJ_6C(Top);
    clear_boss_flags();
    BossFlags |= TOP_OPEN | SIDE;
    WeaponWait = 1;
    second_starts();
}
static void next_throw_series(u16 clock)
{
    ShotClock = clock;
    Turns = 4;
    ShotRate = 0x28;
    ShotTime = 0x64;
}
static void rider_waits(void)                   /* $B5BEB5, state 26 */
{
    if (--Timer == 0) OBJ_STATE(this_object()) = 21;
    end_frame();
}
static void rider_throws_back(void)             /* $B5BE8C, state 25 */
{
    u16 o = this_object();
    if (shot_is_due()) {
        throws();
        if (--Turns == 0) {
            OBJ_STATE(o)++;
            Timer = 100;
            rider_waits();
            return;
        }
    }
    if (SWING_WAY(o) != 0 && boss_swings()) { boss_push_after_up(); SWING_WAY(o) = 0; }
    end_frame();
}
static u16 quarter_way(u16 way) { return hw_divide(minus(way) ? negate(way) : way, 4, NULL); }
static void rider_throws(void)                  /* $B5BE1D, state 24 */
{
    u16 o = this_object();
    if (!shot_is_due()) { end_frame(); return; }
    throws();
    if (--Turns != 0) { end_frame(); return; }
    ShotAt += half(ShotStep);
    u16 way = way_to_side(), step = quarter_way(way);
    ShotStep = minus(way) ? step : negate(step);
    next_throw_series(0x2850);
    SWING_WAY(o) = 1;
    boss_begin_swing(0xC126);
    OBJ_STATE(o) = 25;
    rider_throws_back();
}
static void rider_starts_throwing(void)         /* $B5BDC0, state 23 */
{
    u16 way = way_to_side(), step = quarter_way(way);
    ShotStep = minus(way) ? negate(step) : step;
    if (minus(ShotStep)) BossFlags |= SIDE; else BossFlags &= ~SIDE;
    BossFlags |= TOP_OPEN;
    next_throw_series(0x6020);
    ShotAt = 0;
    OBJ_STATE(this_object())++;
    rider_throws();
}
static void second_flies_to_side(void)          /* $B5BD7F, state 22 */
{
    u16 o = this_object();
    bool swinging = SWING_WAY(o) != 0 && OBJ_62(o) != 0 && !boss_swings();
    if (!swinging) {
        if (SWING_WAY(o) != 0) { boss_push_after_up(); SWING_WAY(o) = 0; }
        u16 speed = OBJ_XSPEED(o);
        if (OBJ_XTARGET(o) == 0 && (minus(speed) ? negate(speed) : speed) < 0x30) {
            OBJ_XSPEED(o) = 0;
            boss_push_after_up();                    /* (nothing: the swing is 0) */
            OBJ_STATE(o)++;
            rider_starts_throwing();
            return;
        }
    }
    if (OBJ_XTARGET(o) != 0 && !minus((OBJ_X(o) - OBJ_5E(o)) ^ OBJ_XTARGET(o))) OBJ_XTARGET(o) = 0;
    end_frame();
}
static void second_starts_to_side(void)         /* $B5BD4D, state 21 */
{
    u16 o = this_object();
    swing_from(0xC121, 22);
    OBJ_5E(o) = minus(boss_from_kong()) ? 0x218 : 0x1E8;
    OBJ_XTARGET(o) = OBJ_5E(o) >= OBJ_X(o) ? 0x100 : 0xFF00;
    TurnRate = 5;
    second_flies_to_side();
}
static void second_bounces(void)                /* $B5BED6, state 28 */
{
    if (bounces()) {
        u16 o = this_object();
        OBJ_YSPEED(o) = 0;
        OBJ_STATE(o)++;
        spawn(0x1B8);
        play_sound(0x66E);
    }
    end_frame();
}
static void second_falls(void)                  /* $B5BEC4, state 27 */
{
    u16 o = this_object();
    OBJ_XTARGET(o) = OBJ_YSPEED(o) = 0;
    OBJ_STATE(o)++;
    OBJ_MOVEMENT(o) = 3;
    PaletteKind = 2;
    second_bounces();
}
static void second_goes(void)                   /* $B5BEF1, state 29 */
{
    if (OBJ_Y(this_object()) < 0x13E) {
        original(0xB880B4, RTL);
        if (!cpu.c && ask_kong(0x29)) {
            AskKongValue0 = 10;
            spawn_two_slots(0x1BA);
            Late = NewObject;
            W16(0xA15C) = 2;
        }
    }
    end_frame();
}
static void second_is_over(void)                /* $B5BF24, state 30 */
{
    OBJ_STATE(this_object())++;
    OBJ_STATE(held(Late)) = 0;
    remove_object_y(held(Below));
    spawn_behind_exit(spawn_exit());
}
static void second_waits_for_counter(void)      /* $B5BF83, state 33 */
{
    if (OBJ_TYPE(held(Below)) != 0) { end_frame(); return; }
    W16(0x194F) |= 1;
    spawn(0x1E2);
    Below = NewObject;
    choose_next();
}
static void falls_from_above(void)              /* $B5C03F, state 38 */
{
    if (bounces()) { u16 o = this_object(); OBJ_YSPEED(o) = 0; OBJ_STATE(o)++; }
    end_frame();
}
static void starts_from_above(void)             /* $B5C01A, state 37 */
{
    u16 o = this_object();
    OBJ_XTARGET(o) = OBJ_YSPEED(o) = 0;
    OBJ_STATE(o)++;
    OBJ_MOVEMENT(o) = 3;
    OBJ_Y(o) = 0x10;
    OBJ_X(o) = 0x220;
    remove_object_y(held(W16(0x1C11)));
    remove_object_y(held(W16(0x1C13)));
    falls_from_above();
}

static void machine_state(u16 state)
{
    switch (state) {
    case 0:  machine_begins(); break;
    case 1:  machine_starts(); break;
    case 2:  swings(); break;
    case 3:  flies_to_place(); break;
    case 4:  waits_for_jets(); break;
    case 5:  below_was_hit(); break;
    case 6:  waits(); break;
    case 7:  top_was_hit(); break;
    case 8:  follow(); break;
    case 9:  flies_swinging(); break;
    case 10: flies_level(); break;
    case 11: slows_down(); break;
    case 12: swings_to_end(); break;
    case 13: jets_run(); break;
    case 14: waits_to_fly(); break;
    case 15: falls_down(); break;
    case 16: flies_out(); break;
    case 17: case 31: break;
    case 18: second_begins(); break;
    case 19: second_starts(); break;
    case 20: case 39: end_frame(); break;
    case 21: second_starts_to_side(); break;
    case 22: second_flies_to_side(); break;
    case 23: rider_starts_throwing(); break;
    case 24: rider_throws(); break;
    case 25: rider_throws_back(); break;
    case 26: rider_waits(); break;
    case 27: second_falls(); break;
    case 28: second_bounces(); break;
    case 29: second_goes(); break;
    case 30: second_is_over(); break;
    case 32: waits_for_swing(true); break;
    case 33: second_waits_for_counter(); break;
    case 34: waits_for_swing(false); break;
    case 35: wait_then_swing(); break;
    case 36: swings_up_then_jets(); break;
    case 37: starts_from_above(); break;
    case 38: falls_from_above(); break;
    case 40: waits_for_counter(); break;
    default: ASSUME(!"a state of the machine: 0-40");
    }
}
/* $B5BAA9: the bobbing is taken off first; follow() puts it on again */
static void machine(u16 state)
{
    if (FreezeFlags & 4) { place_picture(); return; }
    OBJ_Y(this_object()) -= Bob;
    machine_state(state);
}
static void ranges_in(u16 state) { if (state != 0 && state != 18) RANGES; }        /* these two set HitsLeft and do not look at it before */
NATIVE(0xB5BAA9, machine, OBJ, 0) { enter_state(); ranges_in(state_index()); machine(state_index()); }
#define STATE(n) enter_state(); ranges_in(n); machine_state(n)
#define STATE_70(n) enter_state_70(); RANGES; machine_state(n)     /* for the states that others go on into, with another Y */
NATIVE(0xB5BB1C, machine_begins, OBJ, 0) { STATE(0); }
NATIVE(0xB5BB39, machine_starts, OBJ, 0) { STATE_70(1); }
NATIVE(0xB5BB6E, machine_swings, OBJ, 0) { enter_state_70(); RANGES; machine_state(2); }
NATIVE(0xB5BB91, machine_flies_to_place, OBJ, 0) { STATE(3); }
NATIVE(0xB5BBA1, machine_waits_for_jets, OBJ, 0) { STATE(4); }
NATIVE(0xB5BBB3, machine_below_was_hit, OBJ, 0) { STATE(5); }
NATIVE(0xB5BBCD, machine_waits, OBJ, 0) { STATE(6); }
NATIVE(0xB5BBD8, machine_top_was_hit, OBJ, 0) { STATE(7); }
NATIVE(0xB5BB16, machine_only_follows, OBJ, 0) { STATE(8); }
NATIVE(0xB5BBF5, machine_flies_swinging, OBJ, 0) { enter_state_70(); RANGES; machine_state(9); }
NATIVE(0xB5BBFB, machine_flies_level, OBJ, 0) { STATE(10); }
NATIVE(0xB5BC0B, machine_slows_down, OBJ, 0) { STATE_70(11); }
NATIVE(0xB5BC17, machine_swings_to_end, OBJ, 0) { STATE_70(12); }
NATIVE(0xB5BC2F, machine_jets_run, OBJ, 0) { enter_state_70(); RANGES; machine_state(13); }     /* state 12 goes on here, with another Y */
NATIVE(0xB5BC4E, machine_waits_to_fly, OBJ, 0) { STATE_70(14); }
NATIVE(0xB5BC59, machine_falls_down, OBJ, 0) { STATE_70(15); }
NATIVE(0xB5BC73, machine_flies_out, OBJ, 0) { STATE_70(16); }
NATIVE(0xB5BC8B, machine_is_gone, OBJ, 0) { STATE_70(17); }
NATIVE(0xB5BC8E, machine_second_begins, OBJ, 0) { STATE(18); }
NATIVE(0xB5BD21, machine_second_starts, OBJ, 0) { STATE_70(19); }
NATIVE(0xB5BD4A, machine_stands, OBJ, 0) { STATE_70(20); }
NATIVE(0xB5BD4D, machine_starts_to_side, OBJ, 0) { STATE(21); }
NATIVE(0xB5BD7F, machine_flies_to_side, OBJ, 0) { STATE_70(22); }
NATIVE(0xB5BDC0, machine_rider_starts, OBJ, 0) { STATE_70(23); }
NATIVE(0xB5BE1D, machine_rider_throws, OBJ, 0) { STATE_70(24); }
NATIVE(0xB5BE8C, machine_rider_throws_back, OBJ, 0) { STATE_70(25); }
NATIVE(0xB5BEB5, machine_rider_waits, OBJ, 0) { STATE_70(26); }
NATIVE(0xB5BEC4, machine_second_falls, OBJ, 0) { STATE(27); }
NATIVE(0xB5BED6, machine_second_bounces, OBJ, 0) { STATE(28); }
NATIVE(0xB5BEF1, machine_second_goes, OBJ, 0) { STATE(29); }
NATIVE(0xB5BF24, machine_second_is_over, OBJ, 0) { STATE(30); }
NATIVE(0xB5BF3B, machine_second_is_gone, OBJ, 0) { STATE_70(31); }
NATIVE(0xB5BF5C, machine_second_waits, OBJ, 0) { STATE(32); }
NATIVE(0xB5BF83, machine_second_counter, OBJ, 0) { STATE(33); }
NATIVE(0xB5BFA2, machine_first_waits, OBJ, 0) { STATE(34); }
NATIVE(0xB5BFC5, machine_wait_then_swing, OBJ, 0) { STATE_70(35); }
NATIVE(0xB5C002, machine_swings_up_then_jets, OBJ, 0) { STATE(36); }
NATIVE(0xB5C01A, machine_starts_from_above, OBJ, 0) { STATE(37); }
NATIVE(0xB5C03F, machine_falls_from_above, OBJ, 0) { STATE(38); }
NATIVE(0xB5C049, machine_state_39, OBJ, 0) { STATE_70(39); }
NATIVE(0xB5C04C, machine_waits_for_counter, OBJ, 0) { STATE(40); }

/* ---- the part below, type $46C ---- */

/* $B5CC2D: a part moves along with the machine */
static void move_along(void) { u16 o = this_object(); OBJ_X(o) += StepX; OBJ_Y(o) += StepY; }
NATIVE(0xB5CC2D, move_along, RTS, Y) { ASSUME(cpu.y == CurObject); move_along(); }
NATIVE(0xB5CC29, move_along_far, RTL, Y) { native_move_along(); }                   /* for another bank; no caller found */

/* $B5CC42: the Kong who jumped on it is thrown up and to the side */
static void throw_up(u16 kong)
{
    if (!ask_kong(0x13)) return;
    AskKongValue0 = OBJ_X(this_object()) >= OBJ_X(kong) ? 0xFC00 : 0x0400;
    AskKongValue1 = 0xFB00;
    AskKongValue2 = 0;
}
NATIVE(0xB5CC42, throw_up, RTS, X) { ASSUME(cpu.x == CurObject); throw_up(held(cpu.y)); cpu.x = CurObject; }

/* $B5CDE5: the jets run faster while a part is loose */
static void speed_up_jets(void)
{
    if (Jet1 == 0) return;
    u16 one = held(Jet1), two = held(Jet2);
    OBJ_ANIM_SPEED(one) += 0x10;
    OBJ_5C(one) = 1;
    OBJ_ANIM_SPEED(two) = OBJ_ANIM_SPEED(one);
    OBJ_5C(two) = 1;
}
NATIVE(0xB5CDE5, speed_up_jets, RTS, 0) { speed_up_jets(); }

/* $B5CACF: its colours glow (as for the snowman, but three of them): brighter while +$4C is set, then darker again. Returns the carry flag, which goes into
 * the random numbers of state 14. */
static bool glow(bool carry)
{
    u16 o = this_object();
    if (OBJ_4C(o) == 0) {
        if (OBJ_4E(o) == 0) return carry;
        OBJ_4E(o)--;
    } else {
        if (OBJ_4E(o) == 0x1F) return true;
        OBJ_4E(o)++;
    }
    Tmp1A = OBJ_4E(o) & 0x1C;
    u16 colours = 0xFD96 + (Tmp1A >> 1) + Tmp1A;
    W16(0xA69C) = b5w(colours);
    W16(0xA69E) = b5w(colours + 2);
    W16(0xA6A0) = b5w(colours + 4);
    W16(0xA69A) = (W16(o + 0x1F) & 0x0E) << 3 | 0x8D;
    return false;
}
NATIVE(0xB5CACF, machine_glow, RTS, X | Y | C) { cpu.c = glow(cpu.c); }

/* $B5CB80: true = a Kong jumped on it and the frame is done. It is hurt only when it is out. */
static bool below_jumped_on(bool out)
{
    u16 o = this_object(), result;
    load_own_hit_box();
    if (!kong_contact(0x459, &result) || result != 2) return false;
    throw_up(held(cpu.y));
    if (out) {
        OBJ_STATE(o) = 6;
        OBJ_MOVEMENT(o) = 0x15;
        OBJ_YSPEED(o) = 0x180;
        OBJ_CONSTANTS(o) = rom16(0xFF1BCA);
        BossFlags &= ~HAS_BOBBED;
        OBJ_STATE(held(BossObject)) = 5;
        OBJ_XTARGET(BossObject) = 0;
    }
    return true;
}

static void set_flame(u16 flame, u16 animation) { if (OBJ_ANIMATION(flame) != animation) set_animation_of(flame, animation); } /* $B5CC18 */
static void flames(bool one, bool two) { set_flame(held(Flame1), one ? 0x295 : 0x294); set_flame(held(Flame2), two ? 0x295 : 0x294); }
/* $B5CBC4: which flame burns: by where it speeds up to */
static void choose_flames(void)
{
    u16 o = this_object(), d = OBJ_XSPEED(o) - OBJ_XTARGET(o);
    if ((minus(d) ? negate(d) : d) < 0x80) { bool up = OBJ_64(o) >= OBJ_Y(o); flames(up, up); }
    else if (minus(d)) { set_flame(held(Flame2), 0x295); set_flame(held(Flame1), 0x294); }
    else flames(true, false);
}
NATIVE(0xB5CBC4, choose_flames, RTS, 0) { choose_flames(); }

static void rise_or_sink(u16 step) { OBJ_YSPEED(this_object()) += step; limit_y_speed(0x80); run_movement_by(3); }
/* $B5CB1E: flies above the Kong */
static void follow_kong(void)
{
    u16 o = this_object();
    OBJ_5C(o) = OBJ_X(held(ActiveKong));
    OBJ_XTARGET(o) = OBJ_62(o) = (OBJ_5C(o) - OBJ_X(o)) << 2;
    run_movement();
    OBJ_64(o) = OBJ_5E(o) != 0 ? 0x1CB : 0x1A8;
    rise_or_sink(OBJ_64(o) < OBJ_Y(o) ? -8 : 6);
    choose_flames();
}
NATIVE(0xB5CB1E, follow_kong, RTS, X) { follow_kong(); cpu.x = CurObject; }

static u16 clamp(u16 v, u16 least, u16 most) { if (v <= least) v = least; if (v > most) v = most; return v; }      /* in this order: at the left end of the room least is above most */
static void set_beam_ends(void)                 /* $B5C996: both inside the picture */
{
    BeamFrom = OBJ_X(this_object());
    BeamFrom = clamp(BeamFrom, CameraX + 8, CameraX + 0xF8);
    BeamTo = clamp(BeamTo, CameraX + 0x10, CameraX + 0xF0);
}
static u16 below_place(void) { return OBJ_Y(held(BossObject)) - 0x36; }

static void below_slides_out(void)              /* state 2 */
{
    u16 o = this_object();
    move_along();
    if (below_jumped_on(true)) return;
    run_movement();
    Tmp1A = below_place() + OBJ_6C(o);
    if (minus((Tmp1A - OBJ_Y(o)) ^ OBJ_YSPEED(o))) { OBJ_Y(o) = Tmp1A; OBJ_STATE(o) = 5; }
}
static void below_slides_in(void)               /* state 4 */
{
    u16 o = this_object();
    move_along();
    if (below_jumped_on(false)) return;
    run_movement();
    Tmp1A = below_place();
    if (minus((Tmp1A - OBJ_Y(o)) ^ OBJ_YSPEED(o))) { OBJ_Y(o) = Tmp1A; OBJ_STATE(o) = 0; }
}
static void below_bounces(void)                 /* state 6: hit: it bounces in its place */
{
    u16 o = this_object();
    move_along();
    run_movement();
    if (below_place() < OBJ_Y(o)) {
        OBJ_Y(o) = below_place();
        play_level_sound(0x3D);
        u16 v = OBJ_YSPEED(o) >> 1;
        Tmp1A = v;
        v = (v >> 1) + Tmp1A;                   /* three quarters */
        if (v < 0x80) { OBJ_STATE(o) = 0; OBJ_YSPEED(o) = 0; return; }
        OBJ_YSPEED(o) = -v;
        if (!(BossFlags & HAS_BOBBED)) { BossFlags |= HAS_BOBBED; push_boss(0x60, 0x400); }
    }
    speed_up_jets();
}
static void below_rises(void)                   /* state 8: free */
{
    u16 o = this_object();
    rise_or_sink(-8);
    if (OBJ_Y(o) >= 0x1B1) return;
    OBJ_STATE(o)++;
    OBJ_MOVEMENT(o) = 0x105;                    /* $B5CB6E */
    OBJ_XTARGET(o) = OBJ_62(o) = 0x80;
    OBJ_60(o) = 0x3030;
    OBJ_5E(o) = 0;
}
static void below_hunts(void)                   /* state 9 */
{
    u16 o = this_object();
    follow_kong();
    if (OBJ_5E(o) == 0 || --OBJ_5E(o) != 0) return;
    OBJ_4C(o) = 1;                              /* glows */
    OBJ_STATE(o)++;
    OBJ_5E(o) = b5w(stage_below() + 4);
}
static void below_aims(void)                    /* state 10 */
{
    u16 o = this_object();
    follow_kong();
    if (OBJ_5E(o) == 0) return;
    if (b5w(stage_below() + 6) < OBJ_5E(o)) BeamTo = OBJ_X(held(ActiveKong));
    if (--OBJ_5E(o) == 0) {
        play_sound(0x662);
        BeamTime = 4;
        OBJ_4C(o) = 0;
        W16(0x15E2) = 0x1B;
        ShotClock = 9;
        OBJ_5E(o) = 25;
        OBJ_STATE(o)++;
    }
    set_beam_ends();
}
static void below_strikes(void)                 /* state 11 */
{
    u16 o = this_object();
    follow_kong();
    if (OBJ_5E(o) == 0) return;
    if (--OBJ_5E(o) == 0) {
        OBJ_STATE(o) = 9;
        u16 record = stage_below(), least = b5w(record), most = b5w(record + 2);
        OBJ_5E(o) = random_below(most - least, most >= least) + least;
    }
    set_beam_ends();
}
static void below_falls(void)                   /* state 15 */
{
    u16 o = this_object();
    if (OBJ_Y(o) >= 0x259) {
        spawn_level_prize(0x17A);
        spawn_hidden(0x20);
        Below = 0;
        remove_and_end();
        return;
    }
    OBJ_YSPEED(o) += 0x28;
    run_movement_by(3);
}
static void below_sputters(bool carry)          /* state 14: the flames go on and off by chance; it sinks and rises. The carry flag is left over from many places. */
{
    u16 o = this_object();
    if (--OBJ_68(o) == 0) {
        OBJ_STATE(o)++;
        remove_object_y(held(Flame1));
        remove_object_y(held(Flame2));
        below_falls();
        return;
    }
    if (--OBJ_6A(o) == 0) {
        OBJ_6A(o) = random_below(4, carry) + 3;
        bool on;
        if (OBJ_Y(o) < 0x210) on = carry = false;
        else if (OBJ_Y(o) >= 0x228) on = carry = true;
        else on = carry = random_below(4, false) >= 2;
        OBJ_VISIBLE(held(Flame1)) = OBJ_VISIBLE(held(Flame2)) = on ? 0x8001 : HIDDEN;
    }
    OBJ_YSPEED(o) += (OBJ_VISIBLE(held(Flame1)) & 0x4000 ? 0x28 : -0x28) + carry;
    run_movement();
}
static void below_dies(bool carry)              /* state 13 */
{
    u16 o = this_object();
    if (--OBJ_68(o) != 0) { run_movement(); return; }
    OBJ_STATE(o)++;
    OBJ_XTARGET(o) = 0;
    OBJ_68(o) = 500;
    OBJ_MOVEMENT(o) = 0x0D;
    OBJ_6A(o) = 1;
    below_sputters(carry);
}
static void below_starts_dying(void)            /* state 12 */
{
    u16 o = this_object();
    OBJ_STATE(o)++;
    OBJ_MOVEMENT(o) = 7;
    OBJ_XTARGET(o) = 0x40;
    OBJ_YTARGET(o) = 0x30;
    OBJ_60(o) = 0x202;
    OBJ_64(o) = 0x101;
    run_movement_by(7);
    OBJ_5E(o) = OBJ_Y(o) + 0x30;
    OBJ_YSPEED(o) = 0x300;
    OBJ_68(o) = 200;
    flames(false, false);
    below_dies(false);
}
static void below_state(u16 state, bool carry)
{
    u16 o = this_object();
    switch (state) {
    case 0: case 5: move_along(); below_jumped_on(true); break;
    case 1:
        OBJ_STATE(o)++;
        OBJ_YSPEED(o) = 0xFF80;
        OBJ_MOVEMENT(o) = 3;
        below_slides_out();
        break;
    case 2:  below_slides_out(); break;
    case 3:
        OBJ_STATE(o) = 4;
        OBJ_MOVEMENT(o) = 3;
        OBJ_YSPEED(o) = 0x80;
        below_slides_in();
        break;
    case 4:  below_slides_in(); break;
    case 6:  below_bounces(); break;
    case 7:  if (--OBJ_5E(o) == 0) { OBJ_STATE(o)++; play_sound(0x668); } break;
    case 8:  below_rises(); break;
    case 9:  below_hunts(); break;
    case 10: below_aims(); break;
    case 11: below_strikes(); break;
    case 12: below_starts_dying(); break;
    case 13: below_dies(carry); break;
    case 14: below_sputters(carry); break;
    case 15: below_falls(); break;
    default: ASSUME(!"a state of the part below: 0-15");
    }
}
NATIVE(0xB5C7E3, machine_below, OBJ, 0) { enter_state(); RANGES; below_state(state_index(), glow(cpu.c)); }
#define BELOW(n) enter_state(); RANGES; below_state(n, cpu.c)
NATIVE(0xB5C809, machine_below_0, OBJ, 0) { BELOW(0); }
NATIVE(0xB5C813, machine_below_1, OBJ, 0) { BELOW(1); }
NATIVE(0xB5C820, machine_below_2, OBJ, 0) { BELOW(2); }
NATIVE(0xB5C84D, machine_below_3, OBJ, 0) { BELOW(3); }
NATIVE(0xB5C85B, machine_below_4, OBJ, 0) { BELOW(4); }
NATIVE(0xB5C882, machine_below_5, OBJ, 0) { BELOW(5); }
NATIVE(0xB5C88C, machine_below_6, OBJ, 0) { BELOW(6); }
NATIVE(0xB5C8D9, machine_below_7, OBJ, 0) { BELOW(7); }
NATIVE(0xB5C8EA, machine_below_8, OBJ, 0) { BELOW(8); }
NATIVE(0xB5C912, machine_below_9, OBJ, 0) { BELOW(9); }
NATIVE(0xB5C92F, machine_below_10, OBJ, 0) { BELOW(10); }
NATIVE(0xB5C972, machine_below_11, OBJ, 0) { BELOW(11); }
NATIVE(0xB5C9D4, machine_below_12, OBJ, 0) { BELOW(12); }
NATIVE(0xB5CA0D, machine_below_13, OBJ, 0) { BELOW(13); }
NATIVE(0xB5CA2E, machine_below_14, OBJ, 0) { BELOW(14); }
NATIVE(0xB5CAA0, machine_below_15, OBJ, 0) { BELOW(15); }

/* ---- the piece on top, type $470 ---- */

static u16 top_place(void) { return OBJ_Y(held(BossObject)) - 0x24 + OBJ_6C(this_object()); }

/* by the distance to the Kong: 0, 2, 4 -> where in a list of three words; borders $28, $50 */
static u16 by_distance(u16 borders)
{
    u16 o = this_object(), d = distance(OBJ_X(held(ActiveKong)), OBJ_X(o)), i = 0;
    while (d >= b5w(borders + i)) { i += 2; ASSUME(i <= 4); }
    return i;
}
/* $B5CE52: looks at the Kong */
static void top_looks(void)
{
    u16 o = this_object();
    bool kong_left = !minus(OBJ_X(o) - OBJ_X(held(ActiveKong)));
    OBJ_FRAME(o) = b5w((kong_left ? 0xCE82 : 0xCE88) + by_distance(0xCE7C));
}
NATIVE(0xB5CE52, top_looks, RTS, X) { top_looks(); cpu.x = CurObject; }

/* $B5CE02: true = it was hit, by a jump in the first level, by a barrel in the second, and the frame is done */
static bool top_hit(void)
{
    u16 o = this_object(), result, by = 0;
    if (FIRST_LEVEL) {
        load_own_hit_box();
        if (!kong_contact(0x459, &result) || result != 2) return false;
        by = held(cpu.y);
    } else if (!struck_by(0x38)) return false;  /* bug: Y is 0 then, not the Kong: the word at $12 decides to which side he is thrown */
    BossFlags &= ~TOP_OPEN;
    play_level_sound(0x3D);
    throw_up(by);
    OBJ_STATE(o) = 5;
    OBJ_YSPEED(o) = 0x180;
    push_boss(0x60, 0x400);
    OBJ_STATE(held(BossObject)) = 7;
    OBJ_XTARGET(BossObject) = 0;
    return true;
}
static void top_leaves(void)                    /* state 9 */
{
    u16 o = this_object();
    if (OBJ_Y(o) < 0xC0) {
        u16 other = held(OBJ_62(o));
        Top = 0;
        remove_object_y(other);
        remove_and_end();
        return;
    }
    OBJ_YSPEED(o) -= 10;
    run_movement();
}
static void top_rattles(void)                   /* state 8: from side to side, down into the machine; then its rider comes out */
{
    u16 o = this_object(), b = held(BossObject);
    u16 right = W8(o + 0x60), left = W8(o + 0x61);
    if ((u16)(right + OBJ_X(b)) < OBJ_X(o) || (u16)(OBJ_X(b) - left) >= OBJ_X(o)) { OBJ_XSPEED(o) = -OBJ_XSPEED(o); play_sound(0x66A); }
    if ((u16)(OBJ_Y(b) - 12) >= OBJ_Y(o)) { run_movement(); return; }
    OBJ_STATE(o)++;
    OBJ_X(o) = OBJ_X(b);
    OBJ_XSPEED(o) = OBJ_YSPEED(o) = 0;
    Rider = spawn_part(0x13C);
    OBJ_5E(Rider) = 60;
    OBJ_ANIM_SPEED(Rider) = 0x180;
    play_sound(0x668);
    OBJ_62(o) = spawn_part(0x168);
    OBJ_STATE(NewObject) = 2;
    top_leaves();
}
static void top_slides_out(void)                /* state 2: after 100 frames */
{
    u16 o = this_object();
    move_along();
    top_looks();
    if (--OBJ_5E(o) == 0) { OBJ_YSPEED(o) = 0xFFC0; OBJ_STATE(o)++; }
}
static void top_state(u16 state)
{
    u16 o = this_object();
    switch (state) {
    case 0: move_along(); break;
    case 1: OBJ_5E(o) = 100; OBJ_STATE(o)++; top_slides_out(); break;
    case 2: top_slides_out(); break;
    case 3:
        move_along();
        top_looks();
        run_movement();
        if (top_place() >= OBJ_Y(o)) { OBJ_Y(o) = top_place(); OBJ_STATE(o)++; }
        break;
    case 4: move_along(); if (!top_hit()) top_looks(); break;
    case 5:                                     /* bounces */
        move_along();
        OBJ_YSPEED(o) -= 10;
        run_movement();
        if (top_place() >= OBJ_Y(o)) {
            OBJ_Y(o) = top_place() + 1;
            play_level_sound(0x3D);
            u16 v = negate(OBJ_YSPEED(o)) >> 1;
            Tmp1A = v;
            v = (v >> 1) + Tmp1A;
            if (v < 0x80) { OBJ_STATE(o) = 4; OBJ_YSPEED(o) = 0; break; }
            OBJ_YSPEED(o) = v;
        }
        speed_up_jets();
        break;
    case 6: move_along(); top_looks(); break;
    case 7:
        OBJ_FRAME(o) = 0x363D;
        OBJ_STATE(o)++;
        OBJ_XSPEED(o) = 0x200;
        OBJ_60(o) = 0x101;
        OBJ_YSPEED(o) = 0x80;
        OBJ_MOVEMENT(o) = 1;
        top_rattles();
        break;
    case 8: top_rattles(); break;
    case 9: top_leaves(); break;
    default: ASSUME(!"a state of the top: 0-9");
    }
}
NATIVE(0xB5CC65, machine_top, OBJ, 0) { enter_state(); top_state(state_index()); }
#define TOP(n) enter_state(); top_state(n)
NATIVE(0xB5CC7C, machine_top_0, OBJ, 0) { TOP(0); }
NATIVE(0xB5CC82, machine_top_1, OBJ, 0) { TOP(1); }
NATIVE(0xB5CC8A, machine_top_2, OBJ, 0) { TOP(2); }
NATIVE(0xB5CC9E, machine_top_3, OBJ, 0) { TOP(3); }
NATIVE(0xB5CCC0, machine_top_4, OBJ, 0) { TOP(4); }
NATIVE(0xB5CCCC, machine_top_5, OBJ, 0) { TOP(5); }
NATIVE(0xB5CD1C, machine_top_6, OBJ, 0) { TOP(6); }
NATIVE(0xB5CD25, machine_top_7, OBJ, 0) { TOP(7); }
NATIVE(0xB5CD41, machine_top_8, OBJ, 0) { TOP(8); }
NATIVE(0xB5CDBF, machine_top_9, OBJ, 0) { TOP(9); }

/* ---- who rides on it in the second level, type $494 ---- */

static u16 rider_place(void) { return OBJ_Y(held(BossObject)) - 0x27 + OBJ_6C(this_object()); }
/* $B5CFE7 */
static void rider_looks(void)
{
    u16 o = this_object();
    OBJ_FRAME(o) = b5w(0xD020 + by_distance(0xD01A));
    if (OBJ_X(o) >= OBJ_X(held(ActiveKong))) OBJ_ATTR(o) &= ~ATTR_FLIP_X; else OBJ_ATTR(o) |= ATTR_FLIP_X;
}
NATIVE(0xB5CFE7, rider_looks, RTS, 0) { rider_looks(); }

/* $B5CF75: goes down, not deeper than its place; true = it is there */
static bool rider_sinks(void)
{
    u16 o = this_object();
    OBJ_YSPEED(o) -= 0x23;
    if (minus(OBJ_YSPEED(o))) limit_y_speed(0x100);
    run_movement();
    if (rider_place() < OBJ_Y(o)) return false;
    OBJ_Y(o) = rider_place();
    return true;
}
NATIVE(0xB5CF75, rider_sinks, RTS, C | X) { ASSUME(cpu.y == CurObject); cpu.c = rider_sinks(); cpu.x = CurObject; }

/* $B5CFAB: true = a barrel has hit it */
static bool rider_hit(void)
{
    u16 o = this_object();
    if (!struck_by(0x38)) return false;
    OBJ_STATE(o) = 5;
    OBJ_YSPEED(o) = 0;
    u16 b = held(BossObject);
    OBJ_XTARGET(b) = 0;
    TurnRate = 10;
    OBJ_STATE(b) = 20;
    set_animation(0x29C);
    OBJ_ANIM_SPEED(o) = 0x600;
    BossFlags &= ~TOP_OPEN;
    push_boss(0x60, 0x400);
    return true;
}
static u16 slow_animation(void) { return OBJ_ANIM_SPEED(this_object()) -= 8; }                 /* $B5CFA2 */

static void rider_throws_one(void)              /* state 4: goes up a little and comes back */
{
    move_along();
    if (rider_sinks()) OBJ_STATE(this_object()) -= 2;
    if (!rider_hit()) rider_looks();
}
static void rider_state(u16 state)
{
    u16 o = this_object();
    switch (state) {
    case 0:
        move_along();
        if (--OBJ_5E(o) == 0) { OBJ_YSPEED(o) = 0xFF80; OBJ_STATE(o)++; OBJ_STATE(held(BossObject)) = 21; }
        break;
    case 1:
        move_along();
        rider_looks();
        run_movement();
        if (rider_place() >= OBJ_Y(o)) { OBJ_Y(o) = rider_place(); OBJ_STATE(o)++; }
        break;
    case 2: move_along(); if (!rider_hit()) rider_looks(); break;
    case 3: OBJ_YSPEED(o) = 0x280; play_sound(0x60C); OBJ_STATE(o)++; rider_throws_one(); break;
    case 4: rider_throws_one(); break;
    case 5:                                     /* hit: turns round and round, slower and slower */
        move_along();
        rider_sinks();
        if (slow_animation() < 0x3C0) { OBJ_STATE(o)++; OBJ_YSPEED(o) = 0; OBJ_STATE(held(Third)) = 3; }
        animate_and_end();
        break;
    case 6:                                     /* sinks into the machine, which falls then */
        move_along();
        OBJ_YSPEED(o) += 2;
        run_movement();
        slow_animation();
        if (OBJ_Y(o) < OBJ_Y(held(BossObject))) { animate_and_end(); break; }
        OBJ_STATE(BossObject) = 27;
        Rider = 0;
        remove_and_end();
        break;
    default: ASSUME(!"a state of the rider: 0-6");
    }
}
NATIVE(0xB5CEB0, machine_rider, OBJ, 0) { enter_state(); rider_state(state_index()); }
#define RIDER(n) enter_state(); rider_state(n)
NATIVE(0xB5CEC1, machine_rider_0, OBJ, 0) { RIDER(0); }
NATIVE(0xB5CEDC, machine_rider_1, OBJ, 0) { RIDER(1); }
NATIVE(0xB5CEFE, machine_rider_2, OBJ, 0) { RIDER(2); }
NATIVE(0xB5CF0A, machine_rider_3, OBJ, 0) { RIDER(3); }
NATIVE(0xB5CF19, machine_rider_4, OBJ, 0) { RIDER(4); }
NATIVE(0xB5CF2E, machine_rider_5, OBJ, 0) { RIDER(5); }
NATIVE(0xB5CF4B, machine_rider_6, OBJ, 0) { RIDER(6); }
