/* The demonstrations that play when nobody presses a button: which one is next. docs/kernel.md */
#include "game.h"

#define MountType     W16(0x007E)
#define KongInFront   W16(0x05B5)
#define Entrance      W16(0x05B7)
#define StartLevel    W16(0x05B9)
#define ScreenNumber  W16(0x05E3)
#define GameProgress  W16(0x05E5)
#define MapPlace      W16(0x05E7)
#define WholeMapPart  W16(0x05EB)
#define MapFlags      W16(0x05FB)
#define MapFlags2     W16(0x05FD)
#define BoatFlags     W16(0x0611)

/* The next mode, and what the frame runs until it has begun; ends in the kernel ($80803C). X is a result only at $808003, but it is kept as the original leaves it everywhere. */
static void go_on_with(u8 bank, u16 mode, u16 frame_routine)
{
    ModeRoutine = mode;
    W16(0x0050) = bank;
    cpu.a = frame_routine;
    leave_to(0x80803C);
}

/* All have been shown: back to the start of the round */
static void round_is_over(void)
{
    u16 left = DemosLeft;                           /* $FFFF, or $FFFE: $808E88 had set it to $FFFF to end the round (never seen) */
    DemosLeft = 4;
    DemoMode = 0;
    W16(0x044A) = 0;
    if (left == 0xFFFE) { cpu.x = 0x0080; go_on_with(0x80, 0x9489, 0x8370); return; }
    W16(0x00BA) = 3;
    cpu.x = 0x84D6;
    go_on_with(0xB2, 0x84D6, 0x8370);
}

/* Not a demonstration's end but something the map asked for (MapFlags2 $1000; never seen): into level $12 with a sound or song $0563 */
static void into_level_12(void)
{
    GameFlags &= ~1;
    MapFlags2 &= ~0x1000;
    DemoMode = 0;
    LevelNumber = StartLevel = 0x12;
    Entrance = 0;
    cpu.a = 0x0563;
    original(0xB28027, RTL);
    FrameRoutine = NextFrameRoutine = 0x8348;
    cpu.a = 0x8493;
    cpu.x = 0x0080;
    leave_to(0x808003);
}

static void next_demo(void)
{
    if (MapFlags2 & 0x1000) { into_level_12(); return; }
    GameFlags |= 0x8000;
    MountType = 0;
    GameFlags &= ~1;
    DemoPos = 2;
    DemoTime = 0;
    if (--DemosLeft & 0x8000) { round_is_over(); return; }

    ASSUME(DemosLeft < 4);                          /* $808478 and round_is_over() set 4, $808E88 -1 (that ended above); it is counted down only here */
    /* $06D1: their order; the record: length of the inputs (8000 = Kong 2 leads), then the place: a level and its entrance, or FFFF, FFFE, 8xxx */
    ASSUME(W8(0x06D1 + DemosLeft) < 0x10);          /* $B28D82: one of 0-3, then three drawn from the bag of 16 numbers */
    DemoNumber = cpu.x = W8(0x06D1 + DemosLeft) * 2;
    u16 record = rom16(0xFE8406 + DemoNumber);
    W16(0x001E) = record;
    W16(0x0020) = 0x00FE;
    u16 end = rom16(0xFE0000 | record);
    KongInFront = end >> 15;
    DemoEnd = end & 0x7FFF;
    u16 place = rom16(0xFE0000 | (u16)(record + 2));
    GameFlags |= 0x4000;
    if (!(place & 0x8000)) {
        LevelNumber = place & 0xFF;
        Entrance = place >> 8;
        go_on_with(0x80, 0x8493, 0x8344);
    } else if (place == 0xFFFF) {                   /* the whole map, by boat */
        MapPlace = 2;
        GameProgress = 0;
        BoatFlags = 0x0800;
        MapFlags |= 5;
        WholeMapPart = 1;
        ScreenNumber = 0x8002;
        W16(0x05ED) = W16(0x05EF) = 0;
        go_on_with(0xB4, 0x8009, 0x8344);
    } else if (place == 0xFFFE) {                   /* a part of the map (never seen) */
        MapPlace = 3;
        GameProgress = 1;
        W16(0x0659) = W16(0x0639) = 1;
        W16(0x0657) = 0x3F;
        W16(0x065A) = 0x3F;
        go_on_with(0xB4, 0x8009, 0x8344);
    } else {                                        /* at a bear's */
        ScreenNumber = 0x040A;
        W16(0x061D) |= 0x8000;
        go_on_with(0xB4, 0x8000, 0x8344);
    }
}
NATIVE(0x808EE6, next_demo, LEAVE, A | X) { next_demo(); }
