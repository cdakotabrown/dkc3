/* $BCF800-$BCFA43: how the Kongs stand and walk in the screens of the map, and the picture of a cabin turned round. docs/map.md
   +$5E of a Kong: where it walks to (X) or how far (negative or above $100: out of the picture), +$6A: a second place, read by its movement program (probably) */
#include "map.h"

enum { WALKS = 1, RUNS = 2, STANDS_FREE = 4 };
#define KONGS_ARE_SANE() ASSUME((ActiveKong == 0x0878 && OtherKong == 0x08E6) || (ActiveKong == 0x08E6 && OtherKong == 0x0878))
#define A_KONG(o) ASSUME((o) == 0x0878 || (o) == 0x08E6)

/* $BCF800: rows of 32 tiles in VRAM at `row` words: left and right half change places, mirrored. The words are read through RDVRAML, one at a time */
u16 mirror_rows(u16 row, u16 rows)
{
    do {
        Tmp1E = row;
        Tmp1A = 0;
        do {
            reg16(VMADDL, row);
            Tmp1C = regr16(0x2139) ^ 0x4000;
            u16 other = 0x1F - Tmp1A + Tmp1E;       /* $1E goes on with the left one, $1A counts two for each */
            reg16(VMADDL, other);
            u16 right = regr16(0x2139) ^ 0x4000;
            reg16(VMADDL, Tmp1E);
            reg16(VMDATAL, right);
            reg16(VMADDL, other);
            reg16(VMDATAL, Tmp1C);
            row = ++Tmp1E;
            Tmp1A += 2;
        } while ((s16)(Tmp1A - 0x1F) < 0);
        row += 0x10;
    } while (--rows != 0);
    return row;
}
NATIVE(0xBCF800, mirror_rows, RTL, 0) { ASSUME(cpu.x < 0x8000 && cpu.y != 0 && cpu.y <= 0x20); mirror_rows(cpu.x, cpu.y); }

/* $BCF84D: a button: they go faster, once */
void hurry(void)
{ KONGS_ARE_SANE();
    enum { HURRIED = 0x0800 };
    bool before = ScreenFlags & HURRIED;
    ScreenFlags |= HURRIED;
    if (before) return;
    u16 kong = ActiveKong, other = OtherKong;
    u16 speed = Tmp1A = OBJ_XSPEED(kong) != 0 ? 0x0200 : 0x0100;
    OBJ_ANIM_SPEED(kong) = speed;
    u16 walk = OBJ_XSPEED(kong) & 0x8000 ? 0xFC80 : 0x0380;
    OBJ_XSPEED(kong) = walk;
    OBJ_XSPEED(other) = walk;
    OBJ_ANIM_SPEED(other) = speed;
    if (ScreenWait != 0) ScreenWait = 0x40;
}
NATIVE(0xBCF84D, hurry, RTL, 0) { hurry(); }

/* $BCF888: both come on, the second one unseen when only one plays */
void show_kongs(void)
{
    ASSUME(PlayerKind < 2);
    /* The first two blocks are free: the screen's start has cleared them (51 real calls in five tours: both types 0). The two spawns below take the first free blocks; with
     * one of the two in use (invented: $08E6 = 4) the second Kong is made in the third block, and the spawn's script went astray (brk in bank $B9). */
    ASSUME(OBJ_TYPE(0x0878) == 0 && OBJ_TYPE(0x08E6) == 0);
    original(0x80807E, RTL);            /* clears what is left of the objects (probably) */
    original(0xB8806F, RTL);            /* make_kongs_1() of c/kong_start.c */
    set_active_kong(PlayerKind);        /* sets ActiveKong and OtherKong; before that they may hold anything (attract mode) */
    if (!(GameFlags & 0x4000)) OBJ_VISIBLE(OtherKong) = 0xC000;
    original(0x808081, RTL);
}
NATIVE(0xBCF888, show_kongs, RTL, 0) { show_kongs(); }

/* ---- ways to walk out ---- */
static void walk(u16 kong, u16 speed, u16 state, u16 to)
{
    OBJ_XTARGET(kong) = speed;
    OBJ_XSPEED(kong) = speed;
    OBJ_STATE(kong) = state;
    OBJ_5E(kong) = to;
}
static void exit_left(u16 kong)  { walk(kong, 0xFEE0, STANDS_FREE, 0xFFC0); }
static void exit_right(u16 kong) { walk(kong, 0x0120, WALKS, 0x0120); }
static void run_right(u16 kong, u16 speed) { walk(kong, speed, RUNS, 0x0180); OBJ_6A(kong) = 0x00C0; }
static void run_left(u16 kong, u16 speed)  { walk(kong, speed, RUNS, 0xFF80); OBJ_6A(kong) = 0x0090; }
static void run_away(u16 kong, u16 speed)  { walk(kong, speed, RUNS, 0x0180); OBJ_6A(kong) = 0x0070; }
static void fall_in(u16 kong, u16 to)      { walk(kong, 0xFD60, RUNS, to); OBJ_6A(kong) = 0x8120; OBJ_X(kong) += 0x01A0; }
static void walk_up(u16 kong)    { walk(kong, 0x0100, WALKS, 0x0098); }

void walk_out_left(void)                    /* $BCF8AC: both go out to the left */
{ KONGS_ARE_SANE();
    ScreenFlags &= ~0x0800;
    OBJ_YSPEED(OtherKong) = -OBJ_YSPEED(OtherKong);
    exit_left(OtherKong);
    exit_left(ActiveKong);
}
void walk_out_right(void)                   /* $BCF8D6: to the right */
{ KONGS_ARE_SANE();
    ScreenFlags &= ~0x0800;
    exit_right(ActiveKong);
    exit_right(OtherKong);
}
void drive_off(void)      { KONGS_ARE_SANE(); run_right(ActiveKong, 0x02A0); run_right(OtherKong, 0x0280); }          /* $BCF8F8 */
void run_out_left(void)                 /* $BCF91C; bear 10 remembers it */
{ KONGS_ARE_SANE();
    if (BearNumber == 10) W16(0x0629) |= 0x1000;
    run_left(ActiveKong, 0xFCC0);
    run_left(OtherKong, 0xFD00);
}
void run_out_right(void)  { KONGS_ARE_SANE(); run_away(ActiveKong, 0x0360); run_away(OtherKong, 0x0300); }            /* $BCF94E */
void both_fall_in(void)   { KONGS_ARE_SANE(); fall_in(ActiveKong, 0x90); fall_in(OtherKong, 0x70); }                  /* $BCF972 */
void one_falls_in(u16 kong, u16 to) { fall_in(kong, to); }                                          /* $BCF982 */
void lift_other(void)     { KONGS_ARE_SANE(); OBJ_YSPEED(OtherKong) = 0xFFD8; }                                       /* $BCF99E */
void go_to_game(void)     { KONGS_ARE_SANE(); ASSUME(CoinObject >= 0x0878 && CoinObject < 0x1480); W16(CoinObject + 0x62) = 0x18; walk_up(ActiveKong); walk_up(OtherKong); }  /* $BCF9A7 */

NATIVE(0xBCF8AC, walk_out_left, RTL, X)     { walk_out_left(); cpu.x = ActiveKong; }
NATIVE(0xBCF8C4, exit_left, RTL, X)     { A_KONG(cpu.x); exit_left(cpu.x); }
NATIVE(0xBCF8D6, walk_out_right, RTL, 0)    { walk_out_right(); }
NATIVE(0xBCF8E6, exit_right, RTL, 0)    { A_KONG(cpu.x); exit_right(cpu.x); }
NATIVE(0xBCF8F8, drive_off, RTL, X)     { drive_off(); cpu.x = OtherKong; }
NATIVE(0xBCF908, run_right, RTL, X)     { A_KONG(cpu.x); run_right(cpu.x, cpu.a); }
NATIVE(0xBCF91C, run_out_left, RTL, 0)  { run_out_left(); }
NATIVE(0xBCF93A, run_left, RTL, 0)      { A_KONG(cpu.x); run_left(cpu.x, cpu.a); }
NATIVE(0xBCF94E, run_out_right, RTL, 0) { run_out_right(); }
NATIVE(0xBCF95E, run_away, RTL, 0)      { A_KONG(cpu.x); run_away(cpu.x, cpu.a); }
NATIVE(0xBCF972, both_fall_in, RTL, 0)  { both_fall_in(); }
NATIVE(0xBCF982, one_falls_in, RTL, X | Y)  { A_KONG(cpu.x); one_falls_in(cpu.x, cpu.a); }
NATIVE(0xBCF99E, lift_other, RTL, 0)    { lift_other(); }
NATIVE(0xBCF9A7, go_to_game, RTL, 0)    { go_to_game(); }
NATIVE(0xBCF9B9, walk_up, RTL, 0)       { A_KONG(cpu.x); walk_up(cpu.x); }

/* ---- in front of what ---- */
static void put_in_layer(u16 kong, u16 priority)    /* $BCF9D7: priority = bits $3000 */
{
    Tmp1A = priority;
    OBJ_ATTR(kong) = (OBJ_ATTR(kong) & 0xCFFF) | priority;
    OBJ_ORDER(kong) = 0xEE;
}
void put_kongs_in_layer(u16 priority) { KONGS_ARE_SANE(); put_in_layer(ActiveKong, priority); put_in_layer(OtherKong, priority); }
NATIVE(0xBCF9CB, put_kongs_in_layer, RTL, 0) { put_kongs_in_layer(cpu.a); }
NATIVE(0xBCF9D7, put_in_layer, RTL, 0)       { A_KONG(cpu.x); put_in_layer(cpu.x, Tmp1A); }

/* $BCF9E6: the first one is in front of the second, or behind it and a pixel higher (Dixie and Kiddy, by who of them is second; probably) */
void order_kongs(void)
{ KONGS_ARE_SANE();
    if (OtherKong == 0x0878) { OBJ_ORDER(OtherKong) = 0xF0; OBJ_Y(ActiveKong) = 0xA1; }
    else OBJ_ORDER(ActiveKong) = 0xEC;
}
/* $BCFA04: they come back from the throwing game. The original writes +$5E twice, $30 and then $18 */
void kongs_come_back(void)
{ KONGS_ARE_SANE();
    order_kongs();
    OBJ_X(ActiveKong) = OBJ_X(OtherKong) = 0xA0;
    OBJ_XTARGET(ActiveKong) = OBJ_XSPEED(ActiveKong) = 0xFE80;
    OBJ_XTARGET(OtherKong) = OBJ_XSPEED(OtherKong) = 0xFED0;
    OBJ_5E(ActiveKong) = 0x18;
}
NATIVE(0xBCF9E6, order_kongs, RTL, 0)     { order_kongs(); }
NATIVE(0xBCFA04, kongs_come_back, RTL, 0) { kongs_come_back(); }
