/* What the logic programs do to water: tables for HDMA that bend it, line by line, and the splash when a Kong goes in or comes out. docs/scene.md */
#include "scene.h"
#include "engine_spawn.h"

static u16 swap_bytes(u16 v) { return v << 8 | v >> 8; }
static u16 add_carry(u16 a, u16 b, bool *carry) { u32 sum = a + b + *carry; *carry = sum >> 16; return sum; }

/* $B3CADC: the active Kong against the surface */
#define WaterTime   W16(0x0517)     /* frames under water, stops at $FFFF */
enum { FLAG_IN_WATER = 0x0010, SPAWN_SPLASH = 0x28 };
void watch_surface(void)
{
    u16 y = OBJ_Y(other_object(ActiveKong));
    if (y & 0x8000) return;
    bool was_in = GameFlags & FLAG_IN_WATER, is_in = y >= WaterLevel;
    if (is_in) {
        if (WaterTime != 0xFFFF) WaterTime++;
        GameFlags |= FLAG_IN_WATER;
    } else {
        WaterTime = 0;
        GameFlags &= ~FLAG_IN_WATER;
    }
    if (is_in == was_in) return;
    if (!(LevelFlags2 & 0x2000)) {
        CurObject = ActiveKong;
        spawn(SPAWN_SPLASH);
    }
    cpu.a = 0x0766;
    original(0xB28018, RTL);        /* sound */
}
NATIVE(0xB3CADC, watch_surface, RTS, 0) { watch_surface(); }

/* ---- the lake: $B3A8E4 ---- */
#define LakeHorizon W16(0x1B65)
enum { LAKE_WAVE_X = 0xB3ABF4 /* 16 words, twice */, LAKE_WAVE_FAR = 0xB3AC36, LAKE_WAVE_STEP = 0xB3AC58 };
enum { LAKE_ROW = 0xA37A /* 128 bytes: how far each line is moved */, LAKE_LINES = 0xA52A /* pairs of x, y for each line of the reflection */ };

/* 128 displacements: 8 pieces of 16. A piece begins at a line of the slope and adds a row of the wave table step by step; carries go on from one sum to the next */
static void make_lake_wave(void)
{
    u16 row = FrameCount >> 1 & 0x0E;
    u16 slope = KongWaterSpeed != 0 ? ((FrameCount << 1) + CameraX) << 1 : (CameraX << 1) + FrameCount;
    slope <<= 4;
    Tmp1A = slope;
    u16 exact = swap_bytes(CameraX >> 2);
    for (u16 at = 0; at < 0x80; at += 0x10, exact += slope) {
        u16 v = swap_bytes(exact);
        bool carry = false;
        for (int i = 0; i < 16; i++) {
            v = add_carry(v, rom16((i == 0 ? LAKE_WAVE_X : LAKE_WAVE_STEP + (i - 1) * 2) + row), &carry);
            W16(LAKE_ROW + at + i) = v;
        }
    }
}

/* the reflection: the picture above the shore upside down, pressed together: a division gives how many lines of it one line of the water stands for.
 * Quirk: of each four lines the last step is worked out and thrown away, so that two lines show the same */
static void make_reflection(void)
{
    u16 depth = LakeHorizon - ScrollY - 0x3A;
    reg16(WRDIVL, swap_bytes(ScrollY + 0xFE38 - LakeHorizon));
    reg16(WRDIVB, depth & 0x7F);
    W8(LAKE_ROW) = CameraX >> 2;
    u16 lines = depth & 0x7F;
    u16 bottom = ((0x60 - LakeHorizon) & 0xFF) + lines;
    if (bottom >= 0xE0) lines -= bottom - 0xE0;         /* not below the picture */
    lines <<= 2;
    Tmp20 = lines;
    u16 step = regr16(RDDIVL) & 0xFFFE;
    Tmp1A = step;
    Tmp1C = -(LakeHorizon & 0x01FF);
    u16 exact = swap_bytes(LakeHorizon);
    u16 at = 0;
    do {
        for (int i = 0; i < 4; i++) {
            u16 y = swap_bytes(exact);
            W16(LAKE_LINES + 2 + at + i * 4) = y;
            W16(LAKE_LINES + at + i * 4) = W16(LAKE_ROW + i + ((y + Tmp1C) & 0x7F));
            if (i < 3) { u32 sum = exact + step; exact = sum + (sum >> 16); }
        }
        Tmp1C += 4;
        at += 0x10;
    } while (at < Tmp20);
    W16(0x22) = cpu.s - 1;                              /* the original's S is a second accumulator in here; it is kept in $22 */
}

void ripple_lake(void)
{
    u16 phase = FrameCount >> 2 & 0x0F;
    W16(0xA161) = 0xA44A + (phase ^ 0x0F) * 2;
    for (u16 i = 2; i <= 0x1E; i += 2) W16(0xA44A + i) = rom16(LAKE_WAVE_X + 0x20 + i) + CameraX;
    W8(0xA160) = phase + 0x81;
    W8(0xA213) = LakeHorizon - ScrollY - 0x3A;
    W8(0xA21C) = ((phase + 0x0E) & 0x0F) + 0x81;

    u16 y = ScrollY + 0x38, wave = FrameCount >> 1 & 0x1E;
    for (u16 i = 0; i < 0x10; i += 4, wave = (wave + 6) & 0x1E) {       /* the water in front */
        u16 v = rom16(LAKE_WAVE_X + wave) + (KongWaterSpeed != 0 ? FrameCount << 2 : FrameCount);
        W16(0xA1DA + i) = (v >> 1) + CameraX;
        W16(0xA1DC + i) = y;
    }
    W16(0xA404) = y;
    Tmp1E = y;
    for (u16 i = 0; i < 0x20; i += 2) {
        W16(0xA40A + i * 2) = rom16(LAKE_WAVE_X + 0x20 + i) + CameraX;
        W16(0xA40C + i * 2) = y;
    }
    W16(0xA402) = (KongWaterSpeed != 0 ? FrameCount << 1 : FrameCount >> 1) + CameraX;

    u8 lines = 0x60 - LakeHorizon;
    W8(0xA49C) = lines >> 1;
    W8(0xA4A1) = (lines >> 1) + (lines & 1);
    W8(0xA4A6) = W8(0xA46E) = LakeHorizon - ScrollY - 0xC2;
    lines = 0x5B - LakeHorizon;
    W8(0xA46A) = lines >> 1;
    W8(0xA46C) = (lines >> 1) + (lines & 1);
    W8(0xA19A) = lines + 1;
    for (u16 i = 0; i < 0x20; i += 2) W16(0xA1EA + i) = (CameraX >> 2) + rom16(LAKE_WAVE_FAR + i);
    W8(0xA19D) = phase + 0x81;
    W16(0xA19E) = 0xA1EA + (phase ^ 0x0F) * 2;
    make_lake_wave();
    make_reflection();
}
NATIVE(0xB3A8E4, ripple_lake, RTS, 0) { ripple_lake(); cpu.db = cpu.k; }

/* ---- water in the woods: $B3ACF8. Each frame the set of tables that is not shown is made: see upload_woods() ---- */

static bool positive(u16 v) { return (s16)(v - 1) >= 0; }

/* the lines above a place that is `lines` below the top get one value; an entry holds 127 at most. Returns where the table goes on */
static u16 lines_above(u16 at, u16 *lines, u16 value, u16 size, u16 more)
{
    if ((s16)(*lines - 0x80) >= 0) {
        *lines -= 0x7F;
        if (*lines >= 0x7F) *lines = 0x7F;
        W16(at) = 0x7F;
        W16(at + 1) = value;
        if (size == 5) W16(at + 3) = more;
        at += size;
    }
    if (positive(*lines)) {
        W16(at) = *lines;
        W16(at + 1) = value;
        if (size == 5) W16(at + 3) = more;
        at += size;
        *lines = 0;
    }
    return at;
}
/* a layer that lies still above `lines` and sways below, by a ring of 16 values */
static void sway_below(u16 table, u16 ring, u16 lines, u16 phase, bool back_layer)
{
    u16 rest = lines;                                           /* what lines_above leaves for its second entry */
    if ((s16)(rest - 0x80) >= 0) { rest -= 0x7F; if (rest >= 0x7F) rest = 0x7F; }
    bool dry = positive(rest);                                  /* (not positive(lines): from $8000 to $807F the first entry is written, and the second with it) */
    u16 at = lines_above(table, &lines, ring, 3, 0);
    if (back_layer) lines = (dry ? ScrollY : lines) >> 1;       /* the back goes by at half the speed. Quirk: without a dry part the depth below the surface is halved, not the camera's place */
    u16 begin = (phase - lines) & 0x0F;
    lines_at(at, (begin ^ 0x8F) + 1, ring + begin * 2);
    lines_at(at + 3, 0x90, ring);
    lines_at(at + 6, 0x90, ring);
}

void bend_woods(void)
{
    if (WaterLevel == 0x8000) return;
    u16 set = FrameCount & 1 ? 0x0300 : 0;
    W16(0x84) = set;
    u16 surface = WaterLevel - ScrollY, edge = surface - 0x20;

    /* which layers: the air, 32 lines at the surface, 48 below it, the depth */
    u16 lines = edge, at = lines_above(0xA15A + set, &lines, 0x0013, 3, 0);
    bool dry = at != 0xA15A + set;
    lines = dry ? 0x20 : lines + 0x20;                  /* (the surface is above the picture: less of the 32 lines is left) */
    bool shown = positive(lines);
    if (shown) { W16(at) = lines >= 0x20 ? 0x20 : lines; W16(at + 1) = 0x1315; at += 3; }
    lines = shown ? 0x30 : lines + 0x30;
    if (positive(lines)) { W16(at) = lines >= 0x30 ? 0x30 : lines; W16(at + 1) = 0x1304; at += 3; }
    W16(at) = 1; W16(at + 1) = 0x1300; W16(at + 3) = 0;

    /* colour math: none in the air */
    lines = edge;
    at = lines_above(0xA16A + set, &lines, 0x8200, 3, 0);
    W16(at) = 1; W16(at + 1) = 0x6402; W16(at + 3) = 0;

    /* one colour: the backdrop of the air and of the water */
    lines = surface + 0x20;
    at = lines_above(0xA17A + set, &lines, 0, 5, rom16(0xB384B1));
    W16(at) = 1; W16(at + 1) = 0; W16(at + 3) = rom16(0xB384B3); W16(at + 5) = 0;

    /* the surface: 200 lines of a table with a place for each */
    lines = edge;
    at = lines_above(0xA18A + set, &lines, 0xA1DA + set, 3, 0);
    W16(at) = lines + 0xC8;
    W16(at + 1) = 0xA1DA + set - lines * 2;
    W16(at + 3) = 0;

    sway_below(0xA19A + set, 0xA3BA + set, surface, FrameCount >> 2, false);
    sway_below(0xA38A + set, 0xA3FA + set, surface, (u16)~FrameCount >> 3, false);
    sway_below(0xA28A + set, 0xA3DA + set, edge, FrameCount >> 1, true);
    fill(0xA3FA + set, 8, ScrollY);
    fill(0xA40A + set, 8, ScrollY + 1);
    fill(0xA3BA + set, 8, CameraX);
    fill(0xA3CA + set, 8, CameraX + 1);
    fill(0xA3DA + set, 8, CameraX >> 1);
    fill(0xA3EA + set, 8, (CameraX >> 1) + 1);

    /* the surface seen from above: the nearer, the faster it goes by. A slope over 143 lines */
    u16 x = CameraX - (LevelNumber == 0x45 ? 0x1600 : 0x0400);
    Tmp1C = ~x;
    u32 begin = (x >> 2) + x;
    u16 exact = swap_bytes(begin);
    bool carry = begin >> 16;
    u16 table = FrameCount & 1 ? 0xA4D9 : 0xA1D9;
    for (int i = 0x8E; i >= 0; i--) { W16(table + i) = exact; exact = add_carry(exact, Tmp1C, &carry); }
    Tmp1A = FrameCount & 1 ? 0x0380 : 0x0080;
    at = 0xA15A + Tmp1A - 0x10 + (FrameCount >> 1 & 0x0F) * 2;          /* and waves run down it: 8 lines of each 16 one point to the right */
    for (int wave = 0; wave < 5; wave++, at += 0x20) for (int i = 0; i < 16; i += 2) W16(at + i)++;
}
NATIVE(0xB3ACF8, bend_woods, RTS, 0) { bend_woods(); }

/* ---- the river at night: $B3B971 ---- */
#define LightX      W16(0x1C35)
#define LightPalette W16(0xA1BA)    /* asks upload_night() for the palettes: 1, 2 */

void ripple_river(void)
{
    if (SceneLine != 0) {
        SpotX = CameraX - LightX;
        if ((u16)(0xA0 - SpotX) < 0x0140 && SceneNow == 0x0E) LightPalette = 1;
        if (SceneNow == 8) LightPalette = 2;
    }
    u16 near = 0xA1DA + ((0x10 - FrameCount) & 0x3C), far = 0xA2DA + ((FrameCount ^ 0x3C) & 0x3C), back = 0xA3DA + (FrameCount & 0x3C);
    for (int i = 0; i < 9; i += 3) { W16(0xA161 + i) = near; W16(0xA561 + i) = far; }
    for (u16 i = 0; i < 0x1E; i += 3) W16(0xA361 + i) = back;

    /* three rings of 32 pairs x, y */
    static const u8 wave[8] = { 0, 0, 0, 1, 2, 2, 2, 1 };
    u16 clouds = (FrameCount >> 2) + CameraX;
    for (int i = 0; i < 32; i++) {
        u16 at = i * 4;
        W16(0xA1DA + at) = CameraX + wave[i & 7];
        W16(0xA1DC + at) = CameraY - (i & 8 ? 1 : 2);
        W16(0xA2DA + at) = clouds + wave[i & 7];
        W16(0xA2DC + at) = CameraY - (i & 8 ? 1 : 0);
        W16(0xA3DA + at) = CameraX + (i >> 2 & 1);
        W16(0xA3DC + at) = CameraY - ((i - 2) & 8 ? 0 : 1);
    }
}
NATIVE(0xB3B971, ripple_river, RTS, 0) { ripple_river(); cpu.db = cpu.k; }

/* ---- a layer that is all water: $B3C2C4 (programs 19, 1A, 23) ---- */
enum { RING = 0xA51A /* 16 pairs x, y */ };
static u16 set_ring_x(u16 at, u16 x) { W16(RING + at) = x; return (at + 4) & 0x3E; }                   /* $B3C371 */
static u16 lower_ring_y(u16 at)      { W16(RING + at)++; return (at + 4) & 0x3E; }                     /* $B3C381 */
NATIVE(0xB3C371, set_ring_x, RTS, A | X) { ASSUME(cpu.x < 0x40); cpu.x = set_ring_x(cpu.x, cpu.a); }
NATIVE(0xB3C381, lower_ring_y, RTS, A | X | C) { ASSUME(cpu.x < 0x40); u16 at = cpu.x; cpu.x = lower_ring_y(at); cpu.a = W16(RING + at); cpu.c = 0; }

void ripple_pool(void)
{
    static const u8 wave[16] = { 0, 0, 0, 1, 1, 2, 2, 2, 3, 3, 3, 2, 2, 1, 1, 1 };
    for (int i = 0; i < 16; i++) W16(RING + 2 + i * 4) = CameraY + 0x0C;
    u16 at = (FrameCount >> 1 & 0x3C) + 2;
    for (int i = 0; i < 8; i++) at = lower_ring_y(at);
    at = ~FrameCount & 0x3C;
    for (int i = 0; i < 16; i++) at = set_ring_x(at, CameraX - 0x11 + wave[i]);        /* one more than the $10 in the code: the carry is clear there */
}
NATIVE(0xB3C2C4, ripple_pool, RTS, 0) { ripple_pool(); }

/* $B3C44B: waterfalls: 224 lines, each with its own place in the falling water (made once, $B3EA00), three lines further each frame */
void run_waterfall(void)
{
    u16 fallen = (CameraY >> 2) - FrameCount * 3;
    u16 table = FrameCount & 1 ? 0xA16A : 0xA36A;
    Tmp1A = fallen;
    for (u16 i = 0; i < 0x01C0; i += 2) W16(table + i) = W16(0xA56A + i) + fallen;
}
NATIVE(0xB3C44B, run_waterfall, RTS, 0) { run_waterfall(); }
