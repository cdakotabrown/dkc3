/* The Kongs, 10: how they come into a level ($B89CBD-$B89F1D), and how the partner comes back ($B8EF54). docs/kongs.md */
#include "kong.h"

enum { START_TABLE_1 = 0xB89E43, START_TABLE_2 = 0xB89E63 };            /* spawn numbers of Kong 1 and 2: for each way to begin a level (low byte of $0767, from 1) two, by who leads */
enum { MOUNT_START = 0xB89E33 };                                        /* for each animal: state, animation */
#define StartWay  W8(0x0767)
#define StartX    W16(0x077B)
#define StartY    W16(0x077D)
#define StartFlags W16(0x0792)                  /* 0002: looks left */

/* $B89E83 */
static void start_place(u16 kong)
{
    if (LevelFlags & 0x0002) OBJ_ATTR(kong) |= ATTR_PRIORITY;
    OBJ_X(kong) = StartX;
    OBJ_Y(kong) = StartY;
    if (StartFlags & 0x0002) OBJ_ATTR(kong) |= ATTR_FLIP_X;
}
NATIVE(0xB89E83, start_place, RTS, X) { x_is_object(); start_place(cpu.x); }

static void turn_left(u16 kong) { OBJ_ATTR(kong) |= ATTR_FLIP_X; }
static void both_turn_left(void) { if (StartFlags & 0x0002) { turn_left(active_kong()); turn_left(other_kong()); } }
NATIVE(0xB89EAC, both_turn_left, RTS, C) { both_turn_left(); }
NATIVE(0xB89EBE, turn_left, RTS, X | C) { x_is_object(); turn_left(cpu.x); }

static void numbers_on_land(u16 d, u16 column)
{
    KD_GRAVITY(d) = rom16(0xFF1840 + column);
    KD_FALL_MAX(d) = rom16(0xFF1840 + KC_FALL_MAX + column);
}
static u16 make_kong(u16 data, u32 table)
{
    ASSUME(StartWay >= 1 && StartWay <= 8 && KongInFront <= 1);         /* the tables have 8 pairs */
    AnimKong = data;
    make_object(rom16(table + ((StartWay - 1) * 2 + KongInFront) * 2));
    return CurObject = NewObject;
}
static void dress_kong(u16 kong, u16 data)
{
    start_place(kong);
    kong_first_animation(OBJ_5C(kong));
    numbers_on_land(data, data == KONG_1_DATA ? 0 : 2);
    if (LevelFlags & 0x0800) OBJ_CONSTANTS(kong) += 4;                  /* under water */
}

/* The partner behind the active one, or none. The original adds the carry by accident. */
static void place_partner(bool carry)
{
    u16 k = other_kong();
    if (!(GameFlags & GF_PARTNER)) { absent(k); return; }
    OBJ_X(k) += (looks_left(k) ? 0x20 : -0x20) + carry;
    set_state(k, STATE_FOLLOW);
    new_trail(0x1F, 1, 0, 0);
}

/* $B89CBD: makes both Kongs, whom they ride, the bird that comes along */
static void start_kongs(void)
{
    u16 k = make_kong(KONG_1_DATA, START_TABLE_1);
    Kong1Object = k;
    dress_kong(k, KONG_1_DATA);
    k = make_kong(KONG_2_DATA, START_TABLE_2);
    Kong2Object = k;
    dress_kong(k, KONG_2_DATA);
    set_active_kong(KongInFront);
    both_turn_left();
    OBJ_COLLIDES(OtherKong) = 0;
    OBJ_ORDER(OtherKong) = ORDER_OTHER;
    OBJ_COLLIDES(ActiveKong) = COLLIDES_KONG;
    OBJ_ORDER(ActiveKong) = ORDER_ACTIVE;
    k = active_kong();

    if (MountType == 0) {
        bool carry = false;
        if (Companion != 0) {
            make_thing(TYPE_COMPANION);
            u16 bird = other_object(NewObject);
            OBJ_X(bird) = OBJ_X(k);
            carry = OBJ_Y(k) >= OBJ_64(bird);
            OBJ_Y(bird) = OBJ_Y(k) - OBJ_64(bird);
            copy_layer(k, bird);
        }
        place_partner(carry);
    } else if (Mount != 0) {
        make_thing(MountType);
        u16 mount = Mount = CurObject = NewObject;
        OBJ_X(mount) = OBJ_X(k);
        OBJ_Y(mount) = OBJ_Y(k);
        OBJ_ATTR(mount) = (OBJ_ATTR(mount) & 0x0FFF) | (OBJ_ATTR(k) & 0xF000);
        set_state(mount, 1);
        mount_animation(0);
        mount_animal();
        place_partner(cpu.c);                   /* as the camera's routine leaves it */
    } else {                                    /* they are the animal */
        select_active_kong();
        u16 type = MountType;
        MountType = 0;
        turn_into_animal((u16)(type - 0x0230) >> 2);
        mount_camera();
        u16 animal = mount_index();
        set_state(this_object(), rom16(MOUNT_START + animal));
        ride_animation(rom16(MOUNT_START + 2 + animal));
    }
}
NATIVE(0xB89CBD, start_kongs, RTL, 0) { start_kongs(); }

/* $B89EC6, $B89EFB: both Kongs as they stand about elsewhere: on the map of the world and in a scene (probably) */
NATIVE(0xB89EC6, make_kongs_1, RTL, 0)
{
    AnimKong = KONG_1_DATA;
    make_object(0x01F4);
    numbers_on_land(KONG_1_DATA, 0);
    AnimKong = KONG_2_DATA;
    make_object(0x01F2);
    numbers_on_land(KONG_2_DATA, 2);
}
NATIVE(0xB89EFB, make_kongs_2, RTL, Y)
{
    AnimKong = KONG_1_DATA;
    make_object(0x01F8);
    Kong1Object = NewObject;
    AnimKong = KONG_2_DATA;
    make_object(0x01FA);
    Kong2Object = NewObject;
}

/* $B8EF54 (as $B8809C from outside): a barrel sets the partner free: it jumps out of the object being run in an arc to the active Kong */
static void free_partner(void)
{
    if ((GameFlags & GF_PARTNER) || (flags_of_active() & SF_NO_PARTNER)) return;
    GameFlags |= GF_PARTNER;
    if (MountType != 0 && Mount == 0) { show_mount_icon(); return; }
    u16 barrel = this_object(), k = other_kong();
    OBJ_X(k) = OBJ_X(barrel);
    OBJ_Y(k) = OBJ_Y(barrel);
    OBJ_ORDER(k) = (OBJ_ORDER(barrel) & 0x0040) | ORDER_OTHER;
    OBJ_ATTR(k) = (OBJ_ATTR(k) & ~ATTR_PRIORITY) | (OBJ_ATTR(barrel) & ATTR_PRIORITY);
    select_other_kong();
    set_state(k, STATE_TAG_ARC);
    new_trail(0x20, 9, 0, 0);
    kong_animation(0x09);
    CurObject = barrel;
    OBJ_5C(k) = 0x0020;
    OBJ_5E(k) = 0;
    OBJ_60(k) = 0xFA00;
    OBJ_62(k) = 0x0060;
    freeze(0x000F, 0x003C);
}
NATIVE(0xB8EF54, free_partner, RTL, 0) { free_partner(); }
NATIVE(0xB8809C, free_partner_too, RTL, 0) { free_partner(); }
