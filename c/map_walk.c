/* The map: places, the paths between them, and how the Kongs go along one. docs/map.md */
#include "map.h"

#define WalkFrom(o)   W16((o) + 0x5C)   /* where in the list of points it is */
#define WalkStart(o)  W16((o) + 0x68)
#define WalkEnd(o)    W16((o) + 0x6A)
#define WalkMode(o)   W16((o) + 0x5A)
#define WalkDelay(o)  W16((o) + 0x1C)
#define NameObject(o) W16((o) + 0x18)
#define PlaceName(o)  W16((o) + 0x1A)
enum { WALK_POINTS = 0xA8DE /* pairs x, y; before the first one the point where the Kong stands */ };
#define SwapCount     W16(0x1C53)
static bool in_places(u16 address) { return address >= 0xCF00; }        /* the lists of the map lie behind its code */

/* $B4B804 */
u16 place_record(u16 place)
{
    Tmp20 = place;
    Tmp1E = rom16(B4(AreaRecord + 6));
    /* place * 11 + the list's start, as the original adds it up: 8 * place, then three times place and the start, and only the first addition without the carry of the one
     * before. With a number that is a place nothing is ever carried; the whole map's maker is also run with numbers like $6C44 (docs/map.md) */
    u32 sum = (u16)(place << 3) + place;
    for (int i = 0; i < 3; i++) sum = (u16)sum + (i < 2 ? place : Tmp1E) + (sum >> 16);
    return sum;
}
#define AREA_IS_SANE() ASSUME(AreaRecord >= 0xCFCB && AreaRecord <= 0xD01B && (AreaRecord - 0xCFCB) % 10 == 0)       /* one of the nine records */
NATIVE(0xB4B804, place_record, RTS, A | X | Y) { AREA_IS_SANE(); ASSUME(cpu.a < 0x40); cpu.a = cpu.x = place_record(cpu.a); }

/* $B4B9F3: which byte at $0632 belongs to a place, and what it holds (and the next one). No place has the kind $FF and flags: its answer is "goes on, open" */
u16 place_flags(u16 record, u16 *index)
{
    u16 kind = mem8(B4(record + PLACE_KIND));
    if (kind == 0xFF) return 0x81;
    if (kind == 0) kind = MapArea + 0x4D;
    else if (kind == 2) kind = MapArea + 0x55;
    else if (MapArea == 0 && (kind & 0x40)) kind = (kind & 0x3F) + 0x5C;
    *index = kind;
    return PLACE_FLAGS(kind);
}
NATIVE(0xB4B9F3, place_flags, RTS, A | X | Y) { ASSUME(in_places(cpu.x) && cpu.x < 0xD8BE && MapArea <= 8); u16 y = cpu.y; cpu.a = place_flags(cpu.x, &y); cpu.y = y; }

static u16 open_place(u16 place)        /* $B4B4DE; the number of its flags */
{
    u16 index = cpu.y, flags = place_flags(place_record(place), &index);
    PLACE_FLAGS(index) = flags | OPEN;
    return index;
}
NATIVE(0xB4B4DE, open_place, RTS, Y) { AREA_IS_SANE(); ASSUME(cpu.a < 0x20 && MapArea <= 8 && rom8(B4(rom16(B4(AreaRecord + 6)) + cpu.a * PLACE_SIZE + 1)) != 0xFF); cpu.y = open_place(cpu.a); }

/* the places of an area end with $FFFF; numbers come from there and from the paths, both in ROM */
static bool place_exists(u16 place)
{
    u16 record = rom16(B4(AreaRecord + 6));
    for (u16 n = 0; n <= place; n++, record += PLACE_SIZE) if (rom16(B4(record)) == 0xFFFF) return false;
    return place != 0;
}
#define OPEN_AREA_IS_SANE() ASSUME(MapArea <= 8 && AreaRecord == 0xCFCB + 10 * MapArea && AreaPaths == rom16(B4(AreaRecord + 8)))
/* $B4B783: a place is done: $22 = the bits it gets, $1A: also bit 6, but not a second time */
static void finish_place(u16 place)
{
    u16 index = cpu.y, flags = place_flags(place_record(place), &index);
    if (flags & DONE) Tmp1A = 0;
    flags |= W16(0x22);
    if (Tmp1A != 0) flags |= 0x40;
    W8(0x0632 + index) = flags;
}
NATIVE(0xB4B783, finish_place, RTS, 0) { AREA_IS_SANE(); ASSUME(MapArea <= 8 && place_exists(cpu.a)); finish_place(cpu.a); }

/* $B4B909: opens what can be reached from a place, and on through what is no level */
static void open_from(u16 place)
{
    u16 record = place_record(place);
    for (int i = 0; i < 4; i++) {
        u8 path = rom8(B4(record + PLACE_PATHS + i));
        Tmp1C = 0;
        if (path & 0x80) continue;
        if (path & 0x40) Tmp1C = 1;
        Tmp1A = (path & 0x3F) - 1;
        u16 other = rom8(B4(AreaPaths + Tmp1A * PATH_SIZE + Tmp1C)) & 0x3F;
        if ((s16)(other - MapPlace) <= 0) continue;     /* only forwards: the places are numbered on the way */
        u16 next = place_record(other), index = 0, flags = place_flags(next, &index);
        PLACE_FLAGS(index) = flags | OPEN;
        if (rom8(B4(next + PLACE_KIND)) < 0x10) open_from(Tmp20);
    }
}
#define OPEN_FROM_IS_SANE() OPEN_AREA_IS_SANE(); ASSUME(place_exists(MapPlace))
NATIVE(0xB4B909, open_from, RTS, Y) { AREA_IS_SANE(); OPEN_FROM_IS_SANE(); ASSUME(place_exists(cpu.a)); open_from(cpu.a); cpu.y = 0; }
NATIVE(0xB4B906, open_from_here, RTS, Y) { AREA_IS_SANE(); OPEN_FROM_IS_SANE(); open_from(MapPlace); cpu.y = 0; }

/* $B4B44E, $B4B47A: do all places of the area have these bits? */
static u16 if_all_places_have(u16 bits)         /* the place where it ended */
{
    u16 index, n = 1;
    for (;;) {
        u16 flags = place_flags(place_record(n), &index);
        if (!(flags & 0x80) && (flags & bits) != bits) return n;
        n++;
        if (rom16(B4(place_record(n))) == 0xFFFF) break;
    }
    W16(0x22) |= bits;
    return n;
}
NATIVE(0xB4B44E, all_have_1c, RTS, 0) { AREA_IS_SANE(); ASSUME(MapArea <= 8); if_all_places_have(0x1C); }
NATIVE(0xB4B47A, all_have_20, RTS, Y) { AREA_IS_SANE(); ASSUME(MapArea <= 8); cpu.y = if_all_places_have(0x20); }

/* $B4B4A3: on the big map: what else opens after a place */
static void open_next(void)
{
    enum { NEXT_PLACES = 0xB4B4D5 };
    if (MapPlace == 5) { open_place(7); open_place(8); return; }
    for (u32 at = NEXT_PLACES; !(rom16(at) & 0x8000); )
        if (rom8(at++) == MapPlace) {
            if (!(rom16(at) & 0x8000)) open_place(rom8(at));
            return;
        }
}
NATIVE(0xB4B4A3, open_next, RTS, 0) { ASSUME(AreaRecord == 0xCFCB && MapArea == 0); open_next(); }

/* $B4B3DF: the Kongs leave an area: when all of its places are done, it is done, too */
static void leave_area(void)
{
    Tmp1A = 0;
    for (u16 n = 1; ; ) {
        u16 index = cpu.y, flags = place_flags(place_record(n), &index);
        bool level = !(index >= 0x1D && index < 0x25);
        if (level && (flags & 0x80)) goto next;
        if (level && (flags & 0x40)) Tmp1A++;
        if (!(flags & DONE)) return;
    next:
        n++;
        if (rom16(B4(place_record(n))) == 0xFFFF) break;
    }
    if (Tmp1A < 3) Tmp1A = 0;
    MapPlace = W16(0x05E9);
    W16(0x22) = 0;
    if_all_places_have(0x1C);
    if_all_places_have(0x20);
    AreaRecord = 0xCFCB;
    AreaPaths = 0xD55E;
    W16(0x22) |= DONE;
    MapArea = 0;
    finish_place(MapPlace);
    open_from(MapPlace);
    open_next();
}
NATIVE(0xB4B3DF, leave_area, RTS, 0) { AREA_IS_SANE(); ASSUME(MapArea <= 8 && W16(0x05E9) <= 22);       /* the place on the big map, which has 22; 0 happens as well (tour too) */ leave_area(); }

/* ---- where the Kongs stand ---- */
static void read_place(u16 *x, u16 *y) { u16 record = place_record(MapPlace); *x = rom16(B4(record + PLACE_X)); *y = rom16(B4(record + PLACE_Y)); }
NATIVE(0xB4B7F6, read_place, RTS, A | X | Y) { AREA_IS_SANE(); ASSUME(MapPlace < 0x40); read_place(&cpu.a, &cpu.x); cpu.y = Tmp1E + MapPlace * PLACE_SIZE; }
static void put_kong(u16 kong, u16 x, u16 y) { OBJ_X(kong) = x; OBJ_Y(kong) = y; }
NATIVE(0xB4B77D, put_kong, RTS, A | X) { ASSUME(cpu.y == 0x0878 || cpu.y == 0x08E6); put_kong(cpu.y, cpu.a, cpu.x); }
#define KONGS_ARE_SANE() ASSUME((ActiveKong == 0x0878 && OtherKong == 0x08E6) || (ActiveKong == 0x08E6 && OtherKong == 0x0878))
static void put_kongs_at_place(void)
{
    u16 x, y;
    read_place(&x, &y);
    put_kong(ActiveKong, x, y);
    put_kong(OtherKong, x, y);
}
NATIVE(0xB4B771, put_kongs_at_place, RTS, 0) { AREA_IS_SANE(); KONGS_ARE_SANE(); ASSUME(MapPlace < 0x40); put_kongs_at_place(); }

/* $B4B391, $B4B3B2: while a level is played, the place on the map lies in $05F1-$05FA */
static void keep_kongs(void)
{
    W16(0x05F1) = OBJ_X(ActiveKong); W16(0x05F3) = OBJ_Y(ActiveKong);
    W16(0x05F5) = OBJ_X(OtherKong);  W16(0x05F7) = OBJ_Y(OtherKong);
    W16(0x05F9) = PathTaken;
}
NATIVE(0xB4B391, keep_kongs, RTS, 0) { KONGS_ARE_SANE(); keep_kongs(); }
static bool restore_kongs(void)
{
    if (W16(0x05F1) == 0) return false;
    OBJ_X(ActiveKong) = KongWasX = W16(0x05F1);
    OBJ_Y(ActiveKong) = KongWasY = W16(0x05F3);
    OBJ_X(OtherKong) = W16(0x05F5);
    OBJ_Y(OtherKong) = W16(0x05F7);
    PathBefore = W16(0x05F9);
    return true;
}
NATIVE(0xB4B3B2, restore_kongs, RTS, A | C) { KONGS_ARE_SANE(); cpu.c = restore_kongs(); }

static void swim(u16 kong) { OBJ_STATE(kong) = 6; OBJ_32(kong) = MapArea == 7 ? 0x0100 : 0; }
NATIVE(0xB4B75B, swim, RTS, 0) { ASSUME(cpu.x == 0x0878 || cpu.x == 0x08E6); swim(cpu.x); }
static void swim_if_water(void)         /* $B4B735 (what state 6 looks like was not seen; "swim" is a guess) */
{
    if (!(rom8(B4(place_record(MapPlace) + PLACE_MARK)) & 0x40)) return;
    put_kongs_at_place();
    if (!(MapFlags & 0x2000)) MapPlace = 0;
    swim(ActiveKong);
    swim(OtherKong);
}
NATIVE(0xB4B735, swim_if_water, RTS, 0) { AREA_IS_SANE(); KONGS_ARE_SANE(); ASSUME(MapPlace < 0x40); swim_if_water(); }

static void hide_kong(u16 kong) { OBJ_VISIBLE(kong) = 0xC000; }
NATIVE(0xB4B72F, hide_kong, RTS, 0) { ASSUME(cpu.x == 0x0878 || cpu.x == 0x08E6); hide_kong(cpu.x); }
void hide_kongs(void) { hide_kong(ActiveKong); hide_kong(OtherKong); }
NATIVE(0xB4B726, hide_kongs, RTS, 0) { KONGS_ARE_SANE(); hide_kongs(); }

/* $B4B6AE. Bit 15 of MapPlace: they come out of a level that is done */
#define JustDone W16(0x1C8D)
void place_kongs(void)
{
    original(0x80807E, RTL);
    original(0xB88072, RTL);
    JustDone = 0;
    if (MapPlace & 0x8000) {
        JustDone = MapPlace &= 0x7FFF;
        Tmp1A = PlayerKind;
        W16(0x22) = DONE;
        finish_place(MapPlace);
        open_from(MapPlace);
        if (TwoPlayerMode == 1) PlayerKind ^= 1;
        else if (TwoPlayerMode != 0) MapFlags |= 0x2000;                /* the other player's turn */
    }
    set_active_kong(PlayerKind);
    OBJ_5E(ActiveKong) = 0x0170;
    OBJ_STATE(ActiveKong) = 4;
    OBJ_STATE(OtherKong) = 4;
    OBJ_5E(OtherKong) = 0x0180;
    if (!(GameFlags & 0x4000)) hide_kong(OtherKong);
    if (!restore_kongs()) put_kongs_at_place();
    swim_if_water();
}
NATIVE(0xB4B6AE, place_kongs, RTS, 0) { AREA_IS_SANE(); ASSUME(MapPlace == 0 || place_exists(MapPlace & 0x7FFF)); if (MapPlace & 0x8000) OPEN_AREA_IS_SANE(); place_kongs(); }

/* ---- a path becomes a list of points at $7EA8DE ---- */
static u16 list_start(void) { return W16(0x46) = WALK_POINTS; }
NATIVE(0xB4B7F0, list_start, RTS, A | X | Y) { cpu.a = list_start(); }
NATIVE(0xB4B7EB, list_start_far, RTS, A | X | Y) { W16(0x48) = 0x7E; cpu.a = list_start(); }
static void add_word(u16 v) { W16(W16(0x46)) = v; W16(0x46) += 2; }

/* $B4B7A1: turns the list round: SwapCount pairs from both ends */
static void reverse_points(void)
{
    Tmp1E = W16(0x46);
    Tmp1C = 0x7E;
    Tmp1A = WALK_POINTS;
    W16(0x46) -= 2;
    do {
        u16 first = Tmp1A, last = W16(0x46) - 2, x = W16(first), y = W16(first + 2);
        W16(first + 2) = W16(last + 2); W16(last + 2) = y;
        W16(first) = W16(last);         W16(last) = x;
        Tmp1A += 4;
        W16(0x46) -= 4;
    } while ((s16)--SwapCount > 0);
    W16(0x46) = Tmp1E;
}
NATIVE(0xB4B7A1, reverse_points, RTS, Y) { ASSUME(W16(0x48) == 0x7E && SwapCount <= 0x40 && W16(0x46) >= WALK_POINTS + 4 && W16(0x46) < WALK_POINTS + 0x0400 && !(W16(0x46) & 1)); reverse_points(); }

/* $B4BBB3: the point the Kong comes from goes before the list; the last one is where it will be */
static void remember_end(void)
{
    W16(WALK_POINTS - 4) = KongWasX;
    W16(WALK_POINTS - 2) = KongWasY;
    Tmp1C = 0x7E;
    KongWasX = W16(W16(0x46) - 4);
    KongWasY = W16(W16(0x46) - 2);
    Tmp1A = W16(0x46) - 2;
}
NATIVE(0xB4BBB3, remember_end, RTS, Y) { ASSUME(W16(0x46) >= WALK_POINTS && W16(0x46) < 0xF000); remember_end(); }

/* $B4B87C: the place's name goes away */
void leave_name(u16 kong)
{
    u16 name = NameObject(kong);
    if (name == 0) return;
    ASSUME(name >= 0x0878 && name < 0x1480);
    W16(name + 0x6C) = 8;
    NameObject(kong) = 0;
}
NATIVE(0xB4B87C, leave_name, RTS, 0) { ASSUME((cpu.y == 0x0878 || cpu.y == 0x08E6) && (NameObject(cpu.y) == 0 || (NameObject(cpu.y) >= 0x0878 && NameObject(cpu.y) < 0x1480))); leave_name(cpu.y); }

/* $B4BAAB: in the eighth area places open with their number (OpenPlaces, $05FF) */
#define OpenPlaces W16(0x05FF)
static u16 flags_if_open(u16 flags, u16 end)
{
    if (MapArea != 8) return flags;
    s16 n = rom8(B4(end)) - 3;
    return n >= 0 && (s16)(n - OpenPlaces) >= 0 ? 0 : flags;
}
NATIVE(0xB4BAAB, flags_if_open, RTS, A | X) { ASSUME(in_places(cpu.x)); cpu.a = flags_if_open(cpu.a, cpu.x); }

static void find_new_place(u16 record);
/* $B4BA62: may they go to the end of this path? end = address of the place's number in the path; it may become another path, HiddenPath */
#define HiddenPath W16(0x1C67)
static bool path_is_open(u16 *end)
{
    u8 place = rom8(B4(*end));
    if (place & 0x80) { leave_map(1); return true; }
    u16 record = place_record(place & 0x40 ? place & 0x3F : place), index = 0;
    find_new_place(record);
    ShownPlace = place_flags(record, &index);
    if ((ShownPlace & 0x84) == 0x84) {
        ASSUME(HiddenPath == 0 || HiddenPath == 0xD6AE);          /* each area writes it when it begins (c/map_areas.c): one area has such a path */
        if (HiddenPath != 0) *end = Tmp1A = HiddenPath;
        return true;
    }
    return flags_if_open(ShownPlace, *end) & OPEN;
}
static bool path_is_sane(u16 end) { return in_places(end) && (rom8(B4(end)) & 0x80 || (rom8(B4(end)) & 0x3F) < 0x20) && MapArea <= 8; }
NATIVE(0xB4BA62, path_is_open, RTS, X | C) { AREA_IS_SANE(); ASSUME(path_is_sane(cpu.x)); u16 end = cpu.x; cpu.c = path_is_open(&end); cpu.x = end; }   /* X is pushed around what is called */

/* Quirk: if the place at the end is found only now, patch_map() has left its own number in $1A, and the path is read from the memory at the start of the bank */
static u8  near_byte(u16 at) { return at < 0x2000 ? W8(at) : rom8(B4(at)); }
static u16 near_word(u16 at) { return at < 0x2000 ? W16(at) : rom16(B4(at)); }

/* $B4BAC8: end = address of the place's number in the path, $1A the path, $1C = 1 if backwards */
static void walk_path(u16 end)
{
    if (!path_is_open(&end)) return;
    u16 place = rom8(B4(end));
    if (place & 0x40) place = 0;
    u16 path = Tmp1A, at = near_word(path + 2);
    if (at == 0) return;
    MapPlace = place & 0x7F;
    W16(0x48) = 0x7E;
    list_start();
    SwapCount = 0;
    do {                                /* 0: a point follows, else a step (probably for sprites that go alone) */
        u16 v = near_byte(at);
        if (v == 0) { add_word(near_word(at + 1)); v = near_word(at + 3); SwapCount++; at += 4; }
        add_word(v);
        at++;
        SwapCount++;
        ASSUME(W16(0x46) < WALK_POINTS + 0x0400);       /* only after the quirk can it be longer; it would run on over the variables and the stack */
    } while (at < near_word(path + 4));
    if (Tmp1C != 0) {
        SwapCount >>= 2;
        if (SwapCount != 0) reverse_points();
    }
    if (MapPlace != 0) {
        u16 x, y;
        read_place(&x, &y);
        add_word(x);
        add_word(y);
        at = Tmp1E + MapPlace * PLACE_SIZE;
    }
    remember_end();
    u16 kong = ActiveKong, other = OtherKong;
    PlaceName(kong) = near_byte(at) & 0x7F;
    WalkEnd(kong) = W16(0x46);
    WalkEnd(other) = MapPlace != 0 ? W16(0x46) - 4 : W16(0x46);
    W16(0x2E) = 0x14;
    u16 start = list_start(), other_start = start;
    WalkFrom(kong) = WalkStart(kong) = start;
    if (W16(WALK_POINTS - 2) != 0 && ((PathTaken ^ PathBefore) & 0xFF) != 0x40) {       /* the second one comes behind it, unless they turn round */
        W16(0x2E) = 8;
        other_start -= 4;
    }
    WalkFrom(other) = WalkStart(other) = other_start;
    WalkMode(kong) = 9;
    WalkMode(other) = 0;
    OBJ_STATE(other) = 5;
    WalkDelay(other) = W16(0x2E);
    leave_name(kong);
    PathBefore = PathTaken;
}

static bool path_belongs_here(u16 path)
{
    u16 n = path & 0x3F, record = AreaPaths + (n - 1) * PATH_SIZE, end = MapArea == 8 ? 0xD8BE : rom16(B4(AreaRecord + 18));      /* the next area's */
    if (n == 0 || MapArea > 8 || AreaPaths != rom16(B4(AreaRecord + 8)) || record + PATH_SIZE > end) return false;
    return path_is_sane(record + (path >> 6 & 1));
}
NATIVE(0xB4BAC8, walk_path, RTS, 0)
{
    AREA_IS_SANE();
    KONGS_ARE_SANE();
    ASSUME(Tmp1C <= 1 && Tmp1A >= AreaPaths && (Tmp1A - AreaPaths) % PATH_SIZE == 0 && cpu.x == Tmp1A + Tmp1C);
    ASSUME(path_belongs_here((Tmp1A - AreaPaths) / PATH_SIZE + 1 + (Tmp1C << 6)));
    walk_path(cpu.x);
}
static u16 find_path(u16 path)          /* $1A = the path, $1C = 1: its other end */
{
    ASSUME(path_belongs_here(path));
    PathTaken = path;
    Tmp1A = ((path & 0x3F) - 1) * PATH_SIZE + AreaPaths;
    Tmp1C = path >> 6 & 1;
    return Tmp1A + Tmp1C;
}
/* $B4B854 */
void take_path(u16 path) { walk_path(find_path(path)); }
#define PATHS_ARE_SANE(n) ASSUME(AreaPaths >= 0xCF00 && ((n) & 0x3F) != 0 && ((n) & 0x3F) < 0x20 && path_is_sane(AreaPaths + (((n) & 0x3F) - 1) * PATH_SIZE + ((n) >> 6 & 1)))
NATIVE(0xB4B854, take_path, RTS, 0) { AREA_IS_SANE(); KONGS_ARE_SANE(); PATHS_ARE_SANE(cpu.a); take_path(cpu.a); }
NATIVE(0xB4B826, take_path_far, RTL, 0) { AREA_IS_SANE(); KONGS_ARE_SANE(); PATHS_ARE_SANE(cpu.a); take_path(cpu.a); }
/* $B4BA36: only asks */
NATIVE(0xB4BA36, is_path_open, RTL, C) { AREA_IS_SANE(); PATHS_ARE_SANE(cpu.a); u16 end = find_path(cpu.a); cpu.c = path_is_open(&end); }

/* $B4B82E */
void go_direction(u16 direction)
{
    Tmp1C = direction;
    u16 path = rom16(B4(place_record(MapPlace) + direction));
    if ((path & 0xFF) == 0xFF || ((path & 0x80) && !(ShownPlace & DONE))) return;
    take_path(path & 0x80 ? path : path & 0xFF);         /* (of a hidden one the next byte comes along; nobody looks at it) */
}
#define DIRECTION_IS_SANE() do { AREA_IS_SANE(); KONGS_ARE_SANE(); ASSUME(MapPlace < 0x20 && cpu.a >= PLACE_PATHS && cpu.a < PLACE_MARK); } while (0)
NATIVE(0xB4B82E, go_direction, RTS, 0) { DIRECTION_IS_SANE(); go_direction(cpu.a); }
NATIVE(0xB4B81E, go_direction_far, RTL, 0) { DIRECTION_IS_SANE(); go_direction(cpu.a); }

/* ---- the name of a place ---- */
/* $B4B89D: slots = sprite slots for it (2). The text goes to $7EFFE0, "!" behind it if there is nothing left to find */
/* A place without a name (number 0; seen when a tour sets the Kongs on the whole map's place 0 and the land has come out of the lake) takes the list's
 * entry before the first, which lies in bank $7F. The original does not look; neither does this. */
void show_place_name(u16 slots)
{
    enum { NAME = 0xFFE0, NAME_OBJECT = 0x0208 };
    if (!spawn_with_slots(NAME_OBJECT, slots)) return;
    u16 name = NewObject;
    if (TwoPlayerMode == 2 && PlayersTurn != 0) { cpu.x = name; cpu.a = 0xD5; original(0xBB85A0, RTL); }
    OBJ_5E(name) = 0xFFFF;
    NameObject(ActiveKong) = name;
    u16 text = W16(TEXT_LISTS + (u16)(((PlaceName(ActiveKong) & 0x7F) - 1) * 2));      /* Y: it wraps at $FFFF, back into bank $7E; the place written to does not */
    u32 to = NAME;
    do { ASSUME(to < 0x1FFFC); W16(to++) = W16(TEXTS + text); text++; } while (W8(TEXTS + text) != 0);         /* behind bank $7F is no memory */
    if ((ShownPlace & 0x1C) == 0x1C) W16(to++) = '!';
    W16(to) = 0;
}
NATIVE(0xB4B89D, show_place_name, RTS, 0) { KONGS_ARE_SANE(); show_place_name(cpu.a); }
NATIVE(0xB4B889, show_name_of, RTL, 0)
{
    AREA_IS_SANE(); KONGS_ARE_SANE(); ASSUME(cpu.a < 0x20 && MapArea <= 8);
    u16 index = 0;
    ShownPlace = place_flags(place_record(cpu.a), &index);
    show_place_name(2);
}

void show_place(void)
{
    if (ScreenNumber & 0x8000) return;
    u16 record = place_record(MapPlace), name = mem8(B4(record + PLACE_NAME)) & 0x7F, index = 0;     /* mem8: with a number that is no place the record may lie below $8000, in the bank's low memory */
    PlaceName(ActiveKong) = name;
    if (name == 0) return;
    ShownPlace = place_flags(record, &index);
    if (W16(0x1D39) != 0 || (MapFlags2 & 0x2000)) return;
    show_place_name(2);
}
NATIVE(0xB4BCE2, show_place, RTS, 0) { AREA_IS_SANE(); KONGS_ARE_SANE(); ASSUME(MapPlace < 0x20 && MapArea <= 8); show_place(); }
/* $B4BCCD: an area's maker: if the Kongs stand nowhere, they walk in */
void begin_walk_or_name(u16 direction)
{
    if (OBJ_STATE(ActiveKong) == 6 || MapPlace != 0) show_place(); else go_direction(direction);
}
NATIVE(0xB4BCCD, begin_walk_or_name, RTS, 0) { AREA_IS_SANE(); KONGS_ARE_SANE(); ASSUME(cpu.x >= PLACE_PATHS && cpu.x < PLACE_MARK && MapPlace < 0x20 && MapArea <= 8); begin_walk_or_name(cpu.x); }

/* ---- a place that is found: $B4B970 ---- */
#define FoundRecord W16(0x1C89)
#define Waves       W16(0x1C8F)
static void announce_place(void)        /* $B4B9D5 */
{
    play_sound(0x0671);
    play_sound(0x077C);
    make_thing(0x0296);
    MapFlags |= 0x0100;
}
NATIVE(0xB4B9D5, announce_place, RTS, Y) { announce_place(); cpu.y = W16(0x76); }
static void find_new_place(u16 record)
{
    enum { PATCHES = 0xB4B9BF /* bytes, from kind $10 on */ };
    FoundRecord = record;
    u16 kind = rom8(B4(record + PLACE_KIND));
    if (kind < 0x10 || kind >= 0x16 || (PLACE_FLAGS(kind) & OPEN)) return;
    PLACE_FLAGS(kind) |= OPEN;
    if (MapFlags & 0x0080) return;
    MapFlags |= 0x0080;                 /* the map changes there */
    patch_map(rom8(PATCHES + kind));
    CameraYNext = CameraY - 0xE0;
    if (Waves != 0) { remove_other_object(Waves); Waves = 0; }
    announce_place();
    OBJ_X(W16(0x76)) = rom16(B4(FoundRecord + PLACE_X));
    OBJ_Y(W16(0x76)) = rom16(B4(FoundRecord + PLACE_Y));
}
NATIVE(0xB4B970, find_new_place, RTS, X) { ASSUME(in_places(cpu.x)); find_new_place(cpu.x); cpu.x = FoundRecord; }
NATIVE(0xB4B965, find_new_place_far, RTL, 0) { AREA_IS_SANE(); ASSUME(cpu.a < 0x20); find_new_place(place_record(cpu.a)); }

/* ---- leaving, input ---- */
void leave_map(u16 wait)
{
    if (ScreenFlags & SCREEN_WAITS) return;
    ScreenFlags |= SCREEN_WAITS;
    ScreenWait = wait + 1;
    play_sound(0x0774);
}
NATIVE(0xB4CC42, leave_map, RTS, X) { leave_map(cpu.y); }

/* $B4BD15: B or Start on a place: in */
static void enter_place(void)
{
    if (FadeStep != 0 || (MapFlags & 0x4100) || (MapFlags2 & 0x2000)) return;
    if (WalkMode(ActiveKong) >= 2 || OBJ_STATE(ActiveKong) != 1) return;
    if (button_let_go(PadHeld)) leave_map(0);
}
NATIVE(0xB4BD15, enter_place, RTS, 0) { KONGS_ARE_SANE(); enter_place(); }

/* $B4BC2B: opens all places of the map. Only $808471 calls it, for a game with everything open. */
static void set_flags(u16 at, int n, u8 bits) { while (n-- > 0) W16(at++) |= bits; }
NATIVE(0xB4BC2B, open_all_places, RTL, 0)
{
    static const u16 open[] = { 0x0633, 0x067F, 0x0635, 0x0637, 0x068F, 0x0657, 0x0639, 0x0648, 0x0662, 0x0667, 0x063B, 0x064A, 0x066D, 0x064B, 0x0673, 0x0676, 0x0685, 0x064D, 0x067A,
                                0x0641, 0x0687, 0x067B };
    for (unsigned i = 0; i < sizeof open / sizeof *open; i++) W16(open[i]) |= OPEN;
    set_flags(0x0632 + 0x10, 0x0D, 0x80);
    set_flags(0x0632 + 0x1D, 8, 0x80);
    set_flags(0x0632 + 0x4D, 0x10, 0x80);
    set_flags(0x0632 + 0x03, 0x0D, 0x80);
    Tmp1A = 0x10;
    set_flags(0x0632 + 0x25, 0x28, 0x10);
    W16(0x067E) |= 0x1C;
    W16(0x0663) &= ~0x10;
    W16(0x067D) &= ~0x10;
    W16(0x067B) &= ~0x10;
    W16(0x0649) |= 0x84;
}
NATIVE(0xB4BCC0, set_flags, RTS, 0) { ASSUME(cpu.x != 0 && cpu.x < 0x60 && cpu.y < 0x60 && W16(0x1A) < 0x100); set_flags(0x0632 + cpu.y, cpu.x, Tmp1A); }
