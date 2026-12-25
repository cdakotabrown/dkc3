/* The boss of barrels: types 1E8 (the boss), 3EC (what makes its parts work), 0D8 (ten parts), 3F0, 3F4 (barrels), 400 ($B6CCB6-$B6D860). docs/enemies.md
 * Three rounds. Each has a row of numbers in bank $B6: address at $D7BB + (round - 1) * 2 */
#include "enemies.h"

#define BossSmoke      W16(0x1B89)       /* thing $10C; taken away when the boss has fallen (probably) */
#define Boss           W16(0x1B6B)
#define BossRound      W16(0x1B75)       /* 3, 2, 1 */
#define BossSecond     W16(0x1B6D)       /* thing $FA */
#define BossMaker      W16(0x1B6F)       /* type 3EC */
#define BossTime       W16(0x1B7D)
#define PartsAtWork    W16(0x1B7B)       /* the states of all parts, ored: 0 = all are done */
#define BossMovedX     W16(0x1B83)       /* how far the boss has come in this frame: its parts go with it */
#define BossMovedY     W16(0x1B85)
#define BarrelsThere   W16(0x1B87)
#define LastDustX      W16(0x1B93)
#define PictureX       W16(0x1B77)       /* where the picture of the boss stands: it is background */
#define PictureY       W16(0x1B79)
#define BOSS_PART(i)   W16(0x1BBB + (i) * 2)
#define ROUNDS         0xD7BB
#define PART_ATTRS     0xCCDF
enum { BOSS_PARTS = 10, SPAWN_FIRST_PART = 0xE6, SPAWN_SECOND = 0xFA, SPAWN_MAKER = 0xFC, SPAWN_SMALL_BARREL = 0xFE, SPAWN_BOUNCE = 0x100, SPAWN_BROKEN = 0x102, SPAWN_DUST = 0x104,
       SPAWN_LANDS = 0x106, SPAWN_BOSS_SMOKE = 0x10C, FLOOR_OF_ROOM = 0x308 };
/* the numbers of a round, in bytes from the start of its row */
enum { ROW_FIRST = 0, ROW_8 = 2, ROW_5 = 4, ROW_6 = 6, ROW_WAIT_1 = 8, ROW_66 = 0x0A, ROW_6A = 0x0C, ROW_LEFT = 0x0E, ROW_WAIT_2 = 0x10, ROW_BARREL_SPEED = 0x12, ROW_9 = 0x14,
       ROW_BARREL_5E = 0x16, ROW_BARREL_60 = 0x18, ROW_BARREL_THROWN = 0x1A, ROW_BROKEN_5C = 0x1C, ROW_RUN_SPEED = 0x1E, ROW_WAIT_3 = 0x20, ROW_MAKER_9 = 0x22, ROW_MAKER_10 = 0x24, ROW_RUN_66 = 0x26 };

/* $B6D7E9 */
static u16 round_row(void)          { return b6w(ROUNDS + (BossRound - 1) * 2); }
static u16 round_number(int which)  { return b6w(round_row() + which); }
NATIVE(0xB6D7E9, round_row, RTS, X | Y) { ASSUME(BossRound >= 1 && BossRound <= 3); cpu.y = round_row(); }

/* $B6D7F4 */
static u16 parts_at_work(void) { u8 all = 0; for (int i = 0; i < BOSS_PARTS; i++) all |= W8(BOSS_PART(i) + 0x38); return all; }
static void know_parts(void)   { for (int i = 0; i < BOSS_PARTS; i++) known_object(BOSS_PART(i)); }          /* the boss makes them in its first frame */
NATIVE(0xB6D7F4, parts_at_work, RTS, A | X | Y) { know_parts(); cpu.a = cpu.y = parts_at_work(); cpu.x = CurObject; }

/* $B6D836: the place of the picture. The second subtraction takes the first one's carry flag */
static u16 picture_place(u16 at, u16 camera, u16 middle) { return negate(at - camera - middle - (at < camera)); }
static void boss_places_picture(u16 o)
{
    PictureX = picture_place(OBJ_X(o), CameraX, 0x17E);
    PictureY = picture_place(OBJ_Y(o), W16(0x1975), 0x158);
}
NATIVE(0xB6D836, boss_places_picture, RTS, X) { boss_places_picture(this_object()); cpu.x = CurObject; }

/* $B6CFBF: 120 pixels wide, 128 high: throws the Kong back; then 10 frames nothing (+6C) */
static void boss_contact(u16 o)
{
    if (OBJ_6C(o) != 0 && --OBJ_6C(o) != 0) return;
    W16(0x1830) = W16(0x1840) = OBJ_X(o) - 0x3C;
    W16(0x1834) = W16(0x1844) = OBJ_X(o) + 0x3C;
    W16(0x1836) = W16(0x1846) = OBJ_Y(o) + 0x40;
    W16(0x1832) = W16(0x1842) = OBJ_Y(o) - 0x40;
    W16(0x183C) = 0;
    NoContactEffect++;
    if (kong_contact(0x8000) == KONG_NOT_TOUCHED) return;
    if (!ask_kong_action(OtherObject == OtherKong ? 0x14 : 0x13)) return;
    OBJ_6C(o) = 10;
    AskedYSpeed = -0x300;
    AskedXSpeed = OBJ_XSPEED(o) - 0x300;
    AskedValue = 0;
}
NATIVE(0xB6CFBF, boss_contact, RTS, X) { boss_contact(current_in_x()); cpu.x = CurObject; }

/* $B6D80C */
static void boss_frame(u16 o)
{
    boss_contact(o);
    BossMovedX = OBJ_X(o) - OBJ_X_BEFORE(o);
    BossMovedY = OBJ_Y(o) - OBJ_Y_BEFORE(o);
    OBJ_X(BossMaker) = OBJ_X(o) - 0x28;
    OBJ_Y(BossMaker) = OBJ_Y(o);
    boss_places_picture(o);
}
NATIVE(0xB6D80C, boss_frame, RTS, 0) { known_object(BossMaker); boss_frame(this_object()); }

/* $B6CFAA: back from the wall with 3/4 of the speed */
static void boss_bounces(u16 o, u16 speed)
{
    Tmp1A = negate(speed);
    OBJ_XSPEED(o) = half(half(Tmp1A * 3));
}
NATIVE(0xB6CFAA, boss_bounces, RTS, X) { boss_bounces(known_object(cpu.x), cpu.a); }

/* $B6D859: when all have run */
NATIVE(0xB6D859, boss_carries, RTL, 0) { this_object(); stand_on_fixed_box(0x1E); }

/* $B6CED7: the wall is broken: it falls and jumps until it lies still */
static void boss_falls(u16 o)
{
    if (OBJ_YSPEED(o) == 0) {                               /* first it only gets slower */
        u16 speed = OBJ_XSPEED(o);
        if (speed == 0) { OBJ_STATE(o)++; return; }
        u16 less = minus(speed) ? speed + 4 : speed - 4;
        OBJ_XSPEED(o) = minus(less ^ speed) ? 0 : less;
    } else {
        push_y(o, 0x30);
        u16 smoke = BossSmoke;
        if (smoke != 0) {
            push_y(smoke, 0x60);
            if (OBJ_Y(smoke) >= FLOOR_OF_ROOM) { BossSmoke = 0; remove_known_object(smoke); }
        }
    }
    if (OBJ_X(o) >= 0x3CB) { if (!minus(OBJ_XSPEED(o))) boss_bounces(o, OBJ_XSPEED(o)); }
    else if (OBJ_X(o) < 0x3B4 && minus(OBJ_XSPEED(o))) boss_bounces(o, OBJ_XSPEED(o));
    if (OBJ_Y(o) > 0x310) {                                 /* on the floor */
        OBJ_Y(o) = 0x310;
        if (OBJ_5C(o) == 0) { play_sound(0x673); OBJ_5C(o)++; }
        if (!minus(OBJ_YSPEED(o))) {
            u16 speed = OBJ_YSPEED(o) >> 1;
            if (speed < 0x100) OBJ_YSPEED(o) = 0;
            else {
                OBJ_YSPEED(o) = negate(speed);
                if (BossTime == 0) {                        /* the first time */
                    spawn(SPAWN_LANDS);
                    spawn(SPAWN_LANDS + 2);
                    spawn(SPAWN_LANDS + 4);
                    call_y(0xB58036, 0x158);        /* the level's prize */
                }
                BossTime++;
            }
        }
    }
    move_hidden_place();
}

static void boss_makes_parts(u16 o)                         /* $B6CCF3 */
{
    spawn(SPAWN_BOSS_SMOKE);
    BossSmoke = NewObject;
    split_place();
    BossRound = 3;
    OBJ_STATE(o)++;
    Boss = o;
    for (AimX = 0; AimX < BOSS_PARTS * 2; AimX += 2) {
        spawn_no_slot(SPAWN_FIRST_PART + AimX);
        W16(0x1BBB + AimX) = NewObject;
        OBJ_ATTR(NewObject) += b6w(PART_ATTRS + AimX);
    }
    spawn_no_slot(SPAWN_SECOND);
    BossSecond = NewObject;
    OBJ_ATTR(NewObject) += 0x24;
    spawn(SPAWN_MAKER);
    BossMaker = NewObject;
    OBJ_STATE(o) = 11;
}

static void barrel_boss(u16 o, u16 state)
{
    switch (state) {
    case 0:
        boss_makes_parts(o);
        return;
    case 1:
        OBJ_STATE(BossMaker) = 2;
        OBJ_STATE(o)++;
        /* fall through */
    case 2:                                                 /* waits for its maker */
        if (OBJ_STATE(BossMaker) == 0) {
            BossTime = round_number(ROW_WAIT_1);
            OBJ_STATE(BossMaker) = 8;
            OBJ_STATE(o)++;
        }
        move_hidden_place();
        break;
    case 3:                                                 /* then goes some way, not beyond $18B */
        if (--BossTime == 0) {
            OBJ_66(o) = round_number(ROW_66);
            OBJ_6A(o) = round_number(ROW_6A);
            u16 x = OBJ_X(o) - round_number(ROW_LEFT);
            OBJ_62(o) = x >= 0x18B ? x : 0x18B;
            OBJ_64(o) = OBJ_Y(o);
            OBJ_STATE(o)++;
            OBJ_MOVEMENT(o) = 0x14;
        }
        move_hidden_place();
        break;
    case 4:
        if (move_hidden_place()) {                                 /* there */
            play_sound(0x669);
            OBJ_2C(o) = OBJ_62(o);
            OBJ_32(o) = OBJ_64(o);
            OBJ_XSPEED(o) = 0;
            OBJ_STATE(o)++;
            OBJ_MOVEMENT(o) = 0;
            BossTime = round_number(ROW_WAIT_2);
        }
        break;
    case 5:                                                 /* from the beginning, sooner when no barrel is left */
        if (--BossTime == 0) OBJ_STATE(o) = 1;
        else if (BarrelsThere == 0) BossTime = 1;
        move_hidden_place();
        break;
    case 6:                                                 /* it was hit: when it has come to where it goes, and its maker is ready ... */
        if (OBJ_MOVEMENT(o) != 0 && move_hidden_place()) {
            OBJ_XSPEED(o) = 0;
            OBJ_MOVEMENT(o) = 0;
            OBJ_X_BEFORE(o) = OBJ_X(o);
            OBJ_Y_BEFORE(o) = OBJ_Y(o);
        }
        if (OBJ_STATE(BossMaker) == 0) { OBJ_STATE(BossMaker) = 9; OBJ_STATE(o)++; }
        break;
    case 7:                                                 /* ... it is thrown back */
        if (OBJ_STATE(BossMaker) == 0) {
            OBJ_STATE(BossMaker) = 10;
            OBJ_STATE(o)++;
            OBJ_MOVEMENT(o) = 2;
            OBJ_XSPEED(o) = round_number(ROW_RUN_SPEED);
            OBJ_66(o) = round_number(ROW_RUN_66);
            play_sound(0x562);
            play_sound(0x663);
            play_sound(0x764);
        }
        break;
    case 8:
        push_x(o, OBJ_66(o));
        if (minus(OBJ_XSPEED(o))) {                         /* stopped before the wall: the next round, the last one again and again */
            if (--BossRound == 0) BossRound++;
            OBJ_66(o) = 0;
            OBJ_XSPEED(o) = 0;
            OBJ_MOVEMENT(o) = 0;
            BossTime = round_number(ROW_WAIT_3);
            OBJ_STATE(o) = 5;
            OBJ_STATE(BossMaker) = 8;
            break;
        }
        move_hidden_place();
        if (OBJ_X(o) >= 0x3C0) {
            OBJ_YSPEED(o) = 1;
            OBJ_STATE(o)++;
            OBJ_MOVEMENT(o) = 1;
            BossTime = 0;
        } else if ((OBJ_X(o) & 0xFFE0) != LastDustX) {      /* dust each 32 pixels */
            LastDustX = OBJ_X(o) & 0xFFE0;
            spawn_no_slot(SPAWN_DUST);
        }
        break;
    case 9:
        boss_falls(o);
        /* fall through */
    case 10:
        boss_frame(o);
        defer_call(0xD859, THIS_BANK);
        return;
    case 11:                                                /* sleeps until the Kong has come down to it */
        if (OBJ_Y(ActiveKong) >= 0x1E0) OBJ_STATE(o) = 1;
        return;
    default: NO_SUCH_STATE;
    }
    boss_frame(o);
}
NATIVE(0xB6CCB6, barrel_boss, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    known_object(ActiveKong);
    if (state != 0) { known_object(BossMaker); ASSUME(BossRound >= 1 && BossRound <= 3); }
    if (state == 9) other_object(BossSmoke);
    if (FreezeFlags & 4) boss_places_picture(o); else barrel_boss(o, state);
}

/* ---- $B6D0A4: type 3EC: gives each of the ten parts a list of what to do and waits until all are done ---- */
static void parts_get_lists(u16 lists)                      /* $B6D14F */
{
    Tmp1C = lists;
    for (Tmp1A = 0; Tmp1A < BOSS_PARTS * 2; Tmp1A += 2) {
        u16 part = W16(0x1BBB + Tmp1A);
        OBJ_5C(part) = b6w(lists + Tmp1A);
        OBJ_STATE(part) = 2;
        OBJ_60(part) = 0;
    }
}
static void boss_maker(u16 o, u16 state)
{
    static const u8 lists[] = { [2] = ROW_FIRST, [5] = ROW_5, [6] = ROW_6, [7] = ROW_8, [8] = ROW_9, [9] = ROW_MAKER_9, [10] = ROW_MAKER_10 };
    PartsAtWork = parts_at_work();
    switch (state) {
    case 0: case 4:
        return;
    case 1:
        if (PartsAtWork == 0) OBJ_STATE(o) = 0;
        return;
    case 3:
        if (PartsAtWork == 0) OBJ_STATE(o) = swap_bytes(OBJ_STATE(o));
        return;
    case 2: case 5: case 6: case 7: case 8: case 9: case 10:
        OBJ_STATE(o) = state == 8 ? 4 : 1;
        parts_get_lists(round_number(lists[state]));
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6D0A4, boss_maker, OBJ, 0) { know_parts(); ASSUME(BossRound >= 1 && BossRound <= 3); boss_maker(entered_object(), entered_state()); }

/* ---- $B6D425: type 0D8, a part. +5C its list, +5E height beside the boss or time, +60 how often it goes back in the list ----
 * An entry: height (-128 to 99), speed / 16. From 100 on a command. */
enum { PART_COMMANDS = 0x64, PART_ENDS = 0, PART_WAITS, PART_WAITS_FOR_ALL, PART_REPEATS, PART_MAKES_BARREL, PART_SOUNDS };

static void part_swaps_state(u16 o) { OBJ_STATE(o) = swap_bytes(OBJ_STATE(o)); }
static void part_goes(u16 o)                                /* $B6D4E8 */
{
    run_movement_program(3);
    u16 y = OBJ_5E(o) + OBJ_Y(Boss);
    if (minus(OBJ_YSPEED(o)) ? y < OBJ_Y(o) : y > OBJ_Y(o)) return;
    OBJ_Y(o) = y;
    part_swaps_state(o);
}
static void part_reads_list(u16 o)                          /* $B6D493 */
{
    for (;;) {
        u16 at = OBJ_5C(o), command = sign_extend(b6w(at));
        if (minus(command) || command < PART_COMMANDS) {
            OBJ_5E(o) = command;
            u16 speed = b6b(at + 1) * 16;
            OBJ_5C(o) += 2;
            OBJ_YSPEED(o) = (u16)(OBJ_Y(Boss) + command) < OBJ_Y(o) ? negate(speed) : speed;
            OBJ_STATE(o) = 0x0203;
            part_goes(o);
            return;
        }
        switch (command - PART_COMMANDS) {
        case PART_ENDS:
            OBJ_STATE(o) = 0;
            return;
        case PART_WAITS:
            OBJ_STATE(o) = OBJ_STATE(o) << 8 | 5;
            OBJ_5C(o) += 2;
            OBJ_5E(o) = b6b(at + 1);
            return;
        case PART_WAITS_FOR_ALL:
            OBJ_STATE(o) = OBJ_STATE(o) << 8 | 4;
            return;
        case PART_REPEATS:
            if (OBJ_60(o) == 0) OBJ_60(o) = sign_extend(b6w(at + 1));
            else if (!minus(OBJ_60(o)) && --OBJ_60(o) == 0) { OBJ_5C(o) += 4; break; }
            OBJ_5C(o) = b6w(at + 2);
            break;
        case PART_MAKES_BARREL: {
            OBJ_5C(o)++;
            spawn(SPAWN_SMALL_BARREL);
            u16 barrel = NewObject;
            BarrelsThere++;
            OBJ_XSPEED(barrel) = OBJ_XTARGET(barrel) = round_number(ROW_BARREL_SPEED);
            OBJ_5E(barrel) = round_number(ROW_BARREL_5E);
            OBJ_60(barrel) = round_number(ROW_BARREL_60);
            break;
        }
        case PART_SOUNDS:
            OBJ_5C(o) += 3;
            play_sound(b6w(at + 1));
            break;
        default: ASSUME(!"a command that the table does not have");
        }
    }
}
static void boss_part(u16 o, u16 state)
{
    if (OBJ_STATE(o) != 1) { OBJ_X(o) += BossMovedX; OBJ_Y(o) += BossMovedY; }
    switch (state) {
    case 0:
        return;
    case 1: {                                               /* beside the boss, the further the Kong is away the more to the right */
        u16 x = OBJ_X(Boss) - 0x28;
        OBJ_Y(o) = OBJ_Y(Boss);
        Tmp1A = hw_multiply(magnitude(x - OBJ_X(ActiveKong)), 10) >> 8;
        OBJ_X(o) = x + Tmp1A;
        return;
    }
    case 2:
        part_reads_list(o);
        return;
    case 3:
        part_goes(o);
        return;
    case 4:
        if (PartsAtWork == 4) { OBJ_5C(o)++; part_swaps_state(o); }
        return;
    case 5:
        if (--OBJ_5E(o) == 0) part_swaps_state(o);
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6D425, boss_part, OBJ, 0)
{
    u16 o = entered_object();
    known_object(Boss); known_object(ActiveKong);
    ASSUME(entered_state() == (u8)OBJ_STATE(o));                /* the high byte: the state that comes next */
    if (entered_state() == 2) ASSUME(OBJ_5C(o) >= 0xD000 && OBJ_5C(o) < 0xD7E0 && BossRound >= 1 && BossRound <= 3);       /* the lists lie there */
    boss_part(o, entered_state());
}

/* ---- $B6D177: type 3F0, a small barrel that is thrown over the ground ---- */
/* $B6D1F1: true = broken, its routine is over */
static bool small_barrel_contact(void)
{
    if (touch_kong(0x08FB) != KONG_BEAT_IT) return false;
    spawn(SPAWN_BROKEN);
    OBJ_5C(NewObject) = round_number(ROW_BROKEN_5C);
    play_sound(0x60C);
    remove_object();
    original(0xBEC030, RTL);
    return true;
}
static void small_barrel(u16 o, u16 state)
{
    switch (state) {
    case 0:
        if (small_barrel_contact()) return;
        run_movement();
        if (--OBJ_5C(o) == 0) { OBJ_STATE(o)++; set_priority(o, 0x2000); }
        run_animation();
        return;
    case 1: {
        if (small_barrel_contact()) return;
        u16 falls = OBJ_YSPEED(o);
        run_movement_program(0x44);
        if (OBJ_Y(o) >= FLOOR_OF_ROOM) { BarrelsThere--; remove_object(); return; }
        if (on_ground_now(o)) {
            play_sound(0x770);
            OBJ_XTARGET(o) = OBJ_5E(o);
            if (falls >= 0x100) { OBJ_YSPEED(o) = negate(falls) >> 1 | 0x8000; spawn_no_slot(SPAWN_BOUNCE); }
            else if (falls != 0) OBJ_YSPEED(o) = 0;
        }
        run_animation();
        return;
    }
    case 2:
        if (--OBJ_60(o) == 0) { OBJ_STATE(o) = 0; OBJ_VISIBLE(o) = 0; }
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6D177, small_barrel, OBJ, 0) { ASSUME(BossRound >= 1 && BossRound <= 3); small_barrel(entered_object(), entered_state()); }

/* ---- $B6D228: type 3F4, the enemy that can be picked up and thrown at the boss (probably) ---- */
enum { BEETLE_IS_THROWN = 4, BEETLE_WALKS, BEETLE_STUNNED, BEETLE_WAKES, BEETLE_BEATEN, BEETLE_LEAVES };

/* $B6D09A: to the left of the boss's box? */
static bool left_of_boss(u16 boss, u16 other) { return (u16)(OBJ_X(boss) - 0x3C) >= OBJ_X(other); }
/* $B6D03F: false = `other` has run into the boss. In the middle of its height it is a hit: the boss goes back, `other` ends */
static bool misses_boss(u16 boss, u16 other)
{
    if (other == ActiveKong) return !(OBJ_COLLIDES(other) & 0x20) || left_of_boss(boss, other) || (u16)(OBJ_Y(boss) - 0x40) >= OBJ_Y(other);
    if (left_of_boss(boss, other)) return true;
    if (OBJ_STATE(boss) >= 6 || (u16)(OBJ_Y(boss) - 12) >= OBJ_Y(other) || (u16)(OBJ_Y(boss) + 0x16) < OBJ_Y(other)) return false;
    OBJ_5C(other) = 10;
    OBJ_STATE(other) = BEETLE_LEAVES;
    OBJ_STATE(BossMaker) = 7;
    OBJ_STATE(boss) = 6;
    return true;
}
NATIVE(0xB6D03F, misses_boss, RTS, X | Y | C) { known_object(BossMaker); cpu.c = misses_boss(known_object(cpu.x), known_object(cpu.y)); }

/* $B6D3E6: a splash (probably: dust) 8 pixels above it */
static void beetle_bounces_off(u16 o)
{
    spawn_splash(o);
    OBJ_Y(NewObject) -= 8;
    set_priority(NewObject, 0x3000);
}
NATIVE(0xB6D3E6, beetle_bounces_off, RTS, X) { beetle_bounces_off(this_object()); cpu.x = CurObject; }
/* $B6D3FC: true = it fell out of the room and is gone */
static bool beetle_falls_out(u16 o)
{
    if (OBJ_Y(o) < FLOOR_OF_ROOM) return false;
    BarrelsThere--;
    remove_object();
    return true;
}
NATIVE(0xB6D3FC, beetle_falls_out, RTS, X | C) { cpu.c = beetle_falls_out(this_object()); cpu.x = CurObject; }
/* $B6D410 */
static void beetle_walks_again(u16 o) { OBJ_STATE(o) = BEETLE_WALKS; OBJ_XTARGET(o) = round_number(ROW_BARREL_THROWN); }
NATIVE(0xB6D410, beetle_walks_again, RTS, X) { ASSUME(BossRound >= 1 && BossRound <= 3); beetle_walks_again(known_object(cpu.x)); }

static void beetle_beaten(void) { BarrelsThere--; be_beaten(BEETLE_BEATEN, 0x230); }       /* $B6D2E3 */
static void beetle_beaten_in_hands(u16 o)                                                  /* $B6D2D9 */
{
    if (o == W16(0x186B)) W16(0x186B) = 0;
    beetle_beaten();
}
static bool beetle_hits_boss(u16 o)
{
    if (misses_boss(Boss, o)) return false;
    beetle_bounces_off(o);
    return true;
}
/* $B6D382: true = its routine is over */
static bool beetle_contact(u16 o, u16 how)
{
    bool struck = false;
    if (touch_kong(how) < KONG_BOUNCED) {
        if (was_struck(0x38) == NOT_STRUCK) {
            if (!beetle_hits_boss(o)) return false;
            beetle_beaten();
            return true;
        }
        struck = true;
    }
    if ((struck || KongRequest == 0x11) && OBJ_STATE(o) != BEETLE_STUNNED && OBJ_STATE(o) != BEETLE_WAKES) {
        can_be_hit(o);
        OBJ_5C(o) = 0x64;
        OBJ_XTARGET(o) = 0;
        OBJ_STATE(o) = BEETLE_STUNNED;
        start_animation(0x22F);
        play_sound(0x63A);
        return true;
    }
    play_sound(0x63B);
    beetle_beaten();
    return true;
}
static void beetle_moves(u16 o) { run_movement_program(0x44); if (!beetle_falls_out(o)) run_animation(); }
static bool beetle_is_stunned(void) { original(0xBEC033, RTL); return cpu.c; }         /* the same three as in c/enemies_carried.c */
static bool beetle_strikes(u16 how) { load_hit_box(); return strike(0x40, how); }

static void beetle(u16 o, u16 state)
{
    switch (state) {
    case 0:                                                 /* falls out of the boss */
        run_movement_program(0x44);
        if (--OBJ_5C(o) == 0) { beetle_walks_again(o); start_animation(0x22A); }
        run_animation();
        return;
    case 2:
        OBJ_5C(o) = 0x3C;
        /* fall through */
    case 1: case 3:                                         /* in somebody's hands */
        original(0xBEC02D, RTL);
        run_animation();
        if (beetle_strikes(8)) beetle_beaten_in_hands(o);
        return;
    case BEETLE_IS_THROWN:
        if (beetle_strikes(0x10)) { beetle_beaten_in_hands(o); return; }
        if (beetle_hits_boss(o)) { play_sound(0x666); beetle_beaten(); return; }
        if (OBJ_CONTACT_WORD(o) & 2) { beetle_beaten_in_hands(o); return; }
        if (OBJ_CONTACT_WORD(o) & 1) {
            can_be_hit(o);
            OBJ_5C(o) = 0x46;
            OBJ_STATE(o) = BEETLE_STUNNED;
            OBJ_XTARGET(o) = 0;
        }
        run_movement();
        if (!beetle_falls_out(o)) run_animation();
        return;
    case BEETLE_WALKS:
        if (!beetle_contact(o, 0x08A8)) beetle_moves(o);
        return;
    case BEETLE_STUNNED:
        if (beetle_is_stunned() || beetle_contact(o, 0x08AB)) return;
        if (--OBJ_5C(o) == 0) { OBJ_STATE(o)++; OBJ_5C(o) = 0x3C; start_animation(0x231); }
        beetle_moves(o);
        return;
    case BEETLE_WAKES:
        if (beetle_is_stunned() || beetle_contact(o, 0x08AB)) return;
        if (--OBJ_5C(o) == 0) { cannot_be_hit(o); beetle_walks_again(o); start_animation(0x232); }
        run_animation();
        return;
    case BEETLE_BEATEN:
        beaten_flies();
        return;
    case BEETLE_LEAVES:
        run_movement();
        if (--OBJ_5C(o) == 0) { BarrelsThere--; remove_object(); } else run_animation();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6D228, beetle, OBJ, 0)
{
    u16 o = entered_object(), state = entered_state();
    known_object(Boss); known_object(BossMaker); ASSUME(BossRound >= 1 && BossRound <= 3);
    cpu.a = cpu.x = state * 2; cpu.y = o;
    original(0xBEC036, RTL);                                /* takes the message that it is picked up or thrown */
    beetle(o, cpu.x / 2);
}
NATIVE(0xB6D41E, boss_second, OBJ, 0) { entered_object(); run_movement(); }          /* type 400 */
