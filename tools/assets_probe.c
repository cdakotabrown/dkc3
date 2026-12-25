/* The original's code alone (translated, no readable C), with eyes on its data. Built by tools/assets_probe.py into build/assets/probe/; docs/assets.md.
 *
 * Play (the arguments of the headless program):  PROBE_WATCH=<file>  at the end, every byte of the ROM that was read as data, in records of four
 *                                                    32-bit numbers: offset, bytes, who | register << 8, reader. who: 1 CPU, 2 DMA, 4 HDMA;
 *                                                    reader: the lowest address of an instruction that read it (for DMA: of the one that was running);
 *                                                    register: where a DMA sent it ($18 VRAM, $22 colours, $04 sprites, $80 work memory)
 *                                                PROBE_HOOKS=BB8632:3,B79D35:3,...  (address:bytes of its return address) each call of these routines:
 *                                                    "U <routine> <A> <X> <Y> <DB> -> <A> <X> <Y> <lowest and highest ROM offset read> <reads of ROM> [<from>-<to>:<crc32> ...]"
 *                                                    with the stretches of work memory from $2200 on that it wrote, and the CRC-32 of what stands there afterwards
 * Calls:  PROBE_CALLS=<file> <rom>               runs single routines of the ROM on a machine that has only been switched on. Lines of the file:
 *                                                    Z                      work memory cleared
 *                                                    W <address> <byte>     a byte of work memory (0-1FFFF)
 *                                                    C <routine> <A> <X> <Y> <DB> <2|3>   call it (2: it ends with rts, 3: with rtl); prints a line U as above
 *                                                    D <address> <bytes>    prints "D <address> <bytes> <crc32>" of work memory
 * No byte of the game is in this file. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cpu.h"
#include "snes.h"
#include "profile.h"
#include "native.h"

/* ---- no readable C in this program --------------------------------------------------------------------- */
int native_mode, bus_watch;
const Native native_table[] = {{0xFFFFFFFF, 0, 0, 0, 0, 0, 0, 0}};
const int native_count = 0;
int native_call(uint32_t pc) { (void)pc; return 0; }
void native_init(void) {}
void native_report(void) {}
void native_force(void) {}
void bus_note_read(uint32_t a) { (void)a; }
void bus_note_ram_write(uint32_t a) { (void)a; }
void bus_note_write(uint32_t a, uint8_t v) { (void)a; (void)v; }
int bus_port_read(uint8_t *v, int have) { (void)v; (void)have; return 0; }

/* ---- what is read --------------------------------------------------------------------------------------- */
#define ROM_SIZE 0x400000
enum { BY_CPU = 1, BY_DMA = 2, BY_HDMA = 4 };
static uint8_t who[ROM_SIZE], sent_to[ROM_SIZE];
static uint32_t reader[ROM_SIZE];
static uint32_t probe_pc;
static int reading_as, reading_to;
static uint32_t call_first = ~0u, call_last, call_read;

const uint8_t *probe_rom(const uint8_t *p)             /* bus.c, patched: every read of the ROM by way of the bus */
{
    uint32_t at = (uint32_t)(p - snes.rom);
    int as = reading_as ? reading_as : BY_CPU;
    if (!who[at] || probe_pc < reader[at]) reader[at] = probe_pc;
    who[at] |= as;
    if (as == BY_DMA) sent_to[at] = reading_to;
    if (at < call_first) call_first = at;
    if (at > call_last) call_last = at;
    call_read++;
    return p;
}
uint8_t dma_bus_read(uint32_t ea);
uint8_t probe_dma_read(uint32_t ea, uint8_t reg) { reading_as = BY_DMA; reading_to = reg; uint8_t v = dma_bus_read(ea); reading_as = 0; return v; }
uint8_t probe_hdma_read(uint32_t ea) { reading_as = BY_HDMA; uint8_t v = dma_bus_read(ea); reading_as = 0; return v; }

static void write_watch(void)                           /* records of four 32-bit numbers: offset, bytes, who | register << 8, reader */
{
    const char *path = getenv("PROBE_WATCH");
    FILE *f = path ? fopen(path, "wb") : NULL;
    if (!f) return;
    for (uint32_t at = 0; at < ROM_SIZE; ) {
        if (!who[at]) { at++; continue; }
        uint32_t end = at + 1;
        while (end < ROM_SIZE && who[end] == who[at] && reader[end] == reader[at] && sent_to[end] == sent_to[at]) end++;
        uint32_t rec[4] = {at, end - at, who[at] | (uint32_t)sent_to[at] << 8, reader[at]};
        fwrite(rec, sizeof rec, 1, f);
        at = end;
    }
    fclose(f);
}

/* ---- what a routine leaves ------------------------------------------------------------------------------ */
static uint8_t wrote[0x20000];
static int tracking;
void probe_wrote(uint32_t at) { if (tracking) wrote[at & 0x1FFFF] = 1; }

static struct { uint32_t pc; int ret; } hooks[32];
static int nhooks;
static uint8_t hook_low[0x10000];
static struct { uint32_t pc; uint16_t a, x, y, s; uint8_t db; int ret; } call;
static int in_call;

static uint32_t crc32_of(const uint8_t *p, size_t n)
{
    uint32_t c = ~0u;
    for (size_t i = 0; i < n; i++) { c ^= p[i]; for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320 & -(c & 1)); }
    return ~c;
}
static void call_begin(uint32_t pc, int ret)
{
    call.pc = pc; call.a = cpu.a; call.x = cpu.x; call.y = cpu.y; call.s = cpu.s; call.db = cpu.db; call.ret = ret;
    memset(wrote, 0, sizeof wrote);
    in_call = tracking = 1; call_first = ~0u; call_last = 0; call_read = 0;
}
static void call_end(void)
{
    in_call = tracking = 0;
    printf("U %06X %04X %04X %04X %02X -> %04X %04X %04X %06X %06X %X", call.pc, call.a, call.x, call.y, call.db, cpu.a, cpu.x, cpu.y, call_first & 0xFFFFFF, call_last, call_read);
    for (uint32_t at = 0x2200; at < 0x20000; ) {
        if (!wrote[at]) { at++; continue; }
        uint32_t end = at;
        while (end < 0x20000 && wrote[end]) end++;
        printf(" %05X-%05X:%08X", at, end, crc32_of(snes.wram + at, end - at));
        at = end;
    }
    printf("\n");
}

/* ---- colours: PROBE_COLOURS=<file> --------------------------------------------------------------------- */
/* Every 8th logic frame each tile that a layer or a sprite names, with the colours it takes. At the end one line for each pair,
 * "T <CRC-32 of the tile> <bits a dot> <CRC-32 of its colours> <how often>", and for each set of colours "C <CRC-32> <the words>" (15 colours, or 3 for tiles of 2 bits).
 * The way is that of ../dkc2 (pc/src/assets_watch.c); the picture chip's registers as in the console's general documentation. */
typedef struct { uint32_t tile, colours, count; uint8_t bits; } Shown;
enum { SHOWN = 1 << 19, SETS = 1 << 14 };
static Shown shown[SHOWN];
static struct { uint32_t sum; uint8_t n, used, c[30]; } sets[SETS];
static const char *colour_path;

static void write_colours(void)
{
    FILE *f = fopen(colour_path, "w");
    if (!f) return;
    for (int i = 0; i < SETS; i++) if (sets[i].used) {
        fprintf(f, "C %08X ", (unsigned)sets[i].sum);
        for (int k = 0; k < sets[i].n; k++) fprintf(f, "%02X", sets[i].c[k]);
        fprintf(f, "\n");
    }
    for (int i = 0; i < SHOWN; i++) if (shown[i].count) fprintf(f, "T %08X %d %08X %u\n", (unsigned)shown[i].tile, shown[i].bits, (unsigned)shown[i].colours, (unsigned)shown[i].count);
    fclose(f);
}
static uint32_t note_set(const uint8_t *c, int n)
{
    uint32_t sum = crc32_of(c, n);
    for (uint32_t i = sum % SETS, tries = 0; tries < 256; i = (i + 1) % SETS, tries++) {
        if (sets[i].used && sets[i].sum != sum) continue;
        if (!sets[i].used) { sets[i].used = 1; sets[i].sum = sum; sets[i].n = n; memcpy(sets[i].c, c, n); }
        break;
    }
    return sum;
}
static void note_tile(uint32_t at, int bits, uint32_t colours)
{
    uint8_t tile[32];
    int any = 0;
    for (int i = 0; i < 8 * bits; i++) any |= tile[i] = snes.vram[(at + i) & 0xFFFF];
    if (!any) return;
    uint32_t sum = crc32_of(tile, 8 * bits);
    for (uint32_t i = (sum ^ colours * 31u ^ (uint32_t)bits) % SHOWN, tries = 0; tries < 64; i = (i + 1) % SHOWN, tries++) {
        Shown *s = &shown[i];
        if (s->count && (s->tile != sum || s->colours != colours || s->bits != bits)) continue;
        *s = (Shown){ sum, colours, s->count + 1, (uint8_t)bits };
        return;
    }
}
static void colour_watch(void)
{
    static unsigned long frame;
    if (!colour_path) {
        colour_path = getenv("PROBE_COLOURS") ? getenv("PROBE_COLOURS") : "";
        if (*colour_path) atexit(write_colours);
    }
    if (!*colour_path || frame++ % 8) return;
    const uint8_t *reg = snes.ppureg;
    if (reg[0] & 0x80) return;                           /* the screen is off */
    uint32_t sum4[16], sum2[32];
    int have4[16] = { 0 }, have2[32] = { 0 };
    static const uint8_t bits_of[8][4] = { { 2, 2, 2, 2 }, { 4, 4, 2 }, { 4, 4 }, { 8, 4 }, { 8, 2 }, { 4, 2 }, { 4 }, { 0 } };
    int mode = reg[5] & 7;
    for (int layer = 0; layer < 4; layer++) {
        int bits = bits_of[mode][layer];
        if (bits != 2 && bits != 4) continue;
        if (!((reg[0x2C] | reg[0x2D]) >> layer & 1)) continue;
        uint32_t map = (reg[7 + layer] & 0xFC) << 9, tiles = (reg[0x0B + layer / 2] >> (layer & 1) * 4 & 15) << 13;
        static const int screens[4] = { 1, 2, 2, 4 };
        for (int i = 0; i < screens[reg[7 + layer] & 3] * 1024; i++) {
            uint32_t e = snes.vram[(map + 2 * i) & 0xFFFF] | snes.vram[(map + 2 * i + 1) & 0xFFFF] << 8;
            int row = e >> 10 & 7;
            if (bits == 4) {
                if (!have4[row]) { have4[row] = 1; sum4[row] = note_set(snes.cgram + 32 * row + 2, 30); }
                note_tile(tiles + (e & 0x3FF) * 32, 4, sum4[row]);
            } else {
                int quad = (mode ? 0 : 8 * layer) + row;
                if (!have2[quad]) { have2[quad] = 1; sum2[quad] = note_set(snes.cgram + 8 * quad + 2, 6); }
                note_tile(tiles + (e & 0x3FF) * 16, 2, sum2[quad]);
            }
        }
    }
    if (!((reg[0x2C] | reg[0x2D]) & 0x10)) return;
    uint32_t base = (reg[1] & 7) << 14, gap = ((reg[1] >> 3 & 3) + 1) << 13;
    for (int i = 0; i < 128; i++) {
        const uint8_t *o = snes.oam + 4 * i;
        if (o[1] >= 0xE0 && o[1] < 0xF1) continue;       /* below the picture */
        int large = snes.oam[0x200 + i / 4] >> (i % 4 * 2 + 1) & 1, n = o[2], row = 8 + (o[3] >> 1 & 7);
        if (!have4[row]) { have4[row] = 1; sum4[row] = note_set(snes.cgram + 32 * row + 2, 30); }
        for (int k = 0; k < (large ? 4 : 1); k++) {
            int t = ((n & 0xF0) + (k & 2) * 8) & 0xF0; t |= (n + (k & 1)) & 15;
            note_tile(base + t * 32 + (o[3] & 1 ? gap : 0), 4, sum4[row]);
        }
    }
}

void trace_step(uint32_t pc)                            /* before every instruction (-DPC_TRACE in the translated code) */
{
    probe_pc = pc;
    if (pc == 0x808397 || pc == 0x8083BD) colour_watch();   /* a frame's logic is over: memory of the picture chip is as the last picture showed it */
    if (in_call) { if (cpu.s == (uint16_t)(call.s + call.ret) || cpu.s > call.s + 3) call_end(); else return; }
    if (hook_low[pc & 0xFFFF])
        for (int i = 0; i < nhooks; i++) if (hooks[i].pc == pc) { call_begin(pc, hooks[i].ret); break; }
}

/* ---- single calls --------------------------------------------------------------------------------------- */
static int run_calls(const char *script, const char *rom_path)
{
    static uint8_t rom[ROM_SIZE];
    FILE *f = fopen(rom_path, "rb");
    if (!f || fread(rom, 1, sizeof rom, f) != sizeof rom) { fprintf(stderr, "%s: not a ROM of 4 MiB\n", rom_path); return 1; }
    fclose(f);
    if (!(f = fopen(script, "r"))) { perror(script); return 1; }
    snes_init(rom, sizeof rom);
    timing_set_mode(0);
    char line[256];
    while (fgets(line, sizeof line, f)) {
        unsigned a, b, c, d, e, g;
        if (line[0] == 'Z') memset(snes.wram, 0, sizeof snes.wram);
        else if (sscanf(line, "W %x %x", &a, &b) == 2) snes.wram[a & 0x1FFFF] = b;
        else if (sscanf(line, "D %x %x", &a, &b) == 2) printf("D %05X %X %08X\n", a, b, crc32_of(snes.wram + (a & 0x1FFFF), b));
        else if (sscanf(line, "C %x %x %x %x %x %u", &a, &b, &c, &d, &e, &g) == 6) {
            cpu.e = cpu.m = cpu.xf = cpu.dec = 0; cpu.i = 1;
            cpu.d = 0; cpu.s = 0x01FF; cpu.db = e; cpu.a = b; cpu.x = c; cpu.y = d;
            const uint32_t back = 0x80FFFF;             /* what a jsl from bank $80 would leave: never reached as code */
            cpu.k = back >> 16;
            if (g == 3) push8(cpu.k);
            push16((uint16_t)(back - 1));
            cpu.k = a >> 16;
            uint16_t s = cpu.s;
            g_pc = a;
            call_begin(a, g);
            unsigned long steps = 0;
            while (in_call && ++steps < 50000000) {
                if (cpu.s == (uint16_t)(s + g)) { call_end(); break; }      /* trace_step sees it only at the next instruction, and there is none */
                game_step();
            }
            if (in_call) { in_call = tracking = 0; printf("U %06X does not return\n", a); }
        } else if (line[0] != '\n' && line[0] != '#') { fprintf(stderr, "not understood: %s", line); return 1; }
    }
    fclose(f);
    return 0;
}

int game_main(int argc, char **argv);                   /* main.c, compiled with -Dmain=game_main */
int main(int argc, char **argv)
{
    setvbuf(stdout, NULL, _IOFBF, 1 << 16);
    if (getenv("PROBE_CALLS")) {
        profile_init(&argc, argv, 0);
        if (argc < 2) { fprintf(stderr, "usage: PROBE_CALLS=<file> %s <rom>\n", argv[0]); return 1; }
        return run_calls(getenv("PROBE_CALLS"), argv[1]);
    }
    for (const char *p = getenv("PROBE_HOOKS"); p && *p && nhooks < 32; ) {
        char *end;
        hooks[nhooks].pc = strtoul(p, &end, 16);
        hooks[nhooks].ret = *end == ':' ? strtol(end + 1, &end, 10) : 3;
        hook_low[hooks[nhooks].pc & 0xFFFF] = 1;
        nhooks++;
        p = *end == ',' ? end + 1 : end;
        if (p == end && *end) break;
    }
    atexit(write_watch);
    return game_main(argc, argv);
}
