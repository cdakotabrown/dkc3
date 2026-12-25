/* What the logic programs (table $B3A62E) do besides running the objects: moving pictures, blocks of the level that change, weather, lights. The programs
 * themselves are in scene_frames.c. docs/scene.md */
#include "scene.h"

static u16 swap_bytes(u16 v) { return v << 8 | v >> 8; }
static bool sum_carry(u16 a, u16 b) { return a + b > 0xFFFF; }

/* rows of tiles below each other in a map or a picture of VRAM 32 tiles wide; false = the time was up before the end */
static bool queue_rows(u16 source, u16 bank, u16 size, int rows, u16 vram, bool carry)
{
    do {
        Tmp20 = vram;
        if (!queue_upload(source, bank, size, vram, carry)) return false;
        source += size;
        carry = sum_carry(vram, 0x20);
        vram += 0x20;
    } while (--rows != 0);
    Tmp1A = source;
    return true;
}

/* ---- blocks of the level that change ---- */
#define LevelMap      W16(0x008C)       /* 24-bit pointer */
#define LevelMapBank  W16(0x008E)
#define LevelBlocks   W16(0x1967)       /* tiles of the blocks: 32 bytes each, 4 * 4 */
/* writes a block's number into the level's map; leaves its address in $1A as the original does */
static void set_block(u16 place, u16 block)
{
    ASSUME((LevelMapBank & 0xFE) == 0x7E && place != 0xFFFF && (LevelMapBank & 1 || place >= 0x2000));     /* the map lies in $7F (or $7E), never in the stack */
    W16(((LevelMapBank & 1) << 16) + place) = block;
    Tmp1A = place;
    Tmp1C = LevelMapBank;
}

/* $B3A6F7: a thing has asked (SceneWanted = 1..) for one of the changes in the table $B3A7C0: VRAM address, place in the map, rows, block. Block 0 = the big one of 2 * 2 blocks */
enum { BLOCK_CHANGES = 0xB3A7C0 /* 30 of 6 bytes */, BIG_BLOCK_TILES = 0xA874 /* bank $B3 */ };
void change_block(void)
{
    if (SceneWanted == 0) return;
    ASSUME(SceneWanted <= 30);
    u32 change = BLOCK_CHANGES + (SceneWanted - 1) * 6;
    u16 vram = rom16(change), place = rom16(change + 2), block = rom8(change + 5);
    Tmp1A = (SceneWanted - 1) * 2;
    if (block != 0) {
        if (!queue_rows(block * 32 + LevelBlocks, LevelMapBank, 8, rom8(change + 4), vram, sum_carry(block * 32, LevelBlocks))) return;
        SceneWanted = 0;
        set_block(place + LevelMap, block);
    } else {
        if (!queue_rows(BIG_BLOCK_TILES, 0xB3, 14, 8, vram + 1, false)) return;
        SceneWanted = 0;
        place += LevelMap;
        set_block(place, 3);
        set_block(place + 2, 4);
        set_block(place + 0xA0, 5);
        set_block(place + 0xA2, 6);
    }
}
NATIVE(0xB3A6F7, change_block, RTS, 0) { change_block(); }

/* $B3BFB1: the same in the tree houses: SceneNow = 1..5 */
void open_tree(void)
{
    if (SceneNow == 0) return;
    ASSUME(SceneNow <= 5);
    u16 which = (SceneNow - 1) * 4;
    W16(0x22) = which;
    bool big = which == 0x10;
    u16 vram = rom16(0xB3C090 + which), place = rom16(0xB3C092 + which);
    if (!(big ? queue_rows(0xC0C4, 0xB3, 6, 8, vram, true) : queue_rows(0xC0A4, 0xB3, 4, 8, vram, false))) return;
    SceneNow = 0;
    place += LevelMap;
    u16 block = big ? 5 : 1;
    set_block(place, block);
    set_block(place + 2, block + 1);
    set_block(place + 0x40, block + 2);
    set_block(place + 0x42, block + 3);
}
NATIVE(0xB3BFB1, open_tree, RTS, 0) { open_tree(); }

/* $B3B58A: a door in a mill (SceneStart = which) that opens in steps while SceneTime runs down */
void open_door(void)
{
    if (SceneTime == 0 || (--SceneTime & 3) != 0) return;
    ASSUME(SceneTime < 0x20 && SceneStart < 0x28 && !(SceneStart & 3));
    u16 picture = rom16(0xB3B646 + (SceneTime >> 1)), vram = rom16(0xB3B620 + SceneStart), place = rom16(0xB3B61E + SceneStart);
    queue_upload(picture, 0xB3, 0x10, vram, false);
    queue_upload(picture + 0x10, 0xB3, 0x10, vram + 0x20, sum_carry(vram, 0x20));
    place += LevelMap;
    u16 left = SceneTime >= 9 ? 0 : SceneTime >= 4 ? 3 : 1;             /* closed, half open, open (probably) */
    set_block(place, left);
    set_block(place + 2, left == 0 ? 0 : left + 1);
}
NATIVE(0xB3B58A, open_door, RTS, 0) { open_door(); }

/* ---- the light in a mill goes on and off (levels 82, 83 and others): $B3B6D6. 320 bytes of tiles go over from one set to the other in 40 pieces, which lie scattered:
 * SceneNow = how many are changed, SceneWanted * 4 = how many shall be. SceneTask 1 = the mixture is to be sent, 2 = the ready one */
static u16 scattered(u16 *low)          /* $B3B79A: place of piece SceneNow in the tiles */
{
    Tmp1A = (0x27 - SceneNow) * 2;
    Tmp1C = Tmp1A & 0x0E;
    *low = Tmp1C;
    return (u16)((Tmp1A & 0xFFF0) << 1) | Tmp1C;
}
NATIVE(0xB3B79A, scattered, RTS, X | Y) { cpu.x = scattered(&cpu.y); }

static void copy_piece(u16 a, u16 b, u16 c, u16 d)
{
    u16 from, to = scattered(&from);
    ASSUME(to < 0x200);
    W16(0xA15A + to) = rom16(0xB30000 + a + from);
    W16(0xA16A + to) = rom16(0xB30000 + b + from);
    W16(0xA1FA + to) = rom16(0xB30000 + c + from);
    W16(0xA20A + to) = rom16(0xB30000 + d + from);
}
bool fade_mill(bool carry)       /* true: DB has become $B3 */
{
    if (SceneTask != 0) {
        bool sent = SceneTask & 2 ? queue_upload(0xB7F4, 0xB3, 0x0140, 0x2010, carry) : queue_upload(0xA15A, 0x7E, 0x0140, 0x2010, carry);
        if (sent) SceneTask--;
    }
    if ((u16)(SceneWanted * 4) == SceneNow) return false;
    if (SceneTask == 0) SceneTask = 1;
    u16 left;
    do {                                /* one piece in a frame, more while it is far behind */
        if ((u16)(SceneWanted * 4) >= SceneNow) {
            copy_piece(0xB7F4, 0xB804, 0xB894, 0xB8A4);
            SceneNow++;
        } else {
            SceneNow--;
            copy_piece(0xB7B4, 0xB7C4, 0xB7D4, 0xB7E4);
        }
        left = SceneWanted * 4 - SceneNow;
        if (left & 0x8000) left = -left;
    } while (left >= 8);
    return true;
}
NATIVE(0xB3B6D6, fade_mill, RTS, 0) { ASSUME(SceneNow <= 0x28 && SceneWanted <= 0x0A); if (fade_mill(cpu.c)) cpu.db = cpu.k; }

/* ---- moving pictures ---- */

/* $B3B36F: conveyor belts of level $48: three pictures at their own speeds */
void run_belts(void)
{
    if (StartLevel != 0x48) return;
    u16 f = FrameCount, twice = f << 1, four = f << 2;
    queue_upload(rom16(0xB3B3F2 + (four & 0x0E)), 0xEB, 0x0140, 0x2010, f >> 14 & 1);
    queue_upload(rom16(0xB3B3F2 + ((four + twice) & 0x0E)), 0xEB, 0x0140, 0x20B0, sum_carry(four, twice));
    if (KongWaterSpeed == 0x0400) queue_upload(rom16(0xB3B3F2 + (f << 3 & 0x0E)), 0xEB, 0x80, 0x2150, f >> 13 & 1);
    else queue_upload(rom16(0xB3B3F2 + ((four + twice) & 0x0E)), 0xEB, 0x80, 0x2150, sum_carry(four, twice));
    KongWaterSpeed = 0;
}
NATIVE(0xB3B36F, run_belts, RTS, 0) { run_belts(); }

/* $B3B42E: dark pipes: SceneWanted counts 5..0; three things that move now and then, by chance, and one that runs through its 6 pictures */
static void random_picture(u16 counter, u16 pictures, u16 size, u16 vram)
{
    u16 n = W16(counter) - 1;
    if (n & 0x8000) n = (next_random() & 0x1F) + 0x0C;
    W16(counter) = n;
    if (n < 7) queue_upload(rom16(0xB30000 + pictures + n * 2), 0xF4, size, vram, false);
}
void run_pipes(void)
{
    if (--SceneWanted & 0x8000) { SceneTime++; SceneWanted = 5; }
    switch (SceneWanted) {              /* one of them in a frame */
    case 0: random_picture(0xA15A, 0xB519, 0x01C0, 0x2010); break;
    case 1: random_picture(0xA15C, 0xB529, 0x0100, 0x20F0); break;
    case 2: random_picture(0xA15E, 0xB539, 0x0200, 0x2170); break;
    case 3:
        if (--SceneNow & 0x8000) SceneNow = 5;
        ASSUME(SceneNow < 6);
        queue_upload(rom16(0xB3B549 + (u16)(SceneNow * 2)), 0xF4, 0x0120, 0x2270, SceneNow >> 15);
        break;
    }
}
NATIVE(0xB3B42E, run_pipes, RTS, 0) { run_pipes(); }

/* ---- the big trunk of a tree house: $B3C0F4 ---- */
#define TrunkX      W16(0x18A1)
#define TrunkY      W16(0x18A3)
#define TrunkNextX  W16(0x18A5)
#define TrunkNextY  W16(0x18A7)
static u16 shifted_right(u16 v, int by) { return (s16)v >> by; }

/* $B3C1F4: it sways: an eighth of a sine to the side, a 64th up and down, half a turn and more apart. The new place is used one frame later. */
static u16 sway_trunk(void)
{
    TrunkX = TrunkNextX;
    TrunkY = TrunkNextY;
    TrunkNextX = shifted_right(sine(FrameCount << 3), 3);
    u16 angle = ((FrameCount << 4) + 0x01A0) & 0x01FE, v = sine(angle);
    TrunkNextY = ((v >> 6) + 0x1B + (v >> 5 & 1)) & 0xFF;
    return angle;
}
NATIVE(0xB3C1F4, sway_trunk, RTS, X) { cpu.x = sway_trunk(); }
/* $B3C1ED: for the loader: both places are set */
void begin_trunk(void) { sway_trunk(); sway_trunk(); }
NATIVE(0xB3C1ED, begin_trunk, RTL, 0) { begin_trunk(); }

static u8 window_side(u16 x, bool stop_at_0, bool stop_at_ff)
{
    x -= CameraX;
    if (stop_at_0 && (x & 0x8000)) x = 0;
    if (stop_at_ff && (s16)(x - 0xFF) >= 0) x = 0xFF;
    return x;
}
/* two windows, over the two openings; where they are depends on the level */
void run_tree_house(void)
{
    Tmp1A = 0x0158; Tmp1C = 0x0227; Tmp1E = 0x02D8; Tmp20 = 0x03A7;
    if (LevelNumber == 0x31) { Tmp1A = 0x0178; Tmp1C = 0x0247; Tmp1E = 0x0318; Tmp20 = 0x03E7; }
    else if (LevelNumber == 0x98) { Tmp1A = 0x58; Tmp1C = 0x0127; Tmp1E = 0x01F8; Tmp20 = 0x02C7; }
    else if ((u16)(LevelNumber - 0x96) < 3) { Tmp1A = 0x78; Tmp1C = 0x0147; Tmp1E = 0x01F8; Tmp20 = 0x02C7; }
    reg8(WH0, window_side(Tmp1A, true, false));
    reg8(WH1, window_side(Tmp1C, true, true));
    reg8(WH2, window_side(Tmp1E, true, true));
    reg8(WH3, window_side(Tmp20, false, true));
    if ((W16(0x0760) & 0x7F) != 7) return;
    u16 angle = sway_trunk();
    Tmp1A = angle;
    if ((u16)(angle - 0xC8) < 0x0C) { cpu.a = 0x1C; original(0xBFF006, RTL); }          /* it creaks, once to each side (probably) */
    if ((u16)(Tmp1A - 0x01C4) < 0x0C) { cpu.a = 0x1D; original(0xBFF006, RTL); }
}
NATIVE(0xB3C0F4, run_tree_house, RTS, 0) { run_tree_house(); }

/* ---- the light in the dark: $B3D1D4, $B3D23C, $B3D257 ---- */
#define LightTime   W16(0x1B6F)
/* $B3D257: a window of 256 * 224 points with a hole, at SpotX/SpotY; above or below it nothing is lit. $26 = the set of tables. Result: the carry it leaves, see queue_upload() */
bool place_spot(void)
{
    u16 set = W16(0x26);
    u16 sides = spot_sides();
    Tmp1A = sides;
    u16 lines = -0x20 - SpotY;
    bool from_top = false;
    if (lines & 0x8000) {
        lines += 0xE0;
        from_top = !(lines & 0x8000);
        if (!from_top) lines = 0xE0;
    }
    if (lines >= 0xE0) lines = 0xE0;
    u8 half = (lines >> 1) + 1;                         /* two entries: together two lines more than wanted */
    lines_at(0xA17A + set, half, from_top ? sides : 0x00FF);
    lines_at(0xA17D + set, half, from_top ? sides : 0x00FF);
    lines_at(0xA180 + set, 1, from_top ? 0x00FF : sides);
    W8(0xA183 + set) = 0;
    return lines & 1;
}
/* Quirk: it ends with rts, but two logic programs call it with jsl: the bank stays on the stack. The next frame begins with a new stack, so nothing comes of it. */
NATIVE(0xB3D257, place_spot, RTS, C) { ASSUME(W16(0x26) <= 0x0400); cpu.c = place_spot(); }

static void choose_spot_tables(void) { W16(0x26) = FrameCount & 1 ? 0x0200 : 0; }
/* $B3D23C: around BackX, BackY themselves */
bool spot_on_boss(void)
{
    SpotX = BackX - 0x0100;
    SpotY = BackY - 0x0100;
    choose_spot_tables();
    return place_spot();
}
NATIVE(0xB3D23C, spot_on_boss, RTS, C) { cpu.c = spot_on_boss(); }

/* $B3D1D4: the fish that lights the dark reefs (probably): brighter while SceneWanted is set, one step in 2 frames up to $1F, one in 9 frames down. SceneTime: the colours have to be sent */
void run_reef_light(void)
{
    if (LightTime != 0 && --LightTime == 0) SceneWanted = 0;
    if (SceneWanted != 0) {
        if (SceneNow != 0x1F && --SceneStart >= 1) { SceneStart = 1; SceneNow++; SceneTime++; }
    } else if (--SceneStart >= 8) {
        SceneStart = 8;
        if (SceneNow != 0) { SceneNow--; SceneTime++; }
    }
    SpotX = CameraX - BackX;
    SpotY = ScrollY - BackY;
    choose_spot_tables();
}
NATIVE(0xB3D1D4, run_reef_light, RTS, 0) { run_reef_light(); }

/* ---- snow: $B3BC7C ---- */
/* The snow on layer 3: its pictures, the picture of the storm, which weather comes next, and up to 56 bars of the window that hide the hills (probably) */
static u16 scroll_of_snow(void)
{
    u16 both = SceneNow + SceneWanted;
    bool in_front;
    if (both == 9) in_front = SceneNow == 5 ? SceneTime < 0x7F : SceneTime >= 0x60;
    else in_front = both > 9;
    W16(0xA358) = in_front ? CameraY : 0;               /* the storm goes by with the level, falling snow far behind it */
    return in_front ? CameraX : CameraX >> 2;
}

static void place_side(u16 at, u16 bar, u8 a, u8 b, u8 swapped)         /* left and right side; they change places where the bar goes round the end of the 256 points */
{
    if (b < a) { u8 t = a; a = b; b = t; W8(0x1A) = a; W8(bar) ^= swapped; }
    W8(at) = a;
    W8(at + 1) = b;
}
static void place_snow(void)
{
    u16 x = scroll_of_snow();
    Tmp1E = x;
    for (u16 i = 0; i < 28; i++) {
        u32 bars = 0xF6664B + i * 4;
        u16 at = 0xA16A + i * 4, logic = 0xA1FA + i;
        W8(logic) &= 0x0A;
        place_side(at, logic, rom8(bars) - x, rom8(bars + 1) - x, 1);
        if (rom8(bars + 2) == 0) { W8(at + 2) = 0xFF; W8(at + 3) = 0; }
        else place_side(at + 2, logic, rom8(bars + 2) - x, rom8(bars + 3) - x, 4);
    }
    Tmp1A = x * 4 + FrameCount;
    for (u16 i = 0; i < 64; i++) W16(0xA22A + i * 2) = (u16)((sine(FrameCount + i * 8) >> 5) + Tmp1A) >> 2;     /* the flakes sway */
}

static void next_weather(void)          /* one step towards SceneStart, the weather of this place. 2 is only on the way up: down it goes from 3 to 1 */
{
    u16 w = SceneWanted;
    if (w != SceneNow || w == SceneStart) return;
    if (w < SceneStart) SceneWanted = w + 1;
    else if (SceneStart == 1 && SceneNow == 2) SceneWanted = 3;
    else SceneWanted = w - 1 == 2 ? 1 : w - 1;
}

static void move_weather_line(void)     /* SceneLine: where the new weather has got to; at the end SceneNow follows */
{
    u16 line;
    bool over;
    if (SceneWanted == SceneNow) return;
    if (SceneWanted > SceneNow) {
        if (SceneWanted == 2) { reg8(WBGLOG, 0); line = ++SceneTime >> 1; over = line == 0x34; }
        else if (SceneWanted == 3) { line = (++SceneTime >> 1) + 0x34; over = line == 0xFE; }
        else if (SceneWanted == 5) {
            u16 since = SceneTime - 0x5E;
            if (!(since & 0x8000)) SceneLine = since << 1;
            return;
        } else return;
    } else {
        if (SceneWanted == 1) { reg8(WBGLOG, 0x30); line = ++SceneTime >> 1; over = line == 0xFE; }
        else { if (SceneWanted == 4) SceneLine = SceneTime << 1; return; }
    }
    if (!over) { SceneLine = line; return; }
    SceneNow = SceneWanted;
    SceneTime = 0;
    SceneLine = 0xFFFF;
}

void run_snow(bool carry)
{
    ASSUME(SceneNow < 6 && SceneWanted < 6 && SceneStart < 6 && SceneTime < 0x0200);     /* the time: the colours' changes end below $100, but the line of
        * the weather that comes down the screen (move_weather_line()) counts to $FE lines, two frames each: from 2 to 3 it starts at line $34 and the time ends at $194,
        * to 1 it ends at $1FC (seen: level 45 with the vehicle, the replay k_vehicle45, 2 to 3, times $100 to $193) */
    if (SceneTask != 0) {               /* the map of layer 3 in four pieces: from memory (falling snow) or from ROM (storm) */
        bool from_memory = SceneTask & 0x8000;
        u16 piece = SceneTask - 1;
        if (from_memory ? queue_upload(0xA35A, 0x7E, 0x0200, swap_bytes(piece ^ 0x8073), carry) : queue_upload(0x644B, 0xF6, 0x0200, swap_bytes(piece ^ 0x73), carry)) {
            SceneTask--;
            if (from_memory && !(SceneTask & 3)) SceneTask = 0;
        }
    }
    next_weather();
    place_snow();

    u16 both = SceneNow + SceneWanted, picture = FrameCount & 0x0E;
    bool odd = FrameCount & 1;
    if (both >= 7 && odd) queue_upload(rom16(0xB3BF72 + picture), 0xF6, 0x0200, 0x5700, true);
    if (both >= 3 && odd) {             /* flakes: 8 pictures of a few big ones or of many small ones */
        bool few, c;
        if (both != 9) { few = both < 9; c = !few; }
        else if (SceneNow == 4) { few = SceneTime < 0x60; c = !few; }
        else { few = SceneTime >= 0x78; c = few; }
        if (few) queue_upload(rom16(0xB3BF62 + picture), 0xF6, 0x0100, 0x2000, c);
        else queue_upload(rom16(0xB3BF52 + picture), 0xF6, 0x0400, 0x2000, c);
    }
    move_weather_line();
}
NATIVE(0xB3BC7C, run_snow, RTS, 0) { run_snow(cpu.c); cpu.db = cpu.k; }

/* ---- the lights in a mill (levels 42, 94, 95): $B3C66B, $B3C716 ---- */
enum { LAMP_X = 0xB3C6EA /* 11 places from left to right */, LAMP_Y = 0xB3C700 };
#define LampAtX     W16(0x189F)
#define LampAtY     W16(0x18A1)
#define LampGlow    W16(0x18A3)
#define Lamp        W16(0x18A5)         /* byte offset */
static bool lamp_is_near(void)
{
    u16 x = rom16(LAMP_X + Lamp), y = rom16(LAMP_Y + Lamp);
    return x >= Tmp1A && x < Tmp1C && y >= Tmp1E && y < Tmp20;
}
void choose_lamp(void)
{
    Tmp1A = CameraX - 0x78;
    Tmp1C = Tmp1A + 0x01F0;
    Tmp1E = CameraY - 0xB4;
    Tmp20 = Tmp1E + 0x0194;
    ASSUME(Lamp <= 0x14);
    if (lamp_is_near()) {
        if (!(FrameCount & 0x7F)) play_sound(0x0566);
    } else {
        u16 n = 0xFFFE;
        for (;;) {
            do { n += 2; ASSUME(n <= 0x14); } while (Tmp1A >= rom16(LAMP_X + n));       /* the last one's X is larger than any camera's */
            if (Tmp1C < rom16(LAMP_X + n)) break;
            u16 y = rom16(LAMP_Y + n);
            if (y >= Tmp1E && y < Tmp20) break;
        }
        Lamp = n;
    }
    LampAtX = rom16(LAMP_X + Lamp) - CameraX;
    LampAtY = rom16(LAMP_Y + Lamp) - CameraY;
}
NATIVE(0xB3C66B, choose_lamp, RTS, 0) { cpu.db = cpu.k; choose_lamp(); }

static u16 within_picture(u16 y) { if ((s16)(y - 0xE0) >= 0) y = 0xE0; if ((s16)(y - 0xFF4C) < 0) y = 0xFF4C; return y; }
static void w16_both(u16 at, u16 v) { W16(0xA15A + at) = v; W16(0xA17A + at) = v; }
static void both_at(u16 at, u8 lines, u16 values, u16 other_values) { lines_at(0xA15A + at, lines, values); lines_at(0xA17A + at, lines, other_values); }

/* which lines are lit and how the lamp's cone stands: it swings, and with every line it is a bit further to the side */
static void swing_lamp_window(u16 set)
{
    u16 y = within_picture(LampAtY);
    if (y == 1) {                       /* one line above it. Quirk: these entries are written as words, so the low byte of the address behind them becomes 0 */
        W16(0xA19A + set) = 1; W16(0xA1BA + set) = 1;
        W16(0xA19B + set) = 0xA1AC;
        u16 half = (u16)(0xB6 + LampGlow) >> 1;
        lines_at(0xA19D + set, half, 0xA1AA);
        lines_at(0xA1A0 + set, half, 0xA1AA);
        lines_at(0xA1A3 + set, 1, 0xA1AC);
        W16(0xA1A6 + set) = 0;
        W16(0xA1BD + set) = 0xFF; W16(0xA1BE + set) = 0xA1CA;
        W16(0xA1C0 + set) = 0xFF; W16(0xA1C1 + set) = 0xA284;
    } else if ((s16)(y - 2) < 0) {      /* its top is above the picture */
        Tmp1A = y;
        u16 values = 0xA1CA - y * 2;
        lines_at(0xA1BA + set, 0xFF, values);
        lines_at(0xA1BD + set, 0xFF, values + 0xBA);
        u32 lit = y + 0xB8;
        u16 half = (u16)((u16)lit + LampGlow + (lit >> 16)) >> 1;
        lines_at(0xA19A + set, half, 0xA1AA);
        lines_at(0xA19D + set, half, 0xA1AA);
        lines_at(0xA1A0 + set, 1, 0xA1AC);
        W16(0xA1A3 + set) = 0;
    } else {
        u16 above = y >> 1, rest = above + (y & 1);
        lines_at(0xA19A + set, above, 0xA1AC); W16(0xA1BA + set) = above;
        lines_at(0xA19D + set, rest, 0xA1AC); W16(0xA1BD + set) = rest;
        u16 half = (u16)(0xB6 + LampGlow) >> 1;
        lines_at(0xA1A0 + set, half, 0xA1AA);
        lines_at(0xA1A3 + set, half, 0xA1AA);
        lines_at(0xA1A6 + set, 1, 0xA1AC);
        lines_at(0xA1C0 + set, 0xFF, 0xA1CA);
        lines_at(0xA1C3 + set, 0xFF, 0xA2C8);
    }
}
/* the colours of the light, from top to bottom: tables $B3F23F and, $2E8 further, one for the other channel */
static void swing_lamp_colors(u16 at)
{
    enum { COLORS = 0xF23F, MORE = 0x02E8 };
    u16 odd = FrameCount & 1;
    Tmp1A = odd;
    u16 y = within_picture(odd * 3 + LampAtY + LampGlow);
    if (y & 0x8000) {
        Tmp1A = y;
        u16 lines = y + 0xBA, colors = COLORS - y * 4;
        if (lines & 0x80) {
            both_at(at, 0xFF, colors, colors + MORE);
            both_at(at + 3, lines + 1, colors + 0x01FC, colors + MORE + 0x01FC);
            both_at(at + 6, 0x86, colors, colors + MORE);
            at += 9;
        } else {
            both_at(at, lines | 0x80, colors, colors + MORE);
            both_at(at + 3, 0x86, colors, colors + MORE);
            at += 6;
        }
    } else {
        if (y >= 7) {
            Tmp1A = y;
            both_at(at, 0x86, COLORS, COLORS + MORE);
            at += 3;
            y -= 6;
            if (y & 0x80) {
                both_at(at, 0x7F, COLORS, COLORS + MORE);
                at += 3;
                y = Tmp1A - 0x85;
            }
        }
        if (y != 0) { both_at(at, y, COLORS, COLORS + MORE); at += 3; }
        both_at(at, 0xDD, COLORS, COLORS + MORE);
        both_at(at + 3, 0xDD, COLORS + 0x0174, COLORS + MORE + 0x0174);
        both_at(at + 6, 0x86, COLORS, COLORS + MORE);
        at += 9;
    }
    w16_both(at, 0);
}
void swing_lamp(void)
{
    u16 swing = sine(FrameCount << 2);
    Tmp1A = (s16)swing / 8;                             /* rounded towards 0 */
    W16(0x18A7) = rom16(LAMP_X + Lamp) - shifted_right(Tmp1A, 1) - 0x58;
    W16(0x18A9) = W16(0x18A7) + 0xB0;
    Tmp1C = swap_bytes(0x80 - LampAtX);
    u16 x = (swing << 2) + Tmp1C, lines = FrameCount & 1 ? 0xA349 : 0xA1C9;
    for (u16 i = 0; i < 0x0174; i += 2, x += Tmp1A) W16(lines + i) = x;

    Tmp1A = FrameCount >> 2;
    u16 glow = (u16)(sine((FrameCount << 2) + Tmp1A) + 0x0100) >> 5;
    Tmp1A = glow;
    LampGlow = -glow;
    u16 set = FrameCount & 1 ? 0x0400 : 0;
    swing_lamp_window(set);
    if (set) for (int i = 0; i < 4; i++) W16(0xA5BB + i * 3) += 0x0180;
    swing_lamp_colors(set);
}
NATIVE(0xB3C716, swing_lamp, RTS, 0) { ASSUME(Lamp <= 0x14); swing_lamp(); }
