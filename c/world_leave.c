/* A level is left: where to, and what is kept or forgotten. $BBA211-$BBA3D5. docs/world.md */
#include "world.h"
#include "scene.h"

#define LeaveReason      W16(0x195B)   /* 0 = done, 1, 2, ... = through this exit, $80 | n = again, at entrance n; $FFFE, $FFFF below */
#define LIFE_LOST        0xFFFF
#define TO_THE_MAP       0xFFFE
/* The level's exits, from its header: level at $0785 + 2 * (n - 1), entrance in the byte behind it. The original reads them by `lda $0786,x` ($BBA2E5) and `lda $0785,x`
 * ($BBA2F3), X = 2 * (n - 1), 16 bits wide, and keeps the low byte. With a reason the game does not make (invented: $95FF) the address is one where nothing answers; the
 * original then gets the last byte on the bus, the operand's upper one, $07 (the instructions are BD 86 07 and BD 85 07). So the bus is set to that before each read, and
 * both bytes are read, in the original's order (docs/runtime.md, "open bus"; found by kongs). */
static u8 exit_byte(u32 operand, u16 exit)
{
    u32 at = 0xBB0000 + operand + (u16)((exit - 1) * 2);    /* goes on into the next bank */
    snes.open_bus = operand >> 8;
    u8 low = mem8(at);
    mem8(at + 1);
    return low;
}
#define Entrance         W16(0x05B7)
#define KongInFront      W16(0x05B5)
#define FoundLetters     W16(0x05D7)
#define Lives            W16(0x05D5)
#define ScreenNumber     W16(0x05E3)
#define MapPlace         W16(0x05E7)
#define MapFlags         W16(0x05FB)
#define Bananas          W16(0x05D3)
#define CounterShown     W16(0x18CB)
#define CounterGoal      W16(0x18CD)
#define BananasOutside   W16(0x18F1)   /* bit 15: count on from here when the bonus level is over */
#define Companion        W16(0x007A)
#define Mount            W16(0x007C)
#define MountType        W16(0x007E)
/* where a room's exit leads back to: */
#define ExitTaken        W16(0x04EA)
#define LevelOutside     W16(0x04E6)
#define EntranceOutside  W16(0x04E8)
enum { CHECKPOINT = 0x05BB /* 7 words: entrance, level, ..., time */, LAST_LEVEL = 0x23 };

/* the kernel's $808003: this routine is the next mode */
static void go_to(u8 bank, u16 routine) { cpu.a = routine; cpu.x = bank; leave_to(0x808003); }
static void load_a_level(void)          { go_to(0x80, 0x8493); }
static void go_to_map_or_screen(u16 routine)
{
    FrameRoutine = NextFrameRoutine = 0x8362;
    go_to(0xB4, routine);
}

static void forget_checkpoint(void) { for (int i = 0; i < 14; i += 2) W16(CHECKPOINT + i) = 0; }
static void leave_animals(void)     { MountType = Mount = Companion = 0; }

/* $BBA26D */
static void life_is_lost(void)
{
    Entrance = FoundLetters = 0;
    if (Lives & 0x8000) {                                   /* that was the last one */
        forget_checkpoint();
        ScreenNumber = 6;
        go_to_map_or_screen(0x8000);
        return;
    }
    if (TwoPlayerMode == 1) KongInFront ^= 1;
    else if (TwoPlayerMode != 0) MapFlags |= 0x2000;
    leave_animals();
    go_to_map_or_screen(0x8009);
}

/* $BBA3A3: the last level is done: the game is saved (probably) and an ending comes, another one for two players by turns. Not if bit 14 of $061D was set before. */
static void last_level_is_done(void)
{
    W16(0x0655) |= 2;
    bool again = W16(0x061D) & 0x4000;
    W16(0x061D) |= 0x4000;
    original(0x80802A, RTL);
    ModeRoutine = !again && TwoPlayerMode == 2 ? 0x8084 : 0x8051;
    W16(0x0050) = cpu.x = 0x0080;
    cpu.a = 0x8348;
    leave_to(0x80803C);
}

/* $BBA32A. Bug of the original (probably): the ridden animal ($7C) stays, and the time for uploads ($80) is cleared in its place. */
static void level_is_done(void)
{
    FoundLetters = Entrance = 0;
    forget_checkpoint();
    MountType = UploadLimit = Companion = 0;
    if (LevelNumber == LAST_LEVEL) { last_level_is_done(); return; }
    MapPlace |= 0x8000;                                     /* tells the map */
    go_to_map_or_screen(0x8009);
}

/* $BBAD9E: the upper three bits of 512 words, for the way back (probably what has been taken in the level) */
static void keep_things(void) { for (int i = 0x3FE; i >= 0; i -= 2) W16(0x2500 + i) = W16(0x6180 + i) & 0xE000; }

/* $BBA2C8 */
static void leave_through_exit(void)
{
    if (LeaveReason == 0) { level_is_done(); return; }
    W16(0x0539) = W16(0x0536);                              /* the clock, three bytes */
    W16(0x0538) = W16(0x0535);
    keep_things();
    u16 exit = ExitTaken = LeaveReason;
    EntranceOutside = exit_byte(0x0786, exit);
    LevelOutside = LevelNumber;
    LevelNumber = exit_byte(0x0785, exit);
    Entrance = 0;
    if (exit < 4) { go_to(0xB2, 0x9578); return; }
    if (exit >= 0x80) { Entrance = exit & 0x7F; LevelNumber = LevelOutside; }
    load_a_level();
}

/* $BBA36C: back to where the exit was */
static void leave_room(void)
{
    if (ExitTaken == 5) { level_is_done(); return; }
    GameFlags |= 0x0080;
    if (BananasOutside & 0x8000) Bananas = CounterShown = CounterGoal = BananasOutside & 0x7FFF;
    LevelNumber = LevelOutside;
    Entrance = EntranceOutside;
    ExitTaken = 0;
    load_a_level();
}

/* $BBA211 */
void leave_by_reason(void)
{
    cpu.db = 0xBB;
    if (GameFlags & 0x8000) { go_to(0x80, 0x803F); return; }        /* a demonstration ends: the next one */
    read_level_header(Entrance << 8 | Entrance >> 8 | LevelNumber, LEVEL_HEADER);
    if (LeaveReason == LIFE_LOST) life_is_lost();
    else if (LeaveReason == TO_THE_MAP) {
        Entrance = FoundLetters = 0;
        leave_animals();
        go_to_map_or_screen(0x8009);
    } else if ((LevelKind & 7) == 2 || (LevelKind & 7) == 6) leave_room();
    else leave_through_exit();
}
NATIVE(0xBBA211, leave_by_reason, LEAVE, A | X) { leave_by_reason(); }
