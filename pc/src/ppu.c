/* The picture chip's side of the machine: HDMA, and when a line is drawn. The drawing itself is in pc/src/video_beam.c, the picture's layout in
 * pc/src/video.h, what the game uses and what was compared in docs/runtime.md. The behaviour follows Mesen2, the reference of this project. */
#include <string.h>
#include "snes.h"
#include "cpu.h"
#include "video.h"
#include "video_beam.h"

/* ---- HDMA ------------------------------------------------------------------------------------------ */
static const uint8_t HDMA_LEN[8] = {1, 2, 2, 4, 4, 4, 2, 4};
static const uint8_t HDMA_OFS[8][4] = {{0,0,0,0},{0,1,0,0},{0,0,0,0},{0,0,1,1},{0,1,2,3},{0,1,0,1},{0,0,0,0},{0,0,1,1}};

static int in_hdma;                 /* bus.c's call of ppu_before_write has nothing left to do */
static unsigned hdma_cost;          /* master clocks HDMA took from the CPU (see timing.c) */

/* HDMA as Mesen2's SnesDmaController (state and timing): each run waits to a multiple of 8 master clocks,
 * takes 8 clocks of overhead plus 8 per byte read or written, then waits to a whole CPU cycle; it runs on
 * every line while any channel is enabled, even after all tables have ended. */
static unsigned hdma_sync_start(void) { return 8 - ((mclk + hdma_cost) & 7) + 8; }
unsigned hdma_cpu_speed = 6;        /* the CPU cycle HDMA interrupts (timing.c sets it) */
static unsigned hdma_sync_end(unsigned c) { unsigned sp = hdma_cpu_speed; return sp - c % sp; }

/* A channel's state is its registers, as on the console and in Mesen2: $43x8/9 the place in the table, $43xA the line counter with its repeat bit, $43x5/6 the
 * indirect address. So a write to them in the middle of a frame counts at once (seen when the game, gone astray, filled $4300-$437F with $FF, $F0: scenario
 * par_anim11). Only "ended for this frame" (hdma_done) and "transfers on the next line" (hdma_do) are kept beside them. Bit 7 of $43x0 turns the direction round. */
static uint8_t hdma_fetch(uint8_t *r)                   /* the table's next byte */
{
    uint16_t a = r[8] | r[9] << 8;
    uint8_t v = dma_bus_read((uint32_t)r[4] << 16 | a);
    a++; r[8] = a & 0xFF; r[9] = a >> 8;
    return v;
}

static void hdma_init(void)
{
    for (int ch = 0; ch < 8; ch++) { snes.hdma_done[ch] = 0; snes.hdma_do[ch] = 0; }
    if (!snes.hdmaen) return;
    unsigned c = hdma_sync_start();
    for (int ch = 0; ch < 8; ch++) {
        snes.hdma_do[ch] = 1;
        if (!(snes.hdmaen & (1 << ch))) continue;
        uint8_t *r = snes.dmareg[ch];
        r[8] = r[2]; r[9] = r[3];
        r[10] = hdma_fetch(r);
        c += 8;
        if (!r[10]) snes.hdma_done[ch] = 1;
        if (r[0] & 0x40) {                              /* indirect: the data address follows */
            uint8_t lo = hdma_fetch(r);
            c += 8;
            if (!snes.hdma_done[ch]) { r[5] = lo; r[6] = hdma_fetch(r); c += 8; }
            else { r[5] = 0; r[6] = lo; }
        }
    }
    hdma_cost += c + hdma_sync_end(c);
}

static int last_active(int ch)
{
    for (int k = ch + 1; k < 8; k++) if ((snes.hdmaen & (1 << k)) && !snes.hdma_done[k]) return 0;
    return 1;
}

static unsigned hdma_line(void)
{
    if (!snes.hdmaen) return 0;
    unsigned moved = 0, c = hdma_sync_start();
    for (int ch = 0; ch < 8; ch++) {                    /* this line's transfers */
        if (!(snes.hdmaen & (1 << ch)) || snes.hdma_done[ch] || !snes.hdma_do[ch]) continue;
        uint8_t *r = snes.dmareg[ch];
        int mode = r[0] & 7, at = r[0] & 0x40 ? 5 : 8;  /* the address that counts: indirect, or the table itself */
        for (int k = 0; k < HDMA_LEN[mode]; k++) {
            uint16_t a = r[at] | r[at + 1] << 8;
            uint32_t ea = (uint32_t)r[at == 5 ? 7 : 4] << 16 | a;
            uint8_t reg = r[1] + HDMA_OFS[mode][k];
            c += 8;
            if (r[0] & 0x80) {                          /* from the register into memory */
                if (dma_wram_port(ea, reg)) dma_bus_write(ea, 0xFF);
                else { uint8_t v = dma_bbus_read(reg); dma_bus_write(ea, v); }
            } else if (!dma_wram_port(ea, reg)) {
                uint8_t v = dma_bus_read(ea);
                if (reg < 0x40) { beam_catch_up(mclk + hdma_cost + c); if (video_stats_on) video_stats_write(snes.line, beam_dot(mclk + hdma_cost + c), reg, v, 1); }
                in_hdma = 1;
                dma_bbus_write(reg, v);
                in_hdma = 0;
            }
            a++; r[at] = a & 0xFF; r[at + 1] = a >> 8;
        }
        moved += HDMA_LEN[mode];
    }
    for (int ch = 0; ch < 8; ch++) {                    /* then step every table for the next line */
        if (!(snes.hdmaen & (1 << ch)) || snes.hdma_done[ch]) continue;
        uint8_t *r = snes.dmareg[ch];
        r[10]--;                                        /* the whole byte, repeat flag included */
        snes.hdma_do[ch] = r[10] & 0x80;
        uint8_t next = dma_bus_read((uint32_t)r[4] << 16 | r[8] | r[9] << 8);      /* read on every line, used when the count is over */
        c += 8;
        if (!(r[10] & 0x7F)) {
            r[10] = next;
            if (!++r[8]) r[9]++;
            if (r[0] & 0x40) {
                if (!next && last_active(ch)) {         /* Mesen: only one byte, the low one is $00 */
                    r[5] = 0; r[6] = hdma_fetch(r);
                    c += 8;
                } else {
                    r[5] = hdma_fetch(r); r[6] = hdma_fetch(r);
                    c += 16;
                }
            }
            if (!next) snes.hdma_done[ch] = 1;
            snes.hdma_do[ch] = 1;
        }
    }
    hdma_cost += c + hdma_sync_end(c);
    return moved;
}

/* ---- the frame, line by line (called by timing.c) ----------------------------------------------------- */

/* HDMA cost since the last call, in master clocks */
unsigned ppu_take_hdma_cost(void) { unsigned c = hdma_cost; hdma_cost = 0; return c; }

/* line 0: nothing is shown, but the sprites of line 1 are looked up; then (at H=12) HDMA is set up */
void ppu_frame_begin(void) { beam_line(0); }
void ppu_hdma_init(void) { hdma_init(); }
void ppu_frame_start(void) { ppu_frame_begin(); hdma_init(); }

/* HDMA for the next visible line (at H=1104 of the line before) */
unsigned ppu_hdma(void) { return hdma_line(); }

/* the beam is at the start of line 1-224: it is drawn from here on, piece by piece as far as the beam has come whenever a register changes */
void ppu_draw(int line) { beam_line(line); }

/* the same for a program without console timing: the line before is over, HDMA, then the whole line */
unsigned ppu_line(int line)
{
    beam_finish();
    unsigned moved = hdma_line();
    beam_line(line);
    beam_finish();
    return moved;
}

/* the CPU (or DMA) is about to write a register (bus.c) */
void ppu_before_write(uint8_t reg, uint8_t v)
{
    if (!in_hdma) {
        beam_catch_up(mclk);
        if (video_stats_on) video_stats_write(snes.line, beam_dot(mclk), reg, v, 0);
    }
    if (reg == 0x06) beam_mosaic_write(v);
}
void ppu_mosaic_write(uint8_t v) { ppu_before_write(0x06, v); }     /* the name bus.c used before */
