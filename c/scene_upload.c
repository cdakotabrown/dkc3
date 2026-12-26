/* The upload programs, table $B380AC: the first thing in a level's frame, while the picture is off. UploadProgram ($56) picks one, by kind of scenery. Each sends what has
 * changed (sprites, their pictures, the new column and row of the level, one palette) and sets the scroll registers: how fast each layer goes by. What HDMA would show half
 * done is changed here, too. docs/scene.md has the list. */
#include "scene.h"


/* $B3D843: everything in the upload queue goes to VRAM */
void send_uploads(void)
{
    reg16(DMA_MODE(0), 0x1801);
    for (u16 q = UPLOAD_QUEUE; W16(q + 6) & 0x8000; q += 8) {
        ASSUME(q <= UPLOAD_QUEUE + 0x70);               /* 14 entries, and one more if the last picture came in two parts */
        ASSUME(W16(q) != 0);                            /* 0 would be 64 KiB, the stack with them */
        ASSUME(W8(q + 6) & 0x40 || W16(q + 4) >= 0x8000);                       /* pictures lie in ROM ... */
        ASSUME(W8(q + 6) != 0x7E || W16(q + 4) >= 0x2000);                      /* ... or in the buffers of $7E/$7F, not in the stack, */
        ASSUME(W8(q + 6) >= 0xC0 || W16(q + 4) + W16(q) <= 0x10000);            /* and do not go round at the end of the bank */
        reg16(DMA_BANK(0), W16(q + 6));                 /* the low byte of the size gets the $80 of the bank's word ... */
        reg16(DMA_SIZE(0), W16(q));                     /* ... and here its own value */
        reg16(VMADDL, W16(q + 2));
        reg16(DMA_SOURCE(0), W16(q + 4));
        W16(q + 6) = 0;
        reg8(MDMAEN, 1);
    }
}
NATIVE(0xB3D843, send_uploads, RTL, 0) { send_uploads(); }

/* $B380F4 */
static void upload_common(void)
{
    start_dma();
    send_uploads();
    send_layer_column();
    send_layer_row();
    send_palette();
}
NATIVE(0xB380F4, upload_common, RTS, 0) { upload_common(); }

static void upload_sprites_and_palette(void)            /* for scenes that do not scroll */
{
    start_dma();
    send_uploads();
    send_palette();
}

static void scroll_level(u16 h, u16 v) { scroll(h, CameraX); scroll_low(v, ScrollY); }

/* $B3810B, program 00: a dark room with a machine (level 19) */
static void upload_room(void)
{
    upload_common();
    scroll_low(BG3HOFS, CameraX >> 1);
    scroll_level(BG2HOFS, BG2VOFS);
    scroll_low(BG3VOFS, 0);
    picture_on();
}
NATIVE(0xB3810B, upload_room, RTS, 0) { upload_room(); }

/* ---- the lake ---- */

/* $B38158: where the sky, the mountains and the water begin in the HDMA tables, by the camera's height */
#define LakeHorizon W16(0x1B65)
void scroll_lake(void)
{
    LakeHorizon = (ScrollY >> 1) - 0x0110;
    u16 slow = ScrollY >> 4;
    u8 top = 0x26 - slow;
    W8(0xA492) = top;
    W8(0xA47E) = top - 3;

    u16 lines = slow - 0x18 + 0x028A + (slow >= 0x18) - ScrollY;        /* one line more from there on: the carry of the subtraction */
    if (lines > 0xE0) lines = 0xE0;
    W8(0xA478) = W8(0xA48C) = lines >> 1;               /* two entries, since one holds 127 lines at most */
    W8(0xA47B) = W8(0xA48F) = (lines >> 1) + (lines & 1);
    lines = 0x02A8 - ScrollY;
    if (lines > 0xE0) lines = 0xE0;
    W8(0xA15A) = lines >> 1;
    W8(0xA15D) = (lines >> 1) + (lines & 1);

    s8 shore = ~LakeHorizon - 0x28;
    if (shore <= 0) {
        W8(0xA20D) = shore + 0x38;
        W8(0xA20A) = 1;
        W8(0xA20B) = 0xBE;
    } else {
        W8(0xA20A) = shore;
        W8(0xA20D) = 0x38;
        W8(0xA20B) = 0xBA;
    }
    W8(0xA210) = 0x50;
    W16(0xA44A) = CameraX;
    W16(0xA52A) = CameraX >> 2;
    W16(0xA52C) = W16(0xA4BC) = W16(0xA4C0) = (ScrollY >> 1) + 0x00F0;
    W16(0xA4BA) = (u16)(FrameCount + CameraX) >> 2;     /* clouds: they go by without the camera, too */
    W16(0xA4BE) = (u16)((FrameCount >> 1) + CameraX) >> 2;
    scroll(BG3VOFS, LakeHorizon - 0x0121);
}
NATIVE(0xB38158, scroll_lake, RTS, 0) { scroll_lake(); }

/* $B3813E, program 01 */
static void upload_lake(void)
{
    upload_common();
    scroll_lake();
    scroll_low(BG2VOFS, ScrollY);
    picture_on();
}
NATIVE(0xB3813E, upload_lake, RTS, 0) { upload_lake(); }

/* $B3A3BD, program 20: the lake without a level (18) */
static void upload_lake_view(void)
{
    upload_sprites_and_palette();
    scroll_lake();
    scroll(BG2HOFS, W16(0x1C49));
    scroll_low(BG2VOFS, W16(0x1C4B));
    picture_on();
}
NATIVE(0xB3A3BD, upload_lake_view, RTS, 0) { upload_lake_view(); }

/* ---- layers at different speeds ---- */

/* $B38259, program 0B: tree houses. HDMA: the big trunk in the middle has a scroll of its own */
static void upload_tree_house(void)
{
    upload_common();
    u16 middle = (CameraX >> 1) + 0x40;
    scroll_low(BG2HOFS, middle);
    W16(0xA15B) = W16(0xA160) = middle;
    scroll_low(BG3HOFS, middle >> 1);
    scroll(BG1HOFS, CameraX);
    scroll_twice(BG1VOFS, ScrollY);
    W16(0xA165) = W16(0x18A1) + CameraX;
    W16(0xA167) = W16(0x18A3);
    W8(0xA15A) = W8(0xA16A) = W8(0xA170) = 0x64 - (W16(0x18A3) - 0x1F);
    W16(0xA15D) = W16(0xA162) = ScrollY >> 1;
    scroll_low(BG2VOFS, ScrollY >> 1);
    scroll_low(BG3VOFS, ScrollY >> 2);
    picture_on();
}
NATIVE(0xB38259, upload_tree_house, RTS, 0) { upload_tree_house(); }

/* $B382EC, program 05: factory with red walls */
static void upload_red_factory(void)
{
    upload_common();
    scroll_low(BG3VOFS, (u16)(CameraY - 0x0100) >> 3);
    scroll_low(BG3HOFS, CameraX >> 2);
    scroll_low(BG2HOFS, CameraX >> 1);
    scroll_low(BG2VOFS, (u16)(CameraY - 0x0100) >> 2);
    scroll_level(BG1HOFS, BG1VOFS);
    picture_on();
}
NATIVE(0xB382EC, upload_red_factory, RTS, 0) { upload_red_factory(); }

static u16 three_quarters(u16 v) { return (u16)((u16)(v << 1) + v + (v >> 15)) >> 2; }

/* $B38351, program 06: dark pipes. SceneLine holds an object whose 8 colours are sent each frame: its own, or a flat dark or bright red while it glows (probably) */
static void upload_pipes(void)
{
    upload_common();
    u16 o = other_object(SceneLine);
    if (o != 0) {
        u16 glow = OBJ_60(o);
        reg8(CGADD, OBJ_5C(o) & 0xFF);
        bool flat = !(glow & 0x8000) && (glow >= 0x60 || glow < 0x20);
        u8 red = glow >= 0x60 ? 0 : 0x1F;
        if (!flat) for (int i = 0; i < 16; i++) reg8(CGDATA, W8(0x2F80 + i));
        else for (int i = 0; i < 8; i++) { reg8(CGDATA, red); reg8(CGDATA, 0); }
    }
    scroll_low(BG3HOFS, three_quarters(CameraX));
    scroll_low(BG3VOFS, three_quarters(ScrollY));
    scroll_twice(BG2HOFS, FrameCount >> 2);
    scroll_level(BG1HOFS, BG1VOFS);
    picture_on();
}
NATIVE(0xB38351, upload_pipes, RTS, 0) { upload_pipes(); }

/* $B383F8, programs 02 and 09: woods, with or without water (the tables are made by $B3ACF8). Two sets of tables: one is shown, the other one is made */
static void upload_woods(void)
{
    upload_common();
    if (WaterLevel != 0x8000) {
        u16 set = FrameCount & 1 ? 0xA15A : 0xA45A;
        reg16(DMA_SOURCE(1), set);
        reg16(DMA_SOURCE(2), set + 0x20);
        reg16(DMA_SOURCE(3), set + 0x10);
        reg16(DMA_SOURCE(4), set + 0x30);
        reg16(DMA_SOURCE(5), set + 0x40);
        reg16(DMA_SOURCE(6), set + 0x0130);
        reg16(DMA_SOURCE(7), set + 0x0230);
        scroll_low(BG3VOFS, ScrollY - WaterLevel + 0x20);
    }
    scroll_low(BG2HOFS, CameraX >> 1);
    scroll(BG1HOFS, CameraX);
    scroll_low(BG2VOFS, ScrollY >> 1);
    scroll_low(BG1VOFS, ScrollY);
    picture_on();
}
NATIVE(0xB383F8, upload_woods, RTS, 0) { upload_woods(); }

/* $B38523: the higher the cliff, the slower the background goes up with it. height = of the whole level */
static u16 cliff_background(u16 y, u16 height)
{
    y -= 0x0100;
    if (height >= 0x12E0) y >>= 1;
    if (height >= 0x09E0) y >>= 1;
    if (height >= 0x0560) y >>= 1;
    return y >> 2;
}
NATIVE(0xB38523, cliff_background, RTS, A | X) { cpu.a = cliff_background(cpu.a, cpu.x); }

/* $B384B5, programs 04 and 18: cliffs */
#define CliffHeight W16(0x04C0)
static void upload_cliffs(void)
{
    upload_common();
    Tmp1A = cliff_background(CliffHeight, CliffHeight);
    scroll(BG2VOFS, cliff_background(ScrollY, CliffHeight) + 0x011F - Tmp1A);
    scroll_low(BG2HOFS, CameraX >> 2);
    scroll_low(BG3HOFS, (CameraX >> 1) + 0x80);
    scroll_low(BG3VOFS, ScrollY >> 1);
    scroll_level(BG1HOFS, BG1VOFS);
    picture_on();
}
NATIVE(0xB384B5, upload_cliffs, RTS, 0) { upload_cliffs(); }

/* $B39359, program 07: a mill */
static void upload_mill(void)
{
    upload_common();
    scroll_low(BG2HOFS, three_quarters(CameraX));
    scroll_low(BG2VOFS, three_quarters(ScrollY));
    scroll_level(BG1HOFS, BG1VOFS);
    picture_on();
}
NATIVE(0xB39359, upload_mill, RTS, 0) { upload_mill(); }

/* $B39781, programs 0C (used by no level) and 15 */
static void upload_plain(void)
{
    upload_common();
    scroll_level(BG1HOFS, BG1VOFS);
    picture_on();
}
NATIVE(0xB39781, upload_plain, RTS, 0) { upload_plain(); }

/* $B39816, program 10: the hanging garden of level 30 */
static void upload_garden(void)
{
    upload_common();
    scroll_low(BG3HOFS, (u16)((CameraX >> 1) + 0x40) >> 1);
    scroll(BG2HOFS, CameraX);
    scroll_twice(BG2VOFS, ScrollY);
    scroll_low(BG3VOFS, CameraY >> 2);
    scroll(BG1VOFS, BackY);
    picture_on();
}
NATIVE(0xB39816, upload_garden, RTS, 0) { upload_garden(); }

/* $B39EB1, program 13: a mill with a big thing on layer 2 (level 29) */
static void upload_mill_boss(void)
{
    upload_common();
    scroll_low(BG3HOFS, three_quarters(CameraX));
    reg16(DMA_SOURCE(2), 0xA17A + (FrameCount & 1 ? 0 : 0x0200));
    scroll_low(BG3VOFS, three_quarters(CameraY));
    scroll_low(BG2HOFS, BackX);
    scroll_low(BG2VOFS, BackY);
    scroll_level(BG1HOFS, BG1VOFS);
    picture_on();
}
NATIVE(0xB39EB1, upload_mill_boss, RTS, 0) { upload_mill_boss(); }

/* ---- waterfalls ---- */

/* $B385EB: two sets of tables again */
static void waterfall_tables(void)
{
    W16(0xA15B) = FrameCount & 1 ? 0xA36A : 0xA16A;
    W16(0xA15E) = FrameCount & 1 ? 0xA468 : 0xA268;
}
NATIVE(0xB385EB, waterfall_tables, RTS, 0) { waterfall_tables(); }

/* $B38609: layer 3 is a map of columns, too: the one that comes into the picture. The map in bank $B3 (address of its line of columns in SceneNow) says which waterfall
 * a column belongs to; 0 = none. */
bool send_waterfall_column(void)
{
    if ((CameraX & 0xFFF8) == W16(0x197D)) return false;
    reg8(VMAIN, 0x81);
    Tmp1A = CameraX + (W16(0x1989) & 0x8000 ? 0 : 0x0100);     /* goes left: the left side comes in, else the right one */
    u16 column = Tmp1A >> 3 & 0x3F;
    reg16(VMADDL, 0x7000 + column + (column & 0x20 ? 0x03E0 : 0));
    Tmp1E = (((Tmp1A - 0x0100) & 0xFFE0) >> 5) + SceneNow;
    ASSUME(Tmp1E >= 0x8000);       /* a line in the ROM: SceneNow comes from the table at $B3869B, $86AE to $875A. (Seen invented: an address in the stack, where the original's `phk` leaves $B3) */
    u16 tiles = word_after(Tmp1E >> 8, 0xB30000 | Tmp1E) & 0xFF00;       /* `lda ($1E)` */
    if (tiles != 0) {
        Tmp1C = tiles;
        tiles += ((Tmp1A & 0x18) << 3) - 0xC0;
    }
    tiles += 0x87B6;
    /* The byte that counts is the upper one of the word, so the one behind the column's. Level 125's line ($B387AA) ends at
     * $B387B5; with the camera at $0160, the level's right end, the column that comes in is the twelfth, and its byte is the first of the pictures themselves
     * ($B387B6: $A9). "Waterfall $A9" has its pictures at $B32FF6, where nothing answers: 64 bytes of whatever the bus still holds go into VRAM, once in each
     * play of the level (seeds 1 and 4, logic frames 1492 and 1463). The DMA below reads the bus as the console does. docs/scene.md, bugs. */
    /* So: pictures in the ROM, or the place where nothing answers ($2200-$3FFF). Not main memory and not the registers: a transfer that read $4212 would send
     * a byte that depends on where the beam is (seen invented: "VE398:C2/82"), and the lines of the map hold no number that leads there. */
    ASSUME(tiles >= 0x8000 ? tiles <= 0xFFC0 : tiles >= 0x2200 && tiles <= 0x3FC0);
    reg16(DMA_SOURCE(7), tiles);
    reg16(HDMA_NOW(7), tiles);
    reg16(DMA_SIZE(7), 0x40);
    reg16(DMA_MODE(7), 0x1801);
    reg8(DMA_BANK(7), 0xB3);
    snes.next_op = code_byte(0xB38693);         /* what the bus holds when the transfer begins: the opcode behind the write (pc/src/snes.h) */
    reg8(MDMAEN, 0x80);
    reg8(VMAIN, 0x80);
    return true;
}
NATIVE(0xB38609, send_waterfall_column, RTL, 0) { if (send_waterfall_column()) cpu.db = 0xB3; }

static void upload_waterfall_common(void)
{
    if (send_waterfall_column()) cpu.db = 0xB3;
    upload_common();
    waterfall_tables();
}

/* $B3853C, program 1B: the waterfall of level 31 */
static void upload_waterfall_boss(void)
{
    upload_waterfall_common();
    scroll(BG3HOFS, CameraX - 0x1C);
    scroll(BG1HOFS, CameraX);
    scroll(BG2HOFS, CameraX);
    scroll_low(BG1VOFS, ScrollY);
    scroll(BG3VOFS, ScrollY + 0x30);
    picture_on();
}
NATIVE(0xB3853C, upload_waterfall_boss, RTS, 0) { upload_waterfall_boss(); }

/* $B3858F, programs 0D and 17 */
static void upload_waterfalls(void)
{
    upload_waterfall_common();
    scroll(BG3HOFS, CameraX - (CameraX >> 3));
    scroll(BG1HOFS, CameraX);
    scroll(BG2HOFS, CameraX);
    scroll(BG3VOFS, ScrollY - (ScrollY >> 3));
    scroll_low(BG1VOFS, ScrollY);
    picture_on();
}
NATIVE(0xB3858F, upload_waterfalls, RTS, 0) { upload_waterfalls(); }

/* ---- under water: the coral reefs. Everything sways: each layer's table points into 16 values that go in a ring of +0, +1, +2, +1 ---- */

static void sway(u16 table, u16 ring, u16 phase)        /* the ring's first piece ends where the phase wants it; from there on the table repeats whole rings of $90 - $80 lines */
{
    lines_at(table, ((phase ^ 0x0F) & 0x0F) + 0x81, ring + (phase & 0x0F) * 2);
}

/* $B39F34: from here on the same for all */
static void upload_reef(void)
{
    W8(0xA19A) = ((NmiCount & 1) << 2) + 9;
    sway(0xA4EA, 0xA51A, (FrameCount >> 2) + ScrollY);
    sway(0xA5BA, 0xA5EA, ((u16)~FrameCount >> 3) + ScrollY);
    Tmp1A = (u16)((FrameCount >> 1) + ScrollY) >> 1;
    sway(0xA55A, 0xA58A, Tmp1A);

    fill(0xA5EA, 8, ScrollY);
    fill(0xA5FA, 8, ScrollY + 1);
    fill(0xA51A, 4, CameraX);
    fill(0xA522, 4, CameraX + 1);
    fill(0xA52A, 4, CameraX + 2);
    fill(0xA532, 4, CameraX + 1);
    u16 back = CameraX >> 1;
    fill(0xA58A, 3, back);
    fill(0xA590, 3, back + 1);
    fill(0xA596, 2, back + 2);
    fill(0xA59A, 3, back + 3);
    fill(0xA5A0, 2, back + 2);
    fill(0xA5A4, 3, back + 1);
    scroll_low(BG3VOFS, ScrollY >> 1);
    picture_on();
}
/* $B39F1C: with two sets of tables on channels 1 and 2 */
static void upload_deep_reef(void)
{
    u16 set = 0xA15A + (FrameCount & 1 ? 0 : 0x0200);
    reg16(DMA_SOURCE(1), set);
    reg16(DMA_SOURCE(2), set + 0x20);
    upload_reef();
}
/* $B38EF6, programs 03 (used by no level) and 16 */
NATIVE(0xB38EF6, upload_coral, RTS, 0) { upload_common(); upload_reef(); }
/* $B39F19, program 14: level 34 */
NATIVE(0xB39F19, upload_reef_boss, RTS, 0) { upload_common(); upload_deep_reef(); }

/* $B38EFC, programs 1E and 22: dark water, lit by a thing at BackX/BackY. Its light has 32 steps (SceneNow; SceneTime = it has changed): the backdrop and 15 colours each */
static void upload_dark_reef(void)
{
    upload_common();
    if (SceneTime != 0) {
        SceneTime = 0;
        u32 colors = 0xB38F59 + (u16)(SceneNow << 5);
        reg8(CGADD, 0);
        reg8(CGDATA, rom8(colors));
        reg8(CGDATA, rom8(colors + 1));
        reg8(CGADD, 0x11);
        for (int i = 2; i < 32; i++) reg8(CGDATA, rom8(colors + i));
    }
    scroll_low(BG1HOFS, CameraX - BackX);
    scroll_twice(BG1VOFS, ScrollY - BackY);
    upload_deep_reef();
}
NATIVE(0xB38EFC, upload_dark_reef, RTS, 0) { ASSUME(SceneNow < 0x20); upload_dark_reef(); }

/* ---- the river bank at night ---- */
#define LightX      W16(0x1C35)
#define LightY      W16(0x1C37)

/* left and right side of a round window of 256 points around SpotX: $FF/$00 = nothing. The table's first word is what stands above and below it */
u16 spot_sides(void)
{
    u16 left = -SpotX, right = 0x0100 - SpotX;
    if (left & 0x8000) left = 0;
    if (left >= 0xFF) return 0x00FF;
    Tmp1A = left;
    if (right & 0x8000) return 0x00FF;
    if (right >= 0xFF) right = 0xFF;
    return right << 8 | left;
}

/* $B39520: 11 colours from 5 on, by the brightness of the light (SceneNow, two frames for each of 10 steps) */
static void send_light_colors(void)
{
    u16 step = SceneNow >> 1 & 0x1F;
    if (step >= 9) step = 9;
    Tmp1A = step;
    Tmp1C = step * 2;
    reg8(CGADD, 5);
    for (int i = 0; i < 22; i++) reg8(CGDATA, rom8(0xB39555 + step * 22 + i));
}
NATIVE(0xB39520, send_light_colors, RTL, 0) { send_light_colors(); }

/* $B394FF: what the NMI calls ($52) when it comes while the logic is still running: the colours, since the table goes on being shown */
NATIVE(0xB394FF, light_in_late_frame, RTL, 0)
{
    u16 a = Tmp1A, c = Tmp1C;
    send_light_colors();
    Tmp1C = c;
    Tmp1A = a;
    picture_on();
}

/* $B3939E, program 08 */
static void upload_night(void)
{
    start_dma();
    send_uploads();
    send_top_column();
    send_layer_column();
    send_layer_row();
    send_palette();
    if (SceneNow != 0) SceneNow--;
    u16 time = UploadTime + 0x0150;
    if (time < UploadTimeMax) {                         /* the level's palettes with the light on and off (probably); there must be time for 128 colours */
        UploadTime = time;
        if (W16(0xA1BA) == 1) load_palette(0x81, 0, 0x20);
        if (W16(0xA1BA) == 2) load_palette(0x49, 0, 0x20);
    }
    send_light_colors();

    u16 color_math = 0x6401;
    u16 fading = SceneNow - 8;
    if (LightY == 0x0268 && fading < 8 && (fading & 5)) color_math = 0x2401;       /* it flickers before it goes out */
    W16(0xA17E) = color_math;
    SpotX = CameraX - LightX;
    W16(0xA19B) = W16(0xA19E) = spot_sides();
    W16(0xA2D8) = ScrollY - LightY;
    W16(0xA2D6) = CameraX - LightX;
    W16(0xA3D8) = CameraY;
    W16(0xA3D6) = CameraX;
    W16(0xA1D6) = CameraX >> 1;
    W16(0xA1D8) = (CameraY >> 1) - 0x30;

    u16 lines = 0x022F - CameraY;                       /* down to the water */
    if (lines >= 0xFF) lines = 0xFF;
    u8 half = lines >> 1, odd = lines & 1;
    W8(0xA4DA) = W8(0xA45A) = W8(0xA15A) = W8(0xA55A) = W8(0xA17A) = W8(0xA19A) = half;
    W8(0x1A) = half;
    W8(0xA4DD) = W8(0xA45F) = W8(0xA15D) = W8(0xA55D) = W8(0xA17C) = W8(0xA19D) = half + odd;
    u8 sky = half + 0x18;
    if (sky >= 0x78) sky = 0x78;
    W8(0xA35A) = sky;
    W8(0xA35D) = sky + odd;
    picture_on();
}
NATIVE(0xB3939E, upload_night, RTS, 0) { upload_night(); }

/* ---- a mill with moving lights (levels 42, 94, 95) ---- */
static u16 to_byte(u16 v) { return v & 0x8000 ? 0 : v < 0xFF ? v : 0xFF; }

/* $B39863, program 11 */
static void upload_lit_mill(void)
{
    upload_common();
    u16 set = FrameCount & 1 ? 0xA15A : 0xA55A;
    for (int ch = 1; ch <= 4; ch++) reg16(DMA_SOURCE(ch), set + (ch - 1) * 0x20);

    Tmp1A = FrameCount >> 2;
    Tmp1A = (u16)(sine((FrameCount << 2) + Tmp1A) + 0x0100) >> 5;      /* 0..16 */
    u16 wave = (Tmp1A >> 2) + 0xFF - W16(0x18A1);
    fill(0xA52A, 4, wave);
    fill(0xA532, 4, wave + 1);
    fill(0xA53A, 4, wave + 2);
    fill(0xA542, 4, wave + 1);
    Tmp1A = ((FrameCount >> 2) - W16(0x18A1)) & 0x0F;
    lines_at(0xA4CA, (Tmp1A ^ 0x0F) + 0x81, 0xA52A + Tmp1A * 2);

    W8(0xA1AB) = to_byte(W16(0x189F) + 0x80);           /* the light: 256 points wide around $189F */
    W8(0xA1AA) = to_byte(W16(0x189F) - 0x80);
    if (W8(0xA1AA) == W8(0xA1AB)) { W8(0xA1AA) = 0xFF; W8(0xA1AB) = 0; }        /* outside the picture: no window */
    W16(0xA1AC) = 0x00FF;
    scroll_low(BG2HOFS, three_quarters(CameraX));
    scroll_low(BG2VOFS, three_quarters(CameraY));
    scroll_level(BG1HOFS, BG1VOFS);
    picture_on();
}
NATIVE(0xB39863, upload_lit_mill, RTS, 0) { upload_lit_mill(); }

/* ---- caves with pipes, filled with something that hurts (probably) ---- */

/* $B39741: a window over a thing 96 points wide at x in the level; window = 0, 2.. of $2126 */
static bool cave_window(u16 x, u16 window)
{
    Tmp1A = x;
    if ((u16)(x - CameraX + 0x5F) >= 0x015F) return false;
    u16 left = x - CameraX;
    if (left & 0x8000) left = 0;
    reg8(WH0 + window, left);
    u16 right = x + 0x5F - CameraX;
    if (right >= 0xFF) right = 0xFF;
    reg8(WH1 + window, right);
    return true;
}
NATIVE(0xB39741, cave_window, RTS, X) { ASSUME(cpu.x <= 0x10); if (cave_window(cpu.a, cpu.x)) cpu.x += 2; }

/* two tables with the same lines: the layers that are shown, and what colour math takes */
static void cave_lines(u16 at, u16 lines, u16 layers, u16 math)
{
    W16(0xA15A + at) = lines; W16(0xA1DA + at) = lines;
    W16(0xA15B + at) = layers; W16(0xA1DB + at) = math;
}

/* $B39702: the waves on layer 2, 16 values */
static void scroll_cave(void)
{
    lines_at(0xA4EA, ((CameraY ^ 0x0F) & 0x0F) + 0x81, 0xA51A + ((CameraY & 0x0F) << 2));
    scroll_level(BG1HOFS, BG1VOFS);
    picture_on();
}
/* $B39637, programs 19 and 23: with a surface at WaterLevel */
static void upload_flooded_cave(void)
{
    static const u16 falls[] = { 0x0160, 0x0360, 0x0660, 0x0760, 0x0860, 0x0960, 0x0A60 };
    upload_common();
    reg16(WH0, 0x00FF);
    reg16(WH2, 0x00FF);
    if ((u16)(CameraY - WaterLevel + 0xF0) < 0x0108) {
        u16 window = 0;
        for (int i = 0; i < 7; i++) if (cave_window(falls[i], window)) window += 2;
    }
    u16 above = WaterLevel - CameraY, at = 0;
    if (above & 0x8000) above = 0;
    if (above >= 0xF0) above = 0xE0;
    if (above >= 0x80) {
        Tmp1A = above;
        cave_lines(0, 0x7F, 0x0411, 0x0102);
        at = 3;
        above -= 0x7F;
    }
    if (above != 0) { cave_lines(at, above, 0x0411, 0x0102); at += 3; }
    cave_lines(at, 1, 0x1117, 0x0602);
    W16(0xA15D + at) = 0; W16(0xA1DD + at) = 0;
    scroll_cave();
}
NATIVE(0xB39637, upload_flooded_cave, RTS, 0) { upload_flooded_cave(); }
/* $B39631, program 1A */
NATIVE(0xB39631, upload_cave, RTS, 0) { upload_common(); scroll_cave(); }

/* ---- booths and shops: nothing scrolls ---- */

/* $B397A2, programs 0E and 0F: the throwing game */
static void upload_booth(void)
{
    upload_sprites_and_palette();
    bool new_score = W16(0x1B7D) & 4;                   /* the numbers on layer 3 (probably) */
    W16(0x1B7D) &= ~4;
    if (new_score) {
        dma_to_vram(0x76E0, 0xF5C0, 0x7E, 0x0100);
        reg16(TM, 0x0017);
    }
    scroll_low(BG3VOFS, 0x32);
    scroll_low(BG1HOFS, 0xFB);
    scroll_low(BG1VOFS, 0x02);
    picture_on();
    CameraX = 0x0100;
    CameraY = 0x0100;
}
NATIVE(0xB397A2, upload_booth, RTS, 0) { upload_booth(); }

/* $B39E6A, program 12: the snowballs of level 33. One colour changes */
static void upload_snowballs(void)
{
    upload_sprites_and_palette();
    reg8(CGADD, W8(0xA69A));
    reg8(CGDATA, W8(0xA69C));
    reg8(CGDATA, W8(0xA69D));
    scroll_low(BG1VOFS, 0xFF);
    scroll_low(BG2VOFS, 0xFF);
    picture_on();
    CameraX = 0x0100;
    CameraY = 0x0100;
}
NATIVE(0xB39E6A, upload_snowballs, RTS, 0) { upload_snowballs(); }

/* $B3A3A4, program 1F */
static void upload_still(void) { upload_sprites_and_palette(); picture_on(); }
NATIVE(0xB3A3A4, upload_still, RTS, 0) { upload_still(); }

/* ---- snow: $B39BA5, program 0A. Weather and light change with the place in the level: SceneNow 0..5 goes over into SceneWanted, one step at a time ---- */

/* $B39E49: a grey of level - Tmp1A to CGRAM */
static void send_grey(u16 level)
{
    u16 v = level - Tmp1A;
    if (v & 0x8000) v = 0;
    ASSUME(v < 0x40);                                   /* levels go up to $18 */
    Tmp1C = v | v << 10;
    u16 color = v | v << 5 | v << 10;
    reg8(CGDATA, color & 0xFF);
    reg8(CGDATA, color >> 8);
}
NATIVE(0xB39E49, send_grey, RTS, 0) { send_grey(cpu.a); }

/* $B39DA5: the line in the picture where one kind of weather ends and the other begins (SceneLine; $FE and more = none) */
static void split_weather(void)
{
    u16 line = SceneLine;
    if (line >= 0xFE) return;
    if (line >= 0x1E) {
        u16 lines = line - 0x1C;
        W8(0xA15A) = W8(0xA1EA) = lines >> 1;
        W8(0xA15D) = W8(0xA1ED) = (lines >> 1) + (lines & 1);
        W8(0xA1F0) = W8(0xA160) = 0x9D;
        W16(0xA15B) = W16(0xA15E) = 0xA1DE;
        W16(0xA161) = 0xA16A;
        W16(0xA1F1) = 0xA1FA;
    } else {
        W8(0xA160) = W8(0xA1F0) = line + 0x81;
        W8(0xA15A) = W8(0xA15D) = W8(0xA1EA) = W8(0xA1ED) = 1;
        W16(0xA15B) = W16(0xA15E) = 0xA1DC;
        Tmp1A = 0x1C - line;
        W16(0xA161) = 0xA16A + Tmp1A * 4;
        W16(0xA1F1) = 0xA1FA + Tmp1A;
    }
}
NATIVE(0xB39DA5, split_weather, RTS, 0) { split_weather(); }

/* $B39E3F */
static void weather_has_changed(void) { SceneNow = SceneWanted; SceneTime = 0; }
NATIVE(0xB39E3F, weather_has_changed, RTS, 0) { weather_has_changed(); }

static void send_greys(u16 darker, u16 first, u16 a, u16 b, u16 c)      /* three colours of the falling snow */
{
    Tmp1A = darker;
    reg8(CGADD, first);
    send_grey(a); send_grey(b); send_grey(c);
}

/* $B39BEA */
static void change_weather(void)
{
    ASSUME(SceneNow < 6 && SceneWanted < 6 && SceneTime < 0x0200);     /* the time: the colours' changes end below $100, but the line of
        * the weather that comes down the screen (move_weather_line()) counts to $FE lines, two frames each: from 2 to 3 it starts at line $34 and the time ends at $194,
        * to 1 it ends at $1FC (seen: level 45 with the vehicle, the replay k_vehicle45, 2 to 3, times $100 to $193) */
    split_weather();
    u16 from = SceneNow, to = SceneWanted;
    if (from == to) return;

    if (from == 0 || (from == 1 && to == 0)) {          /* 0 and 1: the sky's colours in 16 steps. Quirk: 11 bytes are sent, half a colour more than a step has */
        if (++SceneTime == 0x0100) { weather_has_changed(); return; }
        u16 light = from == 0 ? SceneTime : SceneTime ^ 0xFF;
        Tmp1A = light >> 4 << 1;
        u16 colors = Tmp1A * 5;
        if (StartLevel == 0x2C) colors += 0x00A0;
        if (StartLevel == 0x2D) colors += 0x0140;
        reg8(CGADD, 0x1B);
        for (int i = 0; i < 11; i++) reg8(CGDATA, rom8(0xB399C5 + colors + i));
        return;
    }
    if ((from == 3 && to == 4) || (from == 4 && to == 3)) {             /* the snow in the back comes or goes */
        if (++SceneTime == 0xC0) { weather_has_changed(); return; }
        send_greys((u16)(to == 3 ? SceneTime : 0xC0 - SceneTime) >> 3, 4, 0x08, 0x10, 0x18);      /* (u16: behind $C0 the difference is below 0, and the original shifts it as a word) */
        return;
    }
    if ((u16)(from + to) != 9) return;                  /* 4 and 5: the snow in front */
    if (++SceneTime == 0xD8) { weather_has_changed(); return; }
    if (from == 5) {
        if (SceneTime < 0x78) { reg8(WBGLOG, 0x30); return; }
        if (SceneTime == 0x78) {                        /* now nothing of it is seen: the other pictures take its place */
            reg16(TM, 0x0613);
            reg16(TMW, 0x0400);
            reg8(WBGLOG, 0);
            reg8(CGADD, 1);
            for (int i = 0; i < 6; i++) reg8(CGDATA, 0);
            SceneTask = 0x8004;
            return;
        }
        Tmp1A = (SceneTime - 0x78) >> 3;
        send_greys(0x0C - Tmp1A, 1, 0x04, 0x08, 0x0C);
    } else if (SceneTime < 0x60) {
        send_greys(SceneTime >> 3, 1, 0x04, 0x08, 0x0C);
    } else if (SceneTime == 0x60) {
        static const u16 storm[] = { 0x6318, 0x739C, 0x7FFF };
        reg16(TM, 0x0217);
        reg16(TMW, 0x0007);
        reg8(CGADD, 1);
        for (int i = 0; i < 3; i++) { reg8(CGDATA, storm[i] & 0xFF); reg8(CGDATA, storm[i] >> 8); }
        SceneTask = 4;
    }
}
NATIVE(0xB39BEA, change_weather, RTS, 0) { change_weather(); }

static void upload_snow(void)
{
    upload_common();
    if (!(GameFlags & FLAG_PAUSED)) change_weather();
    scroll_low(BG1HOFS, CameraX >> 2);
    scroll(BG2HOFS, CameraX);
    scroll_low(BG2VOFS, ScrollY);
    scroll_low(BG3VOFS, W8(0xA358));
    picture_on();
}
NATIVE(0xB39BA5, upload_snow, RTS, 0) { upload_snow(); cpu.db = cpu.k; }

/* ---- the laboratory of level 35 ---- */
static void scroll_low_and_high(u16 r, u16 low, u8 high) { reg8(r, low & 0xFF); reg8(r, high); }
static void three_palettes(void) { for (int i = 0; i < 3; i++) send_palette(); }
static u16 at_most_ff(u16 v) { return v >= 0x0100 ? 0xFF : v; }
/* low byte of 10 * frames, cut to steps of 32, minus the frames: what shakes in a flash of lightning (probably) */
static u8 shake(void)
{
    W8(0x1A) = FrameCount << 1;
    return ((u8)(W8(0x1A) * 5) & 0xE0) - FrameCount;
}
static void flicker(void) { reg8(COLDATA, (next_random() & 1) | 0xC0); }          /* blue and green 0 or 1, by chance */

/* $B3A0AD, program 1C. SceneNow counts the parts of the fight: at 2 and at 4 the two big layers change places */
static void upload_laboratory(void)
{
    start_dma();
    send_uploads();
    three_palettes();
    reg16(DMA_SOURCE(2), 0xA19A + (FrameCount & 1 ? 0 : 0x30));
    if (SceneWanted == 0) {
        scroll(BG1HOFS, BackX);
        scroll_low(BG1VOFS, BackY);
        scroll_low_and_high(BG2HOFS, CameraX, W8(0x196E) - 1);
        scroll_low(BG2VOFS, ScrollY);
    }
    if (SceneNow == 4) {
        reg8(TM, 0x17);
        reg16(BG12NBA, 0x0626);
        reg16(BG1SC, 0x7178);
        reg16(CGWSEL, 0x0110);
        reg16(W12SEL, 0x0C03);
        SceneNow++;
    }
    if (SceneNow == 2) {
        reg8(TM, 0x15);
        DmaAndHdma ^= 0x0600;
        reg16(BG12NBA, 0x0662);
        reg16(BG1SC, 0x7C71);
        reg16(CGWSEL, 0x2102);
        reg16(W12SEL, 0x0C30);
        SceneNow++;
    }
    u16 left = 0x014B - CameraX;
    if (left & 0x8000) left = 0;
    reg8(WH2, left);
    reg8(WH0, left);
    reg8(WH1, at_most_ff(0x02B4 - CameraX));
    reg8(WH3, at_most_ff(0x025C - CameraX));
    if (SceneNow == 3) {
        if (!(GameFlags & FLAG_PAUSED)) {
            reg8(COLDATA, 0xE0);
            if (SceneWanted & 2) flicker();
        }
        scroll_low(BG2HOFS, shake() + CameraX);
        W8(0xA17F) = SceneWanted & 0x12;
        scroll_low(BG2VOFS, ScrollY - 0x0C);
        scroll_low_and_high(BG1HOFS, CameraX, W8(0x196E) - 1);
        scroll_low(BG1VOFS, ScrollY);
    }
    scroll_low(BG3HOFS, CameraX + W8(0xA35A));
    picture_on();
}
NATIVE(0xB3A0AD, upload_laboratory, RTS, 0) { upload_laboratory(); }

/* ---- the factory of level 32: $B3A237, program 1D ---- */
static u16 window_lines(u16 at, u16 lines, u16 layers) { W16(0xA15A + at) = lines; W16(0xA15B + at) = layers; return at + 2; }

static void upload_factory_boss(void)
{
    upload_common();
    if (W16(0xA69A) != 0) {                             /* three colours are asked for */
        reg8(CGADD, W8(0xA69A));
        for (int i = 0; i < 6; i++) reg8(CGDATA, W8(0xA69C + i));
        W8(0xA69A) = 0;
    }
    u16 at = 0x60, lines = ~BackY;                      /* layer 1 (value 17) is seen in 128 lines from BackY on only */
    if ((s16)(lines - 1) >= 0) {
        if (lines >= 0x80) {
            lines -= 0x7F;
            if (lines >= 0x70) lines = 0x70;
            window_lines(at, lines, 0x16);
            at = 0x62;
            lines = 0x7F;
        }
        at = window_lines(at, lines, 0x16);
        lines = 0;
    }
    lines += 0x80;
    if ((s16)(lines - 1) >= 0) at = window_lines(at, lines, 0x17);
    window_lines(at, 1, 0x16);
    W16(0xA15C + at) = 0;

    u16 set = FrameCount & 1 ? 0x0280 : 0;
    W16(0xA17E) = 0xA1DA + set;
    W16(0xA181) = 0xA226 + set;
    W16(0xA18E) = 0xA27A + set;
    W16(0xA191) = 0xA2C6 + set;
    W16(0xA19E) = 0xA31A + set;
    W16(0xA1AE) = 0xA3BA + set;
    if (SceneTime != 0) {
        u16 colors = 0xE322 + ((u16)(SceneTime - 1) << 4 & 0x01FF);
        W16(0xA16E) = colors;
        W16(0xA171) = colors + 0x4E;
    }
    scroll_low(BG3HOFS, CameraX >> 1);
    scroll_low(BG3VOFS, ScrollY >> 1);
    scroll(BG1HOFS, BackX);
    scroll_low(BG1VOFS, BackY);
    scroll_level(BG2HOFS, BG2VOFS);
    picture_on();
}
NATIVE(0xB3A237, upload_factory_boss, RTS, 0) { upload_factory_boss(); }

/* ---- the castle of level 36: $B3A3EC, program 21 ---- */
/* a beam between two posts. SceneWanted: 1 = the posts' light, 2 = it burns, 4 = it comes from the right, 8 = there is something between its ends */
#define BeamGoal    W16(0xA21A)
#define BeamLeft    W16(0xA21C)
#define BeamRight   W16(0xA21E)
#define BeamBefore  W16(0xA220)
#define BeamSpeed   W16(0x1BF5)

static void move_beam(void)
{
    if (!(BeamBefore & 2) && (SceneWanted & 2)) {       /* it begins at a post */
        BeamLeft = SceneWanted & 4 ? 0x02CC : 0x0133;
        BeamRight = BeamLeft + 1;
    }
    BeamBefore = SceneWanted;
    SceneWanted &= ~8;
    if (BeamRight < BeamLeft) return;
    SceneWanted |= 8;
    bool from_right = SceneWanted & 4;
    if (!from_right) {                                  /* the front end goes to the goal ... */
        u16 x = BeamRight + BeamSpeed;
        BeamRight = x < BeamGoal ? x : BeamGoal;
    } else {
        u16 x = BeamLeft - BeamSpeed;
        BeamLeft = x >= BeamGoal ? x : BeamGoal;
    }
    if (SceneWanted & 2) return;
    if (!from_right) {                                  /* ... and when it no longer burns the other end follows, one point beyond it: over */
        u16 x = BeamLeft + BeamSpeed;
        BeamLeft = x < BeamGoal ? x : BeamGoal + 1;
    } else {
        u16 x = BeamRight - BeamSpeed;
        BeamRight = x >= BeamGoal ? x : BeamGoal - 1;
    }
}

static void upload_castle(void)
{
    start_dma();
    send_uploads();
    three_palettes();
    if (!(FreezeFlags & 4)) {
        move_beam();
        W8(0xA23A) = 0x30 - CameraY;
        reg8(COLDATA, 0xE0);
        if (!(GameFlags & FLAG_PAUSED) && ((SceneWanted & 3) || BeamRight >= BeamLeft)) flicker();
        reg8(TS, (SceneWanted & 0x10) | 1);
        W8(0xA15D) = W8(0xA25D) = W8(0xA1ED) = W8(0xA26D) = 0x54 - CameraY;
        W16(0xA26B) = W16(0xA26E) = ((W16(0x9B5C) & 6) >> 1) + ScrollY + 0x0B;
        W16(0xA271) = ScrollY + 4;

        u16 x = 0x013B - CameraX;                       /* windows: between the posts, and the beam. Each value is written as a word, over the next one's place */
        W16(0xA1FA) = x & 0x8000 ? 0 : x;
        W16(0xA1FB) = at_most_ff(0x02C4 - CameraX);
        x = BeamLeft - CameraX;
        if (x & 0x8000) x = 0;
        if (x >= 0x0100) W16(0xA1FC) = 0x00FF;
        else {
            W16(0xA1FC) = x;
            x = BeamRight - CameraX;
            if (x & 0x8000) W16(0xA1FC) = 0x00FF;
            else W16(0xA1FD) = at_most_ff(x);
        }
        if (!(SceneWanted & 1)) W16(0xA1FA) = 0x00FF;
        W16(0xA161) = FrameCount & 1 ? 0xA1AD : 0xA16D;
    }
    W16(0xA16A) = ((W16(0x995C) & 0x0E) >> 1) + CameraX;
    scroll(BG3HOFS, (FrameCount >> 1) + CameraX);
    W8(0xA24E) = shake() + CameraX;
    W8(0xA24B) = CameraX + W8(0xA254);
    scroll(BG1HOFS, CameraX);
    scroll_low(BG2VOFS, ScrollY);
    scroll_low(BG1VOFS, ScrollY);
    picture_on();
}
NATIVE(0xB3A3EC, upload_castle, RTS, 0) { upload_castle(); }
