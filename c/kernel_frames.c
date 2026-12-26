/* The machinery around a frame: the NMI, the frame routines it jumps to, and the ends of a frame, where the game sleeps. docs/kernel.md, "A frame".
 * None of these returns. GO: ends where the game goes on: jump_to() another place of the kernel, jump_far() the mode's routine, wait_at() the `wai` in which it
 * sleeps until the next NMI. IRQ: ends in the frame routine, or back in the logic that was interrupted.
 * The registers at the end are part of what is compared: the next routine finds them as they are here. */
#include "game.h"
#include "kernel.h"

#define NmiCall          W16(0x0052)            /* what an NMI calls that comes while a frame's logic is still running; bank in $54 */
#define NmiCallBank      W16(0x0054)
#define NmiCounter       W16(0x005A)            /* counts every NMI; the light that flickers looks at its low byte */
#define ScreenTime       W16(0x00F4)            /* frames since the mode began, 32 bits */
#define ScreenTimeHigh   W16(0x00F6)
#define TimeToFade       W16(0x051D)            /* in a play with a time limit: after so many frames the flash begins (elsewhere: EnemiesToBeat) */
#define TimeToEnd        W16(0x053D)            /* ... and once it stands still, after so many the picture fades */
#define FlashAsked       W16(0x1D89)            /* run_fade() begins the white flash (c/boot.c) */
#define BrightnessAndFade W16(0x04EC)
enum { LOGIC_RUNS = 0x832B, SHOW_BRIGHTNESS = 0x808337, FRAME_STACK = 0x01FF, FLAG2_TIME_IS_OVER = 0x2000 };
enum { FRAME_TIMED = 0x808348, SET_MODE = 0x8083C3, END_FRAME = 0x808384, END_FRAME_SAME_SPRITES = 0x808387, SET_FRAME_ROUTINE = 0x80839D, WAIT = 0x80839A, WAIT_AFTER_CHANGE = 0x8083C0 };

/* Where the game goes on. The C returns right after one of these. */
static void jump_far(u32 place) { cpu.k = place >> 16; g_pc = place; }
static void jump_to(u32 place)  { g_pc = (u32)cpu.k << 16 | (place & 0xFFFF); }          /* in the bank that runs: $80, or its mirror $00 from the reset to the first NMI */
static void wait_at(u32 wai)    { jump_to(wai); }
/* The program around the game (pc/src/native.c) is told two things at the moments at which the translated code tells them: a frame's logic is over (`last`: the last
 * instruction before the `wai`), and $4E/$50 has just been set (the tests' LEVEL puts another mode there). */
void native_frame_over(u32 last);
void native_mode_is_set(void);

/* ---- the NMI ---- */

/* $80CA45, $80CA49: the vector leads here once a picture. The registers are kept for the case that a frame's logic was interrupted, the picture goes off
 * for what the frame sends to it, and the frame routine follows. */
static void nmi(void)
{
    cpu.k = 0x80;
    cpu.m = cpu.xf = 0;
    push16(cpu.d); push16(cpu.a); push16(cpu.x); push16(cpu.y);
    cpu.d = 0;
    cpu.dec = 0;
    regr8(0x4210);                              /* answers the NMI */
    reg8(0x2100, 0x8F);
    cpu.a = ++NmiCounter;
    set_nz(cpu.a);
    jump_far(0x800000 | FrameRoutine);
}
NATIVE(0x80CA45, nmi, IRQ, A | X | Y | C | Z | N | V) { nmi(); }

/* $80832B: the frame routine while a frame's logic is at work (every frame routine sets it first): the logic has taken longer than a picture. The
 * picture stays as it is (NmiCall: its brightness again, on some screens also its colours), and the logic goes on where it was: the game's lag. */
static void nmi_while_logic_runs(void)
{
    u32 call = (u32)W8(0x0054) << 16 | NmiCall;
    ASSUME(call == SHOW_BRIGHTNESS || call == 0xB394FF || call == 0xB4C685);    /* the only three that are ever written there (eight places) */
    original_from(call, RTL, 0x808332);
    cpu.y = pull16(); cpu.x = pull16(); cpu.a = pull16(); cpu.d = pull16();
    set_p(pull8());
    u16 at = pull16();
    jump_far((u32)pull8() << 16 | at);
}
NATIVE(0x80832B, nmi_while_logic_runs, IRQ, A | X | Y | C | Z | N | V) { nmi_while_logic_runs(); }

/* ---- the frame routines: what the NMI jumps to when the frame before is over ---- */

/* Every frame begins with an empty stack: nothing of the frame before is ever returned to. */
static void begin_frame(void)
{
    cpu.s = FRAME_STACK;
    FrameRoutine = cpu.a = LOGIC_RUNS;
    FrameCount++;
    set_nz(FrameCount);
}
static void run_mode(void) { jump_far((u32)W8(0x0050) << 16 | ModeRoutine); }

/* $808348: a frame of a level, or of a screen that counts the play time; the fade stands still */
static void frame_timed(void)
{
    cpu.db = cpu.k;
    begin_frame();
    PlayTime0++;
    set_nz(PlayTime0);
    if (PlayTime0 == 0) {
        PlayTime1++;
        set_nz(PlayTime1);
        if (PlayTime1 == 0) { PlayTime1 = 0xFFFF; set_nz(0xFFFF); }             /* the longest time there is: the upper word stays */
    }
    run_mode();
}
NATIVE(0x808348, frame_timed, GO, 0) { frame_timed(); }

/* The carry as the fade leaves it, from its last comparison. The mode's routine begins with it. */
static bool carry_of_fade(void)
{
    u8 step = FadeStep, wanted = step & 0x7F, count = FadeCount + 1;
    if (step == 0) return cpu.c;
    if (step & 0x80 || wanted != count) return wanted >= count;
    return 15 >= (u8)(Brightness + 1);
}
/* $808344: the same with the fade: most levels */
static void frame_timed_with_fade(void)
{
    bool carry = carry_of_fade(), flash = FlashAsked != 0;
    run_fade();
    if (!flash) { cpu.a = 0; set_nz(0); cpu.c = carry; }        /* else what the flash (c/boot.c) leaves */
    jump_to(FRAME_TIMED);
}
NATIVE(0x808344, frame_timed_with_fade, GO, 0) { frame_timed_with_fade(); }

/* $808362: nothing but the frame itself */
NATIVE(0x808362, frame_plain, GO, 0) { begin_frame(); run_mode(); }

/* $808370: also counts how long the screen has been there */
static void frame_of_screen(void)
{
    begin_frame();
    ScreenTime++;
    set_nz(ScreenTime);
    if (ScreenTime == 0) { ScreenTimeHigh++; set_nz(ScreenTimeHigh); }
    run_mode();
}
NATIVE(0x808370, frame_of_screen, GO, 0) { frame_of_screen(); }

/* $8083CC: a play with a time limit (seen in the ending with the cast, replay end_cast): after TimeToFade frames the white flash is asked for and the time begins
 * again; when the flash has begun and set FLAG2_TIME_IS_OVER ($80882A, c/boot.c), everything stands still, and after TimeToEnd frames the picture fades. */
static void frame_with_time_limit(void)
{
    cpu.s = FRAME_STACK;
    FrameRoutine = LOGIC_RUNS;
    cpu.v = GameFlags2 >> 14 & 1;               /* `bit` */
    cpu.a = ScreenTime;
    if (GameFlags2 & FLAG2_TIME_IS_OVER) {
        GameFlags |= FLAG_PAUSED;
        cpu.c = ScreenTime >= TimeToEnd;
        if (cpu.c) {
            cpu.a = BrightnessAndFade & 0xFF00;
            if (cpu.a == 0) { cpu.a = 0x810F; set_brightness(0x810F); }         /* unless it is fading already */
        }
    } else {
        cpu.c = ScreenTime >= TimeToFade;
        if (cpu.c) { FlashAsked = cpu.a = 1; ScreenTime = 0; }
    }
    FrameCount++;
    ScreenTime++;
    set_nz(ScreenTime);
    run_mode();
}
NATIVE(0x8083CC, frame_with_time_limit, GO, 0) { frame_with_time_limit(); }

/* ---- the ends of a frame ---- */

/* $808384 (others: $808006): the mode stays */
static void end_frame(void)
{
    prepare_oam_dma();
    cpu.a = 0x0400; set_nz(cpu.a);              /* its last value */
    jump_to(END_FRAME_SAME_SPRITES);
}
NATIVE(0x808384, end_frame, GO, 0) { end_frame(); }

/* the last instructions of both ends: the NMI and the console's reading of the pads are switched on, the logic is over */
static void sleep_until_nmi(u32 last, u32 wai)
{
    reg8(0x4200, 0x81);
    cpu.a = (cpu.a & 0xFF00) | 0x81; cpu.n = 1; cpu.z = 0; cpu.m = 1;
    native_frame_over(last);
    reg8(0x4016, 0);
    wait_at(wai);
}
/* $808387: the same without the DMA for the sprites */
static void end_frame_same_sprites(void)
{
    cpu.db = cpu.k;
    FrameRoutine = cpu.a = NextFrameRoutine;
    regr8(0x4210);
    sleep_until_nmi(0x808397, WAIT);
}
NATIVE(0x808387, end_frame_same_sprites, GO, 0) { end_frame_same_sprites(); }

/* $8083C3 (others: $808003): from the next frame on another mode */
static void set_mode(u16 routine, u16 bank)
{
    cpu.db = cpu.k;
    set_nz((u16)(cpu.k << 8));                  /* from pulling the bank: its sign */
    ModeRoutine = routine;
    W16(0x0050) = bank;
    native_mode_is_set();
    jump_to(END_FRAME);
}
NATIVE(0x8083C3, set_mode, GO, 0) { set_mode(cpu.a, cpu.x); }

/* $80839D (others: $80803C): another frame routine, mostly together with another mode, which the caller has set. Reading $4210 forgets
 * an NMI that has come already (probably from a long load before it), so that the next frame begins with a new blank. */
static void set_frame_routine(u16 routine)
{
    FrameRoutine = NextFrameRoutine = routine;
    native_mode_is_set();
    NmiCall = SHOW_BRIGHTNESS & 0xFFFF;
    NmiCallBank = cpu.a = SHOW_BRIGHTNESS >> 16;
    regr8(0x4211);
    regr8(0x4210);
    while (regr8(0x4210) & 0x80) ;
    sleep_until_nmi(0x8083BD, WAIT_AFTER_CHANGE);
}
NATIVE(0x80839D, set_frame_routine, GO, 0) { set_frame_routine(cpu.a); }

/* $808003, $808006, $80803C: for callers in other banks */
NATIVE(0x808003, enter_set_mode, GO, 0)          { jump_to(SET_MODE); }
NATIVE(0x808006, enter_end_frame, GO, 0)         { jump_to(END_FRAME); }
NATIVE(0x80803C, enter_set_frame_routine, GO, 0) { jump_to(SET_FRAME_ROUTINE); }
