/* The Kongs, 8: ropes on the map, and objects to hang on to ($B8C75A-$B8CB99). docs/kongs.md
 * The results of the looks at the map lie in $3A (one end), $3C (the other end), $3E (X), $40 (Y). */
#include "kong.h"

enum { ROPE_LEVEL = 0x0800, ROPE_UPRIGHT = 0x1000 };                    /* bits of a tile's kind (TileHere, TileBelow) */
static u16 hands_above_feet(void) { return this_data() == KONG_1_DATA ? 0x28 : 0x35; }

/* ---- level ropes ---- */

static void remember_rope_ends(u16 x) { Tmp3A = (x & 0xFFF0) + RopeLeft; Tmp3C = Tmp3A + RopeRight; }

/* $B8CA00: does the rope go on at this X? */
static bool rope_at(u16 x) { height_at(this_object(), x, Tmp40); return TileBelow & ROPE_LEVEL; }
NATIVE(0xB8CA00, rope_at, RTS, X | Z) { x_is_this(); cpu.z = !rope_at(cpu.a); cpu.x = CurObject; }

/* $B8C9C7: ends of the rope's piece at the Kong, and of the ones beside it */
static void find_rope_ends(void)
{
    remember_rope_ends(OBJ_X(this_object()));
    if (rope_at(Tmp3A - 0x10)) Tmp3A -= 0x10;
    if (rope_at(Tmp3C + 0x10)) Tmp3C += 0x10;
}

static void look_for_level_rope(void)           /* 40 pixels above the feet */
{
    u16 k = this_object();
    Tmp3E = OBJ_Y(k) - 0x28;
    Tmp40 = height_at(k, OBJ_X(k), Tmp3E);
}
static void rope_height_by_tile(void) { if (!(TileBelow & TileHere & ROPE_LEVEL)) Tmp40 = (Tmp3E & 0xFFE0) + 1; }

/* $B8C959: while it hangs there */
void rope_at_hands(void)
{
    look_for_level_rope();
    if (!(TileBelow & ROPE_LEVEL)) { remember_rope_ends(OBJ_X_BEFORE(this_object())); return; }      /* it has gone past the end */
    rope_height_by_tile();
    find_rope_ends();
}
NATIVE(0xB8C959, rope_at_hands, RTS, X) { rope_at_hands(); cpu.x = CurObject; }

/* $B8C990: true: the hands are at a rope or have passed one in this frame. The ends count only then. */
static bool level_rope_here(void)
{
    look_for_level_rope();
    if (!(TileBelow & ROPE_LEVEL)) return false;
    rope_height_by_tile();
    u16 k = this_object(), feet = Tmp40 + 0x28;
    if (feet != OBJ_Y(k)) {
        bool below = feet >= OBJ_Y(k), below_before = feet >= OBJ_Y_BEFORE(k);
        Tmp1A = Tmp1A >> 1 | (below ? 0x8000 : 0);
        if (below == below_before) return false;
    }
    find_rope_ends();
    return true;
}
NATIVE(0xB8C990, level_rope_here, RTS, X | C) { cpu.c = !level_rope_here(); cpu.x = CurObject; }

/* ---- upright ropes ---- */

/* $B8CB00: is there one at this height, at X = $3E? TileBelow stays as it was. */
static bool upright_at(u16 y)
{
    u16 kept = W16(0x00A8) = TileBelow;
    Tmp40 = y;
    Tmp3A = height_at(this_object(), Tmp3E, y);
    u16 tile = TileBelow;
    TileBelow = kept;
    return tile & ROPE_UPRIGHT;
}
NATIVE(0xB8CB00, upright_at, RTS, X | Z) { x_is_this(); cpu.z = !upright_at(cpu.a); cpu.x = CurObject; }

/* $B8CA55: the rope at X = $3E. True: it goes on above and below. Else $3A: the highest place for the Kong's Y, or $3C: the lowest one; both 0: no rope. */
static bool upright_rope_at(void)
{
    u16 k = this_object();
    Tmp40 = OBJ_Y(k) - hands_above_feet();
    Tmp3E = (Tmp3E & 0xFFF0) | 3;
    Tmp3A = height_at(k, Tmp3E, Tmp40);
    if (!((TileHere | TileBelow) & ROPE_UPRIGHT)) { Tmp3A = 0; Tmp3C = 0; return false; }
    if (TileHere & ROPE_UPRIGHT) {
        if (Tmp40 >= Tmp3A && (u16)(Tmp40 - Tmp3A) >= 0x20) {
            if (upright_at(OBJ_Y(k) + 8)) { Tmp3A = 0; Tmp3C = 0xFFFF; return true; }
            Tmp40 |= 0x000F;                    /* the lower end: looks for it upwards, 16 pixels at a time */
            do { } while (!upright_at(Tmp40 - 0x10));
            Tmp3A = 0;
            Tmp3C = Tmp40 - 7;
            return false;
        }
    } else {
        bool above = upright_at((Tmp40 & 0xFFE0) - 0x1F);
        Tmp3A = above ? Tmp40 : Tmp40 + 0x20;
    }
    Tmp3A += hands_above_feet();
    Tmp3C = 0xFFFF;
    return false;
}
NATIVE(0xB8CA55, upright_rope_at, RTS, X | C) { x_is_this(); cpu.c = upright_rope_at(); cpu.x = CurObject; }

/* $B8CA0D: at the Kong's own X, while it climbs */
bool upright_rope_here(void)
{
    Tmp3E = OBJ_X(this_object());
    if (upright_rope_at()) return true;
    if ((Tmp3A | Tmp3C) == 0) { Tmp3A = Tmp40 + 1 + hands_above_feet(); Tmp3C = 0xFFFF; }
    return false;
}
NATIVE(0xB8CA0D, upright_rope_here, RTS, X | C) { cpu.c = upright_rope_here(); cpu.x = CurObject; }

/* $B8CA3C: a little in front of it (4 pixels to the right, 8 when it looks there: the rope is not in the middle of its tile, probably) */
bool upright_rope_ahead(void)
{
    if (!(LevelFlags2 & 0x0001)) { Tmp3A = 0; Tmp3C = 0; return false; }
    u16 k = this_object();
    Tmp3E = OBJ_X(k) + (looks_left(k) ? 4 : 8);
    return upright_rope_at();
}
NATIVE(0xB8CA3C, upright_rope_ahead, RTS, X | C) { bool there = LevelFlags2 & 0x0001; cpu.c = upright_rope_ahead(); if (there) cpu.x = CurObject; }

/* $B8C8CD: files the request; near an end only when the hands can reach it. True = taken */
bool file_upright_rope(bool goes_on)
{
    u16 k = this_object();
    if (!goes_on) {
        if (Tmp3C == 0) return false;
        if (Tmp3A != 0) {
            if ((u16)(Tmp3A - 0x20) >= OBJ_Y(k)) return false;
            Tmp40 = Tmp3A;
        } else {
            if ((u16)(Tmp3C + (OBJ_YSPEED(k) & 0x8000 ? 0 : 0x0C)) < OBJ_Y(k)) return false;
            Tmp40 = Tmp3C;
        }
    }
    if (!request(REQ_ROPE_UP)) return false;
    RequestArg(0) = Tmp3E;
    RequestArg(1) = Tmp40;
    return true;
}
NATIVE(0xB8C8CD, file_upright_rope, RTS, C) { if (!cpu.c) x_is_this(); cpu.c = file_upright_rope(cpu.c); }

/* ---- what is in reach ---- */

/* X of the Kong between left and right: goes there from up to 4 pixels away, from further only when it looks there. -> $3E */
static bool reach(u16 left, u16 right)
{
    u16 k = this_object();
    Tmp3E = OBJ_X(k);
    if (left >= Tmp3E) {
        if ((u16)(left - Tmp3E) >= 4 && looks_left(k)) return false;
        Tmp3E = left;
    } else if (right < Tmp3E) {
        if ((u16)(right - Tmp3E) < 0xFFFC && !looks_left(k)) return false;
        Tmp3E = right;
    }
    return true;
}

/* $B8C874: a rope of the map */
static bool grab_rope(void)
{
    if ((LevelFlags2 & 0x0002) && level_rope_here() && reach(Tmp3A, Tmp3C)) {
        if (!request(REQ_ROPE_ACROSS)) return false;
        RequestArg(0) = Tmp3E;
        RequestArg(1) = Tmp40;
        OBJ_GROUND(this_object()) = TileBelow;
        return true;
    }
    return file_upright_rope(upright_rope_ahead());
}
NATIVE(0xB8C874, grab_rope, RTS, C) { cpu.c = grab_rope(); }

/* the box of the handle: the object's own routine gives it. Bug of the original: for the second handle it takes the routine of the first one, too. */
static void find_handle_box(u16 handle, u16 d)
{
    OtherObject = handle;
    Tmp42 = KD_HANDLE_CODE(d, 0);
    Tmp44 = KD_HANDLE_BANK(d, 0);
    cpu.a = Tmp44; cpu.x = handle; cpu.y = d;
    original(handle_box_routine(Tmp42, Tmp44), RTL);
}
static bool hands_in_box(void)                  /* the hands reach from 24 to 44 pixels above the feet */
{
    u16 y = OBJ_Y(this_object()) - 0x18;
    return y >= BoxTop && (u16)(y - 0x14) < BoxBottom && reach(BoxLeft, BoxRight);
}

/* $B8C793: hangs on to a small one, climbs on a high one (8 pixels or more) */
static bool grab_handle(u16 handle)
{
    find_handle_box(handle, this_data());
    if ((u16)(BoxBottom - BoxTop) < 8) {
        if (!hands_in_box() || !request(REQ_HOOK)) return false;
        RequestArg(0) = (u16)(BoxLeft + BoxRight) >> 1;
        RequestArg(1) = BoxTop;
        RequestArg(2) = OtherObject;
    } else {
        if (!hands_in_box() || !request(REQ_HANDLE_UP)) return false;
        RequestArg(0) = Tmp42;
        RequestArg(1) = Tmp44;
        RequestObject = OtherObject;
    }
    return true;
}
NATIVE(0xB8C793, grab_handle, RTS, C) { ASSUME(cpu.y == this_data()); cpu.c = grab_handle(cpu.a); }

static void forget_handles(void) { KD_HANDLE(this_data(), 0) = 0; KD_HANDLE(this_data(), 1) = 0; }

/* $B8C911 */
static bool hands_full(void) { return MountType != 0 || Carried != 0; }
NATIVE(0xB8C911, hands_full, RTS, X | C) { cpu.c = hands_full(); }

/* $B8C75A: takes hold of the first thing in reach: a rope of the map, then the objects that have reported themselves */
void grab_handles(void)
{
    u16 d = this_data();
    if (GrabWait != 0) GrabWait--;
    else if (!hands_full() && !((LevelFlags2 & 0x0003) && grab_rope()) && KD_HANDLE(d, 0) != 0 && !grab_handle(KD_HANDLE(d, 0)) && KD_HANDLE(d, 1) != 0) grab_handle(KD_HANDLE(d, 1));
    forget_handles();
}
NATIVE(0xB8C75A, grab_handles, RTS, 0) { grab_handles(); }

/* $B8CB37, $B8CB19: the thrown partner: is a small one in reach? Then it hangs there. */
static bool thrown_reaches(u16 handle)
{
    find_handle_box(handle, this_data());
    if ((u16)(BoxBottom - BoxTop) >= 8 || !hands_in_box()) return false;
    u16 k = this_object();
    OBJ_X(k) = (u16)(BoxLeft + BoxRight) >> 1;
    OBJ_Y(k) = BoxTop + 0x2A;
    OBJ_4C(k) = OtherObject;
    return true;
}
NATIVE(0xB8CB37, thrown_reaches, RTS, C) { ASSUME(cpu.y == this_data()); cpu.c = thrown_reaches(cpu.a); }
bool handle_in_reach(void)
{
    u16 d = this_data();
    bool found = KD_HANDLE(d, 0) != 0 && (thrown_reaches(KD_HANDLE(d, 0)) || (KD_HANDLE(d, 1) != 0 && thrown_reaches(KD_HANDLE(d, 1))));
    forget_handles();
    return found;
}
NATIVE(0xB8CB19, handle_in_reach, RTS, C) { cpu.c = handle_in_reach(); }
