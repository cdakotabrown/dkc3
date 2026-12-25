/* The kernel's part around the start of the console and of a game, $8080C4-$808769 as far as c/kernel.c does not have it. docs/boot.md
 * Not in C, because they wait for the next frame or go on in the mode's routine: the frame routines $808344, $808362, $808370, $8083CC, the ends of a
 * frame $808384, $80839D, $8083C3, and the inner part of the NMI $80832B. */
#include "game.h"
#include "kernel.h"
#include "object.h"
#include "engine_spawn.h"
#include "world.h"
#include "sound.h"
#include "boot.h"
#include "screens.h"

#define NmiCall          W16(0x0052)            /* what an NMI in the middle of a frame's logic calls; bank in $54 */
#define NmiCallBank      W16(0x0054)
#define TitlePart        W16(0x00BA)            /* which of the screens before the game: c/sound_intro.c */
#define Kong1Object      W16(0x0501)
#define ModeFlags        W16(0x053B)
#define TextList         W16(0x0541)
#define KongInFront      W16(0x05B5)
#define Entrance         W16(0x05B7)
#define SavedEntrance    W16(0x05BB)
#define SavedLevel       W16(0x05BD)
#define ScreenNumber     W16(0x05E3)
#define BoatFlags        W16(0x0611)
#define BoothFlags       W16(0x0613)
#define Language         W16(0x06D6)

enum { SHOW_BRIGHTNESS = 0x808337, FRAME_PLAIN = 0x8370, MODE_TITLE = 0xB284D6, MODE_LEVEL = 0xB38076 };

/* ---- the picture chip ---- */

/* $808337: what an NMI calls while a frame's logic is still running */
static void show_brightness(void) { reg8(0x2100, Brightness); }
NATIVE(0x808337, show_brightness, RTL, 0) { show_brightness(); cpu.a = (cpu.a & 0xFF00) | Brightness; cpu.m = 0; }

/* $8081C5: every register to 0, then those that want something else; the picture is off */
void reset_registers(void)
{
    enum { PPU = 0x2101, PPU_COUNT = 0x34, MATHS = 0x4202, MATHS_COUNT = 11, DMA = 0x4300, DMA_CHANNELS = 8, DMA_LAST = 10 };
    static const struct { u16 reg; u8 value; } start[] = {
        { 0x2100, 0x8F }, { 0x2115, 0x80 }, { 0x211A, 0x80 }, { 0x420D, 0x01 }, { 0x2131, 0 }, { 0x2133, 0 }, { 0x4200, 0 }, { 0x4201, 0xFF }, { 0x2132, 0xE0 }, { 0x2130, 0x30 }, { 0x2106, 0 },
        { 0x210D, 0 }, { 0x210D, 0 }, { 0x210F, 0 }, { 0x210F, 0 }, { 0x2111, 0 }, { 0x2111, 0 },                               /* layers: x = 0 */
        { 0x210E, 0xFF }, { 0x210E, 0xFF }, { 0x2110, 0xFF }, { 0x2110, 0xFF }, { 0x2112, 0xFF }, { 0x2112, 0xFF },             /* y = -1: a picture's first line is not shown */
    };
    for (u16 i = 0; i < PPU_COUNT; i++) { reg8(PPU + i, 0); reg8(PPU + i, 0); }     /* twice: some take two bytes */
    for (u16 i = 0; i < MATHS_COUNT; i++) reg8(MATHS + i, 0);
    for (unsigned i = 0; i < sizeof start / sizeof *start; i++) reg8(start[i].reg, start[i].value);
    for (int i = DMA_LAST; i >= 0; i--)
        for (u16 channel = 0; channel < DMA_CHANNELS; channel++) reg8(DMA + channel * 16 + i, 0);
}
static void after_reset_registers(void) { cpu.a = (cpu.a & 0xFF00) | 0xFF; cpu.x = 0xFFFF; cpu.y &= 0xFF; cpu.m = cpu.xf = 0; }
NATIVE(0x8081C5, reset_registers, RTS, 0) { reset_registers(); after_reset_registers(); }
NATIVE(0x808258, reset_registers_far, RTL, 0) { reset_registers(); after_reset_registers(); }

/* $80825E: all of VRAM = the word at $80825C (0) */
void clear_vram(void)
{
    enum { ZEROS = 0x825C, FIXED_WORDS = 0x1809 };
    reg16(0x2116, 0);
    reg16(0x4302, ZEROS); reg16(0x4308, ZEROS);
    reg16(0x4305, 0);                           /* 0 = 65536 bytes */
    reg16(0x4300, FIXED_WORDS);
    reg8(0x4304, 0x80);
    reg8(0x420B, 1);
}
NATIVE(0x80825E, clear_vram, RTS, 0) { clear_vram(); cpu.a = 0x1801; cpu.m = 0; }
NATIVE(0x808282, clear_vram_far, RTL, 0) { clear_vram(); cpu.a = 0x1801; cpu.m = 0; }

/* ---- memory ---- */

/* $808C77: everything but $00-$1F and $06A3-$06D7 (the mark of a start, StartFlags, the bag of numbers). It runs with its stack at $1F, so that the stack
 * page can be cleared, too, and goes back by a jump: the caller's address stays in $1A-$1C, a return address of its own in $1D-$1F. */
static void clear_most_memory(u32 caller)
{
    clear_memory(0x0020, 0x7E, 0x0683);
    clear_memory(0x06D8, 0x7E, 0xF928);
    clear_memory(0x0000, 0x7F, 0);
    W16(0x1A) = caller; W8(0x1C) = caller >> 16;
    W16(0x1D) = 0x8CA8; W8(0x1F) = 0x80;
}
NATIVE(0x808C77, clear_most_memory, RTL, 0)
{
    ASSUME(cpu.s == 0x01FF - 3);                /* its one caller ($8082FB) has just emptied the stack. From anywhere else it would not come back to its
                                                   caller's stack, and what follows is not this routine's any more */
    clear_most_memory((u16)(W16(cpu.s + 1) + 1) | (u32)W8(cpu.s + 3) << 16);
    cpu.s = 0x01FF - 3;                         /* it leaves with the stack at $01FF */
    cpu.x = 0x01FF; cpu.y = 0;
}

/* ---- the start ---- */

enum { MARK = 0x06A3, MARK_SIZE = 8, MARK_STARTED = 0x808D, MARK_CAUGHT = 0x8095 };      /* 8 bytes in memory; the two values are in the kernel's bank */
static bool memory_has_mark(u32 mark)
{
    for (int i = 0; i < MARK_SIZE; i += 2) if (W16(MARK + i) != rom16(mark + i)) return false;
    return true;
}

/* From $8082EC: a game from the beginning without a reset (two jumps lead here, $80B711 and $B49D38; neither was seen running). */
static void restart(u8 program_bank)
{
    screen_off();
    reset_registers();
    clear_most_memory((u32)program_bank << 16 | 0x82FF);
    W16(0x04C8) = 0;
    ModeFlags = 0x4000;
    BagMask = 15;
    refill_bag();
    W16(0x01FE) = 0x8310;                       /* the stack page was cleared; this is the return address of the call before */
    TitlePart = 0;
    ModeRoutine = MODE_TITLE & 0xFFFF;
    W16(0x0050) = MODE_TITLE >> 16;
    cpu.a = FRAME_PLAIN; cpu.x = MODE_TITLE & 0xFFFF; cpu.y = MODE_TITLE >> 16;
    cpu.d = 0; cpu.s = 0x01FF;
    leave_to((u32)program_bank << 16 | 0x803C);
}
NATIVE(0x8082EC, restart, LEAVE, A) { restart(cpu.k); }

/* The three ways the start can end in a message that stays for ever (`stp` at $8080C3): $0F and $10 something in memory started the game, $10 also: the
 * battery memory does not keep what is written; $11 a console of the other television system. The message itself is not in C: the original's code from
 * $808191 on never returns. */
static void stop_with_message(u16 number)
{
    cpu.y = number; cpu.m = cpu.xf = 0;
    original(0x808191, RTS);
}

/* Is there code in memory that jumps to the game's start? `jmp $80C4`, `jmp ($xxxx)` through a pointer to it, or 32 bytes that count up from $60 */
static bool start_is_called_from_memory(u32 data_bank)
{
    for (int at = 0x1FFD; at >= 0; at--) {
        u8 opcode = mem8(data_bank + at);
        if (opcode == 0x4C) {
            if (mem16(data_bank + at + 1) == 0x80C4) return true;
        } else if (opcode == 0x6C) {
            u16 pointer = mem16(data_bank + at + 1);
            if ((pointer >= 0x8000 || pointer < 0x2000) && mem16(data_bank + pointer) == 0x80C4) return true;
        } else if (opcode == 0x60) {
            int i = 0;
            while (i < 0x20 && mem8(data_bank + at + i) == 0x60 + i) i++;
            if (i == 0x20) return true;
        }
    }
    return false;
}

/* The battery memory's first word must keep a number. */
static bool battery_memory_works(void)
{
    u16 number = SRAM16(0) + 1;
    SRAM16(0) = number;
    if (SRAM16(0) != number) return false;
    SRAM16(0) = number - 1;
    return true;
}

/* $8080C4: the reset vector. direct_page, stack, emulation: the processor's registers as the reset left them (0, $01FF, emulation mode).
 * It runs in bank $00, since the vector has no bank; the first NMI's jump goes to bank $80. */
static void start_console(u16 direct_page, u16 stack, bool emulation, u8 program_bank)
{
    const u32 data = (u32)cpu.db << 16;
    bool caught;

    cpu.i = 1;
    reg8(0x2100, 0x80);
    reg8(0x4200, 0x01);
    reg8(0x420D, 0x01);                         /* fast ROM */
    reg8(0x420C, 0);
    cpu.e = 0; cpu.m = cpu.xf = 0;
    if ((u16)(direct_page - 1 + emulation) != 0) { stop_with_message(0x10); return; }

    /* started by a call (its return address is on the stack), or by code in memory: a copier or a cheat device */
    caught = mem16(data + 0xFFFF + stack) == 0x80C3 || start_is_called_from_memory(data);
    if (!caught) {
        if (!battery_memory_works()) { stop_with_message(0x10); return; }
        u8 status = regr8(0x213F);
        regr8(0x2140);                          /* the original reads a word */
        if (status & 0x10) { stop_with_message(0x11); return; }
        cpu.db = program_bank;
        if (memory_has_mark(MARK_CAUGHT)) { stop_with_message(0x10); return; }
    } else {
        cpu.db = program_bank;
        if (!memory_has_mark(MARK_STARTED)) {   /* caught at the first start: memory and battery memory get the mark, and with it no later start works */
            int there = 0;
            for (int i = MARK_SIZE - 2; i >= 0; i -= 2) {
                u16 word = rom16(MARK_CAUGHT + i);
                W16(MARK + i) = word;
                if (SRAM16(i) == word) there++;
                SRAM16(i) = word;
            }
            stop_with_message(there == MARK_SIZE / 2 ? 0x10 : 0x0F);
            return;
        }
    }
    SRAM16(0) = 0;
    reset_registers();
    clear_vram();

    bool was_running = memory_has_mark(MARK_STARTED);
    for (u32 a = 0; a < 0x20000; a++) W8(a) = 0;
    StartFlags = was_running;
    for (int i = 0; i < MARK_SIZE; i += 2) W16(MARK + i) = rom16(MARK_STARTED + i);
    Random0 = Random1 = 0x3127;
    init_sound();
    cpu.db = program_bank;
    original(0x80BBA6, RTS);                    /* the saved games (area menu) */
    StartFlags &= ~4;
    u8 language = SRAM16(8) & 0xFF;
    Language = language >= 3 ? 0 : language;
    cpu.a = Language;
    leave_to(program_bank << 16 | 0x82EC);      /* restart() follows */
}
NATIVE(0x8080C4, start_console, LEAVE, A) { start_console(cpu.d, cpu.s, cpu.e, cpu.k); }

/* ---- a new game, a level ---- */

/* $808411: the game's course from the beginning */
void new_game(void)
{
    for (u16 a = 0x05AF; a <= 0x06A2; a++) W8(a) = 0;
    SavedEntrance = SavedLevel = 0;
    Entrance = 0;
    W16(0x06A1) = ModeFlags;
    LevelNumber = StartLevel = 0x25;
    KongInFront = 0;
    GameFlags = GameFlags2 = 0;
    PlayTime0 = PlayTime1 = 0;
    cpu.a = 0; cpu.x = 0x06A2; cpu.y = 0;
    original(0x80912F, RTS);                    /* area menu */
    W16(0x0630) = 0x0959;
    W16(0x0615) |= 0x000C;
    W16(0x0625) |= 0x0010;
    W16(0x061B) |= 0x0080;
    W16(0x0621) |= 0x0020;
    BoatFlags = 0x0400;
    BoothFlags = 0x0004;
    original(0xB4800C, RTL);                    /* OpenAllPlaces (area scene) */
    DemoMode = 0;
    DemosLeft = 4;
    DemoPos = 2;
    DemoTime = 0;
    TextList = 0x1D93;
    W16(0x0543) = 0;
}
NATIVE(0x808411, new_game, RTL, 0) { new_game(); }

/* $808493: the mode that loads the level LevelNumber. The level's own mode follows: its frame is $B38076 with the two programs of the level's record. */
static void load_level_mode(void)
{
    NmiCall = SHOW_BRIGHTNESS & 0xFFFF;
    NmiCallBank = SHOW_BRIGHTNESS >> 16;
    load_level();
    set_brightness(0x0200);
    W8(0x0058) = W8(0x0773);                    /* LogicProgram and UploadProgram: their low bytes */
    W8(0x0056) = W8(0x0771);
    ModeRoutine = MODE_LEVEL & 0xFFFF;
    W16(0x0050) = MODE_LEVEL >> 16;
    leave_to(0x808006);
}
NATIVE(0x808493, load_level_mode, LEAVE, 0) { load_level_mode(); cpu.db = 0x80; cpu.a = MODE_LEVEL & 0xFFFF; cpu.x = MODE_LEVEL >> 16; }

/* $808669: the Kong of a screen of the map's places (a bear's hut and the like): the table at $80C679 has 8 bytes for each screen, the word at +2 is the
 * spawn number and in its upper bits how it gets its place for tiles. He becomes the active Kong. */
/* the state of what was made last; when nothing was made, NewObject is no object, and the original reads bank 0 wherever that leads */
static u16 new_state(void) { return mem16((u16)(NewObject + 0x38)); }
void spawn_screen_kong(void)
{
    enum { SCREENS = 0x80C679, WITH_FLAGS = 0x8000, NO_SLOT = 0x4000, THREE_SLOTS = 0x2000 };
    UploadLimit = 0x1300;
    ASSUME(ScreenNumber < 54);                  /* the table has 54 records, $80C679-$80C828; the names follow it */
    u16 how = rom16(SCREENS + 2 + (u16)(ScreenNumber * 8)), number = how & 0x1FFF;
    if (!(how & WITH_FLAGS)) spawn(number);
    else if (how & THREE_SLOTS) spawn_with_slots(number, 3);
    else if (how & NO_SLOT) spawn_no_slot(number);
    else spawn_hidden(number);
    KongInFront = 0;
    ActiveKong = NewObject;
    AnimKong = NewObject == Kong1Object ? 0x1480 : 0x14D2;
    if (new_state() & 0x8000) load_picture_set(-new_state());    /* a negative state: the set of pictures it needs */
}
NATIVE(0x808669, spawn_screen_kong, RTL, 0) { spawn_screen_kong(); if (new_state() & 0x8000) cpu.db = 0x80; }

/* ---- development leftovers ---- */

/* $808DFA: records the pad for a demonstration (DemoMode other than 0 and 1; nothing sets that): a new pair of pad and time for each change. The pairs
 * go to $FE8406, where the cartridge has ROM, so only the place in the recording moves on. Stops after $1000 bytes. */
static void record_demo_pad(void)
{
    enum { RECORDING = 0xFE8406, RECORDING_SIZE = 0x1000 };
    if (DemoPos >= RECORDING_SIZE) return;
    u16 held = regr8(0x4218);
    held |= regr8(0x4219) << 8;
    if (held != rom16(RECORDING + DemoPos)) DemoPos += 4;
}
NATIVE(0x808DFA, record_demo_pad, RTS, 0) { record_demo_pad(); }

/* $8084C7 (others call $808039): A = the level frame's two programs (low byte $58, high byte $56); the level's mode from the next frame on */
static void begin_level_mode(u16 programs)
{
    W8(0x0058) = programs;
    W8(0x0056) = programs >> 8;
    cpu.a = MODE_LEVEL & 0xFFFF; cpu.x = MODE_LEVEL >> 16;
    leave_to(0x808003);
}
NATIVE(0x8084C7, begin_level_mode, LEAVE, A | X) { begin_level_mode(cpu.a); }

/* ---- the white flash that ends a play with a time limit ---- */

/* The rows of colours that begin_flash() copies are where the game keeps them: the table $FD3201 has their addresses from $FD341B on, and they
 * lie in $7E in the same order from $317E on. A number that is none gives any place, also the stack (seen: number $43BE, row at $01E6), where
 * the original finds its own return addresses. Asked by begin_flash() and by whoever runs the fade with `$1D89` set: the kernel's run_fade() goes
 * into the original's $808550, not into this C. */
bool flash_rows_in_reach(void)
{
    for (u16 slot = 0x0E; slot >= 2; slot -= 2)
        if ((u16)(rom16(0xFD3201 + (u16)(W16(0x073C + slot) * 2)) - 0x341B + 0x317E) < 0x317E) return false;
    return true;
}

/* $80865A: 15 colours from [$46] to [TextAt]; the first one of the row becomes 0 */
static void copy_colour_row(void)
{
    /* both pointers are read anew for each colour, as the original does: they lie in memory that the copy itself could reach */
    for (u16 i = 0x1E; ; i -= 2) {
        u32 from = (u32)W8(0x48) << 16 | W16(0x46), to = (u32)W8(0x44) << 16 | W16(0x42);
        u16 colour = i != 0 ? mem16(from + i) : 0;
        bus_write(to + i, colour); bus_write(to + i + 1, colour >> 8);
        if (i == 0) break;
    }
}
NATIVE(0x80865A, copy_colour_row, RTS, X) { copy_colour_row(); }

/* $808550: run_fade() calls it when $1D89 is set (the frame routine $8083CC sets it when the time is over, docs/boot.md). Effects are heard again and
 * one is played, the game stands still (GameFlags $40), object $26E is made, the name of the screen (table $80C679, 8 bytes for each screen: the
 * word at +0 is the address of a text that ends with 0) goes to $7EFFE0, and two sets of colours are made ready that the frames after it mix
 * ($8086C9, not in C): all 256 of the picture begin as white ($7E2F80, target $1D8D), and the seven rows of sprite colours in use ($073E-$074A:
 * their numbers; table $FD3201) are kept at $7E2EA0-$7E2F7F, the last two of them ($7E2F40, $7E2F60) replaced by the row of number $100.
 * ScreenNumber is counted on: the next call takes the next screen's name. */
static void begin_flash(void)
{
    enum { SCREENS = 0x80C679, ROWS = 0xFD3201, NAME = 0x7EFFE0, WHITE = 0x7FFF };
    SoundOff = 0;
    play_effect_if_free(0x0778);
    reg8(0x2132, 0xE0);
    DmaAndHdma &= 0x1E01;
    GameFlags |= 0x0040;
    W16(0x1D89) = 0;
    W16(0x1D8B) = 0x8025;                       /* how far the picture's colours still are from their own; $8086C9 counts it down by 1 */
    W16(0x1D8F) = 0x8078;                       /* the same for the two rows, down by 3 */
    spawn_two_slots(0x026E);
    u16 o = NewObject;
    ASSUME(o < 0x1F00);                         /* an object's block, or what NewObject held before if none was free */
    OBJ_ATTR(o) = (OBJ_ATTR(o) & ~ATTR_PALETTE) | 0x0C00;
    if (LevelNumber == 0x11) OBJ_Y(o) += 0x10;
    OBJ_5E(o) = 0xFFFF;

    ASSUME(ScreenNumber < 54);                  /* the table's 54 records, as in spawn_screen_kong() */
    u16 text = rom16(SCREENS + (u16)(ScreenNumber * 8)), i = 0;
    u8 letter;
    do {
        ASSUME((u16)(text + i) >= 0x8000);      /* the names lie in the ROM of the kernel's bank. Below it are memory that this routine and the stack
                                                   are writing, registers, and places where nothing answers: the C cannot read those as the original does */
        letter = mem8(0x800000 + (u16)(text + i));
        W16(NAME + i) = letter;                 /* a word each time: one byte more than the text is cleared */
        i++;
    } while (letter != 0);
    ScreenNumber++;

    W16(0x1D8D) = WHITE;
    for (int at = 0x1FE; at >= 0; at -= 2) W16(0x7E2F80 + at) = WHITE;
    W16(0x1D91) = 0;
    W16(0x42) = 0x2F60; W16(0x44) = 0x7E;       /* TextAt, TextBank: used as a plain pointer here */
    W16(0x48) = 0x7E;
    for (u16 slot = 0x0E; slot >= 2; slot -= 2) {
        W16(0x46) = rom16(ROWS + (u16)(W16(0x073C + slot) * 2)) - 0x341B + 0x317E;      /* where that row lies in $7E */
        ASSUME(W16(0x46) >= 0x317E);            /* the table's addresses begin at $FD341B, and the rows are kept in $7E in the same order from $317E on:
                                                   never the low memory that this routine and the stack are using */
        copy_colour_row();
        W16(0x42) -= 0x20;
    }
    W16(0x48) = 0xFD;
    W16(0x46) = rom16(ROWS + 0x200) - 2;
    W16(0x42) = 0x2F40;
    copy_colour_row();
    W16(0x46) = rom16(ROWS + 0x200) - 2;
    W16(0x42) = 0x2F60;
    copy_colour_row();
    GameFlags2 |= 0x4000;                       /* send_palette() ($8087F9) then sets the screen up once ($80882A) */
}
NATIVE(0x808550, begin_flash, RTL, 0) { begin_flash(); }

/* $808769: the end of a play with a time limit (GameFlags2 bit $2000, docs/boot.md): the picture is drawn while it fades; when it is black, the mode $80B2C8
 * follows with the frame routine $808362. */
static void fade_timed_play(void)
{
    begin_sprites();
    draw_level_sprites();
    hide_unused_sprites();
    ASSUME(W16(0x1D89) == 0 || flash_rows_in_reach());          /* then run_fade() goes on in the original's begin_flash ($808550) */
    run_fade();
    if (Brightness != 0 || FadeStep != 0 || FadeCount != 0) return;
    GameFlags2 &= ~0x2000;
    W16(0x00F4) = 0;
    W16(0x05BB) = 0;                            /* SavedEntrance */
    W16(0x05BD) = 0;                            /* SavedLevel */
    ModeRoutine = 0xB2C8;
    W16(0x0050) = 0x80;
    cpu.a = 0x8362;
    leave_to(0x80803C);
}
NATIVE(0x808769, fade_timed_play, RTL, 0) { fade_timed_play(); }

/* $8086C9 (others call $80804E): one frame of the white flash that begin_flash() started, called by the level's frame while it stands still
 * (GameFlags2 bits $7000). Two counters run down, $1D8B by one and $1D8F by three a frame; both begin above $8000 and become 0 when they fall below it.
 * The 255 colours kept at $7E2D80 are mixed with the colour $1D8D and the fifteen at $7E2F40 with the colour $1D91, by 32 parts at first and by the
 * counter's low bits once it is below $8020; the results lie at $7E2F80 and $7E3140. Then the object NewObject (the Kong that begin_flash made) runs
 * once, as in the objects' loop, and its end is fade_timed_play(): the original pushes the routine's address over its own return address and "returns"
 * into it, with the objects' way out ($04F5) set to $808769, whose `rtl` is the one that goes back to the caller. */
static void run_down(u16 counter, int step)
{
    if (W16(counter) == 0) return;
    W16(counter) -= step;
    if (!(W16(counter) & 0x8000)) W16(counter) = 0;
}
static u16 parts_of(u16 counter) { return (counter < 0x8020 ? counter : 0x8020) & 0x3F; }
static void mix_into(u16 from, u16 to, u16 parts, u16 colour, u16 last)
{
    W16(0x42) = from; W16(0x44) = 0x7E;         /* TextAt, TextBank: a plain pointer here */
    W16(0x1C) = 0x7E; W16(0x1A) = to;
    cpu.a = parts; cpu.x = colour; cpu.y = last;
    original(0xBBC80F, RTL);                    /* mix_with_color() of the area items */
}
static void run_flash(void)
{
    run_down(0x1D8B, 1);
    run_down(0x1D8F, 3);
    mix_into(0x2D80, 0x2F80, parts_of(W16(0x1D8B)), W16(0x1D8D), 0x01FE);
    mix_into(0x2F40, 0x3140, parts_of(W16(0x1D8F)), W16(0x1D91), 0x001E);
    W16(0x7E2F80) = 0;
    ObjectReturnBank = 0x0080;
    ObjectReturn = 0x8769;
    u16 o = NewObject;
    /* Asked: a block of the objects (it is read through whatever data bank the caller has), with the routine of its type and a state that this
     * type has: the routine jumps through a list by the state, and past the list's end anything runs. */
    ASSUME(is_object(o) && screen_object_is_sane(o));
    CurObject = o;
    W8(cpu.s) = W8(o + 5); W8(cpu.s - 1) = W8(o + 3); W8(cpu.s - 2) = W8(o + 2);        /* what the pushes leave below the stack */
    cpu.db = W8(o + 4);
    Constants = W16(o + 6);
    cpu.a = cpu.x = (u16)(OBJ_STATE(o) & 0xFF) << 1;
    cpu.y = o;
    set_nz(cpu.a); cpu.c = 0;
    original((u32)W8(o + 5) << 16 | (u16)(OBJ_ROUTINE(o) + 1), OBJ);
    fade_timed_play();
}
NATIVE(0x8086C9, run_flash, RTL, 0) { run_flash(); }

/* $80882A: once, in the first vblank of the flash. The play ends when the fade is over (GameFlags2 bit $2000). In the levels $0F and $11 the main
 * screen gets the layers 1, 2, 3 and the objects; elsewhere the second window is set for all layers and the objects, with a list for each line of the
 * screen (48 lines 1 to 0, 112 lines $40 to $BF, one line 1 to 0: only the middle is open; channel 7, to $2128/$2129). Then twelve pieces of tiles
 * from $FC2F40-$FC301F go to the objects' tiles at $1E80-$1FFF. */
static void setup_flash_screen(void)
{
    enum { LIST = 0x7EA15A, TILE_BANK = 0xFC };
    GameFlags2 |= 0x2000;
    if (LevelNumber == 0x0F || LevelNumber == 0x11) reg16(0x212C, 0x0017);
    else {
        reg16(0x2123, 0xCCCC);
        reg16(0x2124, 0xCCCC);
        reg16(0x2125, 0x0000);
        reg16(0x212E, 0x1F1F);
        W16(LIST) = 0x0030; W16(LIST + 1) = 0x0001;             /* words that overlap, as the original stores them */
        W16(LIST + 3) = 0x0070; W16(LIST + 4) = 0xBF40;
        W16(LIST + 6) = 0x0001; W16(LIST + 7) = 0x0001;
        reg16(0x4370, 0x2801);
        reg16(0x4372, LIST & 0xFFFF);
        reg8(0x4374, 0x7E);
        reg8(0x4377, 0x7E);
        DmaAndHdma |= 0x8000;
    }
    static const struct { u16 to, from, size; } pieces[12] = {
        { 0x1E80, 0x3000, 0x20 }, { 0x1E90, 0x3000, 0x20 }, { 0x1F80, 0x3000, 0x20 }, { 0x1F90, 0x3000, 0x20 }, { 0x1EA0, 0x2F40, 0x60 }, { 0x1ED0, 0x2F80, 0x60 },
        { 0x1FA0, 0x2FE0, 0x20 }, { 0x1FB0, 0x2FC0, 0x20 }, { 0x1FC0, 0x2FC0, 0x20 }, { 0x1FD0, 0x2FC0, 0x20 }, { 0x1FF0, 0x2FC0, 0x20 }, { 0x1FE0, 0x2FA0, 0x20 },
    };
    for (int i = 0; i < 12; i++) {
        reg16(0x2116, pieces[i].to);
        copy_to_vram(pieces[i].from, TILE_BANK, pieces[i].size);
    }
}
NATIVE(0x80882A, setup_flash_screen, RTS, 0) { setup_flash_screen(); }

/* $8087F9: what send_palette() ($808799) does while $1D8B is set: all 256 colours from $7E2F80 go to the picture chip, and before the first time
 * the screen is set up. */
void send_flash_palette(void)
{
    if (GameFlags2 & 0x4000) {
        GameFlags2 &= ~0x4000;
        setup_flash_screen();
    }
    reg16(0x4300, 0x2200);
    reg16(0x4305, 0x0200);
    reg16(0x4302, 0x2F80);
    reg8(0x4304, 0x7E);
    reg8(0x2121, 0x00);
    reg8(0x420B, 0x01);
}
NATIVE(0x8087F9, send_flash_palette, RTL, 0) { send_flash_palette(); }
