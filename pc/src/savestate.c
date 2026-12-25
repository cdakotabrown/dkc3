/* The machine as a block of bytes: see savestate.h. After snes-libble (same author). */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cpu.h"
#include "snes.h"
#include "profile.h"
#include "savestate.h"
#include "apu.h"
#include "statehandler.h"

#define MAGIC 0x33434B44u            /* "DKC3" */
#define VERSION 3                    /* one more whenever the table below changes */

/* what the runtime keeps outside cpu and snes */
extern uint64_t frame_target, beam_event, irq_at;
extern int ppu_mosaic_counter, ev_kind;
extern uint8_t hdma_delay, irq_step;
void apu_glue_state(StateHandler *sh);
void timing_resume(int saved_cycle_timing);

/* ---- the table: everything that is in a state, in the order of the file ---- */
static uint64_t frame_number;        /* snes.frame: an unsigned long has not the same size everywhere */
typedef struct { void *at; uint32_t size, count; const char *name; } Field;
#define ONE(v)   {&(v), sizeof(v), 1, #v}
#define ROW(v)   {(v), sizeof((v)[0]), sizeof(v) / sizeof((v)[0]), #v}
#define BYTES(v) {(v), 1, sizeof(v), #v}
static const Field fields[] = {
    ONE(cpu.a), ONE(cpu.x), ONE(cpu.y), ONE(cpu.s), ONE(cpu.d), ONE(cpu.db), ONE(cpu.k),
    ONE(cpu.n), ONE(cpu.v), ONE(cpu.m), ONE(cpu.xf), ONE(cpu.dec), ONE(cpu.i), ONE(cpu.z), ONE(cpu.c), ONE(cpu.e),
    ONE(mclk), ONE(next_event), ONE(frame_target), ONE(beam_event), ONE(irq_at), ONE(fastrom), ONE(ppu_mosaic_counter), ONE(ev_kind),
    ONE(nmi_count), ONE(nmi_lock), ONE(nmi_ready), ONE(hdma_pending), ONE(hdma_delay), ONE(irq_line), ONE(irq_ready), ONE(irq_step),
    ROW(snes.wram), ROW(snes.vram), ROW(snes.cgram), ROW(snes.oam), ROW(snes.sram), ROW(snes.ppureg),
    ONE(snes.vram_addr), ONE(snes.vmain), ONE(snes.oam_addr), ONE(snes.oam_latch), ONE(snes.oam_reload), ONE(snes.vram_latch),
    ROW(snes.m7), ONE(snes.m7hofs), ONE(snes.m7vofs), ONE(snes.m7_latch),
    ONE(snes.hv_h), ONE(snes.hv_v), ONE(snes.hv_latched), ONE(snes.hv_hi_h), ONE(snes.hv_hi_v),
    ONE(snes.cg_addr), ONE(snes.cg_latch), ONE(snes.wram_port), ROW(snes.hofs), ROW(snes.vofs), ONE(snes.scroll_prev), ONE(snes.hofs_prev),
    ONE(snes.fixed_r), ONE(snes.fixed_g), ONE(snes.fixed_b),
    ROW(snes.hdma_done), ROW(snes.hdma_do),
    ONE(snes.nmitimen), ONE(snes.hdmaen), ONE(snes.memsel), ONE(snes.wrmpya), ONE(snes.wrdivb), ONE(snes.wrdiv), ONE(snes.rddiv), ONE(snes.rdmpy),
    BYTES(snes.dmareg), ROW(snes.joy), ONE(snes.open_bus), ONE(snes.ppu1_bus), ONE(snes.ppu2_bus), ONE(snes.next_op), ONE(snes.wrio),
    ONE(snes.line), ONE(snes.line_start), ONE(snes.autojoy_start), ONE(snes.autojoy_end), ONE(snes.nmi_flag), ONE(snes.irq_flag),
    ONE(snes.htime), ONE(snes.vtime), ONE(frame_number),
};
enum { FIELDS = sizeof fields / sizeof *fields, HEAD = 6 * 4 };      /* magic, version, address, kind, timing model, bytes of the sound CPU */
enum { IN_WAI, AT_RESET };

static size_t fields_size(void)
{
    static size_t n;
    if (!n) for (int i = 0; i < FIELDS; i++) n += (size_t)fields[i].size * fields[i].count;
    return n;
}

static uint64_t number_at(const void *p, unsigned size)
{
    switch (size) {
    case 1: return *(const uint8_t *)p;
    case 2: return *(const uint16_t *)p;
    case 4: return *(const uint32_t *)p;
    default: return *(const uint64_t *)p;
    }
}
static void put(uint8_t **to, uint64_t v, unsigned size) { while (size--) { *(*to)++ = (uint8_t)v; v >>= 8; } }
static uint64_t get(const uint8_t **from, unsigned size)
{
    uint64_t v = 0;
    for (unsigned i = 0; i < size; i++) v |= (uint64_t)*(*from)++ << (8 * i);
    return v;
}

size_t state_save(uint8_t **out, uint32_t resume_pc)
{
    StateHandler *sh = sh_init(true, NULL, 0);
    apu_glue_state(sh);
    size_t n = HEAD + fields_size() + (size_t)sh->offset;
    uint8_t *b = malloc(n), *p = b;
    if (!b) { sh_free(sh); *out = NULL; return 0; }
    put(&p, MAGIC, 4); put(&p, VERSION, 4); put(&p, resume_pc, 4); put(&p, IN_WAI, 4); put(&p, sw[SW_CYCLE_TIMING] != 0, 4); put(&p, (uint64_t)sh->offset, 4);
    frame_number = snes.frame;
    for (const Field *f = fields; f < fields + FIELDS; f++) {
        if (f->size == 1) { memcpy(p, f->at, f->count); p += f->count; }
        else for (uint32_t i = 0; i < f->count; i++) put(&p, number_at((uint8_t *)f->at + i * f->size, f->size), f->size);
    }
    memcpy(p, sh->data, (size_t)sh->offset);
    sh_free(sh);
    *out = b;
    return n;
}

/* the value of a field that is a single number, in a block of the right size */
static uint64_t value(const uint8_t *b, const void *field)
{
    b += HEAD;
    for (const Field *f = fields; f < fields + FIELDS; f++) {
        if (f->at == field) return get(&b, f->size);
        b += (size_t)f->size * f->count;
    }
    return UINT64_MAX;
}

const char *state_difference(const uint8_t *a, const uint8_t *b, size_t n)
{
    static char text[100];
    size_t at = HEAD;
    if (memcmp(a, b, HEAD)) return "the head";
    for (const Field *f = fields; f < fields + FIELDS; f++) {
        for (uint32_t i = 0; i < f->count; i++, at += f->size)
            if (f->at != snes.sram && memcmp(a + at, b + at, f->size)) {
                snprintf(text, sizeof text, "%s[%X]: %llX, %llX", f->name, (unsigned)i, (unsigned long long)get(&(const uint8_t *){a + at}, f->size), (unsigned long long)get(&(const uint8_t *){b + at}, f->size));
                return text;
            }
    }
    for (size_t i = at; i < n; i++) if (a[i] != b[i]) { snprintf(text, sizeof text, "the sound CPU's part, byte %zX: %02X, %02X", i - at, a[i], b[i]); return text; }
    return NULL;
}

/* The sound CPU's part, unpacked beside the one in use: numbers the emulation uses as an index must be in range. */
static int sound_part_good(const uint8_t *b, size_t n)
{
    static LakeHost host;
    static Apu *spare;
    enum { GLUE = 8 + 8 + 5 };                          /* apu_glue_state adds these behind it */
    static int wanted;
    if (!spare) {
        spare = apu_init(&host);
        apu_reset(spare);
        StateHandler *sh = sh_init(true, NULL, 0);
        apu_handleState(spare, sh);
        wanted = sh->offset + GLUE;
        sh_free(sh);
    }
    if (n != (size_t)wanted) return 0;
    StateHandler *sh = sh_init(false, b, (int)n);
    apu_handleState(spare, sh);
    sh_free(sh);
    const Dsp *d = spare->dsp;
    int good = d->noiseRate < 32 && d->firBufferIndex < 8;
    for (int i = 0; i < 8; i++) {
        const DspChannel *c = &d->channel[i];
        good &= c->bufferOffset < 12 && c->adsrState < 4 && c->startDelay <= 5;
        for (int k = 0; k < 4; k++) good &= c->adsrRates[k] < 32;
    }
    return good;
}

const char *state_problem(const uint8_t *b, size_t n)
{
    static const char broken[] = "The state is damaged.";
    const uint8_t *p = b;
    if (n < HEAD || get(&p, 4) != MAGIC) return "This is not a saved state of this program.";
    if (get(&p, 4) != VERSION) return "The state was made by another version of this program.";
    uint64_t resume = get(&p, 4), kind = get(&p, 4), timing = get(&p, 4), sound = get(&p, 4);
    if (n != HEAD + fields_size() + sound || resume > 0xFFFFFF || kind > AT_RESET || timing > 1) return broken;
    uint64_t now = value(b, &mclk), beam = value(b, &beam_event), start = value(b, &snes.line_start), irq = value(b, &irq_at);
    enum { SECOND = 21477270 };
    if (now >> 50 || start > now + SECOND || now > start + SECOND || value(b, &snes.line) >= 262 || value(b, &ev_kind) > 5 || value(b, &irq_step) > 2
        || value(b, &snes.wram_port) > 0x1FFFF || value(b, &snes.cg_addr) > 0x1FF || value(b, &ppu_mosaic_counter) > 0xFF) return broken;
    if (timing && (beam > now + SECOND || now > beam + SECOND || (irq != UINT64_MAX && (irq > now + SECOND || now > irq + SECOND)))) return broken;
    if (!timing && value(b, &frame_target) > now + SECOND) return broken;
    p = b + n - 21;                                     /* where the sound CPU's clock stands: it must fit the console's */
    uint64_t done = sound >= 21 ? get(&p, 8) : 0;
    double should = (double)now * 32040 * 32 / 21477270;
    if ((double)done > should + 100000 || (double)done < should - 1100000) return broken;
    return sound_part_good(b + n - sound, sound) ? NULL : broken;
}

/* ---- going on from a state ---- */
static jmp_buf top;
static uint32_t resume_at, resume_kind;

void op_wai(uint32_t next);
void game_top(uint32_t reset_pc)
{
    volatile uint32_t pc = reset_pc;
    if (setjmp(top)) {
        if (resume_kind == AT_RESET) pc = resume_at;
        else { op_wai(resume_at + 1); pc = g_pc; }      /* a state is taken inside a wai: go on in there */
    }
    game_run(pc);
}

static int load(const uint8_t *b, size_t n, int keep_battery)
{
    const uint8_t *p = b;
    uint8_t battery[sizeof snes.sram];
    if (n < HEAD || get(&p, 4) != MAGIC || get(&p, 4) != VERSION) return 0;
    resume_at = (uint32_t)get(&p, 4); resume_kind = (uint32_t)get(&p, 4);
    int timing = (int)get(&p, 4);
    size_t sound = (size_t)get(&p, 4);
    if (n != HEAD + fields_size() + sound) return 0;
    memcpy(battery, snes.sram, sizeof battery);
    for (const Field *f = fields; f < fields + FIELDS; f++) {
        if (f->size == 1) { memcpy(f->at, p, f->count); p += f->count; continue; }
        for (uint32_t i = 0; i < f->count; i++) {
            void *to = (uint8_t *)f->at + i * f->size;
            uint64_t v = get(&p, f->size);
            if (f->size == 2) *(uint16_t *)to = (uint16_t)v;
            else if (f->size == 4) *(uint32_t *)to = (uint32_t)v;
            else *(uint64_t *)to = v;
        }
    }
    snes.frame = (unsigned long)frame_number;
    if (keep_battery) memcpy(snes.sram, battery, sizeof battery);
    StateHandler *sh = sh_init(false, p, (int)sound);
    apu_glue_state(sh);
    sh_free(sh);
    if (resume_kind == IN_WAI) timing_resume(timing);   /* the wai's own work is still to do */
    longjmp(top, 1);
}
int state_load(const uint8_t *b, size_t n) { return load(b, n, 0); }
int state_load_keep_battery(const uint8_t *b, size_t n) { return load(b, n, 1); }

/* ---- off and on again ---- */
static uint8_t *first;
static size_t first_n;
void state_power_on(uint32_t reset_pc)
{
    first_n = state_save(&first, reset_pc);
    if (first) first[12] = AT_RESET;
}
void state_reset(void) { if (first) load(first, first_n, 1); }

/* ---- is the table complete? ---- */
static const char *gap(const char *what, const uint8_t *base, size_t from, size_t to)
{
    static char text[80];
    for (size_t at = from; at < to; ) {
        const Field *in = NULL, *next = NULL;
        for (const Field *f = fields; f < fields + FIELDS; f++) {
            const uint8_t *p = f->at;
            if (p == base + at) in = f;
            else if (p > base + at && p < base + to && (!next || p < (const uint8_t *)next->at)) next = f;
        }
        if (in) { at += (size_t)in->size * in->count; continue; }
        size_t end = next ? (size_t)((const uint8_t *)next->at - base) : to;
        if (end - at >= (next ? next->size : 8)) {      /* more than what aligning the next member needs */
            snprintf(text, sizeof text, "%s: bytes %zu to %zu are not in the state", what, at, end - 1);
            return text;
        }
        at = end;
    }
    return NULL;
}
const char *state_unlisted(void)
{
    const char *g = gap("Cpu", (const uint8_t *)&cpu, 0, sizeof cpu);
    if (!g) g = gap("Snes", (const uint8_t *)&snes, 0, offsetof(Snes, rom));
    if (!g) g = gap("Snes", (const uint8_t *)&snes, offsetof(Snes, rom_size) + sizeof snes.rom_size, offsetof(Snes, frame));
    if (!g && offsetof(Snes, frame) + sizeof snes.frame + 8 <= sizeof snes) g = "Snes: something behind `frame` is not in the state";
    return g;
}
