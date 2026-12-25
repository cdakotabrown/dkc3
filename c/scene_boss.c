/* Scenery of the bosses' levels that is worked out line by line: the garden, the reef, the laboratory, the factory, the castle. docs/scene.md */
#include "scene.h"

static u16 swap_bytes(u16 v) { return v << 8 | v >> 8; }
static u16 add_carry(u16 a, u16 b, bool *carry) { u32 sum = a + b + *carry; *carry = sum >> 16; return sum; }
/* a slope: from the last line up, one byte apart, each time `step` further. The entries are 16 bits wide and overlap: what stays of each is its low byte, the whole points */
static void slope_up(u16 at, int lines, u16 start, u16 step)
{
    bool carry = false;
    for (int i = lines - 1; i >= 0; i--) { start = add_carry(start, step, &carry); W16(at + i) = start; }
}

/* $B3CF20: a palette (address in $04F1, bank and first colour in $04F3) for send_palette() */
#define WantedPalette     W16(0x04F1)
#define WantedPaletteBank W16(0x04F3)
static void queue_palette(void)
{
    u16 entry = 0x06FC + (u16)(PaletteAdded * 4);
    ASSUME(PaletteAdded < 16);
    W16(entry) = WantedPalette;
    W16(entry + 2) = WantedPaletteBank;
    PaletteAdded = (PaletteAdded + 1) & 15;
}
NATIVE(0xB3CF20, queue_palette, RTS, 0) { queue_palette(); }
static void add_palette(u16 address, u16 bank_and_color) { WantedPalette = address; WantedPaletteBank = bank_and_color; queue_palette(); }

/* ---- level 30: $B3C4E0. The picture above BackY, a rope or a stem that bends to BackX, and the pictures of the thing on it ---- */
#define StemX       W16(0xA388)         /* follows BackX, one point in two frames */
#define BossPicture W16(0x1B67)
#define BossPictureShown W16(0x1B69)
void bend_stem(bool carry)
{
    u16 lines = 0x013F - BackY;
    Tmp1A = lines;
    if ((s16)(lines - 2) < 0) {
        W16(0xA16A) = 0x7801; W16(0xA16C) = 0x00A3;
        W16(0xA38A) = 0x9E01; W16(0xA38C) = 0x00A4;
        W16(0xA37A) = 0x2001; W16(0xA37C) = 0;
    } else {
        u16 shown = lines >= 0xE0 ? 0xE0 : lines;
        u8 half = shown >> 1, rest = (half | 0x80) + (shown & 1);
        W8(0xA37A) = half; W8(0xA37B) = 0x21;           /* colour window on in all of them ... */
        W8(0xA37C) = rest ^ 0x80; W8(0xA37D) = 0x21;
        W16(0xA37E) = 0x2001; W16(0xA380) = 0;          /* ... and off below */
        W8(0xA16A) = W8(0xA38A) = half | 0x80;
        W8(0xA16D) = W8(0xA38D) = rest;
        W16(0xA16E) = 0xA378 - (u8)(rest ^ 0x80) * 2;
        W16(0xA16B) = 0xA378 - lines * 2;
        W16(0xA170) = 0x7801; W16(0xA172) = 0x00A3;
    }
    Tmp1C = StemX << 1;
    u16 phase = ((FrameCount >> 1) + Tmp1C) & 0x1F;
    W16(0xA38B) = 0xA39A + (phase ^ 0x1F) * 4;
    W16(0xA38E) = W16(0xA38B) + 0xFC;
    W16(0xA15B) = (s16)(BackY - 0x0100) < 0 ? 0x17 : 0x16;              /* layer 1 only while it is in the picture */
    if (!(FrameCount & 1) && StemX != BackX) StemX += (s16)(StemX - BackX) < 0 ? 1 : -1;
    Tmp1A = (s8)(StemX - BackX);
    u16 x = swap_bytes(BackX);
    carry = false;
    for (int i = 0x01FE; i >= 0; i -= 2) { W16(0xA179 + i) = x; x = add_carry(x, Tmp1A, &carry); }
    ASSUME(BossPicture < 4);
    if (BossPicture != BossPictureShown && queue_upload(rom16(0xB3C631 + (u16)(BossPicture * 2)), 0xE9, 0x01CE, 0x656C, BossPicture >> 15)) BossPictureShown = BossPicture;
}
NATIVE(0xB3C4E0, bend_stem, RTS, 0) { bend_stem(cpu.c); }

/* ---- level 34, the boss of the reef: $B3D305. Its mouth opens: the picture is cut at MouthY and the lines between are drawn apart ---- */
#define MouthHeight W16(0x1B87)
#define TongueX     W16(0x1BA1)
#define TongueShift W16(0x1BA5)
static u16 divide(u16 a, u8 b) { reg16(WRDIVL, a); reg8(WRDIVB, b); return regr16(RDDIVL); }
static u16 times_signed(u16 a) { reg8(M7A, a & 0xFF); reg8(M7A, a >> 8); return regr16(MPYM); }         /* a * what is in M7B / 256 */

bool draw_reef_boss(void)
{
    SpotY = BackY;
    SpotX = BackX;
    u16 height = MouthHeight;
    W16(0x5C) = height;
    W16(0x22) = TongueX;
    W16(0x24) = TongueShift;
    if (SceneNow != 0) {
        SpotY += height;
        SpotX -= TongueShift;
    }
    u16 set = FrameCount & 1 ? 0x0200 : 0;
    W16(0x26) = set;
    ASSUME(height <= 0x36 && !(height & 0xFF00));       /* the opening is at most 54 lines high, or the table would run over */

    u16 at = 0xA15A + set, values = 0xA1DA + set;
    u16 above = 0x47 - SpotY;
    if (above == 1) {
        lines_at(at, 1, values);
        at += 3;
        above = 0;
    } else if ((s16)(above - 1) >= 0) {
        if (above >= 0xE0) above = 0xE0;
        lines_at(at, above >> 1, values);
        lines_at(at + 3, (above >> 1) + (above & 1), values);
        at += 6;
        above = 0;
    }
    Tmp1C = above;
    if ((s16)(above + height) > 0) {                    /* what is left of the opening below the upper side of the picture */
        lines_at(at, (above + height) | 0x80, values - above * 4);
        at += 3;
    }
    lines_at(at, 1, 0xA2DA + set);
    W8(at + 3) = 0;

    u16 step = divide(swap_bytes(0x36 - height), height);
    Tmp1C = step;
    u16 end = (height == 0 ? 1 : height) * 4 + set;
    W16(0x28) = end;
    u16 y = W16(0x89), i = set;                         /* 1/256 lines: the byte below SpotY is SpotX's high one */
    do { W16(0xA1DB + i) = y; y += step; i += 4; } while (i != end);
    W16(0xA2DC + set) = 0x36 - height + SpotY;
    place_spot();

    u16 x = TongueX;
    if (x & 0x8000) x = -divide(-x, height); else x = divide(x, height);
    Tmp1A = x;
    u16 now = W16(0x87) & 0xFF00;
    i = set;
    do { W16(0xA1D9 + i) = now; now += x; i += 4; } while (i != end);
    W16(0xA2DA + set) = W16(0x24) + SpotX;

    reg8(M7B, SceneWanted);                             /* and it trembles: 20 lines, a wave of SceneWanted's size */
    u16 wave = sine(SceneWanted << 4);
    if (SceneTime != 0) wave = -wave;
    u16 size = times_signed(wave) << 1;
    reg8(M7A, size & 0xFF); reg8(M7A, size >> 8);
    for (u16 k = 0; k < 0x50; k += 4) {
        reg8(M7B, rom8(0xB3D502 + k));
        W16(0xA1DE + set + k) += regr16(MPYM);
    }
    return true;
}
NATIVE(0xB3D305, draw_reef_boss, RTS, 0) { draw_reef_boss(); }

/* ---- level 35, the laboratory: $B3CBF1 ---- */
#define LiquidLevel   W8(0xA160)        /* a counter of 1/256 pictures */
#define LiquidPicture W8(0xA161)
#define LiquidSpeed   W16(0xA162)
#define LiquidDue     W16(0xA164)
#define LiquidGoal    W16(0xA166)

/* $B3CB76: a picture that runs at a speed of its own */
void run_liquid(void)
{
    if (LiquidSpeed != LiquidGoal) LiquidSpeed += LiquidSpeed < LiquidGoal ? 1 : -1;
    u16 sum = LiquidLevel + (LiquidSpeed & 0xFF);
    LiquidLevel = sum;
    if (sum < 0x0100 && LiquidDue == 0) return;
    u8 next = LiquidPicture + 1;
    LiquidPicture = next == 6 ? 0 : next;               /* quirk: goes on, too, when the last one is still waiting for its upload */
    W8(0xA164) = 1;
    if (queue_upload(rom16(0xB3CBE5 + LiquidPicture * 2), 0xE9, 0x0100, 0x6050, false)) LiquidDue = 0;
}
NATIVE(0xB3CB76, run_liquid, RTS, 0) { ASSUME(LiquidPicture < 0x80); run_liquid(); }

/* $B3CEBA: rows of a picture; the carry says that there was no time for all of them */
static bool queue_picture(u16 source, u16 bank, u16 size, int rows, u16 vram, bool *carry)
{
    do {
        W16(0x22) = vram;
        if (!queue_upload(source, bank, size, vram, *carry)) { *carry = true; return false; }
        source += size;
        Tmp1A = source;
        *carry = vram > 0xFFDF;
        vram += 0x20;
    } while (--rows != 0);
    *carry = false;
    return true;
}
NATIVE(0xB3CEBA, queue_picture, RTS, C)
{
    ASSUME(cpu.y != 0 && cpu.y <= 0x20);
    bool carry = cpu.c;
    queue_picture(Tmp1A, Tmp1C, W16(0x1D), cpu.y, cpu.a, &carry);
    cpu.c = carry;
}

/* $B3CF3A: a big picture, as much of it in each frame as there is time for: from $24 (bank $26), $28 bytes, to VRAM $2A. SceneTime = bytes sent */
static void stream_picture(void)
{
    u16 used = UploadTime + 0x3C, left = UploadTimeMax - UploadTime - 0x3C - (UploadTimeMax < UploadTime);
    (void)used;
    if (left & 0x8000) return;
    left += 2;
    Tmp1A = left;
    u16 size = W16(0x28) - SceneTime;
    if ((s16)(size - left) >= 0) size = left & 0xFFFE;
    W16(0x22) = size;
    u16 vram = SceneTime >> 1;
    bool carry = vram + W16(0x2A) > 0xFFFF;
    if (!queue_upload(SceneTime + W16(0x24), W16(0x26), size, vram + W16(0x2A), carry)) return;
    SceneTime += W16(0x22);
    if (SceneTime == W16(0x28)) { SceneTime = 0; SceneNow++; }
}
NATIVE(0xB3CF3A, stream_picture, RTS, 0) { stream_picture(); }
static void stream(u16 source, u16 bank)
{
    W16(0x24) = source; W16(0x26) = bank; W16(0x28) = 0x1740; W16(0x2A) = 0x6000;
    stream_picture();
}

#define FlashTime   W16(0xA35C)
#define FlashWhere  W16(0xA35E)
/* now and then, by chance, one of four lamps flashes for three frames */
static void flash_lamps(void)
{
    enum { COLORS = 0xB3CED4 };
    u16 time = FlashTime - 1;
    if (time & 0x8000) {
        u16 r;
        do r = next_random() & 0x18; while (r == 0);
        FlashWhere = (r + FlashWhere) & 0x18;           /* never the same one again */
        if (W16(0x0008) != 0x20 && !(SceneWanted & 1)) play_sound(Random0 & 1 ? 0x0771 : 0x0772);
        time = (next_random() & 0x78) + 8;
    }
    FlashTime = time;
    if (time >= 3) return;
    Tmp1A = time;
    W16(0xA1DD) = 0x0842;                               /* the backdrop gets brighter, too */
    u16 color = rom16(COLORS);
    if (time == 2) {
        Tmp1C = color;
        W16(0xA1DD) = 0x0C63;
        color += 0x0421;
    }
    for (u16 lamp = 0xA25A; lamp < 0xA27A; lamp += 8) { W16(lamp) = W16(lamp + 2) = W16(lamp + 4) = color; }
    W16(0xA25A + FlashWhere) = rom16(COLORS + time * 4);
    W16(0xA25C + FlashWhere) = rom16(COLORS + 2 + time * 4);
}

/* a picture in two parts, which are asked for by a word: 2 (or more) = both, 1 = only the second one is left */
typedef struct { u16 source, size; int rows; u16 vram; } Part;
static void send_parts(u16 wanted, const Part *first, const Part *second, bool *carry)
{
    if (W16(wanted) == 0) return;
    *carry = true;                                      /* from the comparison with 1 */
    if (W16(wanted) != 1) {
        if (!queue_picture(first->source, 0xE8, first->size, first->rows, first->vram, carry)) return;
        W16(wanted) = 1;
    }
    if (queue_picture(second->source, 0xE8, second->size, second->rows, second->vram, carry)) W16(wanted) = 0;
}

void run_laboratory(void)
{
    static const Part door[2]  = { { 0xB2EC, 0x0C, 0x0A, 0x744C }, { 0xB364, 0x14, 0x0B, 0x758C } };
    static const Part left[2]  = { { 0xB440, 0x08, 0x09, 0x729C }, { 0xB488, 0x0A, 0x09, 0x7680 } };
    static const Part right[2] = { { 0xB51E, 0x08, 0x08, 0x72BC }, { 0xB55E, 0x0A, 0x08, 0x76A0 } };
    add_palette(0xA25A, 0x017E);
    if (!(FrameCount & 7)) W16(0xA35A)++;               /* layer 3 goes by slowly */
    if (!(FrameCount & 1)) { flash_lamps(); cpu.db = 0xB3; }
    W16(0x26) = (FrameCount & 1 ? 0x30 : 0) + 0x20;
    SpotX = BackX;
    SpotY = BackY;
    bool carry = place_spot();
    if (W16(0xA15A) != 0) { queue_picture(0xB2BC, 0xE8, 0x08, 6, 0x71A3, &carry); W16(0xA15A) = 0; }
    send_parts(0xA15C, &door[0], &door[1], &carry);
    send_parts(0xA15E, &left[0], &left[1], &carry);
    if (W16(0xA168) != 0) { queue_picture(0xB4E2, 0xE8, 0x06, 0x0A, 0x758C, &carry); W16(0xA168) = 0; }
    send_parts(0xA16A, &right[0], &right[1], &carry);

    if (SceneNow == 1) { add_palette(0xCEE4, 0x11B3); SceneNow++; }
    if (SceneNow == 5) { add_palette(0xCF02, 0x11B3); SceneNow++; }
    if (SceneWanted != 0 && SceneNow == 0) stream(0x5F40, 0xF4);
    if (SceneNow == 6) stream(0xE146, 0xE9);
    if (SceneWanted == 0 && SceneNow == 3) { SceneNow = 4; DmaAndHdma ^= 0x0600; }
}
NATIVE(0xB3CBF1, run_laboratory, RTS, 0) { run_laboratory(); }

/* ---- level 32, the factory's boss: $B3CFBE. For SceneTime frames a beam goes from the upper to the lower end ($1BA1, $1BA3: X in the level): four slopes, the sides of the
 * beam and of its bright middle ---- */
void draw_beam(void)
{
    if (SceneTime == 0) return;
    SceneTime--;
    u16 upper = (W16(0x1BA1) - CameraX) & 0xFF, lower = (W16(0x1BA3) - CameraX) & 0xFF;
    SceneNow = upper;
    SceneWanted = lower;
    u16 table = FrameCount & 1 ? 0xA1D9 : 0xA459;

    u16 d = upper - lower;
    reg8(M7A, d & 0xFF); reg8(M7A, d >> 8);
    reg8(M7B, 0x2F);
    u16 slope = (u16)((s16)d >> 1) + d + regr16(MPYM);                  /* d * 1.68 */
    Tmp1C = slope;
    slope_up(table, 0x99, swap_bytes(lower - 8), slope + 4);

    d = lower - upper;
    reg8(M7A, d & 0xFF); reg8(M7A, d >> 8);
    reg8(M7B, 0x0D);
    u16 middle = swap_bytes((u16)((s16)d >> 1) + regr16(MPYM) + upper);
    Tmp1E = middle;
    slope_up(table + 0x0140, 0x55, middle, slope - 0x0E);
    slope_up(table + 0x01E0, 0x55, middle, slope + 0x0E);
    Tmp1A = slope - 5;
    slope_up(table + 0xA0, 0x99, swap_bytes(lower + 7), Tmp1A);

    static const s8 end[4] = { -8, -7, -5, -2 }, other_end[4] = { 6, 5, 3, 0 };         /* it ends in a round */
    for (int i = 0; i < 4; i++) W16(0xA1CC + i) = lower + end[i];
    for (int i = 0; i < 4; i++) W16(0xA1D2 + i) = lower + other_end[i];
}
NATIVE(0xB3CFBE, draw_beam, RTS, 0) { draw_beam(); }

/* ---- level 36, the castle ---- */
/* $B3D5DC: flames and wheels (probably) that change by chance */
#define FlameNow    W16(0xA254)
#define FlameGoal   W16(0xA252)
#define FlameKind   W16(0xA256)
#define WheelPlace  W16(0xA20A)
#define WheelSpeed  W16(0xA20C)
#define WheelGoal   W16(0xA20E)
#define WheelTime   W16(0xA210)
#define WheelShown  W16(0xA212)
#define LeverMoved  W16(0xA214)         /* 1 or 2: which picture */
void run_castle(void)
{
    if (FlameNow != FlameGoal) FlameNow += FlameNow < FlameGoal ? 4 : -4;
    else {
        u16 kind = FlameKind, r = next_random();
        FlameGoal = 0x70 + (kind == 1 ? r & 4 : kind == 2 ? (r & 4) + 0x1C : r & 0x1C);
    }

    if (LeverMoved != 0) {              /* four pieces of 6 bytes */
        static const u16 vram[4] = { 0x749D, 0x74BD, 0x7080, 0x70A0 };
        u16 picture = 0xD72B + (LeverMoved & 2 ? 0x18 : 0);
        bool sent = false;
        for (int i = 0; i < 4; i++) sent = queue_upload(picture + i * 6, 0xB3, 6, vram[i], false);
        if (sent) LeverMoved = 0;       /* quirk: only the last one is looked at; the time runs out for all that follow, so that is enough */
    }

    if (--WheelTime & 0x8000) {         /* a new speed, the other way round */
        u16 r = (next_random() & 0x3F) + 0x20;
        WheelGoal = WheelSpeed & 0x8000 ? r : ~r;
        WheelTime = (next_random() & 0x7F) + 0x30;
    }
    if (WheelSpeed != WheelGoal) WheelSpeed += (s16)(WheelSpeed - WheelGoal) < 0 ? 1 : -1;
    u16 place = WheelSpeed + WheelPlace;
    if (place & 0x8000) place += 0x0300;
    if (place >= 0x0300) place -= 0x0300;
    WheelPlace = place;
    if ((place & 0x0300) == WheelShown) return;
    WheelShown = place & 0x0300;
    if (WheelShown == 0) play_sound(0x0468);
    queue_upload(rom16(0xB3D725 + (WheelShown >> 8) * 2), 0xEC, 0x0200, 0x2000, false);
}
NATIVE(0xB3D5DC, run_castle, RTS, 0) { ASSUME(!(WheelSpeed & 0x7E00) || (WheelSpeed & 0xFE00) == 0xFE00); run_castle(); }

/* $B3D80F: half of it, towards 0 */
static u16 half(u16 v) { return v & 0x8000 ? -((u16)-v >> 1) : v >> 1; }
NATIVE(0xB3D80F, half, RTS, A) { cpu.a = half(cpu.a); }

/* $B3D75B: the floor: a belt whose boards stand 43 points apart, drawn in perspective: 25 lines, each a bit further to the side. SceneNow = place of the belt, SceneTime = its speed,
 * SceneStart = the speed it goes to. Who stands on it is carried along */
void run_floor(void)
{
    u16 place = SceneNow + SceneTime;
    if (place & 0x8000) place += 0x2B00;
    if (place >= 0x2B00) place -= 0x2B00;
    SceneNow = place;
    if (SceneTime != SceneStart) SceneTime += (s16)(SceneTime - SceneStart) < 0 ? 0x10 : -0x10;
    KongWaterSpeed = -SceneTime;
    reg16(WRDIVL, (place >> 8) + CameraX);
    reg8(WRDIVB, 0x2B);
    u16 board = regr16(RDMPYL) - 0x16;
    Tmp1E = board;
    u16 side = board + 0x0180 - CameraX;
    Tmp1C = side * 2;
    u16 step = ~half(half(side * 7)) & 0xFFFE;
    Tmp1A = step;
    u16 x = swap_bytes(board + 0x80), table = FrameCount & 1 ? 0xA16C : 0xA1AC;
    for (int i = 0x30; i >= 0; i -= 2) { W16(table + i) = x; x += step; }
}
NATIVE(0xB3D75B, run_floor, RTS, 0) { run_floor(); }
