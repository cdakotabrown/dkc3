/* Less button delay: shows each picture one picture sooner than the console, and the game does not notice.
 *
 * The console reads the pads as the vertical blank begins, works the frame out while a picture is being sent, sends the result to the picture
 * chip in the next blank, and only the picture after that shows it. All of that picture is decided when the logic is over. So near the end of
 * each picture (line 224, at the next instruction) the machine is copied and the copy goes on: through the blank with its uploads and
 * through one picture, which is drawn. Then the machine is put back as it was. The front end shows the copy's picture where it would have
 * shown the present one.
 *
 *   - It is the same translated code with the same timing, so uploads that take too long, HDMA, fades, loading and lag come out as they will.
 *     A frame whose logic is not over at line 224 goes on in the copy, too: its picture is the old one again, as on the console.
 *   - The copy gets no new buttons. It goes on into the coming frame's logic with the buttons as they are, because that logic may change the picture
 *     while it is being sent. (early_go_on = 0, only for tests: its CPU stops when it asks for the buttons, and such changes are missing: docs/frontend.md.)
 *   - The sound CPU hears nothing of the copy: writes to it are dropped, reads give what it said last, its clock stands still (bus.c, timing.c).
 *   - The present picture is not drawn when the copy of the frame before has drawn it: what this costs is the copying and the blank's uploads.
 *
 * The wide view (video_wide.h) notes things from frame to frame. The copy makes such notes, too, so that the sides belong to the same frame as the
 * middle; wide_keep() and wide_put_back() take them back with the rest.
 *
 * It needs the console's timing (profile.h). A single instruction that lasts from line 224 into the blank, a long DMA, leaves no place for a
 * copy: then the picture shown last, which is the present one, stays for one more. */
#include <setjmp.h>
#include <string.h>
#include "cpu.h"
#include "snes.h"
#include "early.h"
#include "video_beam.h"

int early_on, early_go_on = 1, early_running, early_covers;
uint8_t early_due;
unsigned long early_made, early_missed, early_port_reads;
static WidePicture coming;                      /* the wide one: wide_put_back() takes away what wide_picture() is made from */
static int made;                                /* the coming picture is in video_picture() */

/* ---- what the copy may change: the console, and what the runtime keeps outside of it ---- */
extern uint64_t beam_event, irq_at, frame_target;
extern uint8_t irq_step, wai_over, hdma_delay, apu_sync_due, logic_fresh, dma_active;
extern unsigned dma_clocks;
extern int ev_kind, frame_by_wai, ppu_mosaic_counter;
extern int (*cpu_fail_hook)(const char *what, uint32_t pc);
#define ONE(v) {&(v), sizeof(v)}
static const struct { void *at; size_t size; } parts[] = {
    ONE(snes), ONE(cpu), ONE(g_pc), ONE(mclk), ONE(next_event), ONE(beam_event), ONE(irq_at), ONE(frame_target), ONE(irq_step), ONE(wai_over),
    ONE(hdma_delay), ONE(hdma_pending), ONE(apu_sync_due), ONE(logic_fresh), ONE(dma_active), ONE(dma_clocks), ONE(ev_kind), ONE(frame_by_wai),
    ONE(ppu_mosaic_counter), ONE(fastrom), ONE(timing_in_read), ONE(nmi_count), ONE(nmi_lock), ONE(nmi_ready), ONE(irq_line), ONE(irq_ready),
    ONE(hdma_cpu_speed), ONE(cpu_fail_hook), ONE(early_due),
#ifdef RUNTIME_EARLY_PARTS                      /* what this project's runtime keeps besides (snes.h); a runtime without such has no such name */
    RUNTIME_EARLY_PARTS
#endif
};
static uint8_t kept[sizeof snes + sizeof cpu + 512];
static void copy(int back)
{
    uint8_t *k = kept;
    for (size_t i = 0; i < sizeof parts / sizeof *parts; i++) {
        if (back) memcpy(parts[i].at, k, parts[i].size); else memcpy(k, parts[i].at, parts[i].size);
        k += parts[i].size;
    }
}

/* ---- the copy's life ---- */
static jmp_buf out;
enum { BEGIN, WHOLE, NO_PADS, FAILED };
static int blanks;                              /* that the copy has gone through */

void early_vblank(void) { if (++blanks == 2) longjmp(out, WHOLE); }
/* The copy asks for the buttons. Before the blank they are the ones this frame has already. After it they are the coming frame's, which nobody
 * knows yet: the CPU stops at the next instruction. But some screens (Game Over, for one) ask first and send and switch the picture on afterwards:
 * then it goes on as if the buttons stayed as they are, and stops when the picture is on. */
static int asked;
static void stop(void) { early_due = 1; next_event = 0; }
void early_pads(void)
{
    if (!blanks || !(snes.nmitimen & 1) || early_go_on) return;
    asked = 1;
    if (!(snes.ppureg[0] & 0x80)) stop();
}
void early_screen(uint8_t v) { if (asked && !(v & 0x80)) stop(); }
static int failed(const char *what, uint32_t pc) { (void)what; (void)pc; longjmp(out, FAILED); }

void sleep_until_interrupt(uint32_t next);
void game_step(void);
void early_run(uint32_t pc, int asleep)
{
    if (early_running) longjmp(out, NO_PADS);
    early_due = 0;
    if (!apu_sync_due) next_event = beam_event < irq_at ? beam_event : irq_at;      /* timing.c had set it to "at once" */
    if (!early_on || !video_on || snes.line != 224) return;
    copy(0);
    wide_keep();
    early_running = 1;
    early_covers = 0;
    logic_fresh = 0;
    blanks = asked = 0;
    early_port_reads = 0;
    cpu_fail_hook = failed;
    switch (setjmp(out)) {
    case BEGIN:
        if (asleep) sleep_until_interrupt(pc); else g_pc = pc;
        for (;;) game_step();
    case NO_PADS:
        early_due = 0;
        for (;;) tick(6);
    case WHOLE:
        made = 1;
    }
    beam_finish();
    if (made && wide_extra) coming = *wide_picture();
    copy(1);
    wide_put_back();
    early_running = 0;
    early_covers = 1;                           /* also after a failure: the present picture's drawing is spoilt, and the copy before has shown it */
}

/* ---- for the front end ---- */
const WidePicture *early_wide_picture(void) { return made ? &coming : wide_picture(); }
int early_is_next(void) { return made; }
const VideoPicture *early_picture(void) { return made || !early_covers ? video_picture() : NULL; }
void early_shown(void)
{
    if (made) early_made++; else early_missed++;
    early_covers = made;
    made = 0;
}
void early_forget(void) { early_due = 0; made = 0; early_covers = 0; }
