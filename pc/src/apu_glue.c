/* The sound side: the game's own SPC700 driver running on LakeSnes's SPC700 + S-DSP (pc/3rd/lakesnes).
 *
 * Timing follows Mesen2's: the SPC runs 32040 * 32 cycles a second (half-cycles counted at 32040 * 64 against
 * the 21477270 Hz master clock, from power-on), and whenever the CPU touches an APU port the SPC is caught up
 * to exactly the cycle Mesen2's would be at: by master clock m it has run K(m) = ceil((floor(m*r) - 1) / 2)
 * cycles, r = 32040*64/21477270. LakeSnes runs whole instructions, so the SPC runs as a coroutine (its own
 * stack) and stops at that cycle even mid-instruction, through LakeSnes's per-cycle hook. A CPU write lands
 * at once, or one SPC cycle later when it falls in the second half of the SPC's cycle (Mesen2's rule).
 * The SPC is also caught up when line 225 begins, to the clock of the line's start (Mesen2's end-of-frame catch-up; apu_sync_line), and whenever
 * the frontend takes audio.
 * Save states need the SPC between instructions: apu_glue_state lets it finish the current one first.
 *
 * The DSP writes 32 kHz stereo into a 1024-frame ring; the frontend drains the new samples once per video
 * frame (apu_take_samples). */
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "apu.h"
#include "statehandler.h"
#include "dsp.h"
#include "cpu.h"
#include "snes.h"

/* ---- THIS GAME'S PART (a sister game has another sound program: its own value, 0 = no split of tune and effects) ----
 * Where the game's sound program notes, voice by voice, that an effect has the voice (see apu_set_volumes below): game_port.h says it. */
#include "game_port.h"
#ifndef GAME_APU_EFFECT_FLAGS
#define GAME_APU_EFFECT_FLAGS GAME_SPC_EFFECT_FLAGS
#endif
/* ---- end of this game's part ---- */

static LakeHost host;
static Apu *apu;
static uint16_t ring_read;          /* next DSP ring frame the frontend hasn't taken */

static const double RATIO = (double)(32040 * 64) / 21477270;   /* SPC half-cycles per master clock */
static uint64_t spc_done;           /* SPC cycles run since power-on */
static uint64_t spc_target;         /* the coroutine runs until spc_done reaches this */
static uint8_t pend_val[4], pend_mask;   /* CPU writes the SPC sees one cycle late */
static uint64_t pend_at;
static int boundary_stop, at_boundary;

/* ---- the coroutine ----------------------------------------------------------------------------------- */
#ifdef _WIN32
#include <windows.h>
static LPVOID main_fiber, spc_fiber;
static void co_to_spc(void) { main_fiber = GetCurrentFiber(); SwitchToFiber(spc_fiber); }   /* the caller may be a fiber too (umihara/pc) */
static void co_to_main(void) { SwitchToFiber(main_fiber); }
static void WINAPI fiber_entry(LPVOID unused);
static void co_start(void)
{
    if (!main_fiber) { main_fiber = ConvertThreadToFiber(NULL); if (!main_fiber) main_fiber = GetCurrentFiber(); }
    if (spc_fiber) DeleteFiber(spc_fiber);
    spc_fiber = CreateFiber(256 * 1024, fiber_entry, NULL);
}
#define FIBER_ENTRY static void WINAPI fiber_entry(LPVOID unused)
#else
#include <ucontext.h>
static ucontext_t main_ctx, spc_ctx;
static char *spc_stack;
static void co_to_spc(void) { swapcontext(&main_ctx, &spc_ctx); }
static void co_to_main(void) { swapcontext(&spc_ctx, &main_ctx); }
static void fiber_entry(void);
static void co_start(void)
{
    enum { STACK = 256 * 1024 };
    if (!spc_stack) spc_stack = malloc(STACK);
    getcontext(&spc_ctx);
    spc_ctx.uc_stack.ss_sp = spc_stack;
    spc_ctx.uc_stack.ss_size = STACK;
    spc_ctx.uc_link = NULL;
    makecontext(&spc_ctx, fiber_entry, 0);
}
#define FIBER_ENTRY static void fiber_entry(void)
#endif

FIBER_ENTRY
{
    for (;;) {
        if (boundary_stop) {                    /* between instructions: the state is all in Apu */
            boundary_stop = 0;
            at_boundary = 1;
            co_to_main();
            at_boundary = 0;
            continue;
        }
        spc_runOpcode(apu->spc);
    }
}

/* ---- for the test of the two volumes: one side silent at its source ----
 * An independent truth for "effects 0" and "music 0". Whose note a voice plays is asked here not of the flags but of the sound program's channel, which is in X when it writes to KON
 * (0-7 a song's, 8-15 an effect's: docs/sound.md, "Two volumes"); the voices of the other side get the volume registers 0 from the moment the chip keys them on. So the sound that
 * comes out is the chip's own of one side, echo and all, without any of the arithmetic of dsp.c's split. Nothing of this runs in a play. */
static int silent_side = -1;                            /* -1 off, 0 the tune's voices, 1 the effects' */
static uint8_t note_side[8], voice_side[8], delay_before[8], real_volume[8][2], volume_written[8][2];
static void silence(int v)
{
    for (int side = 0; side < 2; side++) apu->dsp->ram[v << 4 | side] = voice_side[v] == silent_side ? 0 : real_volume[v][side];
}
static unsigned witness[2][2], witness_odd;             /* front: [the channel's side][the flag's side] */
static void tell_witness(void)
{
    printf("WITNESS notes %u: a song's %u, an effect's %u; flag and channel disagree in %u; the channel is not the voice's in %u\n", witness[0][0] + witness[0][1] + witness[1][0] + witness[1][1],
           witness[0][0] + witness[0][1], witness[1][0] + witness[1][1], witness[0][1] + witness[1][0], witness_odd);
}
static void watched_write(void *mem, uint16_t adr, uint8_t val)
{
    if (adr == 0xF3 && apu->dspAdr == 0x4C) for (int v = 0; v < 8; v++) if (val >> v & 1) {
        note_side[v] = apu->spc->x >= 8;
        /* front: the two witnesses side by side at every note: the flag the split goes by, and the channel in X. <GAME>_SILENT_SIDE=-1 counts only */
        witness[note_side[v]][apu->ram[(uint16_t)(apu->dsp->split.effectFlags + v)] != 0]++;
        if (apu->spc->x > 15 || (apu->spc->x & 7) != v) witness_odd++;
    }
    apu_spcWrite(mem, adr, val);
    if (adr == 0xF3 && apu->dspAdr < 0x80 && (apu->dspAdr & 15) < 2) { real_volume[apu->dspAdr >> 4][apu->dspAdr & 15] = val; volume_written[apu->dspAdr >> 4][apu->dspAdr & 15] = 1; silence(apu->dspAdr >> 4); }
}
static void watch_notes(void)
{
    for (int v = 0; v < 8; v++) {
        uint8_t delay = apu->dsp->channel[v].startDelay;
        if (delay == 5 && delay_before[v] != 5) { voice_side[v] = note_side[v]; silence(v); }
        delay_before[v] = delay;
    }
}
/* front (dkc3): the sound program must not see the silence: this game's reads the volumes back (seen: with the tune's voices silent a level loaded one picture sooner,
 * probably the tune's fading out, which was over at once). What it reads is what it wrote. */
static uint8_t watched_read(void *mem, uint16_t adr)
{
    uint8_t v = apu_spcRead(mem, adr), reg = apu->dspAdr & 0x7F;      /* the read itself always: it is a cycle of the sound CPU */
    return adr == 0xF3 && (reg & 15) < 2 && volume_written[reg >> 4][reg & 15] ? real_volume[reg >> 4][reg & 15] : v;
}
void apu_silence_at_source(int side) { silent_side = side; apu->spc->write = watched_write; apu->spc->read = watched_read; atexit(tell_witness); }

/* before every SPC cycle (LakeSnes's apu_cycle) */
static void cycle_hook(Apu *a)
{
    (void)a;
    if (silent_side >= 0) watch_notes();
    while (spc_done >= spc_target) co_to_main();
    if (pend_mask && spc_done >= pend_at) {
        for (int p = 0; p < 4; p++) if (pend_mask & (1 << p)) apu->inPorts[p] = pend_val[p];
        pend_mask = 0;
    }
    spc_done++;
}

static uint64_t cycles_by(uint64_t m)
{
    int64_t t = (int64_t)(m * RATIO) - 1;
    return t <= 0 ? 0 : (uint64_t)(t + 1) / 2;
}

/* the sound CPU runs until it is where Mesen2's is at master clock m */
static void catch_up(uint64_t m)
{
    uint64_t k = cycles_by(m);
    if (k > spc_done) { spc_target = k; co_to_spc(); }
}

void apu_sync(void) { catch_up(mclk); }

/* The frame's end (timing.c, line 225, parity): Mesen2 catches its sound CPU up when the beam enters line 225, to the clock of the line's start, in the middle of
 * the CPU's instruction. Nothing in the game depends on it. It is the one moment of a frame at which both sound CPUs stand at a known clock without the game
 * having touched a port: there the comparison looks (main.c APU_LOG in frontend_vblank, which timing.c calls next; tools/lua/apu_log.lua). So it has to be the
 * line's start here, too, and not the end of the CPU's cycle that crossed it (dkc1's finding; measured on this ROM: docs/runtime.md). */
void apu_sync_line(void) { catch_up(snes.line_start <= mclk ? snes.line_start : mclk); }

void apu_glue_init(void)
{
    if (!apu) apu = apu_init(&host);
    apu_reset(apu);
    apu->dsp->split.effectFlags = GAME_APU_EFFECT_FLAGS;
    apu->dsp->ram[0x7C] = 0;            /* ENDX: undefined at power-on; LakeSnes says $FF, Mesen (zeroed) $00 */
    apu->dsp->ram[0x6C] = 0;            /* FLG: the chip starts with $E0 (dsp->flg) and works with that; Mesen's register reads $00 until it is written */
    /* reset as Mesen2's: no BRK-like sequence, just the vector read (2 cycles), then the IPL ROM runs */
    apu_cycle_hook = NULL;
    apu->spc->resetWanted = false;
    apu->spc->sp = 0xFF;
    uint8_t lo = apu_spcRead(apu, 0xFFFE), hi = apu_spcRead(apu, 0xFFFF);
    apu->spc->pc = lo | hi << 8;
    apu_cycle_hook = cycle_hook;
    spc_done = 2;
    spc_target = 0;
    pend_mask = 0;
    boundary_stop = at_boundary = 0;
    ring_read = 0;
    co_start();
}

/* debug, env APU_PORTS=<video frame>: from then on every write to a port, and every read that gives something new */
static void port_log(char what, int p, uint8_t v)
{
    static long from = -2; static uint8_t last[4];
    if (from == -2) from = getenv("APU_PORTS") ? atol(getenv("APU_PORTS")) : -1;
    if (from < 0 || (long)snes.frame < from) return;
    if (what == 'R' && last[p] == v) return;
    if (what == 'R') last[p] = v;
    printf("AP %c%d %02X frame %lu clock %llu pc %06X spc %04X\n", what, p, v, (unsigned long)snes.frame, (unsigned long long)mclk, (unsigned)g_pc, apu->spc->pc);
}
uint8_t apu_port_read(int p) { apu_sync(); p &= 3; port_log('R', p, apu->outPorts[p]); return apu->outPorts[p]; }
uint8_t apu_port_peek(int p) { return apu->outPorts[p & 3]; }       /* what it says now, without letting it go on */

void apu_port_write(int p, uint8_t v)
{
    apu_sync();
    p &= 3;
    port_log('W', p, v);
    /* Mesen2: a write in the second half of the SPC's current cycle is seen a cycle later */
    if (mclk * RATIO - 2.0 * spc_done <= 1) apu->inPorts[p] = v;
    else {
        if (pend_mask & (1 << p)) apu->inPorts[p] = pend_val[p];
        pend_val[p] = v;
        pend_mask |= 1 << p;
        pend_at = spc_done + 1;
    }
}

/* Volumes for the tune and the effects, 0 to 1; both 1 = every sample as the chip makes it. The game's sound program has 16 channels for 8 voices and
 * notes in one byte for each voice (GAME_SPC_EFFECT_FLAGS + voice, game_port.h) whether an effect has it; the chip looks there when a voice is keyed on
 * (pc/3rd/lakesnes/dsp.c, "the tune and the effects apart"). Why that byte says for certain whose note it is: docs/sound.md, "Two volumes". */
void apu_set_volumes(double tune, double effects) { apu->dsp->split.tune = tune; apu->dsp->split.effects = effects; }
void apu_set_effect_flags(uint16_t address) { apu->dsp->split.effectFlags = address; }       /* for a test: eight bytes that are never 0 make every note an effect's */

/* Copy the DSP output produced since the last call (up to max stereo frames); returns the frame count. */
int apu_take_samples(int16_t *out, int max)
{
    apu_sync();
    uint16_t end = apu->dsp->sampleOffset & 0x3FF;
    int n = 0;
    while (ring_read != end && n < max) {
        out[n * 2] = apu->dsp->sampleBuffer[ring_read * 2];
        out[n * 2 + 1] = apu->dsp->sampleBuffer[ring_read * 2 + 1];
        ring_read = (ring_read + 1) & 0x3FF;
        n++;
    }
    return n;
}

/* save states (savestate.c): the APU between instructions, and where its clock stands */
void apu_glue_state(StateHandler *sh)
{
    if (sh->saving && !at_boundary) {           /* finish the instruction in flight */
        uint64_t keep = spc_target;
        boundary_stop = 1;
        spc_target = UINT64_MAX;
        co_to_spc();
        spc_target = keep;
    }
    apu_handleState(apu, sh);
    sh_handleLongLongs(sh, &spc_done, &pend_at, NULL);
    sh_handleBytes(sh, &pend_mask, &pend_val[0], &pend_val[1], &pend_val[2], &pend_val[3], NULL);
    if (!sh->saving) {
        dsp_splitClear(apu->dsp);
        ring_read = apu->dsp->sampleOffset & 0x3FF;   /* drop audio from before the load */
        spc_target = spc_done;
        boundary_stop = at_boundary = 0;
        co_start();                             /* the coroutine restarts between instructions */
    }
}

/* verification (main.c APU_LOG): the SPC's RAM and the DSP registers */
const uint8_t *apu_debug_ram(void) { return apu->ram; }
const uint8_t *apu_debug_dsp(void) { return apu->dsp->ram; }
uint8_t *apu_debug_ram_w(void) { return apu->ram; }                 /* constructed cases of the comparison only (main.c APU_POKE) */
void apu_debug_dsp_write(uint8_t adr, uint8_t val) { dsp_write(apu->dsp, adr, val); }
