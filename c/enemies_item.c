/* Things to take that fly out of something ($B6C6FC-$B6C885): types 464, 468, 0E4; the coin behind the Koin (c/enemies_koin.c) moves with the same steps. docs/enemies.md
 * +5E its step (the high byte: the one after the first), +5C 0: taking it ends the level (probably), +64 the Y where it bounces and stays, +6C what is won */
#include "enemies.h"

#define SoundOfPrize W16(0x1BCF)        /* set to $82 when it is taken (a sound, probably) */

/* $B6C7E2: bounces at +64 with half its speed */
static void item_bounces(u16 o) { OBJ_YSPEED(o) = negate(half(OBJ_YSPEED(o))); OBJ_Y(o) = OBJ_64(o); }
NATIVE(0xB6C7E2, item_bounces, RTS, X | C) { cpu.c = OBJ_YSPEED(known_object(cpu.x)) & 1; item_bounces(cpu.x); }

/* $B6C7C8 */
static void item_can_be_taken(void)
{
    if (!kong_takes_it() || !taken_by_active_kong()) return;
    ask_kong_2A();
    SoundOfPrize = 0x82;
}
NATIVE(0xB6C7C8, item_can_be_taken, RTS, 0) { this_object(); item_can_be_taken(); }

/* $B6C70A */
enum { ITEM_APPEARS, ITEM_RISES, ITEM_FALLS, ITEM_LIES, ITEM_IS_WON, ITEM_COMES, ITEM_WAITS };
void item_moves(u16 o)
{
    switch (W8(o + 0x5E)) {
    case ITEM_APPEARS:
        play_sound_at_once(0x518);
        play_sound_at_once(0x217);
        play_sound_at_once(0x119);
        OBJ_5E(o) = swap_bytes(OBJ_5E(o));
        item_can_be_taken();
        return;
    case ITEM_RISES:
        if (run_movement()) {
            OBJ_5E(o)++;
            OBJ_XTARGET(o) = 0;
            item_bounces(o);
            OBJ_MOVEMENT(o) = 4;
        }
        if (!minus(OBJ_YSPEED(o))) set_priority(o, 0x3000);
        item_can_be_taken();
        return;
    case ITEM_FALLS:                                        /* until it is too slow to bounce again */
        run_movement();
        if (OBJ_Y(o) >= OBJ_64(o)) {
            if (OBJ_YSPEED(o) < 0x180) { OBJ_YSPEED(o) = 0; OBJ_Y(o) = OBJ_64(o); OBJ_5E(o)++; }
            else item_bounces(o);
        }
        item_can_be_taken();
        return;
    case ITEM_IS_WON:
        if (!run_movement()) return;
        SoundOfPrize = 0x82;
        if (OBJ_5C(o) == 0) { play_music(1); win_prize(OBJ_6C(o)); }
        else { GameFlags2 |= 2; OBJ_STATE(o)++; }
        return;
    case ITEM_COMES:
        if (run_movement()) OBJ_5E(o) = ITEM_LIES;
        /* fall through */
    case ITEM_LIES: case ITEM_WAITS:
        item_can_be_taken();
        return;
    default: NO_SUCH_STATE;
    }
}
NATIVE(0xB6C70A, item_moves, RTS, A | X | Y)
{
    u16 a = cpu.a, x = cpu.x, y = cpu.y;
    ASSUME(y == this_object());
    item_moves(y);
    cpu.a = a; cpu.x = x; cpu.y = y;
}

/* $B6C6FC: type 464, $B6C703: type 468: what they are is in bank BB */
NATIVE(0xB6C6FC, item_464, OBJ, 0) 
{
    u16 o = entered_object(), state = entered_state();
    ASSUME(state <= 4);
    if (state != 2) test_is_known();                        /* the prize of a bonus room looks for a Kong or a thrown thing in every state but 2 */
    item_moves(o);
    go_on_as(0xBBC81E, o, state);
}
NATIVE(0xB6C703, item_468, OBJ, 0) { u16 o = entered_object(), state = entered_state(); item_moves(o); go_on_as(0xBBC824, o, state); }

/* $B6C7F3: type 0E4: when it is taken it flies to its place in the row at the edge of the picture: +62, +64 where, +66, +6A the speeds (probably), +68 what is won */
#define PrizeRow(n)   W16(0x0609 + (n) * 2)         /* 0 = nothing there yet */
#define RowFlyer      W16(0x18E7)
static void item_for_row(u16 o, u16 state)
{
    item_moves(o);
    if (state == 0) {
        if (!kong_takes_it() || !taken_by_active_kong()) return;
        OBJ_6C(o) = 10;
        ask_kong_2A();
        OBJ_STATE(o)++;
        OBJ_5E(o) = ITEM_WAITS;
        OBJ_MOVEMENT(o) = 0x14;
        u16 n = 0;
        while (PrizeRow(n) != 0) { ASSUME(n < 16); n++; }
        OBJ_62(o) = 0x9C + 0x14 * (n + 1);
        OBJ_64(o) = 0x10;
        OBJ_66(o) = 0x14;
        OBJ_6A(o) = 0x32;
        OBJ_VISIBLE(o) = 0x8000;                            /* its place is now one in the picture, not in the level */
        OBJ_X(o) -= CameraX;
        OBJ_Y(o) -= CameraY;
        spawn_no_slot(0x25C);
        RowFlyer = NewObject;
        return;
    }
    ASSUME(state == 1);                                     /* NO_SUCH_STATE */
    if (run_movement()) { call_a(0xB4801E, OBJ_68(o)); remove_object(); }
    if (--OBJ_6C(o) == 0) play_sound(0x778);
}
NATIVE(0xB6C7F3, item_for_row, OBJ, 0) { u16 o = entered_object(); item_for_row(o, entered_state()); }
