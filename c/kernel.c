/* The kernel, $808000-$8090F3: random numbers, fades, pads and pause, copies to the picture chip. docs/kernel.md
 * $808003-$80808C are only jumps to the routines, for callers in other banks. */
#include "game.h"
#include "kernel.h"

/* ---- random numbers ---- */

/* $808C60: a 32-bit shift register; the result is its new first word */
u16 next_random(void)
{
    u16 r0 = Random0, r1 = Random1;
    u16 shifted = r1 << 1 | r0 >> 15;
    u16 middle = r0 >> 8 | r1 << 8;             /* the original reads a word at $03: across both */
    Tmp1C = r0;
    Tmp1A = shifted;
    Random0 = middle ^ shifted;
    Random1 = r0;
    return Random0;
}
NATIVE(0x808C60, next_random, RTL, A | X | Y | C | N | Z) { bool top = Random1 >> 15; cpu.a = next_random(); set_nz(cpu.a); cpu.c = top; }       /* X and Y stay */

/* $808EA8: numbers 0..BagMask at $06AF, one byte each; bit 7 is set when a number has been drawn */
#define BAG 0x06AF
enum { DRAWN = 0x80 };
void refill_bag(void)
{
    ASSUME(BagMask <= 0x1F);                    /* the start sets 15, an object of a bonus level ($BBD085) 31; BagMask itself lies behind the 32 bytes */
    BagLeft = BagMask;
    for (int i = BagMask; i >= 0; i--) W8(BAG + i) = i;
}
NATIVE(0x808EA8, refill_bag, RTS, Y) { refill_bag(); }

/* $808EBE: draws until it meets a number that is still there. With the last one the bag is filled again. */
u16 draw_from_bag(bool *was_last)
{
    bool some_left = false;
    for (int i = 0; i <= BagMask; i++) some_left |= !(W8(BAG + i) & DRAWN);
    ASSUME(some_left && (BagMask & (BagMask + 1)) == 0 && BagMask <= 0x1F);     /* else the original never ends */
    u16 at;
    do at = BAG + (next_random() & BagMask); while (W8(at) & DRAWN);
    u16 number = W8(at);
    W8(at) |= DRAWN;
    *was_last = (s16)--BagLeft < 0;
    if (*was_last) refill_bag();
    return number;
}
NATIVE(0x808EBE, draw_from_bag, RTS, A | C) { bool last; cpu.a = draw_from_bag(&last); cpu.c = last; }

/* ---- brightness ---- */

/* $808501: brightness (low byte) and fade (high byte: FadeStep is cleared first, then the word is written over both) */
void set_brightness(u16 brightness_and_fade)
{
    Brightness = brightness_and_fade & 0xFF;
    FadeStep = brightness_and_fade >> 8;
    FadeCount = 0;                              /* the original's stz is 16 bits wide */
}
NATIVE(0x808501, set_brightness, RTL, A | X) { set_brightness(cpu.a); }

/* $808508: once per frame. Going up it stops at 15, going down at 0. Then what follows when $1D89 asks for it (not in C: the picture for a game left alone, probably). */
void run_fade(void)
{
    u8 step = FadeStep;
    if (step != 0 && ++FadeCount == (step & 0x7F)) {
        FadeCount = 0;
        if (step & 0x80) {
            Brightness--;
            if (Brightness == 0 || (Brightness & 0x80)) { FadeStep = 0; Brightness = 0; }
        } else {
            Brightness++;
            if (Brightness > 15) { Brightness = 15; FadeStep = 0; }
        }
    }
    if (W16(0x1D89) != 0) original(0x808550, RTL);
}
NATIVE(0x808508, run_fade, RTL, 0) { run_fade(); }

/* ---- sprites ---- */

/* $808992: sprites from OamPos to the end of the buffer go below the picture (y = $F0) */
void hide_unused_sprites(void)
{
    ASSUME(OamPos >= OAM_BUFFER && OamPos <= OAM_BUFFER_END && OamPos % 4 == 0);     /* all who write sprites start at $0200 and add 4 */
    for (u16 p = OamPos; p != OAM_BUFFER_END; p += 4) W16(p) = 0xF0FF;
}
NATIVE(0x808992, hide_unused_sprites, RTS, C) { hide_unused_sprites(); cpu.db = cpu.k; cpu.c = 1; }        /* carry: from the comparison that ends the loop */
NATIVE(0x80898C, hide_unused_sprites_far, RTL, C) { hide_unused_sprites(); cpu.c = 1; }

/* $808C43: DMA channel 0 is made ready to send the buffer to OAM; the NMI starts it */
void prepare_oam_dma(void)
{
    reg16(0x4302, OAM_BUFFER);
    reg16(0x4308, OAM_BUFFER);
    reg16(0x4305, 0x0220);
    reg16(0x4300, 0x0400);
    reg8(0x4304, 0);
}
NATIVE(0x808C43, prepare_oam_dma, RTS, 0) { prepare_oam_dma(); }

/* ---- copies ---- */

/* $8087E0: size bytes from ROM or WRAM to VRAM at the address set before */
void copy_to_vram(u16 source, u8 bank, u16 size)
{
    reg16(0x4302, source);
    reg16(0x4305, size);
    reg16(0x4300, 0x1801);
    reg8(0x4304, bank);
    reg8(0x420B, 1);
}
NATIVE(0x8087E0, copy_to_vram, RTL, 0)
{
    ASSUME((cpu.x & 0x40) || cpu.a >= 0x8000);  /* from ROM or a buffer in $7E/$7F, never from the registers or the stack of bank 0 */
    ASSUME((cpu.x & 0x7E) == 0x7E || (cpu.y != 0 && cpu.a + cpu.y <= 0x10000));     /* ... and never round the end of a ROM bank */
    ASSUME((cpu.x & 0xFF) != 0x7E || (cpu.a >= 0x200 && cpu.y != 0 && cpu.a + cpu.y <= 0x10000));     /* ... and never over the stack */
    copy_to_vram(cpu.a, cpu.x, cpu.y); cpu.x &= 0xFF; cpu.y &= 0xFF;
}

/* $808CEC: fills memory with zeros by a DMA that reads VRAM address 0 again and again without moving on. Returns the word that was there, which it puts back. */
u16 clear_memory(u16 address, u8 bank, u16 size)
{
    reg16(0x4305, size);
    reg16(0x4302, address);
    reg8(0x4304, bank);
    reg8(0x4301, 0x39);
    reg8(0x4300, 0x80);
    reg8(0x2115, 0x80);
    reg16(0x2116, 0);
    u16 kept = regr8(0x2139);
    kept |= regr8(0x213A) << 8;
    reg16(0x2116, 0);
    reg16(0x2118, 0);
    reg16(0x2116, 0);
    reg8(0x420B, 1);
    reg16(0x2116, 0);
    reg16(0x2118, kept);
    return kept;
}
NATIVE(0x808CEC, clear_memory, RTL, X | Y)
{
    ASSUME((cpu.y & 0xFF) == 0x7F || (cpu.a != 0 && cpu.x + cpu.a <= 0x10000 && (cpu.x > cpu.s + 3 || cpu.x + cpu.a <= cpu.s - 8)));     /* never over the stack that is in use */
    cpu.x = clear_memory(cpu.x, cpu.y, cpu.a); cpu.y = 0;
}

/* $808CB0: memory for a new screen: $C6-$F9, $06D8-$1D9A, $7E2D80-$7FFFFF */
void clear_for_new_screen(void)
{
    W16(0x044A) = 0;
    clear_memory(0x00C6, 0x7E, 0x0034);
    clear_memory(0x06D8, 0x7E, 0x16C3);
    clear_memory(0x2D80, 0x7E, 0xD280);
    clear_memory(0x0000, 0x7F, 0);
}
NATIVE(0x808CB0, clear_for_new_screen, RTL, 0) { clear_for_new_screen(); }

/* $808D2B: tiles of 4 bits per pixel in VRAM: planes 2 and 3 of each row are put together in plane 2 (probably: makes one colour out of a picture) */
void merge_upper_planes(u16 first_tile, u16 count)
{
    u16 at = first_tile * 16 + 8;               /* in words; the upper planes are the second half of a tile */
    do {
        for (int row = 0; row < 8; row++, at++) {
            reg16(0x2116, at);
            u8 low = regr8(0x2139), high = regr8(0x213A);
            reg16(0x2116, at);
            reg8(0x2118, low | high);
        }
        at += 8;
    } while (--count != 0);
    Tmp1A = 0;
}
NATIVE(0x808D2B, merge_upper_planes, RTL, 0) { ASSUME(cpu.x != 0 && cpu.x < 0x800); merge_upper_planes(cpu.a, cpu.x); }

/* $808799: one palette (15 colours) from the queue to CGRAM. While $1D8B is set, the whole of the darkened palette goes there instead (not in C). */
#define PALETTE_QUEUE 0x06FC                    /* 16 entries: address, bank, first colour */
void send_palette(void)
{
    if (W16(0x1D8B) != 0) { original(0x8087F9, RTL); return; }
    if (PaletteTaken == PaletteAdded) return;
    ASSUME(PaletteTaken < 16);                  /* counts modulo 16 */
    u16 entry = PALETTE_QUEUE + PaletteTaken * 4;
    PaletteTaken = (PaletteTaken + 1) & 15;
    ASSUME((W8(entry + 2) & 0x40) || W16(entry) >= 0x8000 || (W16(entry) >= 0x0200 && W16(entry) <= 0x1FE2));     /* colours lie in ROM, in $7E/$7F or in low memory ($057B in level 36); never the registers or the stack */
    reg16(0x4300, 0x2200);
    reg16(0x4305, 0x001E);
    reg16(0x4302, W16(entry));
    reg8(0x4304, W8(entry + 2));
    reg8(0x2121, W8(entry + 3));
    reg8(0x420B, 1);
}
NATIVE(0x808799, send_palette, RTL, 0) { send_palette(); }

/* $8087D5: all of them */
void send_all_palettes(void)
{
    ASSUME(PaletteTaken < 16 && PaletteAdded < 16);
    do send_palette(); while (PaletteTaken != PaletteAdded);
}
NATIVE(0x8087D5, send_all_palettes, RTL, 0) { send_all_palettes(); }

/* ---- angles ---- */

/* $808D5A: length and angle (1024 = a full turn) to two sides. The table at $B4FCD2 is the first quarter of a sine, 256 steps, 255 = 1.
 * Quirk: with a negative length only the side "across" of the first quarter is taken as 0; the other one is worked out as if the length had no sign. */
static u16 times(u8 factor, u16 length)         /* on the multiplier: length * factor / 256 */
{
    reg8(0x4202, factor);
    reg8(0x4203, length & 0xFF);
    reg8(0x4203, length >> 8);
    return (factor * (u32)length) >> 8;
}
void polar(u16 length, u16 angle, u16 *along, u16 *across)
{
    u8 step = angle & 0xFF;
    u16 not_negative = (s16)length < 0 ? 0 : length;
    u16 sine = 0, cosine = not_negative;
    if (step != 0) {
        sine = times(rom8(0xB4FCD2 + step), not_negative);
        cosine = times(rom8(0xB4FCD2 + (u8)-step), length);
    }
    Tmp1A = sine;
    Tmp1C = cosine;
    switch (angle >> 8 & 3) {
    case 0: *along = cosine;       *across = sine;         break;
    case 1: *along = (u16)-sine;   *across = cosine;       break;
    case 2: *along = (u16)-cosine; *across = (u16)-sine;   break;
    case 3: *along = sine;         *across = (u16)-cosine; break;
    }
}
NATIVE(0x808D5A, polar, RTL, A | X | Y) { u16 along, across; polar(cpu.a, cpu.x, &along, &across); cpu.a = along; cpu.x = across; }

/* ---- pads and pause ---- */

static u16 read_joy(int port) { u16 v = regr8(0x4218 + 2 * port); return v | regr8(0x4219 + 2 * port) << 8; }

/* $808B28: a mouse or something else that is no pad answers with bits 0-2; nothing plugged in gives 0 in the 17th bit. Tmp1A: 1 = no second pad */
void forget_missing_pads(void)
{
    Tmp1A = 0;
    bool strange = Pad1Held & PAD_NOT_A_PAD;
    if (strange) { for (int i = 0; i < 16; i++) regr8(0x4016); cpu.y = 0; }      /* Y stays as it was in all other cases: the map's cave reads it after read_pads */
    if (strange || !(regr8(0x4016) & 1)) Pad1Held = Pad1New = 0;
    strange = Pad2Held & PAD_NOT_A_PAD;
    if (strange) { for (int i = 0; i < 16; i++) regr8(0x4017); cpu.y = 0; }
    if (strange || !(regr8(0x4017) & 1)) { Pad2Held = Pad2New = 0; Tmp1A = 1; }
}
NATIVE(0x808B28, forget_missing_pads, RTS, Y) { forget_missing_pads(); }

/* $808B0B: silence in four of the sound driver's effect channels (probably) */
static void sound_request(u16 request) { cpu.a = request; original(0xB2801B, RTL); }
void pause_sounds(void)
{
    sound_request(0x072D);
    sound_request(0x062D);
    sound_request(0x052D);
    sound_request(0x042D);
}
NATIVE(0x808B0B, pause_sounds, RTS, 0) { pause_sounds(); }

/* $808B93: Select in the pause leaves a level that has been won before. In any other level it begins a hidden sequence: with L and R held all the time,
 * Select, B + Down, X + Up, Select. After it the level can be left, too. */
#define ExitStep     W16(0x1947)                /* 0 = not begun */
#define ExitButtons  W16(0x1949)                /* the part of a step that is pressed; $FFFF = a mistake was made, nothing counts any more */
#define LevelResults(level) W16(0x0632 + (level))      /* 0002 = won (probably) */
static void leave_level(void) { original(0xB8807E, RTL); W16(0x195B) = 0xFFFE; }
void pause_menu(void)
{
    if (ExitStep == 0) {
        if (!(PadNew & PAD_SELECT)) return;
        ASSUME(StartLevel < 0x100);             /* a level's number; their results lie in bytes behind $0632 */
        if (LevelResults(StartLevel) & 2) {
            u16 kind = W16(0x075C);             /* of level: 1, 3 and 6 can be left */
            if (kind == 1 || kind == 3 || kind == 6) leave_level();
            return;
        }
        ExitStep = 1;
        ExitButtons = 0;
    }
    if (ExitButtons == 0xFFFF) return;
    ASSUME(ExitStep <= 5);                      /* the list at $808C33 has five words and its end, $FFFF: with that no 16 buttons are ever pressed, so it stays at 5 */
    if ((PadHeld & (PAD_L | PAD_R)) != (PAD_L | PAD_R)) { ExitButtons = 0xFFFF; return; }
    if (PadNew == 0) return;
    u16 wanted = rom16(0x808C33 + ExitStep * 2);
    u16 pressed = PadNew & wanted;
    if (pressed == 0) { ExitButtons = 0xFFFF; return; }
    if (pressed != wanted) pressed = (pressed | ExitButtons) & PadHeld;         /* the second button of a pair may come later */
    ExitButtons = pressed & PadNew;
    if (pressed != wanted) return;
    ExitStep++;
    if (rom16(0x808C33 + ExitStep * 2) == 0xFFFF) leave_level();
}
NATIVE(0x808B93, pause_menu, RTS, 0) { pause_menu(); }

/* $808E29: the pad of a demonstration, from the recording: pairs of a time in frames and the pad's bits. A button of the real pad ends it. */
void play_demo_pad(void)
{
    bool cannot_stop = W16(0x05FD) & 0x1000;
    bool stopped = !cannot_stop && (read_joy(0) & (PAD_B | PAD_Y | PAD_START));
    if (stopped) {
        DemosLeft = 0xFFFF;
        W16(0x06A3) |= 2;
    }
    if (stopped || (s16)(DemoPos - DemoEnd) >= 0) {             /* fade out, once */
        if (!(GameFlags & 1)) set_brightness(0x810F);
        GameFlags |= 1;
        return;
    }
    Tmp1E = rom16(0xFE8406 + DemoNumber);
    Tmp20 = 0xFE;
    u32 recording = 0xFE0000 | Tmp1E;
    ASSUME(DemoPos < 0x8000);                   /* 2 at the start, counted up to DemoEnd (15 bits) */
    if (DemoTime == 0) {
        DemoPos += 4;
        DemoTime = mem16(recording + DemoPos + 2);
    }
    if ((s16)--DemoTime < 0) DemoTime = 0;
    u16 held = mem16(recording + DemoPos);
    Tmp1A = held;
    Pad1New = Pad2New = (held ^ Pad1Held) & held;
    Pad1Held = Pad2Held = held;
    cpu.y = DemoPos;                            /* read_pads passes Y on */
}
NATIVE(0x808E29, play_demo_pad, RTS, Y) { play_demo_pad(); cpu.db = cpu.k; }

/* $8089CA: once per frame. True: the game is paused, nothing else shall move. */
static bool run_pause(void)                     /* $808AE8 */
{
    if (NextFrameRoutine != 0x83CC && (PadNew & PAD_START)) {
        if (W16(0x04EC) == 0 || W16(0x04EC) >= 0x0100) return GameFlags & FLAG_PAUSED;         /* not while the picture fades */
        pause_sounds();
        W16(0x0430) &= 0xFF00;
        W16(0x0424) = 0;
        W16(0x0426) = 0;
        GameFlags &= ~FLAG_PAUSED;
        return true;                            /* ends with the next frame */
    }
    if (PlayTime0-- == 0) PlayTime1--;          /* the pause does not count */
    pause_menu();
    return GameFlags & FLAG_PAUSED;
}
static u16 swap_sides(u16 pad)                  /* left becomes right; both together become none */
{
    u16 sides = pad >> 8 & 3;
    return (pad & ~(PAD_LEFT | PAD_RIGHT)) | (sides == 1 ? PAD_LEFT : sides == 2 ? PAD_RIGHT : 0);
}
bool read_pads(void)
{
    cpu.db = 0x80;                              /* phk, plb: its own bank stays the data bank for the caller, too; the pause's sounds are written through it */
    while (regr8(0x4212) & 1) ;                 /* the console is still reading */
    if (DemoMode == 1) play_demo_pad();
    else if (DemoMode != 0) {                   /* recording: writes to where the cartridge has ROM */
        u16 now = read_joy(0);
        Pad1New = (now ^ Pad1Held) & read_joy(0);
        Pad1Held = now;
        original(0x808DFA, RTS);
    } else {
        u16 now = read_joy(0);
        Pad1New = (now ^ Pad1Held) & read_joy(0);
        Pad1Released = (now ^ Pad1Held) & Pad1Held;
        Pad1Held = now;
        now = read_joy(1);
        Pad2New = (now ^ Pad2Held) & read_joy(1);
        Pad2Released = (now ^ Pad2Held) & Pad2Held;
        Pad2Held = now;
        forget_missing_pads();
    }
    if (TwoPlayerMode == 0) {
        PadHeld = Pad1Held;
        OtherPadHeld = 0;
        PadNew = Pad1New;
        OtherPadNew = 0;
    } else {
        /* Bug: for the second player the "other" pad is the word behind his own, so it gets what is new on pad 1, and for the new buttons what was released on it */
        ASSUME(TwoPlayerMode == 1 || PlayersTurn < 2);
        u16 second = TwoPlayerMode == 1 ? WhoLeads & 2 : PlayersTurn * 2;
        PadHeld = W16(0x04CA + second);
        OtherPadHeld = W16(0x04CC + second);
        PadNew = W16(0x04CE + second);
        OtherPadNew = W16(0x04D0 + second);
    }
    if (GameFlags & FLAG_PAUSED) return run_pause();
    if (GameFlags2 & FLAG2_ASK_PAUSE) {
        GameFlags2 &= ~FLAG2_ASK_PAUSE;
        GameFlags |= FLAG_PAUSED;
        ExitStep = 0;
        pause_sounds();
        return run_pause();
    }
    if (GameFlags & FLAG_SWAP_SIDES) {
        GameFlags &= ~FLAG_SWAP_SIDES;
        PadHeld = swap_sides(PadHeld);
        PadNew = swap_sides(PadNew);
    }
    return false;
}
NATIVE(0x8089CA, read_pads, RTL, A | Y | Z) { bool paused = read_pads(); cpu.a = paused ? FLAG_PAUSED : 0; cpu.z = !paused; }
