/* The level's map on the screen, $B7B000-$B7C765 and $B7F28D-$B7F43C: when the camera has moved on by a tile, the new column or row of tiles is made from the map (in the
 * frame's logic: fetch_...) and sent to VRAM (in vblank: send_...). docs/world.md
 *
 * Both go through STRIP: 9 blocks = 36 tiles, of which the 32 or 33 that are seen are copied into a buffer that is laid out like the tile map
 * in VRAM, where a tile's place is its place in the level modulo 64 x 32. */
#include "game.h"
#include "world.h"
#include "scene.h"

enum {
    STRIP = 0x1B0D, STRIP_BLOCKS = 9,
    LAYER_ROW = 0x198D, LAYER_COLUMN = 0x1A0D, TOP_COLUMN = 0x1A4D,        /* what is sent */
    TOP_TILES = 6,
    FLIP_X = 0x4000, FLIP_Y = 0x8000,
    DMAP0 = 0x4300, A1T0L = 0x4302, A1B0 = 0x4304, DAS0L = 0x4305, A2A0L = 0x4308,
    TOP_VRAM = 0x70C0,
    PICTURE_HEIGHT = 0xE0,
    COLUMN_TIME = 0x9C, ROW_TIME = 0xF0, TOP_TIME = 0x68,                   /* of UploadUsed */
};
#define ShownColumn  W16(0x197D)                /* x and y (low byte) of the camera, in whole tiles, when the last column and row were sent */
#define ShownRow     W16(0x1981)
#define SecondLayer  W16(0x197B)                /* would pick a second set of buffers; every caller sets it to 0 */

/* ---- making strips --------------------------------------------------------------------------------------- */

typedef enum { COLUMN, ROW } Direction;

/* `count` blocks of the map from address `cell` on, `next` bytes from one to the next; from each the column or row of tiles `line` (0-3).
 * Scratch as the original leaves it: $1A the cell behind the last one, $1C and $1E what it would add for a block and a mirrored one. */
static void fetch_strip(Direction direction, int count, u16 cell, u16 next, u16 line)
{
    const u16 line_step = direction == COLUMN ? 2 : 8, tile_step = direction == COLUMN ? 8 : 2;
    const u16 across_flip = direction == COLUMN ? FLIP_X : FLIP_Y, along_flip = direction == COLUMN ? FLIP_Y : FLIP_X;
    ASSUME(MapBank == 0x7F);                    /* unpacked there ($B3D8E1, $B3D917) before anything is shown */
    ASSUME(BlockTiles <= 0xFFE0);               /* the first block lies in the bank as a whole; the original's sums would carry over */
    u32 bank = (u32)MapBank << 16;
    for (int i = 0; i < count; i++) {
        u16 block = mem16(bank | cell);
        u16 at = BlockTiles + (block << 5) + line_step * (block & across_flip ? 3 - line : line);
        at += block >> 11 & 1;                  /* the original's carry: words that are no blocks, from outside the map, give tiles from odd addresses */
        for (int t = 0; t < 4; t++) {
            u16 tile = mem16((bank | at) + tile_step * (block & along_flip ? 3 - t : t));
            W16(STRIP + 8 * i + 2 * t) = tile ^ (block & (FLIP_X | FLIP_Y));        /* the same bits in a tile */
        }
        cell += next;
    }
    Tmp1A = cell;
    Tmp1C = BlockTiles + line_step * line;
    Tmp1E = BlockTiles + line_step * (3 - line);
}

/* the tiles that are seen, the first one at `pixel` of the level, to their places in a ring of `ring` tiles. $1C: where the copying ended */
static void copy_strip(u16 to, u16 pixel, int count, int ring)
{
    ASSUME(SecondLayer == 0);                   /* $B7C731 and its like clear it; only the screens of the map ($B4B9AA and others) write it, for something else */
    int place = pixel / 8;
    u16 from = place % 4 * 2;
    Tmp1C = from + 2 * count;
    for (int i = 0; i < count; i++) W16(to + 2 * ((place + i) % ring)) = W16(STRIP + from + 2 * i);
}

/* How the maps lie in memory. MapFormat & 15: 0 and 8 = levels that go sideways: column after column of 16 blocks, 1 = the same with 32 blocks.
 * All others row after row: 4 = 32, 5 = 16, 6 and 9 = 96, the rest = 80 blocks to a row (levels that go up, and large ones). */
typedef struct { u16 right, down, height; } MapSteps;       /* bytes to the next block; pixels, 0 = no limit */
static const MapSteps COLUMNS_OF_16 = {32, 2, 0x200}, COLUMNS_OF_32 = {64, 2, 0x400}, ROWS_OF_16 = {2, 0x20, 0}, ROWS_OF_32 = {2, 0x40, 0}, ROWS_OF_80 = {2, 0xA0, 0},
                      ROWS_OF_96 = {2, 0xC0, 0};

static u16 map_cell(MapSteps steps, u16 x, u16 y)
{
    if (steps.height) y %= steps.height;
    u32 at = MapAddress + (u16)(x / 32 * steps.right) + (u16)(y / 32 * steps.down);
    ASSUME(at < 0x10000 && y / 32 * steps.down < 0x10000);      /* maps lie in one bank */
    return at;
}

/* the original goes on in the bank it leaves behind: it must be one that has the main memory in its lower half */
static void leave_map_bank(void)
{
    ASSUME((MapBankAfter & 0x7F) < 0x40);
    cpu.db = MapBankAfter;
}

/* going right: the column that comes in at the right edge */
static u16 new_column_x(void) { return CameraStepX & 0x8000 ? CameraX - 0x100 : CameraX; }

static void fetch_column(MapSteps steps)
{
    if ((CameraX & 0xFFF8) == ShownColumn) return;
    UploadUsed += COLUMN_TIME;
    u16 x = new_column_x();
    fetch_strip(COLUMN, STRIP_BLOCKS, map_cell(steps, x, CameraY - 0x100), steps.down, x / 8 % 4);
    leave_map_bank();
    copy_strip(LAYER_COLUMN, CameraY & 0xFF, 32, 32);
}

/* $B7B75E: LevelFlags & 0080: tiles 2 to 7 of the same column from the map's upper edge, for another tile map that stands still up and down */
void fetch_top_column(void)
{
    if ((CameraX & 0xFFF8) == ShownColumn) return;
    UploadUsed += TOP_TIME;
    u16 x = new_column_x();
    fetch_strip(COLUMN, 2, map_cell(COLUMNS_OF_16, x, 0), 2, x / 8 % 4);
    leave_map_bank();
    for (int i = 0; i < TOP_TILES; i++) W16(TOP_COLUMN + 2 * i) = W16(STRIP + 4 + 2 * i);
}
NATIVE(0xB7B75E, fetch_top_column, RTL, 0) { fetch_top_column(); }

static void fetch_row(MapSteps steps)
{
    if ((CameraY & 0x00F8) == ShownRow) return;
    UploadUsed += ROW_TIME;
    u16 y = CameraY - 0x20;                     /* going down: the row under the picture's lower edge */
    if (CameraStepY & 0x8000) y -= PICTURE_HEIGHT;
    fetch_strip(ROW, STRIP_BLOCKS, map_cell(steps, CameraX - 0x100, y), steps.right, y / 8 % 4);
    leave_map_bank();
    copy_strip(LAYER_ROW, CameraX & 0x1FF, 33, 64);
}

static MapSteps map_format(void)
{
    switch (MapFormat & 15) {
    case 0: case 8: return COLUMNS_OF_16;
    case 1: return COLUMNS_OF_32;
    case 4: return ROWS_OF_32;
    case 5: return ROWS_OF_16;
    case 6: case 9: return ROWS_OF_96;
    default: return ROWS_OF_80;
    }
}

/* The level's frame programs (area scene) call the one that fits their maps: column, then row */
static void update_layer_as(MapSteps steps)
{
    SecondLayer = 0;
    fetch_column(steps);
    fetch_row(steps);
}
void update_layer(void) { update_layer_as(map_format()); }
NATIVE(0xB7B618, fetch_column_sideways, RTL, 0) { fetch_column(COLUMNS_OF_16); }
NATIVE(0xB7B998, fetch_row_sideways, RTL, 0)    { fetch_row(COLUMNS_OF_16); }
void update_layer_sideways(void) { update_layer_as(COLUMNS_OF_16); }
NATIVE(0xB7C731, update_layer_sideways, RTL, 0) { update_layer_sideways(); }
NATIVE(0xB7BE37, fetch_column_high, RTL, 0)     { fetch_column(COLUMNS_OF_32); }
NATIVE(0xB7BF4F, fetch_row_high, RTL, 0)        { fetch_row(COLUMNS_OF_32); }
void update_layer_high(void) { update_layer_as(COLUMNS_OF_32); }
NATIVE(0xB7BE2C, update_layer_high, RTL, 0) { update_layer_high(); }
NATIVE(0xB7BBF2, fetch_column_16, RTL, 0)       { fetch_column(ROWS_OF_16); }
NATIVE(0xB7C067, fetch_column_80, RTL, 0)       { fetch_column(ROWS_OF_80); }
NATIVE(0xB7C189, fetch_row_80, RTL, 0)          { fetch_row(ROWS_OF_80); }
void update_layer_80(void) { update_layer_as(ROWS_OF_80); }
NATIVE(0xB7C2A3, update_layer_80, RTL, 0) { update_layer_80(); }
NATIVE(0xB7C2AE, fetch_column_96, RTL, 0)       { fetch_column(ROWS_OF_96); }
NATIVE(0xB7C3D0, fetch_row_96, RTL, 0)          { fetch_row(ROWS_OF_96); }
void update_layer_96(void) { update_layer_as(ROWS_OF_96); }
NATIVE(0xB7C4EA, update_layer_96, RTL, 0) { update_layer_96(); }
NATIVE(0xB7C4F5, fetch_column_32, RTL, 0)       { fetch_column(ROWS_OF_32); }
NATIVE(0xB7C611, fetch_row_32, RTL, 0)          { fetch_row(ROWS_OF_32); }
void update_layer_32(void) { update_layer_as(ROWS_OF_32); }
NATIVE(0xB7C726, update_layer_32, RTL, 0) { update_layer_32(); }

/* ---- sending: in vblank ----------------------------------------------------------------------------------- */

static void send_strip(u16 vram, u16 from, u16 size)
{
    reg16(VMADDL, vram);
    reg16(A1T0L, from);
    reg16(A2A0L, from);
    reg16(DAS0L, size);
    reg16(DMAP0, 0x1801);
    reg8(A1B0, 0);
    reg8(MDMAEN, 1);
}

/* the new column: two tile maps of 32 x 32 lie side by side */
static void send_column(u16 vram, u16 from, u16 size)
{
    reg8(VMAIN, 0x81);                          /* downwards */
    u16 column = (CameraStepX & 0x8000 ? CameraX : CameraX + 0x100) / 8 % 64;
    send_strip(vram + column % 32 + (column >= 32 ? 0x400 : 0), from, size);
    reg8(VMAIN, 0x80);
}

/* $B7B86D */
void send_layer_column(void)
{
    if ((CameraX & 0xFFF8) == ShownColumn) return;
    ShownColumn = CameraX & 0xFFF8;
    send_column(LayerVram, LAYER_COLUMN, 0x40);
}
NATIVE(0xB7B86D, send_layer_column, RTL, 0) { send_layer_column(); }

/* $B7B8D1: comes before send_layer_column, which notes the column for both */
void send_top_column(void)
{
    if ((CameraX & 0xFFF8) == ShownColumn) return;
    send_column(TOP_VRAM, TOP_COLUMN, 2 * TOP_TILES);
}
NATIVE(0xB7B8D1, send_top_column, RTL, 0) { send_top_column(); }

/* $B7BB06: in both tile maps */
void send_layer_row(void)
{
    if ((CameraY & 0x00F8) == ShownRow) return;
    ShownRow = CameraY & 0x00F8;
    u16 y = CameraStepY & 0x8000 ? CameraY : CameraY + PICTURE_HEIGHT;
    u16 vram = Tmp1A = LayerVram + y / 8 % 32 * 32;
    send_strip(vram, LAYER_ROW, 0x40);
    send_strip(vram + 0x400, LAYER_ROW + 0x40, 0x40);
}
NATIVE(0xB7BB06, send_layer_row, RTL, 0) { send_layer_row(); }

/* ---- the start of a level --------------------------------------------------------------------------------- */

/* $B7F3C5 */
static void fetch_new_columns(void)
{
    MapSteps steps = map_format();
    fetch_column(steps);
    if (steps.right == COLUMNS_OF_16.right && LevelFlags & 0x0080) fetch_top_column();
}
NATIVE(0xB7F3C5, fetch_new_columns, RTS, 0) { fetch_new_columns(); }

/* $B38609, area scene: sends another layer that moves along ($15E4: what of it) */
static void send_other_layer(void)
{
    ASSUME(LevelVariant < 0x14);                /* ten levels have such a layer, each its own number, 0 to $12 */
    ASSUME(CameraX <= W16(0x04BC));             /* CameraMaxX: further right the layer's table has ended */
    W16(0x15E4) = rom16(0xB3869B + LevelVariant);
    if (send_waterfall_column()) cpu.db = 0xB3;         /* the original leaves it like that */
}

/* $B7F415 */
static void send_new_columns(void)
{
    if (LevelFlags & 0x0080) send_top_column();
    if (LevelFlags & 0x0200) send_other_layer();
    send_layer_column();
}
NATIVE(0xB7F415, send_new_columns, RTS, 0) { send_new_columns(); }

/* $B7F328: puts the camera to its place and fills the screen: as if it came from 256 pixels further left, 4 pixels at a time, with a dark screen */
void draw_first_screen(void)
{
    enum { SPEED = 0x048A, CAMERA = 0x0492, TARGET = 0x049A };              /* world_camera.c: x and y with fractions, 4 bytes each */
    update_camera();
    for (int i = 0; i < 8; i += 2) W16(CAMERA + i) = W16(TARGET + i);
    CameraY = W16(TARGET + 5);
    CameraYLessOne = CameraY - 1;
    if (!(LevelFlags & 1)) {
        CameraX = W16(TARGET + 1) - 0x100;
        for (int i = 0; i < 8; i += 2) W16(SPEED + i) = 0;
        ShownRow = CameraY & 0x00F8;
        ShownColumn = (CameraX + 8) & 0x00F8;   /* not a place the camera is at: the first column is sent in any case */
        CameraStepY = 0;
        CameraStepX = 4;
        for (int i = 0; i < 0x40; i++) {
            fetch_new_columns();
            send_new_columns();
            CameraStepX = 4;
            CameraX += 4;
        }
        CameraStepY = 0;
        CameraStepX = 0;
        fetch_new_columns();
    }
    ShownRow = CameraY & 0x00F8;
    for (int i = 0; i < 8; i += 2) W16(SPEED + i) = 0;
}
NATIVE(0xB7F328, draw_first_screen, RTL, 0) { draw_first_screen(); }

/* $B7F28D: a layout = a map with its blocks, what is solid in them, and tiles. Several levels share one.
 * The table $B7B01B has 4 bytes for each: address of a record, routine for the ground. The record: where the map is (24 bits), its place in VRAM, then the tile sets
 * (LayoutTiles). At the map: 24 bits each for the blocks' pictures, what is solid in them, and the end of that; then the map itself, packed: area scene unpacks it
 * ($B3D8D5) and sets MapAddress to $7F0000. */
void set_layout(u16 number)
{
    enum { LAYOUTS = 0xB7B01B, LAYOUT_COUNT = 21, GROUND_BY_PRIORITY = 0xC840, GROUND_WITH_PLATFORMS = 0xC76D };
    ASSUME(number < LAYOUT_COUNT);
    u16 record = rom16(LAYOUTS + 4 * number);
    GroundRoutine = MapGroundRoutine = rom16(LAYOUTS + 4 * number + 2);
    if (LevelFlags & 0x0200) GroundRoutine = GROUND_BY_PRIORITY;
    if (LevelFlags2 & 0x0040) GroundRoutine = GROUND_WITH_PLATFORMS;

    u32 at = rom24(0xB70000 | record), map = at + 9;
    Tmp1A = at;
    MapAddress = map;
    W8(0x1C) = MapDataBank = map >> 16;
    MapBank = map >> 16 | 0x80;
    LayerVram = rom16((0xB70000 | record) + 3);
    LayoutTiles = record + 5;
    at = (u32)W8(0x1C) << 16 | (u16)at;
    BlockTiles = mem16(at);
    BlockTilesBank = mem8(at + 2);
    MapBankAfter = BlockTilesBank | 0x80;       /* until the loader is through, then $80 (probably) */
    BlockTerrain = mem16(at + 3);
    W16(0x92) = 0x8080 | mem8(at + 5);
    u32 end = ((u32)(mem8(at + 8) | 0x80) << 16 | mem16(at + 6)), start = (u32)BlockTerrainBank << 16 | BlockTerrain;
    BlockCount = (end - start) >> 2;
}
NATIVE(0xB7F28D, set_layout, RTL, 0) { set_layout(cpu.a); }
