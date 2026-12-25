/* The camera of a level, $B7D4B1-$B7E49B. docs/world.md
 * A level is covered with zones, rectangles that may touch. The camera follows a Kong, but the picture stays inside the zone the Kong is in and those
 * beside it that the picture can look into. Values with a fraction are 32 bits wide: 8 bits fraction, 24 bits pixels; FP(a) is such a value, PIXELS(a)
 * the 16 bits of its pixels. */
#include "game.h"
#include "object.h"
#include "kernel.h"
#include "world.h"

typedef struct { u32 v; } __attribute__((packed, may_alias)) u32_any;
#define FP(a)            (((u32_any *)&snes.wram[a])->v)
#define PIXELS(a)        W16((a) + 1)

/* ---- the camera's memory, $0450-$04C1. The original has the direct page there. ---- */
enum {
    PREV_TARGET_X = 0x045E, PREV_TARGET_Y = 0x0462,         /* FP: as in the frame before */
    FOLLOWED_X = 0x047A, FOLLOWED_Y = 0x047E,               /* FP: place of the object that is followed, kept inside the level */
    SPEED_X = 0x048A, SPEED_Y = 0x048E,                     /* FP: pixels per frame */
    CAMERA_X = 0x0492, CAMERA_Y = 0x0496,                   /* FP */
    TARGET_X = 0x049A, TARGET_Y = 0x049E,                   /* FP: where the camera wants to be */
};
#define ScratchA        W16(0x0450)
#define ScratchB        W16(0x0452)
#define StepLimitY       W16(0x0454)
#define FollowedObject   W16(0x0456)
#define ShakeNowX        W16(0x0458)    /* added to the speed in this frame */
#define ShakeNowY        W16(0x045A)
#define PrevFollowedY    W16(0x045C)    /* pixels */
#define RoomLeft         W16(0x0466)    /* what the picture may show now */
#define RoomRight        W16(0x0468)
#define RoomTop          W16(0x046A)
#define RoomBottom       W16(0x046C)
#define CameraSets       W16(0x0472)    /* from the level's stage: which CAMERA_SET, low byte on foot, high byte on or as an animal */
#define CameraFlags      W16(0x0474)    /* $8000: look to the side of bit 14 in this frame; $2000: y as in water, until the Kong stands on the ground */
#define LastZone         W16(0x0476)
#define CurrentZone      W16(0x0478)    /* the followed object is in it */
#define StepLimitX       W16(0x0482)    /* how fast the speed may change, 1/256 pixel per frame */
#define EaseX            W16(0x0484)    /* bytes: shifts for the change of speed and for the way that is left */
#define StepLimitYSet    W16(0x0486)
#define EaseY            W16(0x0488)
#define LastGroundY      W16(0x04A2)    /* PIXELS of TARGET_Y when the ground below was last known */
#define FollowInstead    W16(0x04A4)    /* object, 0 = the active Kong */
#define PlaceLeft        W16(0x04A6)    /* where on the picture the Kong stands when it looks left (1/256 pixel from the left edge) */
#define PlaceRight       W16(0x04A8)    /* ... right */
#define PushX            W16(0x04AA)    /* half of what is added to it; signed */
#define PlaceY           W16(0x04AC)    /* ... from the upper edge */
#define PushY            W16(0x04AE)
#define JumpRoom         W16(0x04B0)    /* in the air: how far above PlaceY's line the Kong may get before the picture goes up, less $38 pixels */
#define ShakeX           W16(0x04B2)    /* halved every 4 frames */
#define ShakeY           W16(0x04B4)
#define ShakeSigns       W16(0x04B6)    /* bit 14 x, bit 15 y */
#define CameraMaxX       W16(0x04BC)
#define CameraMaxY       W16(0x04BE)
#define SlopeWay         W16(0x1B5D)    /* scratch of the sloping zones */
#define SlopeNow         W16(0x1B5F)
#define SlopeLength      W16(0x1B61)
#define CameraMinX       W16(0x04B8)    /* $100 */
#define CameraMinY       W16(0x04BA)
#define CameraMaxYLevel  W16(0x04C0)    /* CameraMaxY as it was when the level began */
#define WaterY           W16(0x050F)    /* the line that way 2 looks at (probably water) */
#define SinkingMaxY      W16(0x189F)    /* CameraMaxY of way 4 */
#define LevelCamera      W16(0x0790)    /* from the level's header: sets */
#define LevelStartShift  W16(0x0792)    /* where the picture starts, from the Kong: bits 4, 5 128 pixels right, left; 6, 7 down, up */
#define AnimalType       W16(0x007E)    /* type of the animal that is ridden or carried along, 0 = none (probably) */

enum { SCREEN_W = 0x100, SCREEN_H = 0xE0, CAMERA_SETS = 0xFD17DA, ANIMAL_SETS = 0xFD18DB /* a byte for each animal, from CameraSets' high byte on */, FIRST_ANIMAL = 0x234 };

/* ---- zones ---- (bank $7E, numbers are byte offsets: 2, 4 ... LastZone, sorted by their left edge. 0 is the whole level.) */
#define ZONE_LEFT(z)     W16(0x995A + (z))
#define ZONE_RIGHT(z)    W16(0x9A5A + (z))
#define ZONE_TOP(z)      W16(0x9B5A + (z))
#define ZONE_BOTTOM(z)   W16(0x9C5A + (z))
#define ZONE_KIND(z)     W16(0x9D5A + (z))      /* low byte; ZONE_... */
/* neighbours: bytes, zone / 2, 0 = none */
#define TO_RIGHT(z)      W8(0x9D5B + (z))       /* the first; the next zone in the list may be a second one: second_to_right() */
enum { TO_LEFT = 0x9E5A, TO_UPPER = 0x9F5A, TO_LOWER = 0xA05A };     /* two bytes each */
enum { ZONE_BELOW = 0x03 /* number of zones that touch it from below */, ZONE_BESIDE = 0x0C /* 4: one to the right, 8: two */,
       ZONE_NOT_ENTERED = 0x20, ZONE_SLOPES = 0x40 /* its edges lead from one neighbour's to the other's */, ZONE_NOT_SEEN = 0xA0 };

static u32 fp(u16 low, u16 high) { return (u32)high << 16 | low; }

/* ---- setting up, $B7D4B1 ---------------------------------------------------------------------------------------------------------- */
/* $B7D798: the next zone after `z` that touches x's right edge */
static u16 link_right(u16 x, u16 z)
{
    do {
        do z += 2; while (ZONE_LEFT(z) != ZONE_RIGHT(x));
    } while (ZONE_TOP(x) >= ZONE_BOTTOM(z) || ZONE_TOP(z) >= ZONE_BOTTOM(x));
    TO_RIGHT(x) |= z / 2;
    if (W16(TO_LEFT + z)) W16(TO_LEFT + z + 1) |= x / 2; else W16(TO_LEFT + z) = x / 2;
    return z;
}
/* $B7D7CE: the last zone before `z` that begins where x ends. (Whether they lie above each other is not looked at.) */
static void link_one(u32 list, u16 zone) { u16 w = W16(list); if (w) w = w << 8 | w >> 8; W16(list) = w | zone / 2; }
static u16 link_down(u16 x, u16 z)
{
    do z -= 2; while (ZONE_TOP(z) != ZONE_BOTTOM(x));
    link_one(TO_LOWER + x, z);
    link_one(TO_UPPER + z, x);
    return z;
}

static u16 only(u16 v, u16 mask, u16 rest) { return (v & mask) | (rest & ~mask); }

void camera_normal(void);
static void start_camera(void);

/* $B7D4B1: the zones of the level (list at $FDC259, 5 bytes each, packed in three ways for the map formats), who touches whom, and the camera at its start */
void set_up_camera(void)
{
    for (u16 i = 0; i < 0x800; i += 2) ZONE_LEFT(i) = 0;    /* all lists of zones */
    CameraMinX = CameraMinY = 0x100;
    CameraMaxX = CameraMaxY = 0;
    u16 level = LevelNumber * 2;
    u16 end = W16(0x001E) = rom16(0xFDC25B + level), at = rom16(0xFDC259 + level);
    ASSUME((MapFormat & 15) <= 9);                          /* the table has 10 entries of 8 bytes */
    u32 format = 0xB7D73E + (MapFormat & 15) * 8;
    ZONE_RIGHT(0) = rom16(format); ZONE_BOTTOM(0) = rom16(format + 2);
    ZONE_LEFT(0) = ZONE_TOP(0) = 0x100;
    u16 mask = Tmp1A = rom16(format + 4), shift = Tmp1C = rom16(format + 6);
    u16 z = 0;
    if (at >= end) { CameraMaxX = ZONE_RIGHT(0); CameraMaxY = ZONE_BOTTOM(0); }
    else do {
        u32 p = 0xFDC259 + at;
        z += 2;
        u16 kind = rom16(p) & 15;
        if (mask) {                                         /* two corners */
            ZONE_KIND(z) = only(kind, 0xFF3F, rom16(p + 4));
            ZONE_LEFT(z)   = (rom16(p) & mask) / 2 + 0x100;
            ZONE_RIGHT(z)  = (rom16(p + 2) / 2 & mask) / 2 + 0x108;
            int n = 5 - (shift - 0xD78E);                   /* $B7D78E-$B7D793: a row of lsr, entered where it fits */
            ZONE_TOP(z)    = ((rom16(p + 1) & 0x1FFC) >> n & 0x1FFC) * 2 + 0x100;
            ZONE_BOTTOM(z) = ((rom16(p + 3) / 2 & 0x1FFC) >> n & 0x1FFC) * 2 + 0x108;
        } else if (shift == 0) {                            /* corner and size */
            ZONE_KIND(z) = only(kind, 0xFF3F, rom16(p + 2));
            ZONE_LEFT(z)   = (rom16(p) & 0x1FF0) / 2 + 0x100;
            ZONE_TOP(z)    = (rom16(p + 1) / 2 & 0x1FF0) / 2 + 0x100;
            ZONE_RIGHT(z)  = ZONE_LEFT(z) + (rom8(p + 3) * 2 + 0x20) * 4;
            ZONE_BOTTOM(z) = ZONE_TOP(z) + (rom8(p + 4) * 2 + 0x1C) * 4;
        } else {                                            /* the same for wide, low maps */
            ZONE_KIND(z) = only(kind, 0xFF3F, rom16(p + 2));
            ZONE_LEFT(z)   = (rom16(p) & 0xFFF0) / 2 + 0x100;
            ZONE_TOP(z)    = (rom16(p + 2) & 0x3F) * 8 + 0x100;
            ZONE_RIGHT(z)  = ZONE_LEFT(z) + ((rom16(p + 3) & 0x3FF) * 2 + 0x20) * 4;
            ZONE_BOTTOM(z) = (rom16(p + 4) & 0xFC) * 2 + 0x108;
        }
        if (ZONE_RIGHT(z) >= CameraMaxX) CameraMaxX = ZONE_RIGHT(z);
        if (ZONE_BOTTOM(z) >= CameraMaxY) CameraMaxY = ZONE_BOTTOM(z);
        at += 5;
    } while (at < end);

    LastZone = z;
    u16 before = 0;                                         /* kind of the zone before x */
    for (u16 x = 2; LastZone && x <= LastZone; x += 2) {
        u16 kind = ZONE_KIND(x) & 15, other = x;
        bool last = x == LastZone && before;                /* the last one has nobody to its right (after a zone without neighbours the original looks all the same) */
        before = kind;
        if (last) ;
        else if (kind & ZONE_BESIDE) {
            other = link_right(x, other);
            if ((kind & ZONE_BESIDE) != 4) {                /* two: the second one is the next in the list */
                u32 list = TO_LEFT + other + 2;
                if (W16(list)) W16(list + 1) |= x / 2; else W16(list) = x / 2;
            }
        } else if (kind) do other += 2; while (ZONE_LEFT(other) <= (u16)(ZONE_RIGHT(x) - 1));
        if (kind & ZONE_BELOW) other = link_down(x, other);
        if ((kind & ZONE_BELOW) > 1) link_down(x, other);
    }
    CurrentZone = FollowInstead = PushX = PushY = 0;
    CameraSets = LevelCamera;
    CameraMaxX -= SCREEN_W;
    CameraMaxY -= SCREEN_H;
    CameraMaxYLevel = CameraMaxY;
    camera_normal();
    start_camera();
}
NATIVE(0xB7D4B1, set_up_camera, RTL, 0) { set_up_camera(); }

/* $B7D7FB: the numbers of the level's camera set, 8 bytes at $FD17DA; another set with an animal */
void camera_normal(void)
{
    u8 number = CameraSets;
    if (AnimalType != 0) number = rom8(ANIMAL_SETS + (u8)((u16)(AnimalType - FIRST_ANIMAL) / 4 + W8(0x0473)));
    u32 set = CAMERA_SETS + number * 8;
    PlaceLeft  = rom8(set + 1) << 8;
    PlaceRight = rom8(set + 2) << 8;
    PlaceY     = rom8(set + 3) << 8;
    JumpRoom   = rom8(set + 4) << 8;
    u16 ease = rom16(set + 5);
    EaseX = ease & 0x0F0F;
    EaseY = (ease & 0xF0F0) >> 4;
    StepLimitX    = rom8(set + 7) * 8;
    StepLimitYSet = rom8(set + 8) * 8;
    PushX = PushY = 0;
}
NATIVE(0xB7D7FB, camera_normal, RTL, Y | C) { camera_normal(); cpu.c = 0; }         /* C: out of the last `* 8` of a byte */

/* $B7D931: takes over the place of an object, kept inside the level */
static void look_at_object(u16 object)
{
    FollowedObject = object;
    FP(FOLLOWED_X) = FP(FOLLOWED_Y) = 0;
    u16 x = OBJ_X(object), y = OBJ_Y(object);
    if (ZONE_LEFT(0) >= x) x = ZONE_LEFT(0);
    else if ((u16)(ZONE_RIGHT(0) - 1) < x) x = ZONE_RIGHT(0) - 1;
    else W16(FOLLOWED_X) = OBJ_X_FINE(object);
    PIXELS(FOLLOWED_X) = x;
    if (ZONE_TOP(0) >= y) y = ZONE_TOP(0);
    else if ((u16)(ZONE_BOTTOM(0) - 1) < y) y = ZONE_BOTTOM(0) - 1;
    else W16(FOLLOWED_Y) = OBJ_Y_FINE(object);
    PIXELS(FOLLOWED_Y) = y;
}

/* $B7E109: the zone of the followed object, from the last one backwards; 0 = in none */
static u16 find_zone(void)
{
    u16 z = LastZone, x = PIXELS(FOLLOWED_X), y = PIXELS(FOLLOWED_Y);
    while (x < ZONE_LEFT(z)) z -= 2;
    while (x >= ZONE_RIGHT(z)) z -= 2;
    while (y < ZONE_TOP(z) || y >= ZONE_BOTTOM(z) || x >= ZONE_RIGHT(z)) z -= 2;
    return z;
}

/* $B7D87B: a block that is used like an object ($080A) is put beside the Kong, and the zone there is looked for */
static void start_camera(void)
{
    enum { MARK = 0x080A };
    ASSUME(is_object(ActiveKong));
    u16 shift = LevelStartShift;
    OBJ_X_FRACTION(MARK) = 0;
    OBJ_X(MARK) = OBJ_X(ActiveKong) + (shift & 0x10 ? 128 : shift & 0x20 ? -128 : 0);
    OBJ_Y_FRACTION(MARK) = 0;
    OBJ_Y(MARK) = OBJ_Y(ActiveKong) + (shift & 0x40 ? 128 : shift & 0x80 ? -128 : 0);
    look_at_object(MARK);
    CurrentZone = find_zone();
}

/* ---- where the camera wants to be --------------------------------------------------------------------------------------------------- */
/* place on the picture + 2 * push, as 32 bits in the scratch words; then subject - that, not below 0 */
static void target_minus(int target, u32 from, u16 place, u16 push)
{
    u32 offset = (push & 0x8000 ? 0xFFFF0000 : 0) + (u16)(push * 2) + place;
    ScratchA = (u16)offset; ScratchB = offset >> 16;
    u32 v = from - offset;
    FP(target) = v & 0x80000000 ? 0 : v;
}

/* $B7D99B */
static void aim_x(void)
{
    u16 side = CameraFlags & 0x8000 ? CameraFlags : OBJ_ATTR(FollowedObject);
    CameraFlags &= 0x7FFF;
    target_minus(TARGET_X, FP(FOLLOWED_X), side & ATTR_FLIP_X ? PlaceLeft : PlaceRight, PushX);
}
/* $B7D9DB: way 6: the picture does not move sideways */
static void aim_x_fixed(void) { FP(TARGET_X) = 0x180 << 8; }
/* there and back in 32 steps: 0 ... 15, 15 ... 0 */
static u16 there_and_back(u16 time) { time &= 0x1F; return time < 0x10 ? time : 0x1F - time; }
/* $B7DB00: way 5: like way 0, but zone 1 and the place that is followed sway by 15 pixels in 256 frames */
static void aim_x_swaying(void)
{
    u16 sway = there_and_back(FrameCount >> 3);
    ZONE_LEFT(2) = 0x100 + sway;
    ZONE_RIGHT(2) = 0x2F0 + sway;
    PIXELS(FOLLOWED_X) += sway;
    aim_x();
}

/* $B7DAB9: way 1: the object itself */
static void aim_y_at_object(void)
{
    FP(TARGET_Y) = FP(FOLLOWED_Y);
    target_minus(TARGET_Y, FP(TARGET_Y), PlaceY, PushY);
}
/* $B7D9E6: the ground below the object, so that the picture does not jump along: way 0 */
static void aim_y(void)
{
    u16 object = FollowedObject;
    u16 above_ground = OBJ_GROUND_BELOW(object);
    if (above_ground == 0) CameraFlags &= ~0x2000;
    else if (CameraFlags & 0x2000) { aim_y_at_object(); return; }

    if (!(above_ground & 0x8000)) {
        u32 way = -((u32)above_ground << 8);
        FP(TARGET_Y) = FP(FOLLOWED_Y) - way;
        target_minus(TARGET_Y, FP(TARGET_Y), PlaceY, PushY);
        LastGroundY = PIXELS(TARGET_Y);
        return;
    }
    /* no ground in sight: the picture stays while the Kong is between $38 + JumpRoom and $C8 pixels from its upper edge as it was at the last ground */
    u32 high = FP(FOLLOWED_Y) - 0x3800;
    ScratchA = (u16)high; ScratchB = 0xFFFF;              /* left by a sum nobody uses */
    if (FP(FOLLOWED_Y) < 0x3800) { FP(TARGET_Y) = 0; return; }
    ScratchB = high >> 16;
    u32 v = high - JumpRoom;
    ScratchA = (u16)v;
    if (high < JumpRoom) { FP(TARGET_Y) = 0; return; }
    ScratchB = v >> 16;
    if ((u16)(v >> 8) >= LastGroundY) {
        u32 low = FP(FOLLOWED_Y) - 0xC800;
        ScratchA = (u16)low;
        if (FP(FOLLOWED_Y) < 0xC800) { FP(TARGET_Y) = 0; return; }
        ScratchB = low >> 16;
        if ((u16)(low >> 8) < LastGroundY) return;
        v = low;
    }
    FP(TARGET_Y) = v;
}
/* $B7DAC5: way 2: below the line WaterY the object itself, above it as in way 0 */
static void aim_y_by_line(void) { if (PIXELS(FOLLOWED_Y) >= WaterY) aim_y_at_object(); else aim_y(); }
/* $B7DACF: way 3: while it hangs on a rope that goes across, 64 pixels higher */
static void aim_y_on_ropes(void)
{
    if (!(OBJ_GROUND(FollowedObject) & GROUND_ROPE_ACROSS)) { aim_y(); return; }
    FP(TARGET_Y) = FP(FOLLOWED_Y) - (64 << 8);
    target_minus(TARGET_Y, FP(TARGET_Y), PlaceY, PushY);
    LastGroundY = PIXELS(TARGET_Y);
}
/* $B7DAF4: way 4: as low as the level allows, and that is set by SinkingMaxY in each frame */
static void aim_y_lowest(void) { CameraMaxY = SinkingMaxY; FP(TARGET_Y) = 0x00FFFF00; }
/* $B7DB31: way 5: zone 1 rocks up and down by 7 pixels, once in 64 frames down and up with a rest between */
static void aim_y_swaying(void)
{
    u16 time = (FrameCount + 0x10) >> 2 & 0x1F, sway = time;
    if (time & 8) sway = (time & 0x10) - 1;
    if (time >= 0x10) sway = 0x17 - sway;
    sway &= 7;
    ZONE_TOP(2) = 0x100 + sway;
    ZONE_BOTTOM(2) = 0x1E0 + sway;
    PIXELS(FOLLOWED_Y) = 0x100 + sway;
    W16(TARGET_Y) = 0;
    PIXELS(TARGET_Y) = 0x100 + sway;
}

/* ---- the zones round the object ------------------------------------------------------------------------------------------------------ */
/* $B7E0ED: the zone behind the right neighbour in the list, if it has z as its left neighbour. 0 = no */
static u16 second_to_right(u16 z)
{
    if (TO_RIGHT(z) == 0) return 0;
    u16 next = (TO_RIGHT(z) + 1) * 2;
    u8 me = (u8)z >> 1;
    return W8(TO_LEFT + next) == me || W8(TO_LEFT + next + 1) == me ? next : 0;
}
static bool zone_has_x(u16 z) { return !(ZONE_KIND(z) & ZONE_NOT_ENTERED) && PIXELS(FOLLOWED_X) >= ZONE_LEFT(z) && ZONE_RIGHT(z) >= PIXELS(FOLLOWED_X); }     /* $B7E0AD */
static bool zone_has_y(u16 z) { return !(ZONE_KIND(z) & ZONE_NOT_ENTERED) && PIXELS(FOLLOWED_Y) >= ZONE_TOP(z) && ZONE_BOTTOM(z) >= PIXELS(FOLLOWED_Y); }      /* $B7E0D3 */
static u16 pick(u16 list, u16 z, bool (*fits)(u16))        /* the first of two neighbours that fits; 0 = none */
{
    for (int i = 0; i < 2; i++) { u16 other = W8(list + z + i) * 2; if (other && fits(other)) return other; }
    return 0;
}

/* $B7E032: the object has left its zone: into which neighbour? 0 = none. If it is above or below without a neighbour there, its y is put back to the edge */
static u16 next_zone(u16 z)
{
    u16 x = PIXELS(FOLLOWED_X), y = PIXELS(FOLLOWED_Y), other;
    if (y < ZONE_TOP(z) && y < ZONE_BOTTOM(z)) {
        if ((other = pick(TO_UPPER, z, zone_has_x))) return other;
        PIXELS(FOLLOWED_Y) = ZONE_TOP(z);
    } else if (y >= ZONE_TOP(z) && y >= ZONE_BOTTOM(z)) {
        if ((other = pick(TO_LOWER, z, zone_has_x))) return other;
        PIXELS(FOLLOWED_Y) = ZONE_BOTTOM(z);
    }
    if (x < ZONE_LEFT(z) && x < ZONE_RIGHT(z)) return pick(TO_LEFT, z, zone_has_y);
    if (x >= ZONE_LEFT(z) && x >= ZONE_RIGHT(z)) {
        other = TO_RIGHT(z) * 2;
        if (other && zone_has_y(other)) return other;
        other = second_to_right(z);
        if (other && zone_has_y(other)) return other;
    }
    return 0;
}

/* how much of the picture at the target would lie beside a zone's edge: enough to look into it? */
static bool sees_height(u16 z)          /* 56 lines */
{
    u16 top = PIXELS(TARGET_Y), bottom = top + SCREEN_H, zb = ZONE_BOTTOM(z);
    return bottom >= zb ? zb >= top && (u16)(zb - top) >= 0x38 : bottom >= ZONE_TOP(z) && (u16)(bottom - ZONE_TOP(z)) >= 0x38;
}
static bool sees_width(u16 z)           /* 64 columns */
{
    u16 left = PIXELS(TARGET_X), right = left + SCREEN_W, zr = ZONE_RIGHT(z);
    return right >= zr ? zr >= left && (u16)(zr - left) >= 0x40 : right >= ZONE_LEFT(z) && (u16)(right - ZONE_LEFT(z)) >= 0x40;
}
static bool seen(u16 z) { return !(ZONE_KIND(z) & ZONE_NOT_SEEN); }
/* a zone with only the bit 80 is seen to the side when the followed object is less than 20 pixels away from it */
static bool looks_left(u16 z)
{
    if (!seen(z) && (ZONE_KIND(z) & ZONE_NOT_ENTERED || (u16)(PIXELS(FOLLOWED_X) - 20) >= ZONE_RIGHT(z))) return false;
    return ZONE_RIGHT(z) >= PIXELS(TARGET_X) && sees_height(z);                               /* $B7DCC3 */
}
static bool looks_right(u16 z)
{
    if (!seen(z) && (ZONE_KIND(z) & ZONE_NOT_ENTERED || (u16)(PIXELS(FOLLOWED_X) + 20) < ZONE_LEFT(z))) return false;
    return (u16)(PIXELS(TARGET_X) + SCREEN_W) >= ZONE_LEFT(z) && sees_height(z);         /* $B7DD0E */
}
static bool looks_up(u16 z)    { return seen(z) && ZONE_BOTTOM(z) >= PIXELS(TARGET_Y) && sees_width(z); }                       /* $B7DD4D */
static bool looks_down(u16 z)  { return seen(z) && (u16)(PIXELS(TARGET_Y) + SCREEN_H) >= ZONE_TOP(z) && sees_width(z); }       /* $B7DD7F */
static u16 pick_right(u16 z)
{
    u16 other = TO_RIGHT(z) * 2;
    if (other && looks_right(other)) return other;
    other = second_to_right(z);
    return other && looks_right(other) ? other : 0;
}

/* $B7DDB9: the target inside from..to; if the room is smaller than the picture, its middle, but not outside of what the camera may show at all */
static void keep_inside(int target, u16 from, u16 to, u16 size, u16 min, u16 max)
{
    u16 last = to - size, now = PIXELS(target);
    if (last < from) { now = (u16)(last + from) >> 1; if (now < min) now = min; else if (now >= max) now = max; }
    else if (last < now) now = last;
    else if (from >= now) now = from;
    PIXELS(target) = now;
}
/* $B7DF25, $B7DF47: the same for sloping zones, but if the room ends less than a picture from 0, the target is 0 */
static void keep_inside_slope(int target, u16 from, u16 to, u16 size)
{
    u16 last = to - size, now = PIXELS(target);
    if (to < size) now = 0;
    else if (last < from) now = (u16)(last + from) >> 1;
    else if (last < now) now = last;
    else if (from >= now) now = from;
    PIXELS(target) = now;
}

/* $B7DFB3: way * now / length with the console's 8-bit multiplier and divider: the numbers are halved until they fit, and the result is doubled again */
static u16 part_of_way(void)
{
    int halved = 0;
    u16 way = SlopeWay, now = SlopeNow, length = SlopeLength;
    if (way == 0) return 0;
    for (; way >= 0x100; halved++) way >>= 1;
    reg8(0x4202, way);
    if (now == 0) return 0;
    for (; now >= 0x100; halved++) now >>= 1;
    reg8(0x4203, now);
    u16 product = regr8(0x4216); product |= regr8(0x4217) << 8;
    for (; !(product & 0x8000) && halved > 0; halved--) product <<= 1;
    reg16(0x4204, product);
    if (length == 0) return 0;
    for (; length >= 0x100; halved--) length >>= 1;
    reg8(0x4206, length);
    u16 result = regr8(0x4214); result |= regr8(0x4215) << 8;
    for (; halved > 0; halved--) result <<= 1;
    for (; halved < 0; halved++) result >>= 1;
    return result;
}
/* $B7DF69, $B7DF8A: the part of `way` for how far the target is between the edges `from` and `to` */
static u16 slope(u16 way, u16 from, u16 to, u16 size, u16 target)
{
    SlopeWay = way;
    SlopeLength = to - from - size;
    if (target < from) return 0;
    if ((u16)(target - from) >= SlopeLength) return way;
    SlopeNow = target - from;
    return part_of_way();
}
/* $B7DE0B: a zone that leads from one neighbour to another one that is higher or lower (or further left or right): the room moves with the target. */
static void room_in_sloping_zone(void)
{
    u16 z = CurrentZone;
    if (W16(TO_LEFT + z)) {
        u16 a = W8(TO_LEFT + z) * 2, b = TO_RIGHT(z) * 2, tx = PIXELS(TARGET_X);
        bool down = ZONE_BOTTOM(a) != ZONE_BOTTOM(z);
        u16 way = down ? ZONE_TOP(b) - ZONE_TOP(a) : ZONE_TOP(a) - ZONE_TOP(b);
        u16 part = slope(way, ZONE_RIGHT(a), ZONE_LEFT(b), SCREEN_W, tx);
        RoomTop = down ? ZONE_TOP(a) + part : ZONE_TOP(a) - part;
        way = down ? ZONE_BOTTOM(b) - ZONE_BOTTOM(a) : ZONE_BOTTOM(a) - ZONE_BOTTOM(b);
        part = slope(way, ZONE_RIGHT(a), ZONE_LEFT(b), SCREEN_W, tx);
        RoomBottom = down ? ZONE_BOTTOM(a) + part : ZONE_BOTTOM(a) - part;
        keep_inside_slope(TARGET_Y, RoomTop, RoomBottom, SCREEN_H);
    } else {
        u16 a = W8(TO_UPPER + z) * 2, b = W8(TO_LOWER + z) * 2, ty = PIXELS(TARGET_Y);
        bool right = ZONE_RIGHT(a) != ZONE_RIGHT(z);
        u16 way = right ? ZONE_LEFT(b) - ZONE_LEFT(a) : ZONE_LEFT(a) - ZONE_LEFT(b);
        u16 part = slope(way, ZONE_BOTTOM(a), ZONE_TOP(b), SCREEN_H, ty);
        RoomLeft = right ? ZONE_LEFT(a) + part : ZONE_LEFT(a) - part;
        way = right ? ZONE_RIGHT(b) - ZONE_RIGHT(a) : ZONE_RIGHT(a) - ZONE_RIGHT(b);
        part = slope(way, ZONE_BOTTOM(a), ZONE_TOP(b), SCREEN_H, ty);
        RoomRight = right ? ZONE_RIGHT(a) + part : ZONE_RIGHT(a) - part;
        keep_inside_slope(TARGET_X, RoomLeft, RoomRight, SCREEN_W);
    }
}

/* $B7DB6C: which zones the picture may show, and the target inside them */
static void limit_target(void)
{
    u16 x = PIXELS(TARGET_X), y = PIXELS(TARGET_Y);
    if (ZONE_LEFT(0) >= x)    FP(TARGET_X) = (FP(TARGET_X) & 0xFF000000 /* always 0 in play */) | ZONE_LEFT(0) << 8;
    else if (CameraMaxX < x)  FP(TARGET_X) = (FP(TARGET_X) & 0xFF000000) | CameraMaxX << 8;
    if (ZONE_TOP(0) >= y)     FP(TARGET_Y) = (FP(TARGET_Y) & 0xFF000000) | ZONE_TOP(0) << 8;
    else if (CameraMaxY < y)  FP(TARGET_Y) = (FP(TARGET_Y) & 0xFF000000) | CameraMaxY << 8;

    u16 z = CurrentZone;
    if (z) {
        u16 fx = PIXELS(FOLLOWED_X), fy = PIXELS(FOLLOWED_Y);
        ScratchA = (fx >= ZONE_LEFT(z)) << 3 | (fx >= ZONE_RIGHT(z)) << 2 | (fy >= ZONE_TOP(z)) << 1 | (fy >= ZONE_BOTTOM(z));
        if (ScratchA != 10) { u16 other = next_zone(z); if (other) z = other; }
    } else if (LastZone) z = find_zone();
    CurrentZone = z;

    /* each side: the zone itself, or the neighbour there, or the neighbour's neighbour */
    u16 e, f;
    e = z; ScratchA = z;
    if (z && (e = pick(TO_LEFT, z, looks_left))) {
        if (PIXELS(TARGET_X) < ZONE_LEFT(e)) { ScratchA = e; if ((f = pick(TO_LEFT, e, looks_left))) e = f; }
    } else e = z;
    RoomLeft = ZONE_LEFT(e);
    e = z; ScratchA = z;
    if (z && (e = pick_right(z))) {
        if ((u16)(ZONE_RIGHT(e) - SCREEN_W) < PIXELS(TARGET_X)) { ScratchA = e; if ((f = pick_right(e))) e = f; }
    } else e = z;
    RoomRight = ZONE_RIGHT(e);
    e = z; ScratchA = z;
    if (z && (e = pick(TO_UPPER, z, looks_up))) {
        if (PIXELS(TARGET_Y) < ZONE_TOP(e)) { ScratchA = e; if ((f = pick(TO_UPPER, e, looks_up))) e = f; }
    } else e = z;
    RoomTop = ZONE_TOP(e);
    e = z; ScratchA = z;
    if (z && (e = pick(TO_LOWER, z, looks_down))) {
        if ((u16)(ZONE_BOTTOM(e) - SCREEN_H) < PIXELS(TARGET_Y)) { ScratchA = e; if ((f = pick(TO_LOWER, e, looks_down))) e = f; }
    } else e = z;
    RoomBottom = ZONE_BOTTOM(e);

    if (ZONE_KIND(z) & ZONE_SLOPES) { room_in_sloping_zone(); return; }
    keep_inside(TARGET_X, RoomLeft, RoomRight, SCREEN_W, CameraMinX, CameraMaxX);
    keep_inside(TARGET_Y, RoomTop, RoomBottom, SCREEN_H, CameraMinY, CameraMaxY);
}

/* ---- moving ------------------------------------------------------------------------------------------------------------------------- */
/* $B7E218: shaking: in every fourth frame half as strong as before and the other way; in the three frames between nothing */
static u16 shake_now(int strength_at, bool backwards)
{
    u16 strength = W16(strength_at);
    W16(strength_at) = strength >> 1;
    return strength < 0x40 ? 0 : backwards ? -strength : strength;
}
static void shake(void)
{
    ShakeNowX = ShakeNowY = 0;
    if (FrameCount & 3) return;
    ShakeNowX = shake_now(0x04B2, ShakeSigns & 0x4000);
    ShakeNowY = shake_now(0x04B4, ShakeSigns & 0x8000);
    ShakeSigns ^= 0xC000;
}

/* $B7E25E, $B7E336: the camera's speed. It takes over the target's own speed, and a part of the way that is still left: 1 / 2^ease_way, at least $8 / 256 pixel. The change in
 * one frame is 1 / 2^ease_change of the difference, but not more than `limit`; when it would turn round, the speed is halved instead. */
static int shifts(u8 ease) { return ease > 0x80 ? 0 : ease < 31 ? ease : 31; }      /* 31: nothing but the sign is left */
static void change_speed(int speed, int previous, int target, int camera, u8 ease_change, u8 ease_way, u16 limit)
{
    u32 left = FP(previous) - FP(camera);                   /* the way still to go */
    u32 moved = FP(target) - FP(previous);
    FP(0x0466) = moved;                                     /* the scratch words are RoomLeft ... RoomBottom, which are not needed any more */
    s32 change = (s32)(moved + left);
    change >>= shifts(ease_change);
    ScratchA = (u16)change;
    if (change >> 16 & 0x80) {                              /* negative (the original looks at bit 7 of the upper word, X is 8 bits wide) */
        ScratchB = 0xFFFF;
        if ((u16)-limit >= ScratchA) ScratchA = -limit;
    } else {
        ScratchB = 0;
        if (limit < ScratchA) ScratchA = limit;
    }
    int n = shifts(ease_way);
    if (n) {
        u16 low = (u16)left;
        if (left & 0x80000000) {
            if (low < 0xFFE0) {
                left = (u32)((s32)left >> n);
                low = (u16)left;
                if (low >= 0xFFF8) low = 0xFFF8;
            }
        } else if (low >= 0x20) {
            left >>= n;
            low = (u16)left;
            if (low < 8) low = 8;
        }
        left = (left & 0xFFFF0000) | low;
    }
    u32 wanted = FP(0x046A) = moved + left;
    if (wanted != 0) {
        u32 now = FP(speed) += fp(ScratchA, ScratchB);
        if ((now ^ wanted) & 0x80000000) { FP(speed) = (s32)now >> 1; return; }
        if (wanted & 0x80000000 ? wanted < now : wanted >= now) return;
    }
    FP(speed) = wanted;
}

/* the way of one frame: at most 8 pixels */
static u32 step_of(int speed, u16 shaking)
{
    s32 step = (s32)(FP(speed) + (u32)(s32)(s16)shaking);
    return step > 0x800 ? 0x800 : step < -0x800 ? (u32)-0x800 : (u32)step;
}
static void keep_pixels(int at, u16 first, u16 last) { u16 v = PIXELS(at); if (first >= v) PIXELS(at) = first; else if (last < v) PIXELS(at) = last; }

/* $B7E336: up and down the camera is quick or slow, by where the Kong is on the picture */
static void change_speed_y(void)
{
    u8 change = (u8)EaseY, way = EaseY >> 8;
    u16 limit = StepLimitYSet;
    u16 y = PIXELS(FOLLOWED_Y), top = PIXELS(CAMERA_Y);
    u8 fell = (u8)(y - PrevFollowedY);                      /* pixels since the last frame */
    int quick = 0;
    if (PIXELS(TARGET_Y) < PIXELS(PREV_TARGET_Y) && PIXELS(TARGET_Y) < top) {               /* the target goes up, and is above the picture's edge */
        u16 v = y - 0x20; if (v & 0x8000) v = 0;
        if (v < top && fell < 0xFD) quick = fell < 0xFA ? 2 : 1;
    } else {
        u16 v = y - 0xC0; if (v & 0x8000) v = 0;
        if (v >= top) {
            if ((u16)(v - top) >= 0x18) quick = 2;
            else if (fell >= 3 && fell < 0x80) quick = fell < 8 ? 1 : 2;
        }
    }
    if (quick == 1) { change = way = 3; limit = 0x00C0; }
    if (quick == 2) { change = way = 2; limit = 0x0240; }
    StepLimitY = limit;
    change_speed(SPEED_Y, PREV_TARGET_Y, TARGET_Y, CAMERA_Y, change, way, limit);
}

/* $B7E13F */
static void move_camera(void)
{
    shake();
    if (!(FreezeFlags & 2)) {
        change_speed_y();
        FP(CAMERA_Y) += step_of(SPEED_Y, ShakeNowY);
        keep_pixels(CAMERA_Y, 0x100, CameraMaxY);
        CameraStepY = PIXELS(CAMERA_Y) - CameraY;
        CameraY = PIXELS(CAMERA_Y);
        CameraYLessOne = CameraY - 1;
    }
    if (!(FreezeFlags & 1)) {
        change_speed(SPEED_X, PREV_TARGET_X, TARGET_X, CAMERA_X, (u8)EaseX, EaseX >> 8, StepLimitX);
        FP(CAMERA_X) += step_of(SPEED_X, ShakeNowX);
        if (FP(CAMERA_X) & 0x80000000) FP(CAMERA_X) = 0;
        keep_pixels(CAMERA_X, 0x100, CameraMaxX);
        CameraStepX = PIXELS(CAMERA_X) - CameraX;
        CameraX = PIXELS(CAMERA_X);
        W16(0x196C) = W16(CAMERA_X);                        /* the fraction, before CameraX */
    }
}

/* $B7D8DE: once in each frame of a level */
void update_camera(void)
{
    PrevFollowedY = PIXELS(FOLLOWED_Y);
    FP(PREV_TARGET_X) = FP(TARGET_X);
    FP(PREV_TARGET_Y) = FP(TARGET_Y);
    u16 object = FollowInstead ? FollowInstead : ActiveKong;
    ASSUME(is_object(object) || object == OBJECTS_FIRST - OBJECT_SIZE);
    look_at_object(object);
    static void (*const ways_x[])(void) = { aim_x, aim_x, aim_x, aim_x, aim_x, aim_x_swaying, aim_x_fixed };                                                     /* table $B7D97F */
    static void (*const ways_y[])(void) = { aim_y, aim_y_at_object, aim_y_by_line, aim_y_on_ropes, aim_y_lowest, aim_y_swaying, aim_y };      /* table $B7D98D */
    int way = CameraWays & 15;
    ASSUME(way < 7);                                        /* the tables end there */
    ways_x[way]();
    ways_y[way]();
    limit_target();
    move_camera();
}
NATIVE(0xB7D8DE, update_camera, RTL, 0) { update_camera(); }

/* $B7E46C, $B7E48C: the picture shakes, first to the left or up if strength is negative */
void shake_sideways(u16 strength, bool negative) { ShakeX = negative ? -strength : strength; ShakeSigns &= ~0x4000; }
void shake_up_down(u16 strength, bool negative)  { ShakeY = negative ? -strength : strength; ShakeSigns |= 0x8000; }
NATIVE(0xB7E46C, shake_sideways, RTL, X | Y) { shake_sideways(cpu.a, cpu.n); }      /* the caller has just loaded A */
NATIVE(0xB7E48C, shake_up_down, RTL, X | Y) { shake_up_down(cpu.a, cpu.n); }
