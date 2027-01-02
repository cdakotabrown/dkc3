/* Video timing: turns master clocks (mclk) into picture and interrupt events. After snes-libble (same author). Two modes (profile.h):
 *
 * CYCLE_TIMING on (parity): the scanline scheduler. NTSC: 262 lines of 1364 master clocks, lines 1-224 visible, vblank from line 225. Within
 *   each line, at Mesen2's positions: line 0 sets up HDMA at H=12, every line loses 40 clocks to DRAM refresh at H=538 (minus the clock's phase
 *   within 8), and lines 0-224 run the next line's HDMA at H=1104. Line 240 of odd frames is 1360 clocks. At line 225 the NMI flag rises, the
 *   automatic joypad read runs, and the NMI is entered between two instructions, wherever the game's logic is.
 *
 * A DMA runs byte by byte on that clock, with HDMA in between.
 *
 * CYCLE_TIMING off (enhanced): the frame is driven by the game's own waits (op_wai): the frame's logic always completes first, then the whole
 *   picture is drawn, vblank happens, input is latched and the NMI comes at once. No lag frames, instant loads. mclk still advances, so the
 *   sound CPU keeps time. A loop that waits for something without a wai still gets frames, after 3 frames' worth of clocks. */
#include <stdio.h>
#include <stdlib.h>
#include "cpu.h"
#include "snes.h"
#include "native.h"
#include "profile.h"
#include "early.h"                    /* front: less button delay; every place below is marked `front: early.c` */

#define LINE_MCLK 1364
#define FRAME_MCLK (262 * LINE_MCLK)

uint64_t mclk, next_event = LINE_MCLK;
uint8_t nmi_count, nmi_lock, nmi_ready, irq_line, irq_ready;     /* cpu.h */
uint8_t cycle_locked;                       /* snes.h, IOR */
uint8_t interrupt_entered; uint16_t interrupt_handler; uint64_t interrupt_at;      /* bus.c, snes_interrupt: a handler was entered, where and when */
uint64_t beam_event = LINE_MCLK;            /* the scheduler's next event; next_event is this or the timer IRQ, whichever comes first */
uint64_t irq_at = UINT64_MAX;               /* the timer IRQ's next step: first its flag, 4 clocks later the CPU's IRQ line */
uint8_t irq_step, wai_over;
uint8_t timing_in_read;                     /* inside a read access: HDMA starts at the next cycle (Mesen2) */
uint8_t hdma_pending, hdma_delay;           /* 1 = set-up, 2 = a line's transfer; delay: skip one cycle start */
enum { EV_LINE, EV_HDMA_INIT, EV_REFRESH, EV_HDMA, EV_NMI_FLAG, EV_NMI };
int ev_kind = EV_LINE;                      /* what next_event is (parity; save states keep it) */
uint8_t fastrom;
uint64_t frame_target;              /* enhanced: mclk of the next vblank */
void (*frame_start_hook)(void);     /* line 0 of every frame (pclockstep's RAM pokes) */

void apu_sync(void), apu_sync_line(void);
/* Parity: Mesen2 catches the sound CPU up at the start of line 225, to the clock of the line's start, and once more when its CPU is done with what it
 * was doing there: the instruction, with the interrupt entry behind it if one is taken at its end, or one cycle of a wai (the fetch, each idle cycle).
 * A DMA belongs to its instruction. Nothing in the game can tell: it only decides how far the sound CPU has got when somebody looks at its memory.
 * The comparison (tools/pclockstep.py --apu, main.c APU_LOG in frontend_vblank) looks right behind the first one, where both sound CPUs stand at the
 * same clock (dkc1's finding); the second one decides where the sound CPU stands in a saved state (0 to 4 of its cycles, more after a DMA). */
uint8_t apu_sync_due;                       /* line 225 has begun, the second catch-up is to come (save states keep it) */
static void unit_end(void)
{
    if (apu_sync_due) { apu_sync_due = 0; if (!early_running) apu_sync(); }      /* front: early.c */
}

static void vblank_start(int *nmi)
{
    if (!(snes.ppureg[0] & 0x80)) snes.oam_addr = snes.oam_reload;
    if (!sw[SW_CYCLE_TIMING]) snes.nmi_flag = 1;        /* parity: at H=2 (EV_NMI_FLAG) */
    if (sw[SW_CYCLE_TIMING]) { if (!early_running) apu_sync_line(); apu_sync_due = 1; }     /* as Mesen's end-of-frame catch-up, to the line's start; the second one: unit_end() */
    if (early_running) early_vblank();                  /* front: early.c: a copy that nobody sees or plays */
    else { frontend_vblank(); early_shown(); }          /* present + pace first, then latch fresh input */
    if (snes.nmitimen & 1) {                            /* auto-joypad read enabled */
        /* Mesen2: the read begins at the first multiple of 256 clocks after H=130 and is busy for 33 * 128 clocks */
        snes.autojoy_start = (snes.line_start + 130 + 255) & ~255ull;
        snes.autojoy_end = sw[SW_CYCLE_TIMING] ? snes.autojoy_start + 4224 : 0;
        if (!early_running) frontend_joypad();      /* front: early.c */
    }
    if (snes.nmitimen & 0x80) *nmi = 1;
}

int frame_by_wai;                           /* the video frame that is ending belongs to a `wai` (not to a load that takes several): main.c, HASH_EVERY */
static void whole_frame(void)
{
    int nmi = 0;
    if (mclk < frame_target) mclk = frame_target;
    snes.nmi_flag = 0;
    snes.line = 0;
    if (frame_start_hook) frame_start_hook();
    ppu_frame_start();
    for (int l = 1; l <= 224; l++) ppu_line(l);
    ppu_take_hdma_cost();                               /* enhanced: HDMA costs the game no time */
    snes.line = 225;
    snes.line_start = mclk;
    snes.frame++;
    vblank_start(&nmi);
    frame_target = mclk + FRAME_MCLK;
    next_event = mclk + 3 * (uint64_t)FRAME_MCLK;
    if (nmi) nmi_ready = 1;
}

void timing_set_mode(int cycle)
{
    if (cycle && snes.frame == 0 && snes.line == 0 && mclk < LINE_MCLK) {
        snes.line_start = 0;                            /* power-on: line 0 from clock 0, refresh at H=538 */
        ev_kind = EV_REFRESH;
        next_event = beam_event = 538;
        ppu_frame_start();
    } else if (cycle) {
        snes.line = 0;
        snes.line_start = mclk;
        next_event = beam_event = mclk + LINE_MCLK;
        ev_kind = EV_LINE;
        ppu_frame_start();
    } else {
        frame_target = mclk;
        next_event = mclk + 3 * (uint64_t)FRAME_MCLK;
        apu_sync_due = 0;
    }
}

/* wai: the frame's logic is over, the CPU sleeps until an interrupt line is seen and idles one more cycle. An NMI then enters its handler,
 * which returns to `next` - in this game it hardly ever does: each frame starts with a fresh stack. The timer IRQ, which the title and map
 * screens leave asserted all the time ($4200 = $B1 and $4207-$420A = 0), ends the sleep even though it is masked: those screens do not sleep,
 * they spin in "wai, bra". The frontend's checkpoint (saved states, rewind) runs first, once for each frame; a state taken there resumes
 * right here (savestate.c, game_top). Enhanced: the frame is over now. */
void (*checkpoint_hook)(uint32_t resume_pc);
uint8_t logic_fresh;                        /* the logic is done and nobody has waited yet */
static int resuming;                        /* just loaded: this wai has had its checkpoint */
void sleep_until_interrupt(uint32_t next)       /* front: early.c calls it for its copy (not static) */
{
    uint64_t limit = mclk + 4 * (uint64_t)FRAME_MCLK;
    for (;;) {
        if (early_due) early_run(next, 1);      /* front: early.c */
        int over = wai_over;
        tick(6);
        if (over) return;
        unit_end();
        if (mclk > limit) cpu_fail("wai without an interrupt", next);
    }
}
void op_wai(uint32_t next)
{
    if (bus_watch & 1) cpu_fail("wai inside a checked routine", next);
    if (!nmi_ready) unit_end();             /* the wai's fetch is done; with an NMI seen in it, its entry comes first */
    if (early_due) { wai_over = 0; g_pc = next; early_run(next, 1); }      /* front: early.c */
    if (resuming) resuming = 0;
    else if (logic_fresh) {
        logic_fresh = 0;
        if (checkpoint_hook) checkpoint_hook((next & 0xFF0000) | (uint16_t)(next - 1));
    }
    if (!sw[SW_CYCLE_TIMING]) {
        frame_by_wai = 1;
        whole_frame();
        frame_by_wai = 0;
        if (!nmi_ready) cpu_fail("wai without an NMI", next);
        nmi_ready = 0;
        snes_interrupt(next, 0xFFEA);
        return;
    }
    if (nmi_ready) {                        /* seen while the wai was fetched: the handler is entered first and sleeps before it starts (Mesen2) */
        nmi_ready = 0;
        wai_over = 0;
        snes_interrupt(next, 0xFFEA);
        unit_end();
        sleep_until_interrupt(next);
        return;
    }
    wai_over = 0;
    g_pc = next;                            /* an interrupt that is not masked is entered before the next instruction (front: set first: early.c copies g_pc inside the sleep) */
    sleep_until_interrupt(next);
}

/* after a state load (savestate.c): what the rest of hook_wait would have done, and if the state was taken
 * under the other timing model, restart the scheduler in the current one */
void timing_resume(int saved_cycle_timing)
{
    if (saved_cycle_timing != sw[SW_CYCLE_TIMING]) timing_set_mode(sw[SW_CYCLE_TIMING]);
    resuming = 1;
    early_forget();      /* front: early.c */
}

/* NTSC, non-interlaced: line 240 of every other frame is 4 clocks short (frames alternate 357368 and
 * 357364 master clocks; Mesen2 does the same, starting with a full frame at power-on) */
static unsigned line_length(void) { return snes.line == 240 && (snes.frame & 1) ? LINE_MCLK - 4 : LINE_MCLK; }

static void run_events(void);

/* ---- DMA and HDMA with their clocks, as Mesen2 (parity) --------------------------------------------------
 * A transfer that is asked for ($420B, or HDMA at its H position) lets one CPU cycle start and begins before the next one. It waits for a
 * multiple of 8 master clocks, takes 8 clocks, 8 for each channel, 8 for each byte, and then waits for a whole number of the interrupted CPU
 * cycle's clocks, reckoned from its beginning. HDMA also gets in between two bytes of a DMA; then the DMA has done the waiting, HDMA adds its
 * clocks to the DMA's count, and a channel that both use is lost for the DMA.
 * nmi_lock: a DMA has been asked for and has not begun (the name is from the time when it only held the NMI back). */
uint8_t dma_active;                         /* channels of a DMA that are not done (front: not static, early.c keeps both for its copy) */
unsigned dma_clocks;                 /* since the DMA began, without the DRAM refresh */

void timing_dma_start(uint8_t channels)
{
    if (!channels) return;
    dma_active |= channels;
    nmi_lock = 1;
    hdma_delay = 1;
}
static void dma_wait(unsigned c)
{
    mclk += c;
    if (mclk >= next_event) run_events();
}
static int run_hdma(unsigned speed)
{
    int setup = hdma_pending == 1, inside = dma_active != 0;
    unsigned start = 8 - (mclk & 7), c;
    hdma_pending = 0;
    hdma_cpu_speed = inside ? 1 : speed;    /* with 1 the wait at the end counts as 1 clock: it is taken off below */
    if (setup) ppu_hdma_init(); else ppu_hdma();
    c = ppu_take_hdma_cost();
    if (!snes.hdmaen) return 0;
    if (inside) dma_clocks += c -= start + 1;
    dma_active &= ~snes.hdmaen;
    dma_wait(c);
    return 1;
}
static void hdma_inside(unsigned speed)
{
    if (!hdma_pending) return;
    if (hdma_delay) hdma_delay = 0;
    else run_hdma(speed);
}
static void run_dma(unsigned speed)
{
    static const uint8_t pattern[8][4] = {{0,0,0,0},{0,1,0,1},{0,0,0,0},{0,0,1,1},{0,1,2,3},{0,1,0,1},{0,0,0,0},{0,0,1,1}};
    nmi_lock = 0;
    dma_clocks = 8 - (mclk & 7);
    dma_wait(dma_clocks);
    dma_wait(8); dma_clocks += 8;
    hdma_inside(speed);
    for (int ch = 0; ch < 8; ch++) {
        uint8_t *r = snes.dmareg[ch], i = 0;    /* 8 bits: Mesen2 counts the bytes for the wait at the end like that */
        if (!(dma_active & 1 << ch)) continue;
        dma_wait(8); dma_clocks += 8;
        hdma_inside(speed);
        uint16_t left = r[5] | r[6] << 8;
        do {
            uint16_t a = r[2] | r[3] << 8;
            uint32_t ea = (uint32_t)r[4] << 16 | a;
            uint8_t b = r[1] + pattern[r[0] & 7][i & 3], v = 0xFF;
            int port = dma_wram_port(ea, b);            /* the work RAM and its own port: no read; into the RAM $FF, into the port nothing */
            dma_wait(4);
            if (!port) v = r[0] & 0x80 ? dma_bbus_read(b) : dma_bus_read(ea);
            dma_wait(4);
            if (r[0] & 0x80) dma_bus_write(ea, v); else if (!port) dma_bbus_write(b, v);
            if (!(r[0] & 0x08)) a += r[0] & 0x10 ? -1 : 1;
            r[2] = a & 0xFF; r[3] = a >> 8;
            left--;
            r[5] = left & 0xFF; r[6] = left >> 8;
            i++;
            hdma_inside(speed);
        } while (left && dma_active & 1 << ch);
        dma_clocks += 8 * i;
        dma_active &= ~(1 << ch);
    }
    dma_wait(speed - dma_clocks % speed);
}
/* before a CPU cycle; 1 = something ran: it holds the NMI and the IRQ back by one cycle (Mesen2: IrqLock) */
static int run_transfers(unsigned speed)
{
    uint8_t in_read = timing_in_read;
    int ran = 1;
    if (hdma_delay) { hdma_delay = 0; return 0; }
    timing_in_read = 0;
    if (hdma_pending) ran = run_hdma(speed); else run_dma(speed);
    timing_in_read = in_read;
    return ran;
}

void timing_cycle_start(unsigned speed)
{
    int locked = 0;
    if (hdma_pending | nmi_lock) locked = run_transfers(speed);
    cycle_locked = locked;
    if (nmi_count && --nmi_count == 0) { if (locked) nmi_count = 1; else nmi_ready = wai_over = 1; }
    irq_ready = irq_line && !locked && !cpu.i;
    if (irq_line && !locked) wai_over = 1;
}

/* inside an instruction: line events happen now, the NMI waits for the instruction to end */
void timing_mid(void)
{
    if (sw[SW_CYCLE_TIMING]) run_events();
}

int timing_event(uint32_t pc)
{
    if (early_due) early_run(pc, 0);      /* front: early.c */
    if (!(nmi_ready | irq_ready)) unit_end();
    if (mclk >= next_event) {
        if (sw[SW_CYCLE_TIMING]) run_events();
        else whole_frame();
    }
    /* A handler's first instruction runs before the next interrupt is taken: the CPU looks for one only behind an instruction (Mesen2: CheckForInterrupts follows
     * RunOp). Seen where the game, gone astray, had the timer IRQ on with an empty handler: IRQ, `sei`, `rti`, IRQ again, and the NMI came in during an entry. */
    if (interrupt_entered) {
        interrupt_entered = 0;
        if ((uint16_t)pc == interrupt_handler && mclk - interrupt_at <= 40) { unit_end(); return 0; }       /* 40: the memory refresh may lie between */
    }
    if (nmi_ready) { nmi_ready = 0; snes_interrupt(pc, 0xFFEA); unit_end(); return 1; }
    if (irq_ready) { irq_ready = 0; snes_interrupt(pc, 0xFFEE); unit_end(); return 1; }
    return 0;
}

/* The timer IRQ as Mesen2's counters give it: the horizontal counter is 0 from H=6 to H=14 and then counts dots; a match raises the flag 4
 * clocks later (8 when it is a match at 0 with the horizontal timer on), and the CPU's line another 4 clocks later. */
static void irq_arm(void)
{
    int mode = snes.nmitimen >> 4 & 3;
    if (!(mode & 1) && !(mode & 2)) return;
    if ((mode & 2) && snes.line != snes.vtime) return;
    if ((mode & 1) && snes.htime > 339) return;
    irq_at = snes.line_start + (!(mode & 1) ? (snes.line ? 10 : 6) : snes.htime ? 14 + 4 * snes.htime : 14);
    irq_step = 1;
}
static void irq_event(void)
{
    if (irq_step == 1) { snes.irq_flag = (snes.nmitimen & 0x30) != 0; irq_step = 2; irq_at += 4; }
    else { irq_line = snes.irq_flag; irq_step = 0; irq_at = UINT64_MAX; }
}
void timing_irq_ack(void)
{
    if (irq_step == 2) return;              /* just raised: it stays for 4 clocks */
    snes.irq_flag = irq_line = irq_ready = 0;
}

static void run_events(void)
{
    int nmi = 0;
    for (;;) {
        if (irq_at < beam_event) {
            if (mclk < irq_at) break;
            irq_event();
            continue;
        }
        if (mclk < beam_event) break;
        if (timing_in_read && (ev_kind == EV_HDMA || ev_kind == EV_HDMA_INIT)) break;
        switch (ev_kind) {
        case EV_LINE:
            snes.line_start = beam_event;
            if (++snes.line == 262) { snes.line = 0; snes.frame++; }
            irq_arm();
            if (snes.line == 0) {
                snes.nmi_flag = 0;
                if (frame_start_hook && !early_running) frame_start_hook();      /* front: early.c */
                ppu_frame_begin();
                ev_kind = EV_HDMA_INIT;
                beam_event = snes.line_start + 12 + (snes.line_start & 7);
                break;
            }
            if (snes.line == 224 && early_on && !early_running) early_due = 1;      /* front: early.c */
            if (snes.line <= 224) ppu_draw(snes.line);
            else if (snes.line == 225) {
                early_due = 0;                          /* front: early.c: still set: one instruction since line 224, too late for a copy */
                vblank_start(&nmi);
                ev_kind = EV_NMI_FLAG;                  /* Mesen2: RDNMI at H=2, the NMI edge at H=6 */
                beam_event = snes.line_start + 2;
                break;
            }
            ev_kind = EV_REFRESH;
            beam_event = snes.line_start + 538 - (snes.line_start & 7);
            break;
        case EV_NMI_FLAG:
            snes.nmi_flag = 1;
            ev_kind = EV_NMI;
            beam_event = snes.line_start + 6;
            break;
        case EV_NMI:
            if (snes.nmitimen & 0x80) nmi_count = 1;
            ev_kind = EV_REFRESH;
            beam_event = snes.line_start + 538 - (snes.line_start & 7);
            break;
        case EV_HDMA_INIT:
            hdma_pending = 1; hdma_delay = 1;
            ev_kind = EV_REFRESH;
            beam_event = snes.line_start + 538 - (snes.line_start & 7);
            break;
        case EV_REFRESH:
            mclk += 40;                                 /* DRAM refresh */
            ev_kind = snes.line < 225 ? EV_HDMA : EV_LINE;          /* as Mesen2: lines 0-224 */
            beam_event = snes.line_start + (snes.line < 225 ? 1104 : line_length());
            break;
        case EV_HDMA:
            if (snes.hdmaen) { hdma_pending = 2; hdma_delay = 1; }   /* the next line's HDMA steals the bus */
            ev_kind = EV_LINE;
            beam_event = snes.line_start + line_length();
            break;
        }
    }
    next_event = beam_event < irq_at ? beam_event : irq_at;
    if (apu_sync_due | early_due) next_event = 0;       /* the next instruction's EV() comes to timing_event() */
}
