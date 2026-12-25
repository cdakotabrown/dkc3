/* The HDMA programs (table $B38044, number in $0763): the loader runs one of them; it lays out the tables in $7EA15A.. and sets up the channels. Which are switched on goes to DmaAndHdma.
 * The upload programs then only change values. docs/scene.md */
#include "scene.h"

/* channel: register and mode, the table; the values it points to may lie elsewhere */
static void channel_from(int ch, u16 mode, u16 table, u8 bank, u8 values_bank)
{
    reg16(DMA_MODE(ch), mode);
    reg16(DMA_SOURCE(ch), table);
    reg8(DMA_BANK(ch), bank);
    reg8(HDMA_BANK(ch), values_bank);
}
static void channel(int ch, u16 mode, u16 table) { channel_from(ch, mode, table, 0x7E, 0x7E); }
enum { REPEAT_16 = 0x90 };              /* 16 lines with a value for each */
static void rings(u16 table, int entries, u16 values) { for (; entries > 0; entries--, table += 3) lines_at(table, REPEAT_16, values); }
static void copy_table(u16 to, u32 from, int bytes) { for (int i = 0; i < bytes; i += 2) W16(to + i) = rom16(from + i); }
static void w16_all(u16 v, const u16 *at, int n) { while (n-- > 0) W16(*at++) = v; }
#define PUT(v, ...) do { static const u16 at_[] = { __VA_ARGS__ }; w16_all(v, at_, sizeof at_ / sizeof *at_); } while (0)      /* the same word at several places */

static void plain_time(void) { UploadTimeMax = 0x1200; }                /* $B3ECB9 */
NATIVE(0xB3ECB9, plain_time, RTS, 0) { plain_time(); }
NATIVE(0xB3ECB3, hdma_none, RTS, 0) { DmaAndHdma = 1; plain_time(); }

NATIVE(0xB3E0E9, hdma_reef, RTS, 0)
{
    plain_time();
    rings(0xA4EA, 15, 0xA51A);
    reg16(TM, 0x1113);
    reg16(CGWSEL, 0x0202);
    channel(3, 0x0F43, 0xA4EA);
    DmaAndHdma = 0x0801;
}
NATIVE(0xB3E130, hdma_dark_reef, RTS, 0)
{
    plain_time();
    rings(0xA4EA, 15, 0xA51A);
    channel(1, 0x2C01, 0xA15A);
    channel(2, 0x3001, 0xA1DA);
    channel(3, 0x0F43, 0xA4EA);
    channel(4, 0x1143, 0xA4EA);
    DmaAndHdma = 0x1E01;
}
NATIVE(0xB3E1A7, hdma_laboratory, RTS, 0)
{
    UploadTimeMax = 0x11C0;
    W16(0xA17A) = W16(0xA17C) = 0x4C;
    W16(0xA17E) = 0x1201;
    W16(0xA1AA) = 0xC0;
    W16(0xA1AC) = 0x80;
    W16(0xA1C6) = 0x40;
    W16(0xA1DA) = 0x58;
    W16(0xA1DF) = W16(0xA35C) = 1;
    W16(0xA1DD) = 0x0842;
    channel(1, 0x2D00, 0xA17A);
    channel(2, 0x2601, 0xA19A);
    channel(3, 0x2103, 0xA1DA);
    DmaAndHdma = 0x0C01;
}
NATIVE(0xB3E233, hdma_factory_boss, RTS, 0)
{
    plain_time();
    W16(0xA15A) = W16(0xA15C) = 0xFF;
    lines_at(0xA16A, 0x20, 0xE322);                     /* colours over the height, from ROM */
    lines_at(0xA16D, 0xCE, 0xE322);
    lines_at(0xA170, 0xCE, 0xE370);
    lines_at(0xA173, 0x01, 0xE322);
    copy_table(0xA17A, 0xB3E57A, 16);
    copy_table(0xA18A, 0xB3E58A, 16);
    copy_table(0xA19A, 0xB3E59A, 16);
    copy_table(0xA1AA, 0xB3E5A4, 16);
    channel(1, 0x2640, 0xA17A);                         /* four sides of two windows: the beam */
    channel(2, 0x2740, 0xA18A);
    channel(3, 0x2840, 0xA19A);
    channel(4, 0x2940, 0xA1AA);
    channel_from(5, 0x3240, 0xA16A, 0x7E, 0xB3);
    channel(6, 0x2C00, 0xA1BA);
    DmaAndHdma = 0x7E01;
}
NATIVE(0xB3E5AE, hdma_castle, RTS, 0)
{
    UploadTimeMax = 0x1180;
    PUT(0x60, 0xA15A, 0xA26A, 0xA270);
    W16(0xA160) = 0x98;
    PUT(0xA16A, 0xA15B, 0xA15E);
    lines_at(0xA25A, 0x5C, 0xE6D2);
    lines_at(0xA260, 0x9C, 0xE6DA);
    W16(0xA25E) = 0xE6D6;
    PUT(0x38, 0xA1EA, 0xA1F0);
    PUT(0xA1FA, 0xA1EB, 0xA1EE);
    PUT(0xA1FC, 0xA1F1, 0xA21C);
    W16(0xA23A) = 0x4C;
    W16(0xA23B) = 0x17;
    W16(0xA23D) = 1;
    W16(0xA23E) = 0x1215;
    W16(0xA24A) = 0x30;
    W16(0xA24D) = 1;
    PUT(0x80, 0xA254, 0xA252);
    channel_from(1, 0x2143, 0xA25A, 0x7E, 0xB3);
    channel(2, 0x1142, 0xA15A);
    channel(3, 0x2641, 0xA1EA);
    channel(4, 0x1202, 0xA26A);
    channel(5, 0x2C01, 0xA23A);
    channel(6, 0x0F02, 0xA24A);
    DmaAndHdma = 0x7E01;
}
NATIVE(0xB3E74A, hdma_woods_with_water, RTS, 0)         /* two sets, see bend_woods() */
{
    plain_time();
    for (u16 set = 0; set <= 0x0300; set += 0x0300) {
        rings(0xA19A + set, 16, 0xA3BA + set);
        rings(0xA28A + set, 16, 0xA3DA + set);
        rings(0xA38A + set, 16, 0xA3FA + set);
    }
    channel(1, 0x2C01, 0xA15A);
    channel(2, 0x2103, 0xA17A);
    channel(3, 0x3001, 0xA16A);
    channel(4, 0x1142, 0xA18A);
    channel(5, 0x0D42, 0xA19A);
    channel(6, 0x0F42, 0xA28A);
    channel(7, 0x0E42, 0xA38A);
    DmaAndHdma = 0xFE01;
}

static void pool_tables(void)           /* $B3E84E: under water: caves */
{
    plain_time();
    rings(0xA4EA, 15, 0xA51A);
    rings(0xA5BA, 15, 0xA5EA);
    rings(0xA55A, 15, 0xA58A);
    copy_table(0xA19A, StartLevel == 0x22 ? 0xB3E9C8 : StartLevel == 0x36 ? 0xB3E990 : 0xB3E958, 0x40);
    channel(1, 0x0D43, 0xA15A);
    channel(2, 0x2601, 0xA17A);
    channel(3, 0x0F42, 0xA4EA);
    channel(4, 0x1142, 0xA55A);
    channel(5, 0x3200, 0xA19A);
    channel(6, 0x1042, 0xA5BA);
    DmaAndHdma = 0x7E01;
}
NATIVE(0xB3E84E, hdma_pool, RTS, 0) { pool_tables(); }
NATIVE(0xB3E834, hdma_pool_without_window, RTS, 0) { pool_tables(); DmaAndHdma = 0x7801; }
NATIVE(0xB3E83E, hdma_reef_boss, RTS, 0) { pool_tables(); DmaAndHdma = 0x5C01; SceneTime = 1; }

/* $B3EA00: how far the water has fallen on each line: it gets slower from line to line: a sum of a sum. The fraction begins with what $1B happens to hold. */
NATIVE(0xB3EA00, hdma_waterfall, RTS, 0)
{
    plain_time();
    lines_at(0xA15A, 0xFF, 0xA16A);
    lines_at(0xA15D, 0xFF, 0xA268);
    Tmp20 = 0x01C0;
    Tmp1C = 0;
    u16 v = ~(FrameCount << 1);
    v = v << 8 | v >> 8;
    for (u16 i = 0; i < 0x01C0; i += 2) {
        W16(0xA569 + i) = v;
        v -= Tmp1C;
        u32 sum = W16(0x1B) + Tmp20;
        W16(0x1B) = sum;
        W16(0x1D) += sum >> 16;
        Tmp20 -= 2;
    }
    W16(0x24) = v;
    channel(1, 0x1042, 0xA15A);
    DmaAndHdma = 0x0201;
}

NATIVE(0xB3EA73, hdma_mill, RTS, 0)     /* no HDMA: the tiles for fade_mill() */
{
    plain_time();
    for (u16 tile = 0; tile < 0xA0; tile += 0x20) { copy_table(0xA15A + tile, 0xB3B7B4, 0x20); copy_table(0xA1FA + tile, 0xB3B7D4, 0x20); }
    reg16(VMADDL, 0x2010);
    upload_now(0xA15A, 0x7E, 0x0140);
    DmaAndHdma = 1;
}
NATIVE(0xB3EAC9, hdma_window, RTS, 0) { plain_time(); channel(2, 0x2601, 0xA17A); DmaAndHdma = 0x0401; }

NATIVE(0xB3EAEB, hdma_night, RTS, 0)
{
    UploadTimeMax = 0x12CE;
    W16(0x52) = 0x94FF;                 /* $B394FF runs when a frame comes too late */
    W16(0x54) = 0xB3;
    PUT(REPEAT_16, 0xA160, 0xA163, 0xA166, 0xA560, 0xA563, 0xA566);
    W16(0xA569) = 1;
    PUT(0xA2D6, 0xA55B, 0xA55E);
    W16(0xA56A) = 0xA2DA;
    PUT(0xA1D6, 0xA15B, 0xA15E);
    PUT(0xA3D6, 0xA35B, 0xA35E);
    for (u16 i = 0; i < 0x1E; i += 3) W16(0xA360 + i) = REPEAT_16;
    copy_table(0xA45A, StartLevel == 0x34 ? 0xB3EC81 : 0xB3EC5F, 0x20);
    copy_table(0xA4DA, 0xB3ECA3, 0x20);
    PUT(0x2450, 0xA17A, 0xA17C);
    W16(0xA17E) = 0x6401;
    PUT(0x50, 0xA19A, 0xA19D);
    W16(0xA1A0) = 1;
    PUT(0x00FF, 0xA19B, 0xA19E);
    W16(0xA1A1) = 0xFF00;
    channel(1, 0x0F43, 0xA15A);
    channel(2, 0x2601, 0xA19A);
    channel(3, 0x3100, 0xA17A);
    channel(4, 0x1143, 0xA55A);
    channel(5, 0x0D43, 0xA35A);
    channel(6, 0x2103, 0xA45A);
    channel(7, 0x2C01, 0xA4DA);
    DmaAndHdma = 0xFE01;
}

static void lake_tables(void)           /* $B3ECBF */
{
    W16(0x9B5A) = 0x0170;
    UploadTimeMax = 0x1180;
    copy_table(0xA46A, 0xB3EE8D, 0x0E);
    copy_table(0xA478, 0xB3EE9A, 0x14);
    copy_table(0xA48C, 0xB3EEAA, 0x10);
    copy_table(0xA49C, 0xB3EEBA, 0x16);
    lines_at(0xA19A, 0x5C, 0xA1EA);
    rings(0xA19D, 16, 0xA1EA);
    for (u16 i = 0; i < 0x20; i += 2) { W16(0xA40A + i * 2) = rom16(0xB3ABF4 + i); W16(0xA40C + i * 2) = 0; }
    PUT(0xA44A, 0xA15B, 0xA15E, 0xA164, 0xA167, 0xA16A, 0xA16D, 0xA170, 0xA173);
    W16(0xA20B) = 0xA4BA;
    W16(0xA20E) = 0xA4BE;
    PUT(0xA52A, 0xA211, 0xA214);
    W16(0xA217) = 0xA1DA;
    W16(0xA21A) = 0xA402;
    PUT(0xA40A, 0xA21D, 0xA220, 0xA223, 0xA226, 0xA229);
    for (u16 at = 0xA163; at <= 0xA172; at += 3) W8(at) = REPEAT_16;
    for (u16 at = 0xA21F; at <= 0xA228; at += 3) W8(at) = REPEAT_16;
    W8(0xA175) = W8(0xA22B) = 0;
    W8(0xA216) = 0x84;
    W8(0xA219) = 0x20;
    channel(1, 0x3200, 0xA46A);
    channel(2, 0x0F42, 0xA15A);
    channel(3, 0x1142, 0xA19A);
    channel(4, 0x2C01, 0xA478);
    channel(5, 0x3001, 0xA48C);
    channel(6, 0x2103, 0xA49C);
    channel(7, 0x0D43, 0xA20A);
    DmaAndHdma = 0xFE01;
    cpu.db = 0x80;
}
NATIVE(0xB3ECBF, hdma_lake, RTS, 0) { lake_tables(); }
NATIVE(0xB3F929, hdma_lake_view, RTS, 0) { lake_tables(); UploadTimeMax = 0x1300; DmaAndHdma &= ~0x0400; }

static void cliff_tables(void)
{
    plain_time();
    PUT(0x7864, 0xA16A, 0xA16C);
    W16(0xA16E) = 0x7464;
    PUT(6, 0xA171, 0xA176);
    W16(0xA17B) = 4;
    reg16(CGWSEL, 0x2020);
    PUT(0x2020, 0xA173, 0xA178);
    W16(0xA17D) = 0x2220;
    W16(0xA167) = 0x1F;
    PUT(0x4464, 0xA18A, 0xA18C);
    W16(0xA18E) = 0x4664;
    W8(0xA170) = W8(0xA175) = W8(0xA17A) = W8(0xA15A) = W8(0xA15F) = 0x64;
    W8(0xA164) = 1;
    W8(0xA169) = 0;
    channel(1, 0x0F03, 0xA15A);
    channel(2, 0x0800, 0xA16A);
    channel(3, 0x2E04, 0xA170);
    channel(4, 0x3200, 0xA18A);
}
NATIVE(0xB3EECF, hdma_waterfalls, RTS, 0) { cliff_tables(); DmaAndHdma = 0x1E01; }
NATIVE(0xB3EFA0, hdma_waterfalls_off, RTS, 0) { cliff_tables(); DmaAndHdma = 1; }              /* the same tables, no channel on */

NATIVE(0xB3F071, hdma_garden, RTS, 0)
{
    plain_time();
    W16(0xA15A) = 0x1617;
    lines_at(0xA16A, 0xC0, 0xA27A);
    lines_at(0xA16D, 0xC0, 0xA2FA);
    lines_at(0xA170, 0x01, 0xA378);
    W16(0xA173) = 0;
    W16(0xA37A) = 0x2140;
    W16(0xA37C) = 0x213F;
    W16(0xA37E) = 0x2001;
    W16(0xA380) = 0;
    lines_at(0xA38A, 0xC0, 0xA39A);
    lines_at(0xA38D, 0xDF, 0xA496);
    lines_at(0xA390, 0x01, 0xA79A);
    W16(0xA393) = 0;
    cpu.db = cpu.k;
    for (u16 i = 0; i < 0x0400; i += 4) { W16(0xA39A + i) = 0x7373; W16(0xA39C + i) = rom16(0xB3F184 + (i >> 2 & 0x1E)); }      /* two colours that alternate on each line: colour $73 */
    W16(0xA79A) = 0x7373;
    W16(0xA79C) = 0x3DF4;
    channel_from(1, 0x2C40, 0xF1A4, 0xB3, 0x7E);
    channel(2, 0x3100, 0xA37A);
    channel(3, 0x2143, 0xA38A);
    channel(4, 0x0D42, 0xA16A);
    DmaAndHdma = 0x1E01;
}
NATIVE(0xB3F1AD, hdma_lamp, RTS, 0)
{
    plain_time();
    W16(0x18A5) = 0;
    rings(0xA4CA, 14, 0xA52A);
    channel_from(1, 0x2143, 0xA15A, 0x7E, 0xB3);
    channel_from(2, 0x2143, 0xA17A, 0x7E, 0xB3);
    channel(3, 0x2641, 0xA19A);
    channel(4, 0x1142, 0xA1BA);
    channel(5, 0x1242, 0xA4CA);
    DmaAndHdma = 0x3E01;
}
NATIVE(0xB3F80F, hdma_snow, RTS, 0)
{
    UploadTimeMax = 0x1100;
    lines_at(0xA15A, 0x7F, 0xA1DE);
    lines_at(0xA15D, 0x7F, 0xA1DE);
    lines_at(0xA160, 0x9D, 0xA16A);
    W16(0xA163) = 0;
    PUT(0xFF00, 0xA1DA, 0xA1E4);
    PUT(0x00FF, 0xA1DC, 0xA1DE, 0xA1E0, 0xA1E2);
    lines_at(0xA1EA, 0x7F, 0xA218);
    lines_at(0xA1ED, 0x7F, 0xA218);
    lines_at(0xA1F0, 0x9D, 0xA1FA);
    for (u16 i = 0; i < 0x1D; i++) W8(0xA1FA + i) = 0x0A;
    W8(0xA217) = 0;
    W16(0xA218) = 0x0A;
    rings(0xA21A, 4, 0xA22A);
    for (u16 at = 0xA21A; at < 0xA226; at += 3) W8(at) = 0xC0;
    for (u16 i = 0; i < 0x0400; i++) W16(0xA35A + i * 2) = (i & 3) | (i & 0x60) >> 3 | 0x2000;
    Tmp1A = 3;
    channel(1, 0x2644, 0xA15A);
    channel(2, 0x2440, 0xA1EA);
    channel(3, 0x1142, 0xA21A);
    DmaAndHdma = 0x0E01;
}
