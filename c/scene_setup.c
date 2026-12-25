/* What the loader runs once for a kind of level: the setup program (table $B38012, number in $0761), the level's map unpacked, sizes. docs/scene.md */
#include "scene.h"

enum { SETUP_PROGRAMS = 0xB38012, LEVEL_AREAS = 0xB70000, MAP_SHAPES = 0xB3DB31 /* 10 of 2 words */, UNPACK_ORDERS = 0xB3DB59 };
#define LevelMap      W16(0x008C)       /* 24-bit pointer; packed at first */
#define LevelMapBank  W16(0x008E)
#define LevelBlocks   W16(0x1967)
#define LevelArea     W16(0x1B59)       /* its record in bank $B7 */
#define LevelPart     W16(0x076F)       /* which 10 bytes of the record */
#define MapShape      W16(0x0470)
#define SpriteTiles   W16(0x00C8)

static void vram_fill(u16 vram, u16 tile, int words) { reg16(VMADDL, vram); while (words-- > 0) reg16(VMDATAL, tile); }
static void vram_copy(u32 source, int words, u16 plus, u16 with) { for (; words > 0; words--, source += 2) reg16(VMDATAL, (rom16(source) + plus) | with); }

/* $B38093 (VRAM address already set) */
void upload_now(u16 source, u16 bank, u16 size)
{
    reg16(DMA_SOURCE(0), source);
    reg16(DMA_SIZE(0), size);
    reg16(DMA_MODE(0), 0x1801);
    reg8(DMA_BANK(0), bank);
    reg8(MDMAEN, 1);
}
NATIVE(0xB38093, upload_now, RTS, 0) { ASSUME((u8)cpu.x >= 0xC0 || (u8)cpu.x == 0x7E || (u8)cpu.x == 0x7F); upload_now(cpu.a, cpu.x, cpu.y); }

/* $B3E0C6: what every kind of level needs: pictures that all have, its own pictures, its registers, its palette */
void make_scene(void)
{
    load_tiles(0);
    ASSUME(W16(0x0781) < 68);           /* the level's set of pictures, from its header. The table at $FD1B03 has 68 offsets, then the first list begins; a number from
                                           behind them takes a list's bytes for an offset (seen invented in level 36: $96, "brk executed at $B3FF8E") */
    load_tiles(W16(0x0781));
    load_registers(W16(0x077F));
    load_palette(W16(0x1B57), 0, 0x20);
}
NATIVE(0xB3E0C6, make_scene, RTS, 0) { make_scene(); }

/* ---- the setup programs ---- */
NATIVE(0xB3DC43, setup_night, RTS, 0)
{
    make_scene();
    reg16(VMADDL, 0x7400);
    for (u16 i = 0; i < 0x0200; i += 2) reg16(VMDATAL, rom16(0xF625CB + (i ^ 0x20)) + 0x0200);          /* the right half: neighbouring rows exchanged */
}
NATIVE(0xB3DC67, setup_lake, RTS, 0) { vram_fill(0x6C00, 0x0122, 0x0400); make_scene(); SpriteTiles = 0x02E0; }
NATIVE(0xB3DC82, setup_tree_house, RTS, 0)
{
    cpu.x = 0x0878; cpu.a = 0x0128; original(0xBB85C4, RTL);
    cpu.x = 0x08E6; cpu.a = 0x0128; original(0xBB85C4, RTL);
    make_scene();
}
NATIVE(0xB3DC99, setup_garden, RTS, 0)
{
    vram_fill(0x6000, 0x005F, 0x0801);                  /* (one word too many, in both) */
    vram_fill(0x7800, 0x005F, 0x0401);
    reg8(VMAIN, 0x81);
    vram_fill(0x614F, 0x3C60, 0x1F);                    /* a column */
    reg8(VMAIN, 0x80);
    reg16(VMADDL, 0x790D);
    for (int i = 0x01CC; i >= 0; i -= 2) reg16(VMDATAL, rom16(0xE985DA + i) ^ 0xC000);          /* turned by half a turn */
    reg16(VMADDL, 0x7A0D);
    for (int i = 0x88; i >= 0; i -= 2) reg16(VMDATAL, rom16(0xE98550 + i) ^ 0xC000);
    make_scene();
    load_palette(0x10, 0x70, 4);
}
NATIVE(0xB3DD20, setup_lit_mill, RTS, 0)
{
    vram_fill(0x7000, 0x0172, 0x0401);
    reg16(VMADDL, 0x7000);
    vram_copy(0xDEFF14, 0x02E0, 0x0172, 0);
    make_scene();
}

/* $B3DE89: which weather is it at this X? A list of weather (byte) and where it ends (word) */
void find_weather(u16 x)
{
    ASSUME(!(LevelVariant & 1) && LevelVariant < 0x12);        /* nine lists, the first one begins behind the table */
    W16(0x0450) = x;
    u16 list = rom16(0xFF9E08 + LevelVariant);
    W16(0x42) = SceneLine = list;
    W16(0x44) = 0xFF;
    u16 at = 0xFFFE;
    do at += 3; while (rom16(0xFF0000 + list + at) < x);
    SceneStart = rom8(0xFF0000 + list + at - 1);
}
NATIVE(0xB3DE89, find_weather, RTS, C) { find_weather(cpu.a); cpu.c = 1; }

static void set_colors(u8 first, u32 source, int bytes) { reg8(CGADD, first); while (bytes-- > 0) reg8(CGDATA, rom8(source++)); }
NATIVE(0xB3DD51, setup_snow, RTS, 0)
{
    if (LevelFlags & 0x0400) find_weather(W16(0x077B));
    SceneNow = SceneWanted = SceneStart;
    reg16(VMADDL, 0x7000);
    for (u16 i = 0; i < 0x0400; i++) { Tmp1A = i & 3; reg16(VMDATAL, (i & 3) | (i & 0x60) >> 3 | 0x2000); }
    make_scene();
    vram_fill(0x2000, 0, 0x0200);
    if (SceneStart == 2) { SceneNow = SceneWanted = 1; SceneTime = 0x66; }
    if (SceneStart != 0) set_colors(0x1B, 0xB399C5 + (StartLevel == 0x2D ? 0x01D6 : StartLevel == 0x2C ? 0x0136 : 0x96), 11);       /* five colours and a half: quirk, see upload_snow() */
    if (SceneStart >= 4) {
        static const u8 grey[6] = { 0x08, 0x21, 0x10, 0x42, 0x18, 0x63 };
        reg8(CGADD, 4);
        for (int i = 0; i < 6; i++) reg8(CGDATA, grey[i]);
    }
    if (SceneStart >= 5) {
        static const u8 white[6] = { 0x18, 0x63, 0x9C, 0x73, 0xFF, 0x7F };
        reg16(TM, 0x0217);
        reg16(TMW, 0x0007);
        reg8(CGADD, 1);
        for (int i = 0; i < 6; i++) reg8(CGDATA, white[i]);
        reg16(VMADDL, 0x7000);
        for (int i = 0; i < 4; i++) upload_now(0x644B, 0xF6, 0x0200);
    }
}
NATIVE(0xB3DEB6, setup_reef_boss, RTS, 0) { vram_fill(0x6800, 0x01EA, 0x0800); make_scene(); }
NATIVE(0xB3DECB, setup_with_picture, RTS, 0)
{
    vram_fill(0x6800, 0x00EA, 0x0800);
    reg16(VMADDL, 0x6800);
    vram_copy(0xE8A634, 0x0120, 0xFF00, 0);
    make_scene();
}
NATIVE(0xB3DEFB, setup_reef, RTS, 0) { vram_fill(0x7000, 0x00F2, 0x0400); make_scene(); load_palette(0x27, 0x60, 8); load_palette(0x29, 0, 4); }
NATIVE(0xB3DF2B, setup_dark_reef, RTS, 0) { vram_fill(0x7000, 0x00F2, 0x0400); make_scene(); }
NATIVE(0xB3DF41, setup_waterfalls, RTS, 0) { vram_fill(0x7000, 0x01D8, 0x0400); vram_copy(0xEA7D8A, 0x0400, 0, 0x2000); make_scene(); }
NATIVE(0xB3DF6B, setup_cave, RTS, 0) { make_scene(); load_palette(0x44, 0x10, 8); }
NATIVE(0xB3DF7C, setup_factory_boss, RTS, 0) { vram_fill(0x7800, 0x0150, 0x0800); make_scene(); }
NATIVE(0xB3E072, setup_castle, RTS, 0)
{
    scroll(BG1VOFS, 0xFFE0);
    scroll(BG2VOFS, 0xFFE0);
    scroll(BG1HOFS, 0xFFFB);
    scroll(BG2HOFS, 0xFFFB);
    make_scene();
}
NATIVE(0xB3E09E, setup_woods_with_water, RTS, 0) { vram_fill(0x6C00, 0x0122, 0x0400); make_scene(); load_palette(0x4C, 0x50, 0x0C); SpriteTiles = 0x02E0; }

/* ---- the booth: a map was unpacked to $7F0000; parts of it that depend on who sits there are drawn into the picture ---- */
#define BoothOwner W16(0x00BE)
/* $B3E01F: $1C rows of $1E tiles from $7F:from to VRAM $1A. Returns where it stopped. */
static u16 draw_rows(u16 from)
{
    u16 wide = Tmp1E;
    do {
        for (u16 i = 0; i < wide; i++, from += 2) reg16(VMDATAL, W16(0x10000 + from));
        Tmp1A += 0x20;
        reg16(VMADDL, Tmp1A);
    } while (--Tmp1C != 0);
    return from;
}
NATIVE(0xB3E01F, draw_rows, RTS, X) { ASSUME(Tmp1E != 0 && Tmp1E < 0x20 && Tmp1C != 0 && Tmp1C < 0x20); cpu.x = draw_rows(cpu.x); }
static u16 draw_part(u16 from, u16 rows, u16 wide, u16 vram)
{
    Tmp1C = rows; Tmp1E = wide; Tmp1A = vram;
    reg16(VMADDL, vram);
    return draw_rows(from);
}
static void draw_two_parts(u16 owner) { draw_part(draw_part(rom16(0xB3E03D + owner * 2), 7, 5, 0x6D46), 7, 5, 0x6D55); }
static void draw_one_part(u16 owner)  { draw_part(rom16(0xB3E058 + owner * 2), 0x0E, 0x0C, 0x6D0A); }
NATIVE(0xB3DFF8, draw_two_parts, RTS, 0) { ASSUME(cpu.a < 6 && cpu.db == 0xB3); draw_two_parts(cpu.a); }
NATIVE(0xB3E049, draw_one_part, RTS, 0) { ASSUME(cpu.a >= 6 && cpu.a < 13 && cpu.db == 0xB3); draw_one_part(cpu.a); }

NATIVE(0xB3DF92, setup_booth, RTS, 0)
{
    CameraX = CameraY = 0;
    load_registers(0x31);
    reg16(TM, 0);
    bool small = BoothOwner < 6;
    load_tiles(small ? 0x3A : 0x3C);
    cpu.a = small ? 0x12E2 : 0x19BB; cpu.y = 0xEB; cpu.x = 0;
    original(0xBB85DF, RTL);                            /* unpack */
    cpu.db = cpu.k;
    if (small) draw_two_parts(BoothOwner); else draw_one_part(BoothOwner);
    load_palette(BoothOwner + 0x53, 0, 0x20);
    W16(0x053D) = 0x80;
}

/* ---- the map of the level ---- */
static u16 blocks(u16 points) { return points >> 5; }
NATIVE(0xB3DACD, blocks, RTS, A | X) { cpu.a = blocks(cpu.a); }

/* $B3DBCB: 16 * 16 bits by the chip that knows 8 * 8. Result in $1A, 32 bits */
static u16 chip_times(u8 a, u8 b) { reg8(WRMPYA, a); reg8(WRMPYB, b); return regr16(RDMPYL); }
static u32 multiply(u16 x, u16 a)
{
    W16(0x3E) = x;
    W16(0x40) = a;
    u32 product = chip_times(x, a);
    product += (u32)chip_times(x >> 8, a) << 8;
    product += (u32)chip_times(x, a >> 8) << 8;
    product += (u32)chip_times(x >> 8, a >> 8) << 16;
    Tmp1A = product;
    Tmp1C = product >> 16;
    W8(0x1E) = 0;
    return product;
}
NATIVE(0xB3DBCB, multiply, RTS, Y) { multiply(cpu.x, cpu.a); }             /* Y is kept, and $B5C290 goes on using it */
NATIVE(0xB3DBC7, multiply_far, RTL, Y) { multiply(cpu.x, cpu.a); }

/* A level is a rectangle in a big map that lies row by row (shapes 0-3, 8) or column by column. $2E, $30 = the big map's size, $36, $38 = the level's, $3A, $3C = where it begins,
 * all in blocks. Results: $1A = place of its first block in bytes, $2A = bytes of a piece, $2C = pieces, $26 and $28 = from piece to piece in the big map and in memory */
static void order(u16 across, u16 along, u16 big, u16 piece, u16 pieces, u16 step)
{
    u32 place = (multiply(big, across) + along) << 1;
    Tmp1A = place;
    Tmp1C = place >> 16;
    W16(0x2A) = piece << 1;
    W16(0x2C) = pieces;
    W16(0x26) = big << 1;
    W16(0x28) = step << 1;
}
NATIVE(0xB3DB6D, order_by_x, RTS, 0) { order(W16(0x3A), W16(0x3C), W16(0x30), W16(0x38), W16(0x36), W16(0x34)); }
NATIVE(0xB3DB9A, order_by_y, RTS, 0) { order(W16(0x3C), W16(0x3A), W16(0x2E), W16(0x36), W16(0x38), W16(0x32)); }

static void copy_piece(void)            /* $B3DAA3 */
{
    u32 from = Tmp20 | (u32)(W16(0x22) & 0xFF) << 16;
    for (u16 i = 0; i != W16(0x2A); i += 2) W16(0x10000 + (u16)(W16(0x24) + i)) = mem16(from + i);
}
static void next_source(void) { u32 sum = Tmp20 + W16(0x26); Tmp20 = sum; W16(0x22) += sum >> 16; }
static void next_place(void)  { W16(0x24) += W16(0x28); }
NATIVE(0xB3DAA3, copy_piece, RTS, 0) { ASSUME(cpu.db == 0x7F && W16(0x2A) != 0 && !(W16(0x2A) & 1) && !(W16(0x24) & 1)); copy_piece(); }
NATIVE(0xB3DAB6, next_source, RTS, 0) { next_source(); }
NATIVE(0xB3DAC5, next_place, RTS, 0) { next_place(); }

/* $B3D9EB: cuts the level's part out of the big map */
static void cut_out_map(void)
{
    u16 to = 0;
    W16(0x84) = to;
    W16(0x86) = 0x7F00;
    Tmp20 = LevelMap;
    W16(0x22) = LevelMapBank & 0xFF;
    u16 area = LevelArea;
    W16(0x2E) = blocks(rom16(LEVEL_AREAS + area));
    W16(0x30) = blocks(rom16(LEVEL_AREAS + 2 + area));
    u16 part = area + 4 + LevelPart * 10;
    u16 left = rom16(LEVEL_AREAS + part), right = rom16(LEVEL_AREAS + 2 + part), top = rom16(LEVEL_AREAS + 4 + part), bottom = rom16(LEVEL_AREAS + 6 + part);
    W16(0x3A) = blocks(left);
    W16(0x3C) = blocks(top);
    W16(0x36) = blocks(right - left);
    W16(0x38) = blocks(bottom - top);
    MapShape = rom16(LEVEL_AREAS + 8 + part);
    W16(0x32) = rom16(MAP_SHAPES + MapShape * 4);
    W16(0x34) = rom16(MAP_SHAPES + 2 + MapShape * 4);
    original(0xB30000 | rom16(UNPACK_ORDERS + MapShape * 2), RTS);

    u32 from = Tmp20 + Tmp1A;
    Tmp20 = from;
    W16(0x22) += Tmp1C + (from >> 16);
    W16(0x24) = to;
    do { copy_piece(); next_source(); next_place(); } while (--W16(0x2C) != 0);
}
NATIVE(0xB3D9EB, cut_out_map, RTS, 0)
{
    ASSUME(LevelArea < 0xF000 && LevelPart < 0x40 && rom16(LEVEL_AREAS + 12 + LevelArea + LevelPart * 10) < 10);
    /* The map is copied from where set_up_scene() has unpacked it ($B3D8EC: bank $7F), or from the cartridge (the header's bank with bit 7 set, $B7F2D2; that way ran in
     * no level). From a bank whose lower half is the main memory (invented: $00, $01, $86) the copy would read the stack, where the original has its return addresses
     * and the C has none: 3 differences of that kind in $7F01F4-$7F01F6. */
    ASSUME((u8)LevelMapBank == 0x7F || (u8)LevelMapBank >= 0xC0);
    cut_out_map();
}

/* $B3DAD3: the tiles of the blocks go behind the map in $7F */
static void place_blocks(void)
{
    Tmp20 = LevelBlocks;
    W16(0x22) = W8(0x8F);
    W8(0x8F) = 0x80;
    LevelBlocks = W16(0x24);
    if (W16(0x1B5B) & 0x8000) {         /* not packed (no level has that, probably) */
        u32 from = Tmp20 | (u32)(W16(0x22) & 0xFF) << 16;
        u16 to = W16(0x24);
        for (u16 i = 0; to != 0xA000; i += 2, to += 2) W16(0x10000 + to) = mem16(from + i);
    } else {
        u8 db = cpu.db;
        cpu.db = cpu.k;
        unpack(Tmp20, W16(0x22), LevelBlocks);
        cpu.db = db;
    }
}
NATIVE(0xB3DAD3, place_blocks, RTS, 0)
{
    /* Bit 7 of the blocks' bank ($1B5C, written at $B7F2F2 only, from the layout's header in ROM) says "not packed". No layout has it: $B3DB04-$B3DB13 ran in none of the 161 levels
     * of the coverage log, and each level comes through here. So the copy above is read, not checked; invented calls with the bit differed in one byte of $7F (446 of 1476),
     * probably one that the copy read from the stack page. */
    ASSUME(!(W16(0x1B5B) & 0x8000));
    place_blocks();
}

static void map_is_in_memory(void) { LevelMap = 0; W8(0x8E) = 0x7F; }
NATIVE(0xB3D917, map_is_in_memory, RTS, 0) { map_is_in_memory(); }

/* $B3D90A: a routine of this bank that the setup program may have left in $88 or $8A. None does (probably) */
static void run_hook(u16 routine)
{
    /* None of the 25 setups leaves one: set_up_scene() clears both words before the setup runs, no `sta` to $88 or $8A is in the setups ($B3DC00-$B3E200), and the call
     * at $B3D913 ran in none of the 161 levels of the coverage log. What follows is read, not checked: an invented address (forced calls) runs whatever lies there. */
    ASSUME(routine == 0);
    if (routine == 0) return;
    cpu.db = cpu.k;
    W16(0x42) = routine;
    cpu.x = 0;
    original(0xB30000 | routine, RTS);
}
NATIVE(0xB3D90A, run_hook, RTS, 0) { ASSUME(cpu.z == (cpu.a == 0)); run_hook(cpu.a); }

/* $B3D87A: the loader's first call */
#define SaveFlags W16(0x053B)
void set_up_scene(void)
{
    W16(0x88) = W16(0x8A) = 0;
    ASSUME(SetupProgram < 25);          /* a byte of the level's header (its upper byte is 0): the table has 25 entries, behind it lies the next table */
    ASSUME(W16(0x0781) < 68);           /* as in make_scene(), which nearly every setup calls: here it runs as the original's code, and that asks nothing */
    original(0xB30000 | rom16(SETUP_PROGRAMS + SetupProgram * 2), RTS);
    if (LevelsKind == 2) {                              /* other pictures for some things, by a flag of the player's */
        u8 kind = W16(0x075E);
        if (kind == 3) load_tiles(SaveFlags & 1 ? 0x16 : 8);
        else if (kind == 4 && (SaveFlags & 1)) load_tiles(0x15);
    }
    MapShape = 0;
    if (LevelFlags & 1) return;                         /* no map */
    if (!(W16(0x1B5B) & 0x80)) {                        /* the big map is packed */
        unpack(LevelMap, LevelMapBank & 0xFF, 0x1000);
        LevelMap = 0x1000;
        W8(0x8E) = 0x7F;
    }
    run_hook(W16(0x88));
    cut_out_map();
    place_blocks();
    map_is_in_memory();
    run_hook(W16(0x8A));
}
NATIVE(0xB3D87A, set_up_scene, RTL, 0) { set_up_scene(); }

/* $B3D9A9: size of the level's map in memory, in blocks of 8 */
void find_map_size(void)
{
    Tmp20 = LevelMap;
    W16(0x22) = LevelMapBank & 0xFF;
    u16 area = LevelArea + 4;
    Tmp1A = LevelPart * 2;
    Tmp1C = area;
    u16 shape = rom16(LEVEL_AREAS + 8 + (u16)(area + LevelPart * 10));
    ASSUME(LevelArea >= 0x8000 && LevelPart < 0x40 && shape < 10);
    W16(0x15FA) = rom16(MAP_SHAPES + (u16)(shape * 4)) >> 3;
    W16(0x15FC) = rom16(MAP_SHAPES + 2 + (u16)(shape * 4)) >> 3;
}
NATIVE(0xB3D9A9, find_map_size, RTL, 0) { find_map_size(); }

/* $B3D999: the loader's last call: the picture around the camera, the tables for HDMA */
enum { HDMA_PROGRAMS = 0xB38044 };
void begin_scene(void)
{
    ASSUME(HdmaProgram < 25);
    draw_first_screen();
    original(0xB30000 | rom16(HDMA_PROGRAMS + HdmaProgram * 2), RTS);
    UploadQueueEnd = 0;
}
NATIVE(0xB3D999, begin_scene, RTL, 0) { begin_scene(); }
