/* How the map and the screens inside its places begin: two modes that make everything and leave with the routine of their frames. docs/map.md
 * The frames themselves are in c/map_frames.c. */
#include "map.h"

#define ModeFlags     W16(0x053B)      /* bit 1: a second kind of game (probably) */
#define JustDone      W16(0x1C8D)      /* the level that was just finished, 0 = none */
#define ButtonTime    W16(0x1C47)

static void next_mode(u16 frame) { cpu.a = frame; cpu.x = 0x00B4; leave_to(0x808003); }

/* A maker from a table of the ROM. It is C as well, and is entered through its address. */
static void make(u16 maker) { ASSUME(maker >= 0x8000); original(B4(maker), RTS); }

/* $B4807B: ScreenNumber: low byte which screen * 2, high byte which bear */
static void load_screen(void)
{
    begin_screen();
    W16(0xB4) = (take_palette(0xCF) | 0x3000) + 0x01C0;
    BearNumber = ScreenNumber;
    ScreenNumber &= 0x00FF;
    u16 record = ScreenRecord = rom16(0xB4F638 + ScreenNumber);
    load_palette(rom16(B4(record + 4)), 0, 0x20);
    load_tiles(rom16(B4(record)));
    load_registers(rom16(B4(record + 2)));
    u8 texts = rom8(B4(record + 10));
    if (texts != 0) {
        Tmp20 = Tmp1E = 0;
        unpack_texts(texts);
        original(0xB7802A, RTL);            /* ... and group 15 behind them */
    }
    make(rom16(B4(record + 6)));
    ScreenWait = 0x70;
    ButtonTime = 0xFFF0;
    send_four_palettes();
    cpu.a = 0x0200;
    original(0x808024, RTL);            /* the picture comes on */
    ScreenFlags &= ~1;
    next_mode(rom16(B4(rom16(0xB4F638 + ScreenNumber) + 8)));
}
NATIVE(0xB4807B, load_screen, LEAVE, A | X) { load_screen(); }

/* $B4B087: the area MapArea; 0 = the whole map */
static void load_map(void)
{
    enum { WHOLE_MAP_MUSIC = 0xB4B175, AREA_RECORDS = 0xB4CFB9 };
    begin_screen();
    W16(0x044A) = GameFlags & 0x8000;
    if (!W16(0x044A)) {
        cpu.a = MapArea == 0 ? rom8(WHOLE_MAP_MUSIC + WholeMapPart) : MapArea == 8 ? 0x12 : 0x11;
        original(0xB28009, RTL);        /* music */
    }
    if (MapArea == 0) W16(0x06E0) = W16(0x06E2) = 1;
    AreaRecord = rom16(AREA_RECORDS + MapArea * 2);
    AreaPaths = rom16(B4(AreaRecord + 8));
    load_palette(rom16(B4(AreaRecord + 4)), 0, 0x20);
    load_tiles(rom16(B4(AreaRecord)));
    load_registers(rom16(B4(AreaRecord + 2)));
    ButtonTime = 0xFFF0;
    ScreenFlags = 0;
    ScreenWait = 1;
    KongWasX = KongWasY = 0;
    place_kongs();
    if (JustDone != 0 && (ModeFlags & 2)) original(0x80802A, RTL);
    ChoiceTexts = take_palette(0x0A) | 0x2000;
    W16(0x1C5B) = take_palette(0x9B) | 0x2000;
    original(0x808081, RTL);
    Tmp20 = Tmp1E = 0;
    unpack_texts(0x0E);
    original(0xB7802A, RTL);            /* ... and group 15 behind them */
    make(rom16(0xB4BBE5 + MapArea * 2));
    if (MapFlags & 0x4800) hide_kongs();
    if (!(MapFlags2 & 0x1000)) prepare_marks();
    cpu.a = 0x0200;
    original(0x808024, RTL);
    send_four_palettes();
    next_mode(0xB179);
}
NATIVE(0xB4B087, load_map, LEAVE, A | X) { ASSUME(MapArea <= 8 && WholeMapPart < 4); load_map(); }
