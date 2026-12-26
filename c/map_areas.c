/* The nine areas of the map: 0 the whole map (scrolls over two screens; its pictures change), 1..8 one screen each. Each has a maker, a routine for the vertical blank and one for the
 * frame (tables $B4BBE5, $B4BBFF, $B4BC19). docs/map.md */
#include "map.h"

#define PlacePalette  W16(0x1C4D)       /* for the marks of the places: done ... */
#define PlacePalette2 W16(0x1C5B)       /* ... and not */
#define FlagObject    W16(0x1C5D)       /* the last object of the area's list */
#define JustDone      W16(0x1C8D)
#define HiddenPath    W16(0x1C67)
#define ShakeStep     W16(0x1C8B)
#define Emerges       W16(0x1C95)       /* 1..6: step of the piece of land that comes out of the lake (probably) */
#define ErupTime      W16(0x1D39)       /* 16 * so many frames until the change of the volcano is over (probably) */
#define ComesFromX    W16(0x05ED)
#define ComesFromY    W16(0x05EF)
enum { LEAVES_AT_ONCE = 0x0004 };       /* in MapFlags2 */
#define KONGS_ARE_SANE() ASSUME((ActiveKong == 0x0878 && OtherKong == 0x08E6) || (ActiveKong == 0x08E6 && OtherKong == 0x0878))


/* ---- the big map's blocks: two layers in $7E4180 and $7E6180 ---- */
static void send_map_rows(void)         /* $B4CA7D: one row of 32 * 2 tiles of both, below or above the picture */
{
    static const u16 layer[2][2] = { { 0x4180, 0x7000 }, { 0x6180, 0x7800 } };
    for (int i = 0; i < 2; i++) {
        W16(0x22) = layer[i][0];
        Tmp20 = layer[i][1];
        u16 row = Tmp1A = ((W16(0x048E) & 0x8000 ? 0xF8 : 0x01E0) + CameraY) << 2;
        u16 vram = (row & 0x03E0) + Tmp20, from = (row << 1 & 0x0FC0) + W16(0x22);
        reg16(VMADDL, vram);
        reg16(DMA_SOURCE(0), from); reg16(HDMA_NOW(0), from);
        reg16(DMA_SOURCE(7), from + 0x1000); reg16(HDMA_NOW(7), from + 0x1000);
        reg16(DMA_SIZE(0), 0x40);   reg16(DMA_SIZE(7), 0x40);
        reg16(DMA_MODE(0), 0x1801); reg16(DMA_MODE(7), 0x1801);
        reg8(DMA_BANK(0), 0x7E);    reg8(DMA_BANK(7), 0x7E);
        reg8(MDMAEN, 1);
        reg16(VMADDL, vram + 0x0400);
        reg8(MDMAEN, 0x80);
    }
}
NATIVE(0xB4CA7D, send_map_rows, RTS, 0) { send_map_rows(); }

void patch_map(u16 patch)
{
    enum { PATCHES = 0xB4CA2F /* 13 of 6 bytes: from, to, columns, rows */ };
    u32 entry = PATCHES + patch * 6;
    u16 from = rom16(entry);
    Tmp1A = from;
    Tmp1C = rom16(entry + 2);
    Tmp1E = Tmp20 = rom8(entry + 4);
    W16(0x22) = rom8(entry + 5);
    do {
        for (u16 i = 0; i < Tmp20; i++, from += 2) W16(0x6180 + Tmp1C + i * 2) = W16(0x8180 + from);
        Tmp1C += 0x40;
        Tmp1E = Tmp20;
    } while (--W16(0x22) != 0);
}
NATIVE(0xB4C9DD, patch_map, RTS, X) { ASSUME(cpu.a < 13); patch_map(cpu.a); }
static void unpack_land(void) { unpack_to(0xEB, 0x05EE, 0x8A9A); }      /* $B4CC34 */
NATIVE(0xB4CC34, unpack_land, RTS, 0) { unpack_land(); }

static void make_whole_map(void)
{
    unpack(0x081C, 0xEB, 0);
    reg16(VMADDL, 0x6C00);
    for (u16 i = 0; i < 0x0800; i += 2) reg16(VMDATAL, W16(0x10000 + i) + 0x6B);
    unpack_to(0xF2, 0, 0x6180);
    unpack_to(0xE9, 0x230A, 0x82E8);
    for (int i = 5; i >= 0; i--) if (PLACE_FLAGS(0x10 + i) & 1) patch_map(i);           /* places that were found */
    if (W16(0x0696) & 1) { patch_map(12); unpack_land(); }
    if (W16(0x0694) & 2) {
        bool before = MapFlags2 & 0x0800;
        MapFlags2 |= 0x0800;
        if (before) patch_map(6); else ErupTime = 0x10;
        W16(0x86D7) = W16(0x86D9) = W16(0x86DA) = 0;
        LevelNumber++;
    }
    unpack_to(0xF2, 0x15A9, 0x4180);
}
NATIVE(0xB4C93B, make_whole_map, RTS, 0) { make_whole_map(); }
/* pictures of the other areas' marks */
static void unpack_marks_1(void) { unpack_to(0xE9, 0x26FB, 0x82E8); }
NATIVE(0xB4CAF6, unpack_marks_1, RTS, 0) { unpack_marks_1(); }
static void unpack_marks_3(void) { unpack_to(0xE9, 0x2796, 0x82E8); }
NATIVE(0xB4CB04, unpack_marks_3, RTS, 0) { unpack_marks_3(); }
static void unpack_marks_6(void) { unpack_to(0xE9, 0x2817, 0x82E8); }
NATIVE(0xB4CB12, unpack_marks_6, RTS, 0) { unpack_marks_6(); }
static void unpack_marks_7(void) { unpack_to(0xE9, 0x2893, 0x82E8); }
NATIVE(0xB4CB20, unpack_marks_7, RTS, 0) { unpack_marks_7(); }

/* ---- tables for HDMA: water that swings: 8 lines with a value of their own, again and again ---- */
static void swing_values(u16 at)        /* $B4C3C7: 8 words */
{
    static const u8 v[8] = { 0x30, 0x30, 0x31, 0x31, 0x32, 0x32, 0x31, 0x31 };
    for (int i = 0; i < 8; i++) W16(at + i * 2) = v[i];
}
static u16 repeat_8(u16 at, int n, u16 values) { for (; n > 0; n--, at += 3) lines_at(at, 0x88, values); return at; }
static void water_everywhere(void) { repeat_8(0xA15A, 29, 0xA1BA); swing_values(0xA1BA); }
NATIVE(0xB4C3AB, water_everywhere, RTS, 0) { water_everywhere(); }
static void water_with_gap(int above, u8 lines, u16 x)
{
    u16 at = repeat_8(0xA15A, above, 0xA35A);
    lines_at(at, lines, 0xA358);
    W16(0xA358) = x;
    at = repeat_8(at + 3, 28 - above, 0xA35A);
    W16(at) = 0;
    swing_values(0xA35A);
}
static void water_with_gap_3(void) { water_with_gap(7, 0x40, 8); }
NATIVE(0xB4C3ED, water_with_gap_3, RTS, 0) { water_with_gap_3(); }
static void water_with_gap_7(void) { water_with_gap(23, 0x18, 0); }
NATIVE(0xB4C46D, water_with_gap_7, RTS, 0) { water_with_gap_7(); }
static void water_below(void) { lines_at(0xA15A, 0xC0, 0xA1DA); repeat_8(0xA15D, 28, 0xA1BA); swing_values(0xA1BA); }
NATIVE(0xB4C440, water_below, RTS, 0) { water_below(); }

/* ---- the marks of the places ---- */
#define PlaceNumber   W16(0x003E)
/* $B4CE39: one mark: +$5E, +$60 palettes, +$62 place, +$64 name, frame: high byte the place, low byte its flags */
static void make_mark(u16 record, u16 place)
{
    enum { MARK_LISTS = 0xB4CEDB };
    Tmp1A = 0;
    u16 flags = W16(0x3C) = rom16(B4(record + PLACE_MARK));
    if ((flags & 0x3F) == 0) return;
    PlaceNumber = place;
    W16(0x26) = flags & 0x3F;
    u16 mark = make_hidden(0x01FE);
    OBJ_5E(mark) = PlacePalette;
    W16(mark + 0x60) = PlacePalette2;
    W16(mark + 0x62) = PlaceNumber;
    W16(mark + 0x64) = W16(0x84);
    u16 at = rom16(MARK_LISTS + MapArea * 2) + W16(0x26), y = rom16(B4(at + 2));
    OBJ_X(mark) = rom16(B4(at));
    if (y & 0x8000) { OBJ_STATE(mark)++; W16(mark + 0x5C) = W16(0x86)++; y &= 0x7FFF; }
    OBJ_Y(mark) = y;
    W16(0x24) = swapped(PlaceNumber);
    u16 done = W16(0x3A);
    if (done & 0x80) OBJ_VISIBLE(mark) = 0xC000;
    if (!(done & 2)) done &= 1;
    OBJ_FRAME(mark) = OBJ_FRAME_SENT(mark) = (done & 0xFF) | W16(0x24);
    if (W16(0x3C) & 0x80) OBJ_ORDER(mark) = 0xEC;
}
#define AREA_IS_SANE() ASSUME(AreaRecord >= 0xCFCB && AreaRecord <= 0xD01B && (AreaRecord - 0xCFCB) % 10 == 0 && MapArea <= 8)
NATIVE(0xB4CE39, make_mark, RTS, Y) { AREA_IS_SANE(); ASSUME(cpu.x >= 0xD092 && cpu.x < 0xD55C && rom16(B4(cpu.x)) != 0xFFFF); make_mark(cpu.x, cpu.y); cpu.y = PlaceNumber; }
static void make_marks(void)            /* $B4CE02 */
{
    W16(0x86) = 1;
    u16 record = place_record(1);
    for (u16 n = 1; ; ) {
        if (!(rom8(B4(record)) & 0x80)) {
            W16(0x84) = rom8(B4(record));
            PlaceNumber = n;
            u16 index;
            W16(0x3A) = place_flags(record, &index);
            if (W16(0x3A) & 1) make_mark(record, n);
        }
        record = place_record(++n);
        if (rom16(B4(record)) == 0xFFFF) break;
    }
}
NATIVE(0xB4CE02, make_marks, RTS, 0) { AREA_IS_SANE(); make_marks(); }
void prepare_marks(void)
{
    W16(0x06D8) = W16(0x06DA) = W16(0x06DC) = W16(0x06DE) = 1;
    load_tiles(0x24);
    cpu.a = 0x2D; cpu.x = 0x24;
    original(0x808033, RTL);
    make_marks();
}
NATIVE(0xB4CDDE, prepare_marks, RTS, 0) { AREA_IS_SANE(); prepare_marks(); }
static void make_new_mark(void)
{
    u16 mark = make_hidden(0x02E2);
    OBJ_5E(mark) = PlacePalette & 0xEFFF;
    W16(mark + 0x60) = PlacePalette2 & 0xEFFF;
    play_sound(0x076F);
}
NATIVE(0xB4CEBA, make_new_mark, RTS, 0) { make_new_mark(); }
static void marks_in_front(void) { PlacePalette2 |= 0x3000; PlacePalette |= 0x3000; }                   /* $B4C0EF */
NATIVE(0xB4C0EF, marks_in_front, RTS, 0) { marks_in_front(); }
static void kong_in_front(u16 kong) { OBJ_ATTR(kong) |= 0x3000; }
static void kongs_in_front(void) { kong_in_front(ActiveKong); kong_in_front(OtherKong); }
NATIVE(0xB4C0DE, kongs_in_front, RTS, 0) { KONGS_ARE_SANE(); kongs_in_front(); }
NATIVE(0xB4C0E7, kong_in_front, RTS, 0) { ASSUME(cpu.x == 0x0878 || cpu.x == 0x08E6); kong_in_front(cpu.x); }
NATIVE(0xB4C2E8, kongs_in_front_too, RTS, 0) { KONGS_ARE_SANE(); kongs_in_front(); }
NATIVE(0xB4C2F1, kong_in_front_too, RTS, 0) { ASSUME(cpu.x == 0x0878 || cpu.x == 0x08E6); kong_in_front(cpu.x); }

/* ---- makers: table $B4BBE5 ---- */
static u16 make_arrow(u16 x, u16 y) { u16 o = make_thing(0x0210); OBJ_X(o) = x; OBJ_Y(o) = y; return o; }     /* (what type $210 is was not looked at) */
static void make_exit(u16 list, u16 kind, u16 flags) { u16 o = make_no_slot(list); OBJ_5E(o) = kind; W16(o + 0x5C) = flags; }
static void set_edge(void) { CameraX = 0x20; W16(ActiveKong + 0x52) = 0x20; }
static bool all_done_here(u16 last_place) { return MapPlace == last_place && JustDone != 0; }
static void leave_at_once(void) { MapFlags2 |= LEAVES_AT_ONCE; }
#define QUEUE_IS_SANE() (W16(0x155E) <= 0x78 && !(W16(0x155E) & 7))        /* the upload queue: 15 entries of 8 */
#define MAKER_IS_SANE() do { AREA_IS_SANE(); KONGS_ARE_SANE(); ASSUME(AreaPaths >= 0xCF00 && MapPlace < 0x20 && QUEUE_IS_SANE()); } while (0)

static void make_big_arrow(void) { u16 o = make_arrow(0x01CE, 0x0269); W16(0x1C99) = OBJ_ATTR(o) & 0x0E00; }
NATIVE(0xB4BE97, make_big_arrow, RTS, 0) { make_big_arrow(); }
static void begin_camera(void)          /* $B4C4C1 */
{
    enum { CAMERA_LEVELS = 0xB4C545 };
    W16(0xA4) = 0;
    W16(0x0470) = 7;
    W8(0x0790) = 5;
    W8(0x0792) = 2;
    W8(0x078F) = 1;
    LevelNumber = rom8(CAMERA_LEVELS + WholeMapPart);
    if (WholeMapPart == 2 && (W16(0x0694) & 2)) LevelNumber++;
    set_up_camera();
    set_up_camera();
    W16(0x04A6) = W16(0x04A8) = 0x8000;
    update_camera();
    /* a Kong on the map (type $0304, $B2C08E) has the states 0 to 27 (c/things_map.c asks the same; bit 15 is taken off in map_frame()): with another one the jump through
       its table runs what is no code (seen invented: $FFFE, "brk executed at $B40007"). The other things' states are known to their own C only. */
    for (u16 kong = 0x0878; kong <= 0x08E6; kong += OBJECT_SIZE) ASSUME(OBJ_TYPE(kong) != 0x0304 || (OBJ_STATE(kong) & 0x7FFF) < 28);
    ask_objects();                              /* scene.h */
    original_from(0xBB85C1, RTL, 0xB4C510);     /* the objects run once, what the makers have made among them (the Kongs live on from the screen before) */
    W16(0x0496) = W16(0x049E);
    W16(0x0498) = W16(0x04A0);
    W16(0x0492) = W16(0x049A);
    W16(0x0494) = W16(0x049C);
    CameraY = W16(0x049F);
    ScrollY = CameraY - 1;
    CameraX = W16(0x049B);
    W16(0x048A) = W16(0x048C) = W16(0x048E) = W16(0x0490) = 0;
}
NATIVE(0xB4C4C1, begin_camera, RTS, 0) { ASSUME(WholeMapPart < 4); begin_camera(); }
NATIVE(0xB4BD4F, make_area_0, RTS, 0)
{
    enum { VEHICLES = 0xB4CFB1 };
    AREA_IS_SANE();
    KONGS_ARE_SANE();
    ASSUME(AreaPaths >= 0xCF00 && QUEUE_IS_SANE());     /* no word about MapPlace: the whole map is also made with a number that is no place (tours too, tov: $6C44, $4891) */
    ASSUME(WholeMapPart < 4);
    UploadTimeMax = 0x1200;
    LevelNumber = WholeMapPart + 2;
    make_whole_map();
    FlagObject = make_objects(0xD025);
    if (MapFlags2 & 0x1000) make_thing(0x0342);
    else if (MapFlags2 & 0x2000) { LevelNumber = 6; OBJ_STATE(make_no_slot(0x0374)) = 0; }
    else { make_hidden(0x02B0); make_hidden(0x0234); make_thing(0x0232); }
    if (ErupTime == 0) make_big_arrow();

    u16 vehicle = Speaker = make_thing(rom16(VEHICLES + WholeMapPart * 2));
    if (MapFlags2 & 0x1000) {
        W16(vehicle + 6) = OBJ_32(vehicle);
        OBJ_X(ActiveKong) = ComesFromX;
        OBJ_Y(ActiveKong) = ComesFromY;
    }
    if (ComesFromX != 0) { OBJ_X(vehicle) = ComesFromX; OBJ_Y(vehicle) = ComesFromY; }
    bool ride = MapFlags & 0x40;
    if (!(MapFlags & 0x2000)) MapFlags &= ~0x40;
    if (!ride) {
        begin_walk_or_name(8);
        if ((ScreenNumber & 0x80FF) == 0x8002) { W16(Speaker + 0x62) = 0x0180; ride = true; }
    }
    if (ride) { OBJ_STATE(OtherKong) = OBJ_STATE(ActiveKong) = 8; leave_name(ActiveKong); }

    water_everywhere();
    set_channels(0xDF48);
    lines_at(0xA1CA, 0x40, 0xEED9);
    lines_at(0xA1CD, 0x8F, 0xEEDD);
    W16(0xA1D0) = 0;
    DmaAndHdma = 0x0E01;
    cpu.s -= 2;                         /* the original's `jsr`: the objects run once in there, and one of them may end the frame without coming back; then the two bytes are
                                           still on the stack. Seen with invented values only ("S:01F2/01F4": GameFlags = $FFFF; a state left in a free block, $0C20 = $10) */
    begin_camera();
    cpu.s += 2;
    W16(0x048E) = 0;
    Tmp1E = CameraY;                    /* the whole picture, row by row */
    for (CameraY -= 0x0100; ; CameraY += 8) { send_map_rows(); if ((u16)(CameraY + 8) == Tmp1E) break; }
    cpu.db = cpu.k;
    W16(0x52) = 0xC685;                 /* $B4C685 runs when a frame comes too late */
    W16(0x54) = 0xB4;
    marks_in_front();
    HiddenPath = 0;
}
NATIVE(0xB4BEB3, make_area_1, RTS, 0)
{
    MAKER_IS_SANE();
    unpack_marks_1();
    make_arrow(0x4E, 0xAD);
    make_no_slot(0x02BE);
    make_exit(0x02A2, 0x0A, 0x0648);
    water_everywhere();
    set_channels(0xDF5C);
    DmaAndHdma = 0x0201;
    begin_walk_or_name(8);
    marks_in_front();
    set_edge();
    HiddenPath = 0;
    if (all_done_here(8)) { MapFlags |= 0x4000; leave_at_once(); }
}
NATIVE(0xB4BF23, make_area_2, RTS, 0)
{
    enum { SCROLLS = 0xB4ED19 };
    MAKER_IS_SANE();
    set_channels(0xDF64);
    for (u16 i = 0; i < 0x01C0; i += 2) W16(0xA35A + i) = rom16(SCROLLS + i);
    DmaAndHdma = 0x0E01;
    make_objects(0xD030);
    cpu.x = make_arrow(0xE7, 0x29); cpu.a = 0x97;
    original(0xBB85A0, RTL);
    make_exit(0x029E, 0x0A, 0x0649);
    HiddenPath = W16(0x0649) & 4 ? 0xD6AE : 0;
    begin_walk_or_name(6);
    ShakeStep = 0xFFFF;
    if (all_done_here(9)) { go_direction(6); leave_at_once(); }
}
NATIVE(0xB4BFAB, make_area_3, RTS, 0)
{
    MAKER_IS_SANE();
    FrameCount = 3;
    unpack_marks_3();
    OBJ_ATTR(make_arrow(0x78, 0x27)) |= 0x4000;
    make_objects(0xD03E);
    make_exit(0x029C, 0x0A, 0x064A);
    reg16(VMADDL, 0x78C0);
    for (u16 i = 0; i < 0x0200; i += 2) reg16(VMDATAL, rom16(0xEA98D9 + i) + 0x47);
    water_with_gap_3();
    set_channels(0xDF78);
    DmaAndHdma = 0x1E01;
    HiddenPath = 0;
    begin_walk_or_name(6);
    bool quiet = (MapFlags & 0x2000) || (MapFlags2 & 2);
    if (!quiet && (W16(0x0668) & 2)) {  /* something happens on the screen: bit $0200 */
        make_thing(0x0356);
        MapFlags |= 0x0300;
        FrameCount = 0xFFDB;
        quiet = true;
    }
    if (quiet) W16(0x84FE) = W16(0x8500) = 0;
    if (all_done_here(9)) { go_direction(8); leave_at_once(); }
}
NATIVE(0xB4C066, make_area_4, RTS, 0)
{
    MAKER_IS_SANE();
    kongs_in_front();
    marks_in_front();
    make_arrow(0xF5, 0x12);
    Tmp1A = 0x745E;
    for (int i = 0; i < 4; i++, Tmp1A += 0x20) { reg16(VMADDL, Tmp1A); reg16(VMDATAL, 0x3447); }
    water_below();
    set_channels(0xDF92);
    DmaAndHdma = 0x0601;
    make_objects(0xD055);
    set_edge();
    HiddenPath = 0;
    begin_walk_or_name(8);
    if (all_done_here(9)) { take_path(0x0D); leave_at_once(); }
}
NATIVE(0xB4C102, make_area_5, RTS, 0)
{
    MAKER_IS_SANE();
    make_objects(0xD065);
    make_exit(0x02A4, 0x0A, 0x064C);
    W8(0xA26E) = 0xFF;
    scroll(BG1VOFS, 0xFFFF);
    scroll(BG2VOFS, 0xFFFF);
    set_channels(0xDFA0);
    DmaAndHdma = 0xFC01;
    begin_walk_or_name(6);
    HiddenPath = 0;
    if (all_done_here(7)) { go_direction(9); leave_at_once(); }
}
NATIVE(0xB4C160, make_area_6, RTS, 0)
{
    MAKER_IS_SANE();
    unpack_marks_6();
    make_objects(0xD05D);
    marks_in_front();
    set_edge();
    W16(0x1C7D) = make_no_slot(0x02FA);                /* two boats or lifts (probably) and what hangs on them */
    W16(0x1C7F) = make_no_slot(0x02FC);
    OBJ_GROUND_Y(make_no_slot(0x02C2)) = W16(0x1C7F);
    OBJ_GROUND_Y(make_no_slot(0x02C4)) = W16(0x1C7F);
    W16(0x1C83) = W16(0x0629) & 0x1000 ? 0 : 4;
    for (u16 list = 0x02C6; list <= 0x02C8; list += 2) { u16 o = make_no_slot(list); OBJ_GROUND_Y(o) = W16(0x1C7D); OBJ_STATE(o) = W16(0x1C83); }
    make_exit(0x02A6, 0x0B, 0x064D);
    OBJ_ATTR(make_arrow(0x3A, 0x47)) |= 0x4000;
    if (W16(0x0676) & 2) W16(0x0674) |= 1;
    play_sound(0x0675);
    play_sound(0x0576);
    water_everywhere();
    set_channels(0xDF5C);
    DmaAndHdma = 0x0201;
    HiddenPath = 0;
    begin_walk_or_name(8);
    if (OBJ_X(ActiveKong) == 0xA8 && JustDone != 0) { JustDone = 0; take_path(0x15); leave_at_once(); }
}
#define LightTime W16(0xA75A)
#define LightNow  W16(0xA75C)
#define LightGoal W16(0xA75E)
NATIVE(0xB4C263, make_area_7, RTS, 0)
{
    MAKER_IS_SANE();
    if (MapPlace >= 8 && MapPlace < 10) kongs_in_front();
    unpack_marks_7();
    make_arrow(0xEC, 0xA7);
    make_objects(0xD070);
    water_with_gap_7();
    set_channels(0xDFCC);
    DmaAndHdma = 0x1E01;
    reg16(VMADDL, 0x76C0);
    for (u16 i = 0; i < 0xC0; i += 2) reg16(VMDATAL, rom16(0xEC88B8 + i) + 0x47);
    make_thing(0x02DE);
    make_thing(0x02E0);
    LightTime = 0x10;
    LightNow = LightGoal = 0;
    HiddenPath = 0;
    show_place();
    W16(ActiveKong + 0x62) = 0x0200;
}
NATIVE(0xB4C2F9, make_area_8, RTS, 0)
{
    MAKER_IS_SANE();
    water_everywhere();
    set_channels(0xDFE6);
    DmaAndHdma = 0x0201;
    W16(0x06E0) = 0xFFFF;
    reg16(VMADDL, 0x0800);
    for (u16 i = 0; i < 0x0300; i += 2) reg16(VMDATAL, rom16(0xC07A66 + i));
    if (MapFlags & 0x0200) {            /* the explosions that bear 12 has sold */
        MapFlags = (MapFlags & ~0x0200) | 0x0100;
        FlagObject = make_hidden(0x02CA);
        make_hidden(0x02CC);
        make_hidden(0x02CE);
        make_hidden(0x02D0);
    }
    make_arrow(0xE2, 0xB2);
    make_objects(0xD07E);
    if (MapFlags2 & 0x0100) {
        load_palette(0x4B, 0, 0x20);
        reg8(COLDATA, 0xE0);
        reg8(COLDATA, 0x2F);
        make_hidden(0x0320);
    } else if (MapFlags2 & 0x0080) { MapFlags2 &= ~0x0080; make_hidden(0x0320); }
    HiddenPath = 0;
    begin_walk_or_name(6);
}

/* ---- in the vertical blank: table $B4BBFF ---- */
enum { SKY = 0xE147 /* the colours of the sky, 127 lines of 4 bytes and on */, SKY_ABOVE = 0xE647 };
static void send_sky(void)
{
    ASSUME(W16(0xA1DB) >= SKY - 0x0200 && W16(0xA1DB) <= SKY_ABOVE);
    u16 from = ((W16(0xA1DB) - SKY) & 0xFFE3) + SKY;
    reg8(CGADD, 1);
    for (int i = 0; i < 8; i++, from += 4) { reg8(CGDATA, rom8(B4(from + 2))); reg8(CGDATA, rom8(B4(from + 3))); }
}
NATIVE(0xB4C699, send_sky, RTS, 0) { send_sky(); }
static void send_water_palette(void)
{
    u16 lines = 0x014C - CameraY;
    if (lines & 0x8000) lines = 0xFFFF;
    lines++;
    W8(0xA1CA) = lines;
    if (lines == 0) return;
    load_palette_from(rom16(0xFD5549), 0x20, 4);
}
NATIVE(0xB4C6C9, send_water_palette, RTS, 0) { send_water_palette(); }
/* when the camera or a new piece of land needs it: 8 lines more of the map, from the bottom up to CameraY */
static void send_changed_rows(void)
{
    u16 direction = W16(0x048E), y = CameraY;
    CameraY = CameraYNext;
    CameraYNext += 8;
    W16(0x048E) = 0;
    send_map_rows();
    CameraY = y;
    W16(0x048E) = direction;
    if (CameraYNext >= CameraY) MapFlags &= ~0x0080;
}
NATIVE(0xB4C549, upload_area_0, RTS, 0)
{
    u16 at = 0xA1DA, above = 0x01CD - CameraY;
    Tmp1A = above;
    if ((s16)above > 0) {
        if (above & 0x80) { W16(at) = above + 1; W16(at + 1) = SKY_ABOVE - above * 4; Tmp1A = 0x7F; at += 3; }
        W16(at) = Tmp1A | 0x80;
        W16(at + 1) = SKY_ABOVE - Tmp1A * 4;
        at += 3;
        Tmp1A = 0;
    }
    W16(at) = W16(at + 3) = 0xFF;
    W16(at + 1) = SKY - Tmp1A * 4;
    W16(at + 4) = SKY - Tmp1A * 4 + 0x01FC;
    send_sky();
    send_water_palette();
    send_map_rows();

    u16 phase = Tmp1A = ((FrameCount >> 2) - CameraY) & 7;
    lines_at(0xA15A, phase + 0x81, 0xA1BA + (phase ^ 7) * 2);
    scroll(BG1HOFS, CameraX - 0x0100);
    scroll(BG3HOFS, CameraX - 0x0100);
    static const u8 swing[8] = { 0, 0, 1, 1, 2, 2, 1, 1 };
    for (int i = 0; i < 8; i++) W16(0xA1BA + i * 2) = CameraX + swing[i];
    scroll(BG1VOFS, ScrollY - 0x0100);
    scroll(BG2VOFS, ScrollY - 0x0100);
    scroll(BG3VOFS, ScrollY - 0x0100);
    if (MapFlags & 0x0080) send_changed_rows();
}
/* $B4C685: when a frame comes too late */
NATIVE(0xB4C685, late_frame, RTL, 0) { u8 db = cpu.db; cpu.db = cpu.k; send_sky(); picture_on(); cpu.db = db; }

static u8 swing_table(u16 at, int slower) { u8 phase = W8(0x1A) = (FrameCount & 0xFF) >> slower & 7; W8(at) = phase + 0x81; return phase; }
NATIVE(0xB4C8E5, swing_water, RTS, AL) { cpu.a = (cpu.a & 0xFF00) | (u8)(swing_table(0xA15A, 2) + 0x81); }
NATIVE(0xB4C8DD, swing_water_slowly, RTS, 0) { swing_table(0xA15A, 3); }
NATIVE(0xB4C8F9, swing_water_below, RTS, 0) { swing_table(0xA15D, 2); }
static void swing_two_waters(void)
{
    u8 phase = swing_table(0xA15A, 2);
    W8(0xA15D) = 0x87;
    W8(0xA19C) = (phase ^ 7) + 0x81;
    W8(0xA1A2) = phase + 0x81;
}
NATIVE(0xB4C90D, swing_two_waters, RTS, 0) { swing_two_waters(); }
static void send_tiles(u8 bank, u16 from, u16 size, u16 vram)
{
    reg16(DMA_SOURCE(0), from); reg16(HDMA_NOW(0), from);
    reg16(DMA_SIZE(0), size);
    reg16(VMADDL, vram);
    reg16(DMA_MODE(0), 0x1801);
    reg8(DMA_BANK(0), bank);
    reg8(MDMAEN, 1);
}
NATIVE(0xB4C6EF, upload_area_1, RTS, 0) { swing_table(0xA15A, 2); }
static void shake_area(void)            /* $B4C6F7 */
{
    enum { SHAKES = 0xB4C719 };
    if (ShakeStep & 0x8000) return;
    CameraY = rom16(SHAKES + ShakeStep * 2) + 4;
    ShakeStep--;
    scroll(BG1VOFS, CameraY - 1);
}
NATIVE(0xB4C6F7, shake_area, RTS, A) { ASSUME(ShakeStep & 0x8000 || ShakeStep < 16); if (ShakeStep & 0x8000) cpu.a = ShakeStep; else { shake_area(); cpu.a = CameraY - 1; } }
NATIVE(0xB4C6F3, upload_area_2, RTS, 0) { ASSUME(ShakeStep & 0x8000 || ShakeStep < 16); shake_area(); }
NATIVE(0xB4C739, upload_area_3, RTS, 0)
{
    enum { PICTURES = 0xB4C7AE, PICTURES_2 = 0xB4C7BE };
    u8 phase = swing_table(0xA15A, 2);
    W8(0xA172) = phase + 0x81;
    W8(0xA16C) = 0x88 - phase;
    if (FrameCount & 3) return;
    u16 picture = FrameCount >> 1 & 0x0E;
    send_tiles(0xF4, rom16(PICTURES + picture), 0x0300, 0x5480);
    send_tiles(0xF4, rom16(PICTURES_2 + picture), 0x0300, 0x5600);
}
NATIVE(0xB4C7CE, upload_area_4, RTS, 0) { swing_table(0xA15D, 2); }
NATIVE(0xB4C7D2, upload_area_5, RTS, 0) { if (FrameCount & 1) send_tiles(0xF3, rom16(0xF36023 + (FrameCount & 0x0E)), 0x02C0, 0x5470); }
NATIVE(0xB4C808, upload_area_6, RTS, 0) { swing_table(0xA15A, 2); scroll(BG2VOFS, 0xFBFE); }
NATIVE(0xB4C81A, upload_area_7, RTS, 0)
{
    enum { LIGHTS = 0xB4C86B, PICTURES = 0xB4C873 };
    swing_two_waters();
    load_palette(rom16(LIGHTS + (LightNow & 3) * 2), 0x7C, 1);
    if (!(FrameCount & 3)) send_tiles(0xEC, rom16(PICTURES + (FrameCount >> 1 & 0x0E)), 0x0240, 0x5480);
}
NATIVE(0xB4C883, upload_area_8, RTS, 0)
{
    swing_table(0xA15A, MapFlags2 & 0x0100 ? 3 : 2);
    if (!(MapFlags2 & 0x0200)) return;
    MapFlags2 &= ~0x0200;               /* it gets dark: colours that were worked out, and less light */
    reg16(DMA_MODE(0), 0x2200);
    reg16(DMA_SIZE(0), SceneStart);
    reg16(DMA_SOURCE(0), 0x2F80);
    reg8(DMA_BANK(0), 0x7E);
    reg8(CGADD, 0);
    reg8(MDMAEN, 1);
    u8 dark = SceneNow;
    reg8(COLDATA, dark | 0x80);
    reg8(COLDATA, dark >> 1 | 0x40);
    reg8(COLDATA, (u8)(0x0F - dark) | 0x20);
}

/* ---- the frame: table $B4BC19 ---- */
static void change_map(u16 patch)       /* a piece of land, and its rows are sent one after the other */
{
    patch_map(patch);
    CameraYNext = CameraY - 0xE0;
    MapFlags |= 0x0080;
}
static void run_new_land(void)
{
    if (Emerges == 0 || (FrameCount & 0x0F)) return;
    make_no_slot(0x02DA);
    play_sound(0x060E);
    shake_sideways(0x1000, false);
    if (FrameCount & 0x1F) return;
    change_map(Emerges + 6);
    if (++Emerges != 7) return;
    Emerges = 0;
    MapFlags &= ~0x10;
    make_new_mark();
}
static u16 random_plus(u16 mask, u16 more) { original(0x808018, RTL); return (cpu.a & mask) + more + cpu.c; }         /* quirk: with the carry of the random number */
static void run_eruption(void)
{
    if (ErupTime == 0 || (FrameCount & 0x0F)) return;
    ErupTime--;
    if (ErupTime & 0x8000 || ErupTime == 1) return;
    if (ErupTime == 0) { show_place_name(2); make_big_arrow(); return; }
    play_sound(0x060E);
    shake_up_down(0x0800, false);
    if (!spawn(0x02F8)) return;                                  /* no room for it */
    u16 rock = NewObject;
    OBJ_ANIM_SPEED(rock) = 0x80;
    OBJ_X(rock) = random_plus(0x1F, 0x0278);
    OBJ_Y(rock) = random_plus(0x0F, 0x0170);
    if (ErupTime == 6) { MapFlags |= 0x0080; patch_map(6); CameraYNext = CameraY - 0xE0; }
}
NATIVE(0xB4CB2E, run_area_0, RTS, 0)
{
    KONGS_ARE_SANE();
    if (!(MapFlags & 1) && OBJ_MOVEMENT(ActiveKong) == 0) { MapFlags |= 0x21; leave_map(0x30); }
    update_camera();
    if (MapFlags2 & 8) { MapFlags2 &= ~8; Emerges = 1; unpack_land(); }
    ASSUME(Emerges < 7);                /* here and not at the top: with the bit the routine writes it before reading it (tour sc_opens) */
    run_new_land();
    run_eruption();
}
/* layers that swing: a table for all lines, plus a sine that goes on by an eighth of a turn from entry to entry */
static void swing_lines(u16 to, u16 from, u16 bytes, u16 angle)
{
    for (u16 i = 0; i < bytes; i += 2, angle += 0x40) W16(to + i) = (sine(angle) >> 8) + rom16(B4(from + i));
}
NATIVE(0xB4CC57, run_area_2, RTS, 0)
{
    if (!(FrameCount & 3)) for (u16 i = 0; i < 0x01C0; i += 2) W16(0xA35A + i)--;
    Tmp1A = 0;
    swing_lines(0xA15A, 0xEB3C, 0x01D6, (u16)~FrameCount << 5);
}
NATIVE(0xB4CCB3, run_area_3, RTS, 0)
{
    if (!(MapFlags & 0x0200) || (MapFlags2 & 2) || FadeStep != 0 || (FrameCount & 7)) return;
    u16 which = FrameCount >> 5 & 0x0E, at = 0x995A + which, step = W16(at);
    if (step == 0) play_sound(0x060E);
    if (++step >= 6) return;
    W16(at) = step;
    if (which == 8 && step >= 5) { MapFlags2 |= 2; MapFlags &= ~0x0300; }
}
NATIVE(0xB4CD0B, run_area_5, RTS, 0)
{
    u16 back = ~FrameCount;
    swing_lines(0xA15A, 0xE65D, 0x60, (back << 4) - (FrameCount << 4));
    Tmp1A = FrameCount << 3;
    swing_lines(0xA1BA, 0xE6BD, 0x30, (back << 4) - Tmp1A);
    W16(0xA26C) = back >> 2;
    W16(0xA270) = back >> 3;
}
NATIVE(0xB4CD9D, run_area_6, RTS, 0)    /* carried to the other side: bears 9 and 10 */
{
    KONGS_ARE_SANE();
    if (!(MapFlags & 0x0800)) return;
    MapFlags &= ~0x0800;
    MapPlace += MapPlace == 3 || MapPlace == 10 ? 1 : -1;
    OBJ_STATE(ActiveKong) = 0;
}
NATIVE(0xB4CDC0, run_area_7, RTS, 0)
{
    KONGS_ARE_SANE();
    if (FadeStep == 0 && OBJ_Y(ActiveKong) >= 0xE6) leave_map(1); else flicker_light();
}
NATIVE(0xB4CC56, run_area_1, RTS, 0) { }
NATIVE(0xB4CD0A, run_area_4, RTS, 0) { }
NATIVE(0xB4CDDD, run_area_8, RTS, 0) { }

/* ---- sprites that are drawn without an object ---- */
static void draw_picture(u16 picture, u16 x, u16 object) { cpu.a = picture; cpu.x = x; cpu.y = object; original(0xB78018, RTL); }
NATIVE(0xB4B4EB, draw_flags, RTS, A)    /* one object drawn at two places, 8 pictures */
{
    ASSUME(FlagObject >= 0x0878 && FlagObject < 0x1480);
    ASSUME(OamPos % 4 == 0 && OamPos >= 0x0200 && OamPos <= 0x0400);    /* the sprites' buffer; draw_picture()'s C asks the same (c/world_draw.c), here it runs as the original's code */
    if (!(FrameCount & 3)) {
        Tmp1A = (FrameCount & 0x1C) >> 2;
        OBJ_FRAME(FlagObject) = (FrameCount & 0x1C) + Tmp1A + W16(FlagObject + 0x5C);
    }
    draw_picture(0x01D9, 0x02B8, FlagObject);
    draw_picture(0x01D9, 0x02D8, FlagObject);
}
#define Wreck W16(0x1C97)               /* an object with 4 + 4 sprites of its own (what it is was not seen) */
static void set_size_bit(u16 at)        /* $B4B59B: the high table of the sprites: this one is large */
{
    W16(0x0400 + (at >> 4 & 0x1F)) |= rom16(0xB4B5B5 + (at & 0x0C));
}
NATIVE(0xB4B59B, set_size_bit, RTS, X) { set_size_bit(cpu.x); }
NATIVE(0xB4B523, draw_wreck, RTS, A)
{
    enum { SPRITES = 0xB4B577 /* for +4..+$20: place, tile and attributes */ };
    u16 last = cpu.a, object = Wreck;
    ASSUME((last == 0x10 || last == 0x20) && OamPos >= 0x0200 && OamPos < 0x0380 && object < 0x1480 && (object == 0 || object >= 0x0878));
    if (object == 0) return;
    PlaceNumber = last;
    W16(0x3A) = last != 0x10 ? 0 : W16(object + 0x5C) < 0x10 ? W16(object + 0x5C) : 0x10;
    cpu.x = OBJ_X(object); cpu.a = OBJ_Y(object) + W16(0x3A);
    original(0xB7801B, RTL);
    if (cpu.c) return;
    do {
        cpu.y = PlaceNumber;
        cpu.a = rom16(SPRITES + PlaceNumber);
        original(0xB78021, RTL);
        if (!cpu.c) {
            u16 at = cpu.x;
            W16(at) = cpu.a;
            W16(at + 2) = rom16(SPRITES + 2 + PlaceNumber) + W16(0x1C99);
            set_size_bit(at);
            OamPos = at + 4;
        }
        PlaceNumber -= 4;
    } while (PlaceNumber & 0x0F);
    cpu.a = PlaceNumber;                /* quirk: the caller ($B4B24C) goes on with A as if it were still the number of the area */
}
NATIVE(0xB4B5C5, draw_smoke, RTS, 0)    /* area 3: five puffs (probably), each at its step 0..5 */
{
    enum { PLACES = 0xB4B601 };
    ASSUME(OamPos >= 0x0200 && OamPos < 0x0380);
    if (MapFlags2 & 2) return;
    u16 at = OamPos;
    for (int i = 8; i >= 0; i -= 2) {
        W16(at) = rom16(PLACES + i);
        u16 tile = W16(0x995A + i) + 0x31F9;
        if (tile >= 0x31FE) continue;
        PlaceNumber = tile;
        W16(at + 2) = tile | (i & 4) << 12;
        OamPos = at += 4;
    }
}
#define Waves W16(0x1C8F)
NATIVE(0xB4B60B, draw_waves, RTS, 0)    /* up to 8 places at $7EA228, pictures at $7EA248 */
{
    for (int i = 0x0E; i >= 0 && Waves != 0; i -= 2) {
        ASSUME(Waves >= 0x0878 && Waves < 0x1480 && (Waves - 0x0878) % OBJECT_SIZE == 0);
        ASSUME(W16(Waves + 0x60) < 0x1000);         /* its first picture. With an invented one the drawing takes its data from anywhere, the stack too */
        u16 picture = W8(0xA248 + i);
        if (picture == 0) continue;
        OBJ_FRAME(Waves) = picture + W16(Waves + 0x60);
        Tmp1A = W16(0xA228 + i * 2);
        draw_picture(W16(0xA22A + i * 2), Tmp1A, Waves);
    }
}
NATIVE(0xB4B640, draw_explosions, RTS, A)       /* area 8: four objects one after the other in memory */
{
    u16 object = FlagObject, at = OamPos;
    ASSUME(object < 0x1480 - 3 * OBJECT_SIZE && (object == 0 || object >= 0x0878) && at >= 0x0200 && at < 0x03F0);
    if (object == 0) return;
    for (Tmp1A = 4; Tmp1A != 0; Tmp1A--, object += OBJECT_SIZE, at += 4) {
        W16(at) = (u8)(OBJ_Y(object) - 3) << 8 | W8(object + 0x12);
        u32 tile = OBJ_4C(object) + OBJ_ATTR(object);       /* its carry goes into the next sum */
        W16(at + 2) = tile + 0x80 + (tile >> 16);
        OamPos = at + 4;
    }
    cpu.a = object;
}
