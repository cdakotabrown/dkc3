/* The object engine, part 7: hit boxes ($BCE2F5-$BCE8E9). docs/objects.md
 * A box is four words: left, top, right, bottom, in pixels of the level; a right edge of 0 = no box. A picture's box is in the ROM as left, top,
 * width, height relative to the object (address in the table of pictures $BC8000, +3), and is mirrored with the object. */
#include "game.h"
#include "ram.h"
#include "object.h"
#include "engine.h"
#include "engine_boxes.h"

enum {
    KONG_BOX = 0x1800,       /* the active Kong: its picture's box, a second one at +8, both together at +16 */
    OTHER_KONG_BOX = 0x1818, /* the same three for the other Kong */
    OWN_BOX = 0x1830,        /* the object being run; $1838 a second one (right edge at $183C) */
    SEARCH_BOX = 0x1840,     /* what the tests compare with: a copy of OWN_BOX */
    CARRIED_BOX = 0x1848,    /* what a Kong carries or rides ($7A, $7C) */
    FOUND_BOX = 0x00D8,      /* the box of the object that was found */
    WANTED_BOX = 0x00D0,
    FIXED_BOXES = 0xE14B,    /* bank $BC: boxes that are not a picture's, 8 bytes each */
    PICTURES = 0xBC8000,
};
#define LEFT(b)    W16(b)
#define TOP(b)     W16((b) + 2)
#define RIGHT(b)   W16((b) + 4)
#define BOTTOM(b)  W16((b) + 6)
#define Touched       W16(0x1852)     /* result of the last test: 1 second box, 2 own second box, 4 picture's box, $200 / $400 the carried thing */
#define KongTest      W16(0x1864)     /* 24-bit address of the test that the types call through: KONG_TEST_... */
#define ContactMask   W16(0x00E2)
#define Carried       W16(0x007A)     /* objects the Kongs carry or ride (area kongs) */
#define CarriedOther  W16(0x007C)

static bool low(u16 a) { return a >= 0x0200 && a < 0x1F00; }      /* a block or a box: low memory above the direct page and the stack */
/* a word of a box's shape, read with the data bank $BC: `shape` + offset may run on into bank $BD */
static u16 shape16(u32 at)
{
    ASSUME(at < 0xFFFF);                         /* no shape lies across the end of the bank */
    if (at >= 0x8000) return rom16(0xBC0000 + at);
    ASSUME(at < 0x1FFE && (at < 0x00FF || at >= 0x0200));      /* low memory, but not the stack: what lies there is not the game's state */
    return W16(at);
}

/* the box of a picture; pictures with bit 15 are a list in RAM ($7F0003, from the offset in $7FFFFE) */
static u16 shape_of_frame(u16 frame)
{
    if (!(frame & 0x8000)) { ASSUME(frame < 0x7FFC); return rom16(PICTURES + 3 + frame); }      /* an offset into the table of pictures */
    u16 at = (frame & 0x7FFF) + W16(0x1FFFE);
    ASSUME(at < 0xFFF0);
    return W16(0x10003 + at);
}

/* What the original leaves in A, Y and the carry. Callers read them (tools/results.py), so they are carried along. */
typedef struct { u16 a, y; bool c; } Left;

/* $BCE542 */
static void place_box(u16 o, u32 shape, u16 box, Left *r)
{
    ASSUME(low(o) && low(box));
    if (OBJ_ATTR(o) & ATTR_FLIP_X) { RIGHT(box) = OBJ_X(o) - shape16(shape); LEFT(box) = RIGHT(box) - shape16(shape + 4); }
    else { LEFT(box) = OBJ_X(o) + shape16(shape); RIGHT(box) = LEFT(box) + shape16(shape + 4); }
    if (OBJ_ATTR(o) & ATTR_FLIP_Y) {
        BOTTOM(box) = OBJ_Y(o) - shape16(shape + 2);
        r->c = BOTTOM(box) >= shape16(shape + 6);
        r->a = TOP(box) = BOTTOM(box) - shape16(shape + 6);
    } else {
        TOP(box) = OBJ_Y(o) + shape16(shape + 2);
        r->c = (u32)TOP(box) + shape16(shape + 6) > 0xFFFF;
        r->a = BOTTOM(box) = TOP(box) + shape16(shape + 6);
    }
    r->y = shape;
}
/* $BCE535: the box of the object's picture; without a picture no box */
static void box_of_frame(u16 o, u16 box, Left *r)
{
    ASSUME(low(o) && low(box));
    if (OBJ_FRAME(o) == 0) { RIGHT(box) = 0; r->a = 0; r->y = box; return; }
    place_box(o, shape_of_frame(OBJ_FRAME(o)), box, r);
}
/* $BCE519 */
static void fixed_box(u16 o, u16 number, u16 box, Left *r) { ASSUME(number < 0x400); place_box(o, (u16)(FIXED_BOXES + number * 8), box, r); }

static void copy_box(u16 from, u16 to) { LEFT(to) = LEFT(from); RIGHT(to) = RIGHT(from); BOTTOM(to) = BOTTOM(from); TOP(to) = TOP(from); }

/* $BCE4C7: three boxes in a row: the third becomes what holds the first two; one without a box does not count */
static void join_boxes(u16 first, Left *r)
{
    u16 second = first + 8, both = first + 16;
    if (RIGHT(second) == 0) { copy_box(first, both); r->a = TOP(first); return; }
    if (RIGHT(first) == 0) { copy_box(second, both); r->a = TOP(second); return; }
    RIGHT(both) = RIGHT(first) >= RIGHT(second) ? RIGHT(first) : RIGHT(second);
    LEFT(both) = LEFT(first) < LEFT(second) ? LEFT(first) : LEFT(second);
    TOP(both) = TOP(first) < TOP(second) ? TOP(first) : TOP(second);
    r->c = BOTTOM(first) >= BOTTOM(second);
    r->a = BOTTOM(both) = r->c ? BOTTOM(first) : BOTTOM(second);
}

/* $BCE3C0: a picture that is drawn shifted (DRAW_SHIFTED) has its box shifted, too */
static void shift_box(u16 o, u16 box, Left *r)
{
    r->a = OBJ_VISIBLE(o) & 0x800F;
    r->c = r->a >= (0x8000 | DRAW_SHIFTED);
    if (r->a != (0x8000 | DRAW_SHIFTED)) return;
    u16 dy = (u16)(s8)W8(o + 0x59), dx = (u16)(s8)W8(o + 0x58);
    TOP(box) += dy; BOTTOM(box) += dy;
    LEFT(box) += dx;
    r->c = (u32)RIGHT(box) + dx > 0xFFFF;
    r->a = RIGHT(box) += dx;
}

static void set_kong_test(u16 routine) { KongTest = routine; W16(0x1865) = 0xBCE5; }       /* as the original writes it: the middle byte twice */

/* $BCE2F5: once a frame before the objects run: no boxes, the test is that with the active Kong, and bit $4000 of its flags is cleared */
void clear_hit_boxes(void)
{
    RIGHT(0x1800) = 0; RIGHT(0x1808) = 0; RIGHT(0x1810) = 0; RIGHT(0x1818) = 0; RIGHT(0x1820) = 0; RIGHT(0x1828) = 0; RIGHT(CARRIED_BOX) = 0;
    set_kong_test(KONG_TEST_ACTIVE);
    ASSUME(ActiveKong < 0x1F00);                 /* 0 outside the levels: the word at $4A then */
    OBJ_ANIM_FLAGS(ActiveKong) &= ~0x4000;
}
NATIVE(0xBCE2F5, clear_hit_boxes, RTL, 0) { clear_hit_boxes(); }

/* $BCE321: a Kong (the object being run) has a fixed box as its second one; for the other Kong the test becomes the one with both Kongs */
void kong_fixed_box(u16 number)
{
    Left r;
    u16 kong = CurObject, box = KONG_BOX + 8;
    if (kong != ActiveKong) { set_kong_test(KONG_TEST_OTHER); box = OTHER_KONG_BOX + 8; }
    fixed_box(kong, number, box, &r);
    copy_box(box, box + 8);
}
NATIVE(0xBCE321, kong_fixed_box, RTL, 0) { kong_fixed_box(cpu.a); }

/* $BCE343 (jump table $BCE2D1; never seen running): the same as the Kong's first box */
void kong_fixed_first_box(u16 number)
{
    Left r;
    u16 kong = CurObject, box = KONG_BOX;
    if (kong != ActiveKong) { set_kong_test(KONG_TEST_OTHER); box = OTHER_KONG_BOX; }
    fixed_box(kong, number, box, &r);
    copy_box(box, box + 16);
}
NATIVE(0xBCE343, kong_fixed_first_box, RTL, 0) { kong_fixed_first_box(cpu.a); }

/* $BCE365: the same for the active Kong's place, joined with its picture's box */
void kong_second_box(u16 number)
{
    Left r;
    fixed_box(CurObject, number, KONG_BOX + 8, &r);
    join_boxes(KONG_BOX, &r);
}
NATIVE(0xBCE365, kong_second_box, RTL, 0) { kong_second_box(cpu.a); }

/* $BCE3B7: the box of something a Kong carries */
void carried_box(u16 object) { Left r; box_of_frame(object, CARRIED_BOX, &r); }
NATIVE(0xBCE3B7, carried_box, RTL, A | X | Y | C) { Left r = { cpu.a, cpu.y, cpu.c }; box_of_frame(cpu.x, CARRIED_BOX, &r); cpu.a = r.a; cpu.y = r.y; cpu.c = r.c; }

/* $BCE376: the active Kong's own box, when it is the object being run. `second`: bits of the first box's right edge; if one is set the picture's
 * box goes to the second place (the caller's A, whatever it holds). Then the thing in $1B63 as second box, or what it carries ($7A, $7C).
 * *x: what is left in X. */
static void kong_box_with(u16 second, Left *r, u16 *x)
{
    u16 kong = *x = CurObject;
    r->c = kong >= ActiveKong;
    if (kong != ActiveKong) return;
    u16 box = second & RIGHT(KONG_BOX) ? KONG_BOX + 8 : KONG_BOX;
    box_of_frame(kong, box, r);
    shift_box(kong, box, r);
    join_boxes(KONG_BOX, r);
    if ((*x = W16(0x1B63)) != 0) { box_of_frame(*x, KONG_BOX + 8, r); join_boxes(KONG_BOX, r); return; }
    if ((*x = Carried) != 0) { box_of_frame(*x, CARRIED_BOX, r); return; }
    if ((r->a = W16(0x007E)) == 0) return;
    if ((*x = CarriedOther) != 0) box_of_frame(*x, CARRIED_BOX, r);
}
void kong_box(u16 second) { Left r; u16 x; kong_box_with(second, &r, &x); }
NATIVE(0xBCE376, kong_box, RTL, A | X | Y | C) { Left r = { cpu.a, cpu.y, cpu.c }; u16 x; kong_box_with(cpu.a, &r, &x); cpu.a = r.a; cpu.x = x; cpu.y = r.y; cpu.c = r.c; }

/* $BCE3FC: the other Kong's box (second place if it has a first one already); from then on the test is the one with both Kongs */
void other_kong_box(void)
{
    Left r;
    u16 box = RIGHT(OTHER_KONG_BOX) != 0 ? OTHER_KONG_BOX + 8 : OTHER_KONG_BOX;
    box_of_frame(OtherKong, box, &r);
    shift_box(OtherKong, box, &r);
    join_boxes(OTHER_KONG_BOX, &r);
    set_kong_test(KONG_TEST_OTHER);
}
NATIVE(0xBCE3FC, other_kong_box, RTL, 0) { other_kong_box(); }

static void own_box_ready(Left *r) { copy_box(OWN_BOX, SEARCH_BOX); r->a = TOP(OWN_BOX); RIGHT(OWN_BOX + 8) = 0; W16(0x1860) = 0; W16(0x1862) = 0; }
static void leave_own(const Left *r) { cpu.a = r->a; cpu.x = CurObject; cpu.y = r->y; cpu.c = r->c; }

/* $BCE425: the box of the object being run, from its picture, for the tests that follow */
void load_hit_box(void) { Left r; box_of_frame(CurObject, OWN_BOX, &r); own_box_ready(&r); }
NATIVE(0xBCE425, load_hit_box, RTL, A | X | Y | C) { Left r = { cpu.a, cpu.y, cpu.c }; box_of_frame(CurObject, OWN_BOX, &r); own_box_ready(&r); leave_own(&r); }

/* $BCE43C: the same with a fixed box */
void fixed_hit_box(u16 number) { Left r; fixed_box(CurObject, number, OWN_BOX, &r); own_box_ready(&r); }
NATIVE(0xBCE43C, fixed_hit_box, RTL, A | X | Y | C) { Left r = { cpu.a, cpu.y, cpu.c }; fixed_box(CurObject, cpu.a, OWN_BOX, &r); own_box_ready(&r); leave_own(&r); }

static bool apart(u16 a, u16 b) { return RIGHT(a) < LEFT(b) || RIGHT(b) < LEFT(a) || BOTTOM(b) < TOP(a) || BOTTOM(a) < TOP(b); }

/* LevelFlags & $0200: two objects of different priority do not touch, unless one of them has $2000 in OBJ_COLLIDES */
static bool on_other_layers(u16 other)
{
    if (!(W16(0x0775) & 0x0200)) return false;
    ASSUME(low(CurObject) && low(other));
    if (!((OBJ_ATTR(CurObject) ^ OBJ_ATTR(other)) & ATTR_PRIORITY)) return false;
    return !((OBJ_COLLIDES(CurObject) | OBJ_COLLIDES(other)) & 0x2000);
}

/* $BCE682: does the search box touch a Kong's boxes? `boxes` = KONG_BOX or OTHER_KONG_BOX. Touched: 1 the second box, 4 the picture's box. */
static bool touches_kong_left(u16 kong, u16 boxes, u16 *a)      /* *a: what the original leaves in A */
{
    Touched = 0;
    ASSUME(low(kong));
    *a = 0;
    if (!(ContactMask & OBJ_COLLIDES(kong))) return false;
    u16 both = boxes + 16, second = boxes + 8;
    if ((*a = RIGHT(both)) < LEFT(SEARCH_BOX) || (*a = RIGHT(SEARCH_BOX)) < LEFT(both) || (*a = BOTTOM(SEARCH_BOX)) < TOP(both) || (*a = BOTTOM(both)) < TOP(SEARCH_BOX)) return false;
    if (RIGHT(second) != 0 && !(RIGHT(second) < LEFT(OWN_BOX) || RIGHT(OWN_BOX) < LEFT(second) || BOTTOM(OWN_BOX) < TOP(second) || BOTTOM(second) < TOP(OWN_BOX)))
        Touched |= 1;
    if (RIGHT(OWN_BOX + 8) != 0 && !apart(OWN_BOX + 8, boxes)) Touched |= 2;
    if (!(RIGHT(boxes) < LEFT(OWN_BOX) || RIGHT(OWN_BOX) < LEFT(boxes) || BOTTOM(OWN_BOX) < TOP(boxes) || BOTTOM(boxes) < TOP(OWN_BOX))) Touched |= 4;
    if (on_other_layers(OtherObject)) Touched = 0;
    *a = Touched;
    return Touched != 0;
}
static bool touches_kong(u16 kong, u16 boxes) { u16 a; return touches_kong_left(kong, boxes, &a); }

/* $BCE5D4: ... or what the Kong carries ($7A; otherwise the Kong's own OBJ_COLLIDES is asked). Touched: $400, with the own second box $200. */
static bool touches_carried(u16 kong)
{
    u16 object = kong;
    if (Carried != 0) object = OtherObject = Carried;
    Touched = 0;
    ASSUME(low(object));
    if ((ContactMask & OBJ_COLLIDES(object)) && RIGHT(CARRIED_BOX) != 0 && !apart(CARRIED_BOX, SEARCH_BOX)) {
        if (RIGHT(OWN_BOX + 8) == 0) Touched |= 0x0400;
        else {
            if (!apart(OWN_BOX + 8, CARRIED_BOX)) Touched |= 0x0200;
            /* the original compares two edges with the Kong's box ($1802, $1806) instead of the carried one's: kept */
            if (!(RIGHT(CARRIED_BOX) < LEFT(OWN_BOX) || RIGHT(OWN_BOX) < LEFT(CARRIED_BOX) || BOTTOM(OWN_BOX) < TOP(KONG_BOX) || BOTTOM(KONG_BOX) < TOP(OWN_BOX)))
                Touched |= 0x0400;
        }
    }
    if (on_other_layers(OtherObject)) Touched = 0;
    ContactMask = 0;
    return Touched != 0;
}

/* $BCE5BC: the other Kong was not touched: the active one, then what it carries */
static bool then_active_kong(void)
{
    if (ContactMask == 0) return false;
    u16 kong = ActiveKong;
    if (kong != OtherObject) {
        OtherObject = kong;
        if (touches_kong(kong, KONG_BOX)) return true;
    }
    return touches_carried(kong);
}

bool touches_next_kong(void) { return then_active_kong(); }
NATIVE(0xBCE5BC, touches_next_kong, RTL, A | C) { bool asked = ContactMask != 0; cpu.c = touches_next_kong(); cpu.a = asked ? Touched : 0; }

/* $BCE59E: the test while only the active Kong counts. `mask` against the Kong's OBJ_COLLIDES. True: touched; OtherObject = the Kong or what it
 * carries, Touched says which box. */
bool touches_active_kong(u16 mask)
{
    ContactMask = mask;
    OtherObject = ActiveKong;
    if (touches_kong(ActiveKong, KONG_BOX)) return true;
    return then_active_kong();
}
NATIVE(0xBCE59E, touches_active_kong, RTL, A | C) { cpu.c = touches_active_kong(cpu.a); cpu.a = Touched; }

/* $BCE58E: the test once the other Kong has a box: that one first */
bool touches_a_kong(u16 mask)
{
    ContactMask = mask;
    OtherObject = OtherKong;
    if (touches_kong(OtherKong, OTHER_KONG_BOX)) return true;
    return then_active_kong();
}
NATIVE(0xBCE58E, touches_a_kong, RTL, A | C) { cpu.c = touches_a_kong(cpu.a); cpu.a = Touched; }

/* $BCE5AE: the active Kong's boxes only */
bool touches_kong_only(u16 mask)
{
    ContactMask = mask;
    OtherObject = ActiveKong;
    return touches_kong(ActiveKong, KONG_BOX);
}
NATIVE(0xBCE5AE, touches_kong_only, RTL, A | C)
{
    u16 a;
    ContactMask = cpu.a;
    OtherObject = ActiveKong;
    cpu.c = touches_kong_left(ActiveKong, KONG_BOX, &a);
    cpu.a = a;
}

/* the registers of the search, as the original leaves them */
typedef struct { u16 a, x, y; } Search;

/* $BCE779: goes on below OtherObject: the next object from the third block on (the Kongs' two are left out) that is not the one being run, has one of
 * the kinds in ContactMask and whose picture's box touches the wanted box ($D0). Its box is then at $D8. An object of another layer ends the search. */
static bool next_touching(Search *r)
{
    for (;;) {
        u16 o = r->a = OtherObject -= OBJECT_SIZE;
        if (o < OBJECTS_FIRST + OBJECT_SIZE + 1) return false;
        if (o == CurObject) continue;
        ASSUME(low(o));
        r->x = o;
        if ((r->a = OBJ_TYPE(o)) == 0 || (r->a = OBJ_COLLIDES(o) & ContactMask) == 0) continue;
        u32 shape = r->y = shape_of_frame(OBJ_FRAME(o));
        if (!(OBJ_ATTR(o) & ATTR_FLIP_Y)) {
            u16 top = r->a = OBJ_Y(o) + shape16(shape + 2);
            if (top > BOTTOM(WANTED_BOX)) continue;
            TOP(FOUND_BOX) = top;
            u16 bottom = r->a = top + shape16(shape + 6);
            if (bottom < TOP(WANTED_BOX)) continue;
            BOTTOM(FOUND_BOX) = bottom;
        } else {
            u16 bottom = r->a = OBJ_Y(o) - shape16(shape + 2);
            if (bottom < TOP(WANTED_BOX)) continue;
            BOTTOM(FOUND_BOX) = bottom;
            u16 top = r->a = bottom - shape16(shape + 6);
            if (top > BOTTOM(WANTED_BOX)) continue;
            TOP(FOUND_BOX) = top;
        }
        if (OBJ_ATTR(o) & ATTR_FLIP_X) {
            u16 right = r->a = OBJ_X(o) - shape16(shape);
            if (right < LEFT(WANTED_BOX)) continue;
            RIGHT(FOUND_BOX) = right;
            u16 left = r->a = right - shape16(shape + 4);
            if (left > RIGHT(WANTED_BOX)) continue;
            LEFT(FOUND_BOX) = left;
        } else {
            u16 left = r->a = OBJ_X(o) + shape16(shape);
            if (left > RIGHT(WANTED_BOX)) continue;
            LEFT(FOUND_BOX) = left;
            u16 right = r->a = left + shape16(shape + 4);
            if (right < LEFT(WANTED_BOX)) continue;
            RIGHT(FOUND_BOX) = right;
        }
        if ((r->a = W16(0x0775) & 0x0200) == 0) return true;
        ASSUME(low(CurObject));
        r->x = CurObject; r->y = o;
        if ((r->a = (OBJ_ATTR(CurObject) ^ OBJ_ATTR(o)) & ATTR_PRIORITY) == 0) return true;
        return (r->a = (OBJ_COLLIDES(CurObject) | OBJ_COLLIDES(o)) & 0x2000) != 0;
    }
}
bool find_next_touching(void) { Search r; return next_touching(&r); }
NATIVE(0xBCE779, find_next_touching, RTL, A | X | Y | C) { Search r = { cpu.a, cpu.x, cpu.y }; cpu.c = next_touching(&r); cpu.a = r.a; cpu.x = r.x; cpu.y = r.y; }

/* $BCE75E: the first such object, from the last block down, that touches the search box */
static void start_search(u16 mask)
{
    ContactMask = mask;
    OtherObject = OBJECTS_END;
    LEFT(WANTED_BOX) = LEFT(SEARCH_BOX); RIGHT(WANTED_BOX) = RIGHT(SEARCH_BOX); BOTTOM(WANTED_BOX) = BOTTOM(SEARCH_BOX); TOP(WANTED_BOX) = TOP(SEARCH_BOX);
}
bool find_touching(u16 mask) { start_search(mask); return find_next_touching(); }
NATIVE(0xBCE75E, find_touching, RTL, A | X | Y | C) { start_search(cpu.a); Search r = { TOP(SEARCH_BOX), cpu.x, cpu.y }; cpu.c = next_touching(&r); cpu.a = r.a; cpu.x = r.x; cpu.y = r.y; }

/* $BCE85F: the box of OtherObject if it is a Kong or a carried thing -> the box at `to` (in the direct page). `kong_boxes`: which of the active
 * Kong's three. BOX_NONE: OtherObject is none of them (nothing written); BOX_EMPTY: it has no box (`to` is cleared). */
static int kongs_box(u16 to, u16 kong_boxes)
{
    u16 from;
    if (OtherObject == ActiveKong) from = kong_boxes;
    else if (OtherObject == OtherKong) from = kong_boxes + 0x18;
    else if (OtherObject == CarriedOther || OtherObject == Carried) from = CARRIED_BOX;
    else return BOX_NONE;
    if (RIGHT(from) == 0) { RIGHT(to) = 0; LEFT(to) = 0; BOTTOM(to) = 0; TOP(to) = 0; return BOX_EMPTY; }
    copy_box(from, to);
    return BOX_COPIED;
}
static int plain_box(u16 to, u16 from)
{
    if (RIGHT(from) == 0) { RIGHT(to) = 0; LEFT(to) = 0; BOTTOM(to) = 0; TOP(to) = 0; return BOX_EMPTY; }
    copy_box(from, to);
    return BOX_COPIED;
}
int found_is_kongs_whole_box(void) { return kongs_box(FOUND_BOX, KONG_BOX + 16); }      /* $BCE837 */
int found_is_kongs_box(void) { return kongs_box(FOUND_BOX, KONG_BOX); }                  /* $BCE83F */
int want_search_box(void) { return plain_box(WANTED_BOX, SEARCH_BOX); }                  /* $BCE84F */
int want_own_box(void) { return plain_box(WANTED_BOX, OWN_BOX); }                        /* $BCE857 */
int found_is_kongs_second_box(void) { return kongs_box(FOUND_BOX, KONG_BOX + 8); }       /* $BCE82F (jump table $BCE2DA; never seen running) */
int want_own_second_box(void) { return plain_box(WANTED_BOX, OWN_BOX + 8); }               /* $BCE847 (jump table $BCE2E3; never seen running) */
NATIVE(0xBCE82F, found_is_kongs_second_box, RTL, C) { cpu.c = found_is_kongs_second_box() == BOX_EMPTY; }
NATIVE(0xBCE847, want_own_second_box, RTL, C) { cpu.c = want_own_second_box() == BOX_EMPTY; }
NATIVE(0xBCE837, found_is_kongs_whole_box, RTL, C) { cpu.c = found_is_kongs_whole_box() == BOX_EMPTY; }
NATIVE(0xBCE83F, found_is_kongs_box, RTL, C) { cpu.c = found_is_kongs_box() == BOX_EMPTY; }
NATIVE(0xBCE84F, want_search_box, RTL, C) { cpu.c = want_search_box() == BOX_EMPTY; }
NATIVE(0xBCE857, want_own_box, RTL, C) { cpu.c = want_own_box() == BOX_EMPTY; }

/* $BCE8A3: the box of picture `frame` at a place -> $D8; mirrored in x if `flipped` (the caller's carry) */
void box_at(u16 frame, u16 x, u16 y, bool flipped)
{
    u32 shape = shape_of_frame(frame);
    if (frame & 0x8000) flipped = (u32)(frame & 0x7FFF) + W16(0x1FFFE) > 0xFFFF;      /* a picture of the list in RAM: the carry is that of the addition */
    LEFT(FOUND_BOX) = x; TOP(FOUND_BOX) = y;         /* the place is kept in the box itself */
    if (!flipped) { LEFT(FOUND_BOX) += shape16(shape); RIGHT(FOUND_BOX) = LEFT(FOUND_BOX) + shape16(shape + 4); }
    else { RIGHT(FOUND_BOX) = LEFT(FOUND_BOX) - shape16(shape); LEFT(FOUND_BOX) = RIGHT(FOUND_BOX) - shape16(shape + 4); }
    TOP(FOUND_BOX) += shape16(shape + 2);
    BOTTOM(FOUND_BOX) = TOP(FOUND_BOX) + shape16(shape + 6);
}
NATIVE(0xBCE8A3, box_at, RTL, 0) { box_at(cpu.a, cpu.x, cpu.y, cpu.c); }
