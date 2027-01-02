/* Memory map and hardware registers for the recompiled game (HiROM, 4 MiB ROM, 2 KiB SRAM). After snes-libble (same author). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cpu.h"
#include "snes.h"
#include "native.h"
#include "early.h"                   /* front: less button delay; the four places below are marked `front: early.c` */
#include "video.h"
#include "profile.h"

Snes snes;
Cpu cpu;

void snes_init(const uint8_t *rom, size_t size)
{
    memset(&snes, 0, sizeof snes);
    snes.rom = rom;
    snes.rom_size = size;
    memset(&cpu, 0, sizeof cpu);
    cpu.e = cpu.m = cpu.xf = cpu.i = 1;
    cpu.s = 0x1FF;
    mclk = 186;                         /* as Mesen2: the CPU leaves reset 186 master clocks after power-on */
    next_event = 1364; fastrom = 0;
    snes.htime = snes.vtime = 0x1FF;
    snes.wrio = 0xFF;                   /* as Mesen2 */
    for (int ch = 0; ch < 8; ch++) memset(snes.dmareg[ch], 0xFF, 12);      /* $43x0-$43xB at power-on, as Mesen2 and the console */
    apu_glue_init();
}

uint8_t snes_pad2;                      /* a pad is in port 2 (snes.h) */
int (*cpu_fail_hook)(const char *what, uint32_t pc);   /* native.c: a failure inside a check is caught there */
void (*fatal_hook)(const char *msg);    /* the window frontend shows it (Windows has no console) */

void cpu_fail(const char *what, uint32_t pc)
{
    if (cpu_fail_hook) cpu_fail_hook(what, pc);
    char msg[256];
    snprintf(msg, sizeof msg, "cpu_fail: %s at $%06X (A=%04X X=%04X Y=%04X S=%04X D=%04X DB=%02X P=%02X E=%d)",
             what, pc, cpu.a, cpu.x, cpu.y, cpu.s, cpu.d, cpu.db, get_p(), cpu.e);
    fprintf(stderr, "%s\n", msg);
    if (fatal_hook) fatal_hook(msg);
#ifdef PC_TRACE
    extern void trace_dump(void);
    trace_dump();
#endif
    fflush(stdout);
    exit(2);
}

/* ---- PPU memory ports -------------------------------------------------------------------------------- */
static uint16_t vram_remap(uint16_t a)
{
    switch ((snes.vmain >> 2) & 3) {
    case 1: return (a & 0xFF00) | ((a & 0x001F) << 3) | ((a >> 5) & 7);
    case 2: return (a & 0xFE00) | ((a & 0x003F) << 3) | ((a >> 6) & 7);
    case 3: return (a & 0xFC00) | ((a & 0x007F) << 3) | ((a >> 7) & 7);
    }
    return a;
}
static void vram_step(void)
{
    static const uint16_t inc[4] = {1, 32, 128, 128};
    snes.vram_addr += inc[snes.vmain & 3];
}

static void vram_prefetch(void)
{
    uint32_t a = (vram_remap(snes.vram_addr) & 0x7FFF) * 2;
    snes.vram_latch = snes.vram[a] | snes.vram[a + 1] << 8;
}

static void ppu_write(uint8_t reg, uint8_t v)
{
    if (!bus_watch) ppu_before_write(reg, v);           /* the picture so far, with the old registers; not in the rehearsals of native.c, which wind the clock back */
    if (!reg && snes.ppureg[0] & 0x80 && snes.line == 225) snes.oam_addr = snes.oam_reload;     /* forced blank was on in the first line of vblank */
    if (!reg && early_running) early_screen(v);      /* front: early.c */
    snes.ppureg[reg & 0x3F] = v;
    switch (reg) {
    case 0x02: snes.oam_reload = (snes.oam_reload & 0x200) | v << 1; snes.oam_addr = snes.oam_reload; break;
    case 0x03: snes.oam_reload = (v & 1) << 9 | (snes.oam_reload & 0x1FE); snes.oam_addr = snes.oam_reload; break;
    case 0x04:
        if (snes.oam_addr < 0x200) {
            if (!(snes.oam_addr & 1)) snes.oam_latch = v;
            else { snes.oam[snes.oam_addr - 1] = snes.oam_latch; snes.oam[snes.oam_addr] = v; }
        } else {
            snes.oam[0x200 | (snes.oam_addr & 0x1F)] = v;
        }
        snes.oam_addr = (snes.oam_addr + 1) & 0x3FF;
        break;
    case 0x0D: case 0x0F: case 0x11: case 0x13: {    /* BGnHOFS */
        int l = (reg - 0x0D) >> 1;
        if (!l) { snes.m7hofs = (int16_t)((uint16_t)(v << 8 | snes.m7_latch) << 3) >> 3; snes.m7_latch = v; }
        snes.hofs[l] = (v << 8 | (snes.scroll_prev & ~7) | (snes.hofs_prev & 7)) & 0x3FF;   /* as Mesen2 */
        snes.scroll_prev = snes.hofs_prev = v;
        break;
    }
    case 0x0E: case 0x10: case 0x12: case 0x14: {    /* BGnVOFS */
        int l = (reg - 0x0E) >> 1;
        if (!l) { snes.m7vofs = (int16_t)((uint16_t)(v << 8 | snes.m7_latch) << 3) >> 3; snes.m7_latch = v; }
        snes.vofs[l] = (v << 8 | snes.scroll_prev) & 0x3FF;
        snes.scroll_prev = v;
        break;
    }
    case 0x32:
        if (v & 0x20) snes.fixed_r = v & 31;
        if (v & 0x40) snes.fixed_g = v & 31;
        if (v & 0x80) snes.fixed_b = v & 31;
        break;
    case 0x1B: case 0x1C: case 0x1D: case 0x1E: case 0x1F: case 0x20: {    /* M7A-M7D (16 bits), M7X, M7Y (13 bits) */
        uint16_t w = v << 8 | snes.m7_latch;
        snes.m7[reg - 0x1B] = reg < 0x1F ? (int16_t)w : (int16_t)(w << 3) >> 3;
        snes.m7_latch = v;
        break;
    }
    case 0x15: snes.vmain = v; break;
    case 0x16: snes.vram_addr = (snes.vram_addr & 0xFF00) | v; vram_prefetch(); break;
    case 0x17: snes.vram_addr = (snes.vram_addr & 0x00FF) | v << 8; vram_prefetch(); break;
    case 0x18:
        snes.vram[(vram_remap(snes.vram_addr) & 0x7FFF) * 2] = v;
        if (!(snes.vmain & 0x80)) vram_step();
        break;
    case 0x19:
        snes.vram[(vram_remap(snes.vram_addr) & 0x7FFF) * 2 + 1] = v;
        if (snes.vmain & 0x80) vram_step();
        break;
    case 0x21: snes.cg_addr = v << 1; break;
    case 0x22:
        if (!(snes.cg_addr & 1)) snes.cg_latch = v;
        else { snes.cgram[snes.cg_addr - 1] = snes.cg_latch; snes.cgram[snes.cg_addr] = v & 0x7F; }
        snes.cg_addr = (snes.cg_addr + 1) & 0x1FF;
        break;
    }
}

/* In a rehearsal the sound CPU stands still. Its driver answers each message by sending the number in port 0 back; without that every invented call that waits for it would never end
 * (proposed by sound, 2026-12-24: all 448 invented calls of the loader were "impossible"). Port 0 then gives what was last written, and before that the number the game holds as its last ($06; every routine waits first): set by native.c before each comparison. */
uint8_t sound_echo; int sound_echoed;

/* $2000-$2FFF where no register is. Mesen2 hands every such read to its picture chip, which answers with its own last byte at $21x4-$21x6 and $21x8-$21xA
 * and, since it looks at the address through the mask $210F only, at the same places of every odd page up to $2Fxx; everywhere else with the bus's byte.
 * On the console only $21xx is decoded, so the odd pages $23xx-$2Fxx would give the bus's byte, probably; we follow Mesen2, the reference of every comparison
 * (docs/runtime.md). The game gets there only in states it probably cannot make (a picture pointer of $04:2CC9, scenario par_anim3b). */
static uint8_t ppu_nothing(uint16_t lo)
{
    uint16_t r = lo & 0x210F;
    return (r >= 0x2104 && r <= 0x2106) || (r >= 0x2108 && r <= 0x210A) ? snes.ppu1_bus : snes.open_bus;
}

uint8_t bbus_read(uint8_t reg)
{
    if (reg >= 0x40 && reg < 0x80) {                    /* the real SPC700 (apu_glue.c) */
        uint8_t v;
        if (bus_port_read(&v, 0)) return v;
        if (early_running) { early_port_reads++; v = apu_port_peek(reg & 3); }     /* front: early.c's copy: the sound CPU hears and says nothing new */
        else if (bus_watch & 4) v = !(reg & 3) && sound_echoed ? sound_echo : apu_port_peek(reg & 3);      /* a rehearsal with invented values must not drive the sound CPU ahead of the clock, which is set back afterwards */
        else v = apu_port_read(reg & 3);
        if (bus_watch & 1) bus_port_read(&v, 1);
        return v;
    }
    /* The picture chips keep their own last bytes (Mesen2: Ppu1OpenBus, Ppu2OpenBus): bits that a register does not have come from there. */
    switch (reg) {
    case 0x38: { uint8_t v = snes.oam[snes.oam_addr < 0x200 ? snes.oam_addr : 0x200 | (snes.oam_addr & 0x1F)];
                 snes.oam_addr = (snes.oam_addr + 1) & 0x3FF; return snes.ppu1_bus = v; }
    case 0x34: case 0x35: case 0x36: return snes.ppu1_bus = ((int32_t)snes.m7[0] * (int8_t)(snes.m7[1] >> 8)) >> (8 * (reg - 0x34)) & 0xFF;
    case 0x37:                                          /* latch the beam position; the value is whatever the bus holds */
        { uint64_t h = mclk - snes.line_start; snes.hv_h = (uint16_t)((h <= 1292 ? h : h <= 1310 ? h - 2 : h - 4) >> 2); }      /* dots 323 and 327 are 6 clocks long, not 4 (Mesen2; found by ../dkc1's check_bus.py) */
        snes.hv_v = (uint16_t)snes.line; snes.hv_latched = 1;
        break;
    case 0x39: { uint8_t v = snes.vram_latch & 0xFF; if (!(snes.vmain & 0x80)) { vram_prefetch(); vram_step(); } return snes.ppu1_bus = v; }
    case 0x3A: { uint8_t v = snes.vram_latch >> 8; if (snes.vmain & 0x80) { vram_prefetch(); vram_step(); } return snes.ppu1_bus = v; }
    case 0x3C: { uint8_t v = snes.hv_hi_h ? (snes.hv_h >> 8 & 1) | (snes.ppu2_bus & 0xFE) : snes.hv_h & 0xFF; snes.hv_hi_h ^= 1; return snes.ppu2_bus = v; }
    case 0x3D: { uint8_t v = snes.hv_hi_v ? (snes.hv_v >> 8 & 1) | (snes.ppu2_bus & 0xFE) : snes.hv_v & 0xFF; snes.hv_hi_v ^= 1; return snes.ppu2_bus = v; }
    case 0x3E: return snes.ppu1_bus = 0x01 | (snes.ppu1_bus & 0x10);
    case 0x3F: { uint8_t v = (snes.frame & 1) << 7 | snes.hv_latched << 6 | (snes.ppu2_bus & 0x20) | 0x03;       /* bit 4 clear: NTSC */
                 snes.hv_latched = snes.hv_hi_h = snes.hv_hi_v = 0; return snes.ppu2_bus = v; }
    case 0x3B: { uint8_t v = snes.cgram[snes.cg_addr]; if (snes.cg_addr & 1) v = (v & 0x7F) | (snes.ppu2_bus & 0x80);
                 snes.cg_addr = (snes.cg_addr + 1) & 0x1FF; return snes.ppu2_bus = v; }
    case 0x80: { uint8_t v = snes.wram[snes.wram_port]; snes.wram_port = (snes.wram_port + 1) & 0x1FFFF; return v; }
    }
    return ppu_nothing(0x2100 | reg);
}

void bbus_write(uint8_t reg, uint8_t v)
{
    if (reg < 0x40) { ppu_write(reg, v); return; }
    if (reg < 0x80) {                                  /* a rehearsal: the sound CPU must not hear it, by a DMA either (found by things: the game then waited for ever at $B28262) */
        if (early_running) return;      /* front: early.c */
        if (!(bus_watch & 4)) apu_port_write(reg & 3, v);
        else if (!(reg & 3)) { sound_echo = v; sound_echoed = 1; }
        return;
    }
    switch (reg) {
    case 0x80: if (bus_watch & 1) bus_note_ram_write(snes.wram_port);
        snes.wram[snes.wram_port] = v; snes.wram_port = (snes.wram_port + 1) & 0x1FFFF; break;
    case 0x81: snes.wram_port = (snes.wram_port & 0x1FF00) | v; break;
    case 0x82: snes.wram_port = (snes.wram_port & 0x100FF) | v << 8; break;
    case 0x83: snes.wram_port = (snes.wram_port & 0x0FFFF) | (v & 1) << 16; break;
    }
}

/* ---- DMA ------------------------------------------------------------------------------------------- */
void timing_dma_start(uint8_t channels);               /* timing.c: with the original's clocks, byte by byte */
/* DMA and HDMA drive both buses themselves: over the A bus they reach neither the B bus's registers ($21xx) nor $420B, $420C and their own $43xx. Reading
 * there, or where nothing answers, gives the byte that was on the bus last; writing does nothing. A transfer of 64 KiB from $000117 (a sign in a state that
 * the game never has) ran over $2139, which counted the VRAM address on: everything behind lay one word too far.
 * Every byte a transfer reads or writes is on the bus afterwards (Mesen2: ReadDma, WriteDma). When a transfer begins, the bus holds the opcode behind the
 * instruction that wrote $420B: in parity mode by itself (the transfer begins a cycle after that fetch, timing.c), otherwise from snes.next_op (run_dma). */
static int dma_own(uint32_t ea)
{
    uint16_t lo = ea & 0xFFFF;
    if (ea >> 16 & 0x40) return 0;                     /* $40-$7F, $C0-$FF: memory only */
    return (lo >= 0x2100 && lo < 0x2200) || lo == 0x420B || lo == 0x420C || (lo >= 0x4300 && lo < 0x4380);
}
uint8_t dma_bus_read(uint32_t ea) { if (!dma_own(ea)) snes.open_bus = bus_read(ea); return snes.open_bus; }
void dma_bus_write(uint32_t ea, uint8_t v) { if (!dma_own(ea)) bus_write(ea, v); snes.open_bus = v; }
int dma_wram_port(uint32_t ea, uint8_t reg)        /* as Mesen2 (CopyDmaByte) */
{
    uint8_t bank = ea >> 16;
    return reg == 0x80 && (bank == 0x7E || bank == 0x7F || (!(bank & 0x40) && (ea & 0xFFFF) < 0x2000));
}
uint8_t dma_bbus_read(uint8_t reg) { return snes.open_bus = bbus_read(reg); }
void dma_bbus_write(uint8_t reg, uint8_t v) { bbus_write(reg, v); snes.open_bus = v; }

static void run_dma(uint8_t channels)                  /* enhanced: at once */
{
    uint64_t c = 24;
    if (sw[SW_CYCLE_TIMING]) { timing_dma_start(channels); return; }
    if (!channels) return;                             /* writing 0 starts nothing */
    snes.open_bus = snes.next_op;
    static const uint8_t pattern[8][4] = {{0,0,0,0},{0,1,0,1},{0,0,0,0},{0,0,1,1},{0,1,2,3},{0,1,0,1},{0,0,0,0},{0,0,1,1}};
    for (int ch = 0; ch < 8; ch++) {
        if (!(channels & (1 << ch))) continue;
        uint8_t *r = snes.dmareg[ch];
        uint8_t dmap = r[0], bbad = r[1];
        uint16_t a = r[2] | r[3] << 8;
        uint8_t bank = r[4];
        uint32_t n = r[5] | r[6] << 8;
        if (!n) n = 0x10000;
        c += 8 + 8 * (uint64_t)n;
        for (uint32_t k = 0; k < n; k++) {
            uint8_t b = bbad + pattern[dmap & 7][k & 3];
            uint32_t ea = (uint32_t)bank << 16 | a;
            if (dmap & 0x80) dma_bus_write(ea, dma_wram_port(ea, b) ? 0xFF : dma_bbus_read(b));
            else if (!dma_wram_port(ea, b)) dma_bbus_write(b, dma_bus_read(ea));
            if (!(dmap & 0x08)) a += (dmap & 0x10) ? -1 : 1;
        }
        r[2] = a & 0xFF; r[3] = a >> 8; r[5] = r[6] = 0;
    }
    mclk += c;
}

/* ---- CPU-side registers ---------------------------------------------------------------------------- */
void (*joy_read_hook)(void);
int joy_side;                            /* this read of $4218 is only the upper half of a 16-bit read of $4217 (a product), not a look at the pad */

static uint8_t hvbjoy(void)
{
    uint64_t h = mclk - snes.line_start;
    return (snes.line >= 225) << 7 | (h > 1096 || h < 4) << 6 | (mclk >= snes.autojoy_start && mclk < snes.autojoy_end) | (snes.open_bus & 0x3E);
}

static uint64_t product_read_watched = ~0ull >> 1;     /* the same inside the runs of a compared call, whose clock is wound back */
uint64_t product_read;                  /* when $4217 was read last; the two halves of a 16-bit read are one CPU cycle apart, two instructions are more */

/* $4000-$4FFF. Bits that a register does not have, and every address without one, give the bus's byte (for an absolute operand the address's upper byte:
 * `bit $4000` at $B49348 reads $40). A read here does not change that byte (Mesen2: "reading from the internal CPU bus does not update the external bus"). */
static uint8_t cpureg_read(uint16_t a)
{
    uint8_t ob = snes.open_bus;
    if (a >= 0x4300 && a < 0x4380) {                    /* $43xC-$43xE are nothing; $43xF is $43xB again */
        int r = a & 15;
        return r >= 12 && r < 15 ? ob : snes.dmareg[(a >> 4) & 7][r == 15 ? 11 : r];
    }
    switch (a) {
    /* a pad in port 1, none in port 2, after the automatic read has taken the 16 bits: ones */
    case 0x4016: return (ob & 0xFC) | 0x01;
    case 0x4017: return (ob & 0xE0) | 0x1C | (snes_pad2 ? 1 : 0);
    case 0x4210: { uint8_t v = snes.nmi_flag << 7 | 0x02 | (ob & 0x70);                 /* CPU version 2 */
                   if (!sw[SW_CYCLE_TIMING] || snes.line != 225 || mclk - snes.line_start >= 6) snes.nmi_flag = 0;     /* it stays for 4 clocks */
                   return v; }
    case 0x4211: { uint8_t v = snes.irq_flag << 7 | (ob & 0x7F); timing_irq_ack(); return v; }
    case 0x4212: return hvbjoy();
    case 0x4213: return snes.wrio;
    case 0x4214: return snes.rddiv & 0xFF;
    case 0x4215: return snes.rddiv >> 8;
    case 0x4216: return snes.rdmpy & 0xFF;
    case 0x4217: if (bus_watch) product_read_watched = mclk; else product_read = mclk; return snes.rdmpy >> 8;
    case 0x4218:
        if (early_running) early_pads();      /* front: early.c */
        else if (joy_read_hook) {
            if (!bus_watch) { joy_side = mclk - product_read <= 8; joy_read_hook(); }
            else native_pad_read(mclk - product_read_watched <= 8);        /* a compared call (native.c): one value of the replay for all its runs */
        }
        return snes.joy[0] & 0xFF;
    case 0x4219: return snes.joy[0] >> 8;
    case 0x421A: return snes.joy[1] & 0xFF;
    case 0x421B: return snes.joy[1] >> 8;
    case 0x421C: case 0x421D: case 0x421E: case 0x421F: return 0;       /* pads 3 and 4 */
    }
    return ob;                                          /* nothing answers: see bus_read() */
}

static void cpureg_write(uint16_t a, uint8_t v)
{
    if (a >= 0x4300 && a < 0x4380) {
        int r = a & 15;
        if (r < 12 || r == 15) snes.dmareg[(a >> 4) & 7][r == 15 ? 11 : r] = v;
        return;
    }
    switch (a) {
    case 0x4201: snes.wrio = v; break;
    case 0x4200:
        if (snes.nmi_flag && (v & 0x80) && !(snes.nmitimen & 0x80)) nmi_count = 2;     /* switched on inside vblank: at once */
        snes.nmitimen = v;
        if (!(v & 0x30)) timing_irq_ack();
        break;
    case 0x4207: snes.htime = (snes.htime & 0x100) | v; break;
    case 0x4208: snes.htime = (snes.htime & 0xFF) | (v & 1) << 8; break;
    case 0x4209: snes.vtime = (snes.vtime & 0x100) | v; break;
    case 0x420A: snes.vtime = (snes.vtime & 0xFF) | (v & 1) << 8; break;
    case 0x4202: snes.wrmpya = v; break;
    case 0x4203: snes.rdmpy = snes.wrmpya * v; snes.rddiv = v; break;   /* hardware leaves B in RDDIV */
    case 0x4204: snes.wrdiv = (snes.wrdiv & 0xFF00) | v; break;
    case 0x4205: snes.wrdiv = (snes.wrdiv & 0x00FF) | v << 8; break;
    case 0x4206:
        if (v) { snes.rddiv = snes.wrdiv / v; snes.rdmpy = snes.wrdiv % v; }
        else { snes.rddiv = 0xFFFF; snes.rdmpy = snes.wrdiv; }
        break;
    case 0x420B: run_dma(v); break;
    case 0x420C: snes.hdmaen = v; break;
    case 0x420D: snes.memsel = v; fastrom = v & 1; break;
    }
}

/* ---- the bus --------------------------------------------------------------------------------------- */
static inline const uint8_t *rom_at(uint8_t bank, uint16_t lo)
{
    return &snes.rom[(((uint32_t)(bank & 0x3F) << 16) | lo) % snes.rom_size];
}

static inline unsigned mem_speed(uint32_t addr)
{
    uint8_t b = addr >> 16;
    uint16_t lo = addr & 0xFFFF;
    if (b >= 0x40 && b < 0x80) return 8;
    if (b >= 0xC0) return fastrom ? 6 : 8;
    if (lo >= 0x8000) return (b & 0x80) && fastrom ? 6 : 8;
    if (lo < 0x2000) return 8;
    if (lo < 0x4000) return 6;
    if (lo < 0x4200) return 12;
    if (lo < 0x6000) return 6;
    return 8;
}
unsigned code_speed_at(uint32_t pc) { return mem_speed(pc); }

/* The CPU's own registers, $4000-$4FFF of banks $00-$3F and $80-$BF: what is read there does not get onto the bus outside of the CPU (Mesen2). */
static inline int cpu_own(uint32_t addr) { return (addr & 0x40F000) == 0x004000; }
uint8_t fetch_at(uint32_t a) { uint8_t v = bus_read(a); if (!cpu_own(a)) snes.open_bus = v; return v; }

/* as Mesen2: a read samples the bus 4 master clocks before the end of the access, a write at its end */
uint8_t rd8(uint32_t addr)
{
    unsigned sp = mem_speed(addr);
    timing_in_read = 1;                                /* HDMA waits for the cycle's end (Mesen2) */
    tick_s(sp - 4, sp);
    timing_in_read = 0;
    uint8_t v = bus_read(addr);
    if (!cpu_own(addr)) snes.open_bus = v;
    mclk += 4;                                         /* the rest of the same cycle */
    if (mclk >= next_event) timing_mid();
    return v;
}
void wr8(uint32_t addr, uint8_t v) { tick(mem_speed(addr)); bus_write(addr, v); }

uint8_t bus_read(uint32_t addr)
{
    uint8_t bank = addr >> 16;
    uint16_t lo = addr & 0xFFFF;
    if (bus_watch & 1) {                                /* native.c notes what a routine reads */
        if (bank == 0x7E || bank == 0x7F) bus_note_read(addr & 0x1FFFF);
        else if (lo < 0x2000 && !(bank & 0x40)) bus_note_read(lo);
        else if (lo >= 0x6000 && lo < 0x8000 && !(bank & 0x40) && (bank & 0x20)) bus_note_read(0x20000 | (lo & 0x7FF));      /* the battery memory */
    }
    if (bank == 0x7E || bank == 0x7F) return snes.wram[addr & 0x1FFFF];
    if (bank >= 0x40 && !(bank >= 0x80 && bank < 0xC0)) return *rom_at(bank, lo);
    /* banks $00-$3F and $80-$BF */
    if (lo < 0x2000) return snes.wram[lo];
    if (lo >= 0x8000) return *rom_at(bank, lo);
    if (lo >= 0x6000 && (bank & 0x20)) return snes.sram[lo & 0x7FF];
    if (lo >= 0x2100 && lo < 0x2200) return bbus_read(lo & 0xFF);
    if (lo >= 0x2000 && lo < 0x3000) return ppu_nothing(lo);
    if (lo >= 0x4000 && lo < 0x5000) return cpureg_read(lo);
    /* Nothing answers: the last byte on the bus is read (snes.h, open_bus). For an absolute operand that is the address's upper byte: the game does it in
     * two places, `bit $4000` and `bit $2000` at $B49348 and $B49350 (meant were numbers); with 0 here the bear never offers its thing. For a pointer it is
     * the pointer's last byte, or what a DMA, an HDMA or the next fetch put there since. */
    return snes.open_bus;
}

void bus_write(uint32_t addr, uint8_t v)
{
    uint8_t bank = addr >> 16;
    uint16_t lo = addr & 0xFFFF;
    if (bus_watch & 1) {                                /* native.c notes what a routine writes without having read it */
        if (bank == 0x7E || bank == 0x7F) bus_note_ram_write(addr & 0x1FFFF);
        else if (lo < 0x2000 && !(bank & 0x40)) bus_note_ram_write(lo);
        else if (lo >= 0x6000 && lo < 0x8000 && !(bank & 0x40) && (bank & 0x20)) bus_note_ram_write(0x20000 | (lo & 0x7FF));
    }
    if (bank == 0x7E || bank == 0x7F) { snes.wram[addr & 0x1FFFF] = v; return; }
    if (bank >= 0x40 && !(bank >= 0x80 && bank < 0xC0)) return;      /* ROM */
    if (lo < 0x2000) { snes.wram[lo] = v; return; }
    if (lo >= 0x6000 && lo < 0x8000) { if (bank & 0x20) snes.sram[lo & 0x7FF] = v; return; }
    if ((bus_watch & 2) && lo >= 0x2100 && lo < 0x4400) {
        bus_note_write(lo, v);
    }
    if (lo >= 0x2100 && lo < 0x2200) { bbus_write(lo & 0xFF, v); return; }
    if (lo >= 0x4000 && lo < 0x4400) { cpureg_write(lo, v); return; }
}

/* ---- interrupts -------------------------------------------------------------------------------------- */
void snes_interrupt(uint32_t pc, uint16_t vector)
{
    uint32_t at = (uint32_t)cpu.k << 16 | (pc & 0xFFFF);            /* the live bank: the translated code names bank $80 also while it runs in $00 */
    tick(code_speed_at(at)); fetch_at(at); tick(6);   /* as Mesen2: a wasted opcode read and an internal cycle */
    push8(pc >> 16);
    push16(pc & 0xFFFF);
    push8(get_p());
    cpu.i = 1; cpu.dec = 0;
    cpu.k = 0;
    g_pc = rd16(vector);
        /* timing.c: its first instruction comes before the next interrupt */
    interrupt_entered = 1; interrupt_handler = (uint16_t)g_pc; interrupt_at = mclk;
}

/* brk and cop: the two bytes have been fetched. The CPU pushes K, the address behind them and P and goes on through the vector ($00FFE6, $00FFE4; in
 * emulation mode $00FFFE, $00FFF4, without K). The game has no handler: this ROM's vectors point to $5003 and $2045, where nothing answers, and what
 * runs from there is whatever the bus holds. The game is lost by then; the original goes on like that, and so does the program, so that both stay
 * comparable. Outside parity mode it is said on stderr, since with readable C in place it is the sign of a fault; in a comparison of native.c
 * (cpu_fail_hook) the call ends there as before. */
void op_soft_interrupt(const char *name, uint32_t pc, uint16_t next)
{
    int cop = name[0] == 'c';
    if (!sw[SW_CYCLE_TIMING]) {
        static int said;
        char what[32];
        snprintf(what, sizeof what, "%s executed", name);
        if (cpu_fail_hook) cpu_fail_hook(what, pc);
        if (said < 20 && ++said) fprintf(stderr, "%s at $%06X (A=%04X X=%04X Y=%04X S=%04X D=%04X DB=%02X P=%02X E=%d): the game goes on through its vector, as the console does%s\n",
                                         what, pc, cpu.a, cpu.x, cpu.y, cpu.s, cpu.d, cpu.db, get_p(), cpu.e, said == 20 ? " (said for the last time)" : "");
    }
    if (cpu.e) { push16(next); push8(get_p() | 0x20); }
    else { push8(cpu.k); push16(next); push8(get_p()); }
    cpu.i = 1; cpu.dec = 0;
    cpu.k = 0;
    g_pc = rd16(cpu.e ? (cop ? 0xFFF4 : 0xFFFE) : (cop ? 0xFFE4 : 0xFFE6));
}
