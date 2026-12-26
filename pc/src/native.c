/* Readable C (c/) in place of the original's routines, and the check that both do the same.
 *
 * NATIVE=1      every routine that has a NATIVE line runs as C.
 * NATIVE=check  the original stays in charge. When it enters such a routine: the original is run first, instruction by instruction, to its return;
 *               the machine is put back; the C runs on the same state; then ALL of WRAM, SRAM, VRAM, CGRAM, OAM, the picture and DMA registers, S, D,
 *               DB, the widths, the named results, and every write to the hardware in its order must be equal. Only stack bytes below the routine's
 *               own stack pointer are left out: nothing can read them but the next push. The game goes on with the original's result.
 * NATIVE_FUZZ=n after a real call, n more with 1 to 4 of the values changed that the original READ from WRAM or got in A, X, Y. States on which the
 *               original itself fails (crash, no return within the limit) are counted as "impossible", not as passed.
 * Works without cycle timing only (--enhanced): C takes no time. */
#include <setjmp.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#ifdef _WIN32       /* the comparison (NATIVE=check) is for Linux: here only so much that the file compiles (taken over from ../dkc2) */
#define sigjmp_buf jmp_buf
#define sigsetjmp(b, s) setjmp(b)
#define siglongjmp longjmp
#define SIGALRM 14
#define alarm(n) ((void)0)
#endif
#include "cpu.h"
#include "snes.h"
#include "native.h"

int native_mode;
int bus_watch;
static uint8_t *is_native;                  /* by ROM offset: a quick look before the table */
typedef struct { unsigned long calls, forced, checked, changed, fuzzed, impossible, fails; uint8_t off; } Stat;
static Stat *stat;
static unsigned long samples = 400, fuzz_n, force_n;
static int every;
static uint32_t rng = 12345;
static uint32_t rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

/* ---- what the bus tells ---- */
#define NREADS 4096
static uint32_t reads[NREADS]; static int nreads;
static uint8_t read_seen[0x20800];                                      /* from 0x20000 on: the battery memory; 1 = read first, 2 = written first */
static uint32_t fresh[0x20800]; static int nfresh;                      /* written by the original without having been read before */
typedef struct { uint32_t a; uint8_t v; } Wr;
#define NWR 200000
static Wr *wr_log[2]; static int wr_n[2], wr_side;
void bus_note_read(uint32_t a) { if (!read_seen[a]) { read_seen[a] = 1; if (nreads < NREADS) reads[nreads++] = a; } }
void bus_note_ram_write(uint32_t a) { if (!read_seen[a]) { read_seen[a] = 2; fresh[nfresh++] = a; } }
void bus_note_write(uint32_t a, uint8_t v) { if (wr_n[wr_side] >= NWR) cpu_fail("check: more hardware writes than can be kept", g_pc); wr_log[wr_side][wr_n[wr_side]] = (Wr){a, v}; wr_n[wr_side]++; }

/* the answers of the sound CPU: the C gets the ones the original got (bus_watch 8) */
#define NPORTS 1000000
static uint8_t ports[NPORTS]; static int nports, port_at;
int bus_port_read(uint8_t *v, int have)
{
    if (have) {
        if (nports >= NPORTS) cpu_fail("check: more answers of the sound CPU than can be kept", g_pc);     /* a failure, never a shorter comparison */
        ports[nports++] = *v;
        return 0;
    }
    if (!(bus_watch & 8)) return 0;
    if (port_at >= nports) cpu_fail("check: the C reads the sound ports more often than the original", g_pc);
    *v = ports[port_at++];
    return 1;
}

/* ---- the machine, saved and put back ---- */
typedef struct { Snes s; Cpu c; uint64_t mclk, next_event; uint32_t pc; } Machine;
static Machine before, truth;
static void keep(Machine *m) { m->s = snes; m->c = cpu; m->mclk = mclk; m->next_event = next_event; m->pc = g_pc; }
static void put(const Machine *m) { snes = m->s; cpu = m->c; mclk = m->mclk; next_event = m->next_event; g_pc = m->pc; }

static sigjmp_buf out;
static volatile int guarded; static const char *why; static char why_buf[128];
extern int (*cpu_fail_hook)(const char *what, uint32_t pc);
static int on_cpu_fail(const char *what, uint32_t pc)
{
    if (!guarded) return 0;
    snprintf(why_buf, sizeof why_buf, "%s at $%06X", what, pc); why = why_buf;
    siglongjmp(out, 1);
}
static void on_signal(int sig)
{
    if (!guarded) { signal(sig, SIG_DFL); raise(sig); return; }
    why = sig == SIGALRM ? "no end within a second" : "memory fault"; siglongjmp(out, 1);
}

static const Native *find(uint32_t pc)
{
    int lo = 0, hi = native_count - 1;
    while (lo <= hi) { int m = (lo + hi) / 2; if (native_table[m].addr == pc) return &native_table[m]; if (native_table[m].addr < pc) lo = m + 1; else hi = m - 1; }
    return NULL;
}
static uint32_t return_address(int ret)     /* of the routine just entered */
{
    if (ret == 0) return (snes.wram[OBJ_RETURN] | snes.wram[OBJ_RETURN + 1] << 8 | (uint32_t)snes.wram[OBJ_RETURN + 2] << 16);   /* objects: jml [$04F5] */
    uint16_t r = snes.wram[(cpu.s + 1) & 0x1FFF] | snes.wram[(cpu.s + 2) & 0x1FFF] << 8;
    uint8_t k = ret == 3 ? snes.wram[(cpu.s + 3) & 0x1FFF] : cpu.k;
    return (uint32_t)k << 16 | (uint16_t)(r + 1);
}
/* LEAVE: a routine that ends a mode does not return. It jumps to the kernel, which files what the next frame runs: $808003 and $80803C with their targets, or $808006, the end of each frame of a mode. */
static uint32_t kernel_end(uint32_t pc)     /* one name for both entries of each; 0 = goes on */
{
    switch (pc | 0x800000) {
    case 0x808003: case 0x8083C3: return 0x808003;
    case 0x80803C: case 0x80839D: return 0x80803C;
    case 0x808006: case 0x808384: return 0x808006;       /* the plain end of a frame: the mode stays */
    case 0x808387: return 0x808387;                      /* the same without the DMA for the sprites ($80B33D) */
    case 0x8082EC: return 0x8082EC;                      /* the game begins again with the logos ($80B711, $B49D38) */
    }
    return 0;
}
static uint32_t leaves_to;
void leave_to(uint32_t addr) { leaves_to = addr; }

/* GO, IRQ (c/game.h; from ../dkc1, docs/frames.md there): the machinery around a frame. Such a routine never returns; its C sets g_pc, cpu.k and cpu.s itself. The original's run of a GO
 * routine is over at a `wai` (not run: there the game sleeps), at the entry of another GO routine and behind `jml [$004E]`, which begins the mode; that of an IRQ routine behind
 * its `jmp (address)` or its `rti`. Then the place, all registers and flags, S and all memory must be equal, but for the stack that is free again. */
enum { GO = 4, IRQ = 5 };
#define NEVER(n) ((n)->ret == GO || (n)->ret == IRQ)
/* What the translated code tells the program (tools/recomp.py: hook_logic_done, HOOKS) and the interpreter does not: the C of a GO routine says it at the same places. Inside a
 * comparison it is only noted, and native_call() passes it on when the call is done. */
static uint32_t over_at; static int mode_was_set;
void native_frame_over(uint32_t last) { if (guarded) over_at = last; else hook_logic_done(last); }
void native_mode_is_set(void) { if (guarded) mode_was_set = 1; else hook_mode_change(); }

/* An object can end the level from inside of the objects' loop: it jumps to the kernel, and whoever called the loop is never returned to. If C called it (original()),
 * that C is left in the middle, too: original_pushed() sees the kernel's address and jumps back here, to the outermost C routine that is running (found by scene, 2026-12-24). */
static sigjmp_buf leave_buf; static int in_c;
/* The same with the return of that outermost routine itself: original code called by it that takes the stack down to there and goes on at its return address has returned for it
 * (found by engine: the objects' loop $BBB8A5 with an object whose routine is no code). Without this only the original's side stopped there. */
static uint32_t outer_back; static uint16_t outer_s; static int outer_ret;
extern uint8_t sound_echo; extern int sound_echoed;                 /* bus.c */

static void run_c(const Native *n)
{
    uint32_t back = n->ret == 1 || NEVER(n) ? 0 : return_address(n->ret);
    int outermost = !in_c, mode = native_mode, watch = bus_watch;
    if (outermost) {
        in_c = 1; outer_back = back; outer_s = cpu.s + n->ret; outer_ret = NEVER(n) ? 1 : n->ret;
        if (sigsetjmp(leave_buf, 0)) {
            in_c = 0; native_mode = mode; bus_watch = watch; cpu.k = leaves_to >> 16; g_pc = leaves_to;
            return;
        }
    }
    leaves_to = 0;
    n->fn();
    if (outermost) in_c = 0;
    if (NEVER(n)) return;
    if (n->ret == 1 || leaves_to) {             /* a routine that returns on some ways only may use leave_to(), too, as the last thing it does ($808769) */
        if (!kernel_end(leaves_to)) cpu_fail("LEAVE without leave_to($808003, $80803C, $808006, $808387 or $8082EC)", n->addr);
        back = leaves_to;
    } else cpu.s += n->ret;
    cpu.k = back >> 16; g_pc = back;
}
/* what a LEAVE hands to the kernel depends on the way out it took: $808003 files A and X, $80803C files A, the others nothing */
static int results_of(const Native *n)
{
    uint32_t end = kernel_end(g_pc);
    return (end && n->ret != 1 ? 0 /* nobody is returned to, so nobody reads them */ : n->results) | (end == 0x808003 ? 3 : end == 0x80803C ? 1 : 0);
}
/* the original, one instruction after the other, to its return; 0 = it did not come back */
uint8_t *native_cover;                      /* by ROM offset: instructions of the original that ran in a comparison (NATIVE_COVER=file) */
static int new_path;                        /* the last run reached some for the first time */
static int low_1, low_2;                    /* GO, IRQ: the lowest S that run had before it set a new stack (-1: it set none), and since then */
static int run_original(const Native *n, unsigned long limit)
{
    new_path = 0;
    const int never = NEVER(n);
    low_1 = -1; low_2 = cpu.s;
    uint32_t back = n->ret == 1 || never ? 0 : return_address(n->ret); uint16_t s = cpu.s + n->ret;
    if ((cpu.k ^ n->addr >> 16) != 0x80) cpu.k = n->addr >> 16;             /* just after reset the same ROM runs in bank $00: it goes on there */
    g_pc = (uint32_t)cpu.k << 16 | (n->addr & 0xFFFF);
    for (unsigned long i = 0; i < limit; i++) {
        if (g_pc & 0x8000 || (g_pc >> 16 & 0x7F) >= 0x40) {
            uint8_t *c = &native_cover[g_pc & 0x3FFFFF];
            if (!*c) *c = new_path = 1;
        }
        if (never) {
            uint32_t k = rom_key(g_pc); uint8_t op = k == ~0u ? 0 : snes.rom[k];
            if (n->ret == GO && (op == 0xCB || (i && op && is_native[k] == 2))) return 1;
            int ends = n->ret == GO ? op == 0xDC && snes.rom[k + 1] == 0x4E && snes.rom[k + 2] == 0x00 : op == 0x6C || op == 0x40;
            interp_one();
            if (op == 0x1B || (op == 0x9A && !cpu.xf)) { if (low_1 < 0) low_1 = low_2; low_2 = cpu.s; }         /* tcs, txs */
            if (cpu.s < low_2) low_2 = cpu.s;
            if (ends) return 1;
            continue;
        }
        interp_one();
        if (kernel_end(g_pc) || (n->ret != 1 && cpu.s == s && g_pc == back)) return 1;          /* any routine can be left for good: an object ends the level */
    }
    why = "no return";
    return 0;
}

static uint32_t return_to;
void original_pushed(uint32_t addr, int ret, const uint8_t *bytes, int n);
/* The same, but the return address on the stack is the one that the original's own call leaves: `to` is where the original goes on after it (bank included).
 * For routines that may read the stack through a pointer of an invented state: both sides then find the same bytes (anims, 2026-12-25: enemy_step_42, W001A:BB/02). */
void original_from(uint32_t addr, int ret, uint32_t to) { return_to = to; original_pushed(addr, ret, NULL, 0); }
void original(uint32_t addr, int ret) { original_pushed(addr, ret, NULL, 0); }          /* called by the C: a routine that has not been ported */
/* The same with something of its caller's on the stack: bytes[0] is pushed first, above the return address. For code that is entered in the middle and
 * takes them off itself ($B9A1A0: the condition of an animation script). */
void original_pushed(uint32_t addr, int ret, const uint8_t *bytes, int n)
{
    int mode = native_mode, watch = bus_watch; uint16_t s = cpu.s; uint8_t k = cpu.k;
    if (mode == NATIVE_CHECK) native_mode = NATIVE_OFF;
    cpu.k = addr >> 16;
    if (ret == 3) push8(k);
    uint32_t back;
    if (ret == 0) back = return_address(0);     /* OBJ: no return address on the stack, it ends with jml [$04F5] */
    else if (return_to) { push16((uint16_t)(return_to - 1)); back = return_to; return_to = 0; }      /* what the original's own jsr or jsl leaves there */
    else { push16(0xFFFE); back = (uint32_t)(ret == 3 ? k : addr >> 16) << 16 | 0xFFFF; }
    for (int i = 0; i < n; i++) push8(bytes[i]);
    g_pc = addr;
    unsigned long steps = 0;
    while (!(g_pc == back && cpu.s == s)) {
        if (in_c && (kernel_end(g_pc) || (outer_ret != 1 && g_pc == outer_back && cpu.s == outer_s))) { leaves_to = g_pc; siglongjmp(leave_buf, 1); }          /* see run_c() */
        game_step();
        if (++steps > 20000000) cpu_fail("original() does not return", addr);
    }
    cpu.k = k; native_mode = mode; bus_watch = watch;
}

static void complain(const Native *n, Stat *st, const char *what, int fuzz)
{
    st->fails++;
    if (st->fails > 3) return;
    printf("NFAIL %s $%06X%s: %s\n", n->name, n->addr, fuzz ? " (changed values)" : "", what);
    printf("      in: A=%04X X=%04X Y=%04X S=%04X D=%04X DB=%02X P m%d x%d c%d\n", before.c.a, before.c.x, before.c.y, before.c.s, before.c.d, before.c.db, before.c.m, before.c.xf, before.c.c);
}

/* ASSUME in the C (c/game.h): invented values that break it are no test case; a call of the game itself that breaks it is a failure */
static int assumed_wrong;
void native_assume(const char *what, const char *file, int line)
{
    if (!guarded) {                         /* plain play: go on, but say it once for each place: a real state of the game contradicts the C (level 113, the ride) */
        static struct { const char *file; int line; } said[256]; static int nsaid;
        if (native_mode != NATIVE_ON) return;
        for (int i = 0; i < nsaid; i++) if (said[i].line == line && !strcmp(said[i].file, file)) return;
        if (nsaid == 256) return;
        said[nsaid].file = file; said[nsaid++].line = line;
        printf("ASSUMED %s:%d frame %lu: %s\n", strrchr(file, '/') ? strrchr(file, '/') + 1 : file, line, (unsigned long)snes.frame, what);
        return;
    }
    snprintf(why_buf, sizeof why_buf, "ASSUME(%s) is wrong, %s:%d", what, strrchr(file, '/') ? strrchr(file, '/') + 1 : file, line); why = why_buf;
    assumed_wrong = 1;
    siglongjmp(out, 1);
}

static int free_from, free_to;              /* a second part of the stack that is free again (GO) */
static int diff_mem(char *msg, size_t n, const char *area, const uint8_t *orig, const uint8_t *mine, const uint8_t *was, int len, int skip_from, int skip_to)
{
    if (!memcmp(orig, mine, len)) return 0;
    int bad = 0; size_t at = strlen(msg);
    for (int i = 0; i < len; i++) {
        if (orig[i] == mine[i] || (i >= skip_from && i < skip_to) || (area[0] == 'W' && i >= free_from && i < free_to)) continue;
        if (bad++ < 8 && at < n) at += snprintf(msg + at, n - at, " %s%04X:%02X/%02X(was %02X)", area, i, orig[i], mine[i], was[i]);
    }
    return bad;
}

static int clean;                        /* env NATIVE_CLEAN=1: without the junk described below, to look for a cause */
/* The pads in a compared call. The replay hands out one value for each read of $4218; a compared call runs the routine many times. So the value is taken from
 * the replay once, in the original's run of the real call, and every other run of that call (the C's, and both with invented values) gets it again, read for
 * read. Before, no run of a compared call took a value: a frame routine that reads the pads never saw a new button there and the replay fell behind by one
 * value for each such call (found by menu: the winner's screen, where a fault planted in "Start leaves" passed). */
enum { PAD_NO, PAD_TAKE, PAD_AGAIN };
static int pad_mode, pad_n, pad_at;
static uint16_t pad_log[64][2];
void native_pad_read(int beside_a_product)
{
    extern void (*joy_read_hook)(void); extern int joy_side;
    if (pad_mode == PAD_TAKE) {
        joy_side = beside_a_product;
        joy_read_hook();
        if (!beside_a_product && pad_n < 64) { pad_log[pad_n][0] = snes.joy[0]; pad_log[pad_n++][1] = snes.joy[1]; }
    } else if (pad_mode == PAD_AGAIN) {
        if (beside_a_product && !wr_side) return;           /* the original's 16-bit read of a product: no look at the pad (bus.c, joy_side); the C makes no such read */
        if (pad_at < pad_n) { snes.joy[0] = pad_log[pad_at][0]; snes.joy[1] = pad_log[pad_at++][1]; }
    }
}
/* both versions from the state in `before`; 1 = equal, 0 = different, -1 = the original fails there. Leaves the original's result in the machine. */
extern int cmp_watch, cmp_n; extern uint16_t cmp_log[512][5];       /* build/pc/gen/interp.c */
static int compare(const Native *n, Stat *st, int fuzz)
{
    static char msg[2000];
    msg[0] = 0; why = NULL;
    wr_n[0] = wr_n[1] = 0;
    memset(read_seen, 0, sizeof read_seen);
    nreads = nfresh = 0;
    native_mode = NATIVE_OFF;
    put(&before); next_event = UINT64_MAX;
    wr_side = 0; bus_watch = fuzz ? 7 : 3; nports = 0; guarded = 1; sound_echo = snes.wram[0x06]; sound_echoed = fuzz != 0;
    if (fuzz) { pad_mode = PAD_AGAIN; pad_at = 0; } else { pad_mode = PAD_TAKE; pad_n = 0; }
    cmp_n = 0; cmp_watch = 1;
    int came_back = !sigsetjmp(out, 1) && run_original(n, fuzz ? 300000 : 20000000);
    cmp_watch = 0;
    pad_mode = PAD_NO;
    if (!came_back) {
        guarded = 0; bus_watch = 0;
        if (!fuzz) complain(n, st, why, 0);
        put(&before); native_mode = NATIVE_CHECK;
        return -1;
    }
    guarded = 0; bus_watch = 0;
    uint32_t left_at = NEVER(n) ? 0 : kernel_end(g_pc);
    keep(&truth);
    put(&before); next_event = UINT64_MAX;
    /* What the original writes without having read it does not depend on what was there. So the C finds something else there than what has to come out: a write that it forgets shows in every
     * comparison, also where the right value stood there already (world, 2026-12-24: a cleared cell that was 0 before). Not the stack page, and for an object not its way back at $04F5. */
    static uint8_t junk[0x20800];
    int dirty = 0;
    for (int i = 0; i < nfresh && !clean; i++) {
        uint32_t a = fresh[i];
        if ((a >= 0x100 && a < 0x200) || (n->ret == 0 && a >= OBJ_RETURN && a < OBJ_RETURN + 3)) continue;
        uint8_t *p = a >= 0x20000 ? snes.sram + (a & 0x7FF) : snes.wram + a, right = a >= 0x20000 ? truth.s.sram[a & 0x7FF] : truth.s.wram[a];
        *p = junk[a] = right ^ (1 + rnd() % 255);
        fresh[dirty++] = a;
    }
    wr_side = 1; bus_watch = 2 | 4 | 8; port_at = 0; guarded = 1; pad_mode = PAD_AGAIN; pad_at = 0;
    int ok = 1;
    assumed_wrong = 0;
    alarm(2);
    if (sigsetjmp(out, 1)) {
        in_c = 0;                               /* the C was cut off: its jump point is gone */
        pad_mode = PAD_NO;
        if (assumed_wrong && fuzz) { alarm(0); guarded = 0; bus_watch = 0; native_mode = NATIVE_CHECK; return -1; }
        ok = 0; snprintf(msg, sizeof msg, "the C: %s", why); }
    else run_c(n);
    alarm(0); guarded = 0; bus_watch = 0; pad_mode = PAD_NO;
    if (ok) {
        int bad = 0, low = before.c.s >= 0x100 && before.c.s < 0x2000 ? before.c.s + 1 : 0;       /* the stack below the entry's S */
        int stack_floor = low > 0x100 ? low - 0x100 : 0;
        free_from = free_to = 0;
        if (NEVER(n)) {
            /* Where only the original's `jsr`, `jsl`, `phk` and `pea` wrote and what is free again when it is over; the C has no return addresses to put there. For GO: from the lowest S up to the S at
             * the end, and where a frame's routine sets a new stack, below the S it was entered with. What the NMI had pushed above that is compared, and for IRQ everything is. */
            stack_floor = low = 0;
            if (n->ret == GO) { stack_floor = low_2 + 1; low = truth.c.s + 1; if (low_1 >= 0) { free_from = low_1 + 1; free_to = before.c.s + 1; } }
            if ((truth.pc ^ g_pc) & 0xFFFF) { bad++; snprintf(msg + strlen(msg), sizeof msg - strlen(msg), " goes on at $%06X/$%06X", truth.pc, g_pc); }
            if (truth.s.nmi_flag != snes.nmi_flag || truth.s.irq_flag != snes.irq_flag) { bad++; snprintf(msg + strlen(msg), sizeof msg - strlen(msg), " $4210/$4211 read by one side only"); }
        }
        bad += diff_mem(msg, sizeof msg, "W", truth.s.wram, snes.wram, before.s.wram, 0x20000, stack_floor, low);
        bad += diff_mem(msg, sizeof msg, "S", truth.s.sram, snes.sram, before.s.sram, 0x800, 0, 0);
        bad += diff_mem(msg, sizeof msg, "V", truth.s.vram, snes.vram, before.s.vram, 0x10000, 0, 0);
        bad += diff_mem(msg, sizeof msg, "CG", truth.s.cgram, snes.cgram, before.s.cgram, 0x200, 0, 0);
        bad += diff_mem(msg, sizeof msg, "O", truth.s.oam, snes.oam, before.s.oam, 0x220, 0, 0);
        bad += diff_mem(msg, sizeof msg, "R21", truth.s.ppureg, snes.ppureg, before.s.ppureg, 0x40, 0, 0);
        bad += diff_mem(msg, sizeof msg, "DMA", truth.s.dmareg[0], snes.dmareg[0], before.s.dmareg[0], 0x80, 0, 0);
        size_t at = strlen(msg);
        if (!NEVER(n) && kernel_end(g_pc) != left_at) { bad++; at += at < sizeof msg ? snprintf(msg + at, sizeof msg - at, " leaves to $%06X/$%06X", left_at, kernel_end(g_pc)) : 0; }
        for (int i = 0, said = 0; i < dirty; i++) {
            uint32_t a = fresh[i];
            if ((a >= 0x20000 ? snes.sram[a & 0x7FF] : snes.wram[a]) != junk[a]) continue;
            if (said++ < 4) at += at < sizeof msg ? snprintf(msg + at, sizeof msg - at, " NOT WRITTEN BY THE C: %s%04X", a >= 0x20000 ? "S" : "W", a >= 0x20000 ? a & 0x7FF : a) : 0;
        }
        int results = NEVER(n) ? 0x7F : results_of(n);
#define REG(cond, name, f) if ((cond) && truth.c.f != cpu.f) { bad++; at += at < sizeof msg ? snprintf(msg + at, sizeof msg - at, " %s:%04X/%04X", name, truth.c.f, cpu.f) : 0; }
        /* A routine that left to the kernel through the mirror (an invented object routine in a bank below $40) stands at $00xxxx on the original's side and at $80xxxx on the C's:
           kernel_end() takes both for the same place, so K is compared the same way there. Only with invented values (engine, 23:10 on 2026-12-24: run_objects, level 40, 29 differences -> 0). */
        if (left_at) { truth.c.k |= 0x80; cpu.k |= 0x80; }
        REG(1, "S", s) REG(1, "D", d) REG(1, "DB", db) REG(1, "K", k) REG(1, "m", m) REG(1, "x", xf) REG(1, "i", i) REG(1, "dec", dec)
        REG(results & 1, "A", a) REG(results & 2, "X", x) REG(results & 4, "Y", y)
        REG(results & 8, "c", c) REG(results & 16, "z", z) REG(results & 32, "n", n) REG(results & 64, "v", v)
        if ((n->results & 128) && (truth.c.a ^ cpu.a) & 0xFF) { bad++; at += at < sizeof msg ? snprintf(msg + at, sizeof msg - at, " AL:%02X/%02X", truth.c.a & 0xFF, cpu.a & 0xFF) : 0; }
        int m = wr_n[0] < wr_n[1] ? wr_n[0] : wr_n[1];
        int w = 0; while (w < m && wr_log[0][w].a == wr_log[1][w].a && wr_log[0][w].v == wr_log[1][w].v) w++;
        if (w < m || wr_n[0] != wr_n[1]) {
            bad++;
            if (at < sizeof msg) at += snprintf(msg + at, sizeof msg - at, " hardware write %d of %d/%d:", w, wr_n[0], wr_n[1]);
            if (w < m && at < sizeof msg) snprintf(msg + at, sizeof msg - at, " %04X=%02X/%04X=%02X", wr_log[0][w].a, wr_log[0][w].v, wr_log[1][w].a, wr_log[1][w].v);
        }
        if (bad) { ok = 0; if (at < sizeof msg - 40) snprintf(msg + strlen(msg), sizeof msg - strlen(msg), " | %d differences (original/C)", bad); }
    }
    if (!ok) complain(n, st, msg, fuzz);
    else if (dirty /* a C that does nothing would have left the junk */ || memcmp(truth.s.wram, before.s.wram, 0x100) || memcmp(truth.s.wram + 0x200, before.s.wram + 0x200, 0x1FE00) || wr_n[0]) st->changed++;
    truth.next_event = before.next_event;       /* the clock stays where the original got to: the sound CPU has followed it */
    put(&truth);
    native_mode = NATIVE_CHECK;
    return ok;
}

static const uint16_t EDGE[] = {0, 1, 2, 3, 4, 7, 8, 0x0F, 0x10, 0x20, 0x3F, 0x40, 0x7F, 0x80, 0xFF, 0x100, 0x101, 0x1FF, 0x200, 0x7FFF, 0x8000, 0x8001, 0xFF00, 0xFFF0, 0xFFFE, 0xFFFF};
static uint16_t odd_value(uint16_t was)
{
    switch (rnd() % 6) {
    case 0: return EDGE[rnd() % (sizeof EDGE / sizeof *EDGE)];
    case 1: return was + 1;
    case 2: return was - 1;
    case 3: return was ^ (1 << (rnd() & 15));
    case 4: return -was;
    default: return rnd();
    }
}

/* NATIVE_POISON=1 (tools/playcheck.py): registers and flags that the C does not name as results get random values. If a caller does use one of them, the
 * play goes another way than the original's: a result has been forgotten. */
static int poison;
static void spoil_unnamed(const Native *n)
{
    int r = results_of(n);
    if (!(r & 1)) cpu.a = r & 128 ? (cpu.a & 0xFF) | (rnd() & 0xFF00) : rnd();
    if (!(r & 2)) cpu.x = rnd() & (cpu.xf ? 0xFF : 0xFFFF);
    if (!(r & 4)) cpu.y = rnd() & (cpu.xf ? 0xFF : 0xFFFF);
    if (!(r & 8)) cpu.c = rnd() & 1;
    if (!(r & 16)) cpu.z = rnd() >> 3 & 1;
    if (!(r & 32)) cpu.n = rnd() >> 5 & 1;
    if (!(r & 64)) cpu.v = rnd() >> 7 & 1;
}

/* what a run of the original read, and what it compared: where invented values go, and which ones make a difference */
typedef struct { uint32_t at[NREADS]; int n; uint16_t cmp[512][5]; int ncmp; } Seen;
static void note_seen(Seen *s)
{
    s->n = nreads; memcpy(s->at, reads, nreads * sizeof *reads);
    s->ncmp = cmp_n; memcpy(s->cmp, cmp_log, sizeof cmp_log);
}
static uint8_t *cell(const Native *n, uint32_t a)   /* a byte of memory that may be invented */
{
    if (a >= 0x20000) return before.s.sram + (a & 0x7FF);
    if (a >= (uint32_t)before.c.s && a < 0x200) return NULL;            /* not the way back; the byte at S neither, since two are written */
    /* ... which for an object's routine is the pointer at $04F5. Only the object loop writes it ($B38042, $B3808A). An invented one can be an
     * address inside the routine (the shared tail $B38000): the original then counts as returned too early. Writes to it are still compared. */
    if (n->ret == 0 && a >= OBJ_RETURN - 1 && a < OBJ_RETURN + 3) return NULL;
    return before.s.wram + a;
}
/* The same for a word: none where its second byte would lie behind the array (the last byte of memory, of a mirror of the battery memory). An invented word there
 * went into whatever follows in Snes: the ROM was then read one byte off (found by menu: read_slot, player_2_from_file in replay m_timest, "S7FF:ED(00)").
 * Every place that writes two bytes takes its pointer from here. */
static uint8_t *word_cell(const Native *n, uint32_t a)
{
    if ((a & 0x207FF) == 0x207FF || a == 0x1FFFF) return NULL;
    return cell(n, a);
}
/* Takes a number that the original compared, looks for where it came from (a register, or something read: the same number, one or two beside it, or half
 * of it), and puts there what makes the comparison come out the other way. 0 = its origin was not found. */
static int plant_compared(const Native *n, const Seen *s)
{
    if (!s->ncmp) return 0;
    const uint16_t *c = s->cmp[rnd() % s->ncmp];
    uint16_t r = c[0], v = c[1], want;
    if (c[2]) want = rnd() % 3 == 0 ? r | v : rnd() % 2 ? r & ~v : r ^ (v & (1 << (rnd() & 15)));
    else want = v + (rnd() % 3 ? 0 : rnd() % 2 ? 1 : -1);
    int all = s->n + 3, from = rnd() % all;
    for (int i = 0; i < all; i++) {
        int k = (from + i) % all;
        if (k < 3) {
            uint16_t *g = k == 0 ? &before.c.a : k == 1 ? &before.c.x : &before.c.y;
            if (*g == r) { *g = before.c.xf && k ? want & 0xFF : want; return 1; }
            continue;
        }
        uint8_t *p = cell(n, s->at[k - 3]);
        if (!p) continue;
        if (c[3]) { if (*p == (uint8_t)r) { *p = want; return 1; } continue; }
        if (!word_cell(n, s->at[k - 3])) continue;
        uint16_t w = p[0] | p[1] << 8; int16_t d = w - r;
        if (d >= -2 && d <= 2) want += d;
        else if ((uint16_t)(w * 2) == r) want /= 2;
        else if (r < 0x100 && *p == r && want < 0x100) { *p = want; return 1; }
        else continue;
        p[0] = want; p[1] = want >> 8;
        return 1;
    }
    return 0;
}

/* Limits on computed numbers ("at most 3 pixels above the ground"): the number compared is nowhere in memory. So it is learned what moves it: one input
 * is changed by d alone, and a comparison whose difference then changes by d or -d hangs on it. Kept for each routine for the whole run: where the
 * comparison is, which input (a register, a byte of the object in $70, else an address) and the sign. Later the input is set so that the
 * difference becomes -1, 0 or 1. Found with two planted faults in move_with_ground that had passed. */
typedef struct { uint32_t at; uint16_t pc; int8_t sign; uint8_t kind; } Link;       /* kind 0 A, X, Y; 1 the object in $70; 2 an address */
enum { NLINKS = 96 };
typedef struct { Link l[NLINKS]; int n; } Links;
static Links *links;
static uint16_t this_obj(void) { return before.s.wram[0x70] | before.s.wram[0x71] << 8; }
static uint8_t *input(const Native *n, const Link *l)
{
    if (l->kind == 0) return (uint8_t *)(l->at == 0 ? &before.c.a : l->at == 1 ? &before.c.x : &before.c.y);
    return word_cell(n, l->kind == 1 ? (uint32_t)(uint16_t)(this_obj() + l->at) : l->at);          /* add_to() writes a word */
}
static void add_to(uint8_t *p, const Link *l, uint16_t d)
{
    uint16_t w = (p[0] | p[1] << 8) + d;
    p[0] = w; p[1] = w >> 8;
    if (l->kind == 0 && l->at && before.c.xf) p[1] = 0;
}
static int probe(const Native *n, const Seen *s, Link *l, uint16_t *d)         /* changes one input by a number that hardly comes about by chance */
{
    int k = rnd() % (s->n + 3);
    if (k < 3) { l->kind = 0; l->at = k; }
    else {
        uint32_t a = s->at[k - 3];
        l->kind = a - this_obj() < 0x6E ? 1 : 2; l->at = l->kind == 1 ? a - this_obj() : a;
    }
    uint8_t *p = input(n, l);
    if (!p) return 0;
    *d = 5 + rnd() % 20; if (rnd() % 2) *d = -*d;
    add_to(p, l, *d);
    return 1;
}
static const uint16_t *compared_at(const Seen *s, uint16_t pc)
{
    for (int i = 0; i < s->ncmp; i++) if (s->cmp[i][4] == pc && !s->cmp[i][2]) return s->cmp[i];
    return NULL;
}
static void learn(Links *t, Link l, uint16_t d, const Seen *was)       /* after the run: cmp_log against the comparisons without the change */
{
    for (int i = 0; i < cmp_n; i++) {
        const uint16_t *c = cmp_log[i], *b = c[2] ? NULL : compared_at(was, c[4]);
        if (!b) continue;
        uint16_t moved = (c[0] - c[1]) - (b[0] - b[1]), m = c[3] ? 0xFF : 0xFFFF;
        if (((moved ^ d) & m) && ((moved + d) & m)) continue;
        l.pc = c[4]; l.sign = ((moved ^ d) & m) ? -1 : 1;
        int k = 0; while (k < t->n && (t->l[k].pc != l.pc || t->l[k].kind != l.kind || t->l[k].at != l.at)) k++;
        if (k == t->n && t->n < NLINKS) t->n++;
        t->l[k < NLINKS ? k : rnd() % NLINKS] = l;
    }
}
static int plant_linked(const Native *n, const Links *t, const Seen *s)
{
    for (int tries = 0; t->n && tries < 8; tries++) {
        const Link *l = &t->l[rnd() % t->n];
        const uint16_t *c = compared_at(s, l->pc);
        uint8_t *p = c ? input(n, l) : NULL;
        if (!p) continue;
        uint16_t d = rnd() % 3 - 1 - (c[0] - c[1]);
        add_to(p, l, l->sign < 0 ? -d : d);
        return 1;
    }
    return 0;
}

/* NATIVE_STATE=1: what was invented, against the real machine: address:invented(real). In the line after the NFAIL's two. */
static void print_state(const Native *n, const Machine *tried, const Machine *real)
{
    if (!getenv("NATIVE_STATE")) return;
    printf("STATE %s:", n->name);
    for (unsigned i = 0; i < 0x20000; i++) if (tried->s.wram[i] != real->s.wram[i]) printf(" %05X:%02X(%02X)", i, tried->s.wram[i], real->s.wram[i]);
    for (unsigned i = 0; i < 0x800; i++) if (tried->s.sram[i] != real->s.sram[i]) printf(" S%03X:%02X(%02X)", i, tried->s.sram[i], real->s.sram[i]);
    printf(" A %04X(%04X) X %04X(%04X) Y %04X(%04X)\n", tried->c.a, real->c.a, tried->c.x, real->c.x, tried->c.y, real->c.y);
}

int native_call(uint32_t pc)
{
    if (!is_native[pc & 0x3FFFFF]) return 0;
    const Native *n = find(pc);
    if (!n) return 0;
    Stat *st = &stat[n - native_table];
    if (st->off) return 0;
    st->calls++;
    if (native_mode == NATIVE_ON) {
        /* the frame is over while C waits for original() to return: as in original_pushed(), seen here when the translated code gets there without a step in between */
        if (n->ret == GO && in_c) { leaves_to = (uint32_t)cpu.k << 16 | (pc & 0xFFFF); siglongjmp(leave_buf, 1); }
        run_c(n);
        if (poison && !NEVER(n)) spoil_unnamed(n);      /* GO, IRQ: all registers are results */
        return 1;
    }
    /* the first calls all, later ones now and then; a quarter is left alone, so that routines called from here are met in play themselves */
    if (st->checked >= 3 && !every && rnd() % 4 == 0) return 0;           /* NATIVE_EVERY=1: none is left alone (a call that matters, as the one frame with a new button, is then never missed by chance) */
    if (st->checked >= samples && rnd() % (1 + st->calls / samples)) return 0;
    g_pc = pc; keep(&before);
    static Machine real; real = before;
    over_at = 0; mode_was_set = 0;
    int r = compare(n, st, 0);
    const uint32_t over = n->ret == GO && snes.rom[g_pc & 0x3FFFFF] == 0xCB ? over_at ? over_at : g_pc : 0; const int set = mode_was_set;
    if (r < 0) { st->off = 2; put(&real); return 0; }          /* the check cannot be used here (it waits, or never returns) */
    st->checked++;
    static Machine result; keep(&result);
    static Seen of_real, of_base; note_seen(&of_real); of_base = of_real;
    unsigned long rounds = st->checked <= samples / 4 + 1 ? fuzz_n : fuzz_n / 8;
    static Machine base; base = real;           /* invented values that led to code not seen before are the start for further ones */
    for (unsigned long k = 0; k < rounds; k++) {
        before = k & 1 ? base : real;
        const Seen *seen = k & 1 ? &of_base : &of_real;
        Links *t = &links[n - native_table];
        static Seen start; Link l; uint16_t d = 0; int one = rnd() % 4;
        if (one == 0 && probe(n, seen, &l, &d)) start = *seen;
        else d = 0;
        for (int c = d || (one == 1 && plant_linked(n, t, seen)) ? 0 : 1 + rnd() % 4; c > 0; c--) {
            if (rnd() % 2 && plant_compared(n, seen)) continue;
            unsigned pick = rnd() % (seen->n + 3);
            if (pick < 3) {
                uint16_t *r16 = pick == 0 ? &before.c.a : pick == 1 ? &before.c.x : &before.c.y;
                *r16 = odd_value(*r16);
                if (before.c.xf) { before.c.x &= 0xFF; before.c.y &= 0xFF; }
            } else {
                uint8_t *p = word_cell(n, seen->at[pick - 3] & 0x3FFFE);
                if (!p) continue;
                uint16_t v = odd_value(p[0] | p[1] << 8);
                p[0] = v; p[1] = v >> 8;
            }
        }
        st->fuzzed++;
        static Machine tried; tried = before;
        unsigned long failed = st->fails;
        if (compare(n, st, 1) < 0) { st->impossible++; continue; }
        if (d) learn(t, l, d, &start);
        if (st->fails != failed) print_state(n, &tried, &real);
        if (new_path) { base = tried; note_seen(&of_base); if (rounds < fuzz_n * 20) rounds += fuzz_n; }
    }
    put(&result);
    if (set) hook_mode_change();
    if (over) hook_logic_done(over);            /* after the last instruction, not before it as the translated code has it */
    return 1;
}

/* A routine play has hardly met: both versions run on the machine as it is at the end of a frame, with invented arguments. The game's own state is
 * put back afterwards. Counted as "forced": it says that C and original agree, not that the game ever gets there. */
/* What the object loop and the Kongs' dispatcher hand to a routine, so that an invented call of one is not thrown away as impossible (found by kongs; the
 * tables: $B8A191 a Kong's states, 4 bytes each, and $BB8084 the types' routines, address - 1 and bank). A quarter of the calls stays without it. */
static uint16_t rom_word(uint32_t a) { return snes.rom[a & 0x3FFFFF] | snes.rom[(a + 1) & 0x3FFFFF] << 8; }
static uint16_t ram_word(uint32_t a) { return snes.wram[a] | snes.wram[a + 1] << 8; }
static void put_word(uint32_t a, uint16_t v) { snes.wram[a] = v; snes.wram[a + 1] = v >> 8; }
static void fit_object(const Native *n)
{
    if (n->ret != 0 || rnd() % 4 == 0) return;
    int two = rnd() & 1, state = -1, type = -1, m = 0;
    uint16_t lo = n->addr & 0xFFFF; uint8_t bank = n->addr >> 16;
    if (bank == 0xB8) for (int i = 0; i < 120; i++) if (rom_word(0xB8A191 + 4 * i) == lo && rnd() % ++m == 0) state = i;
    if (state < 0) for (int t = 0; t < 312; t++) if ((uint16_t)(rom_word(0xBB8084 + 4 * t) + 1) == lo && snes.rom[0x3B8086 + 4 * t] == bank && rnd() % ++m == 0) type = t;
    if (state < 0 && type < 0) return;
    put_word(0x4F9, two ? 0x8E6 : 0x878); put_word(0x4FB, two ? 0x14D2 : 0x1480); put_word(0x4FD, two ? 0x878 : 0x8E6); put_word(0x4FF, two ? 0x1480 : 0x14D2);
    put_word(0x878, 0x22C); put_word(0x8E6, 0x230);
    cpu.db = bank;
    if (state >= 0) {
        uint16_t kong = rnd() % 3 ? ram_word(0x4F9) : ram_word(0x4FD), data = kong == 0x878 ? 0x1480 : 0x14D2;
        put_word(0x70, kong); put_word(0x72, data); put_word(0x74, 0x1480 + 0x14D2 - data); put_word(0x6A, ram_word(kong + 6));
        put_word(kong + 0x38, state); cpu.a = cpu.x = state * 4; cpu.y = kong;
    } else {
        uint16_t thing = 0x878 + 0x6E * (2 + rnd() % 26), s = rnd() % 6;
        put_word(0x70, thing); put_word(thing, type * 4); put_word(thing + 0x38, s); put_word(0x6A, ram_word(thing + 6));
        cpu.a = cpu.x = s * 2; cpu.y = thing;
    }
}

void native_force(void)
{
    /* Not before a level runs with its ground's routine set ($1963; found by kongs: before that the originals end in `brk`, and the attempts were used up on
     * an empty machine), or in runs without a level not before the map. The attempts are given out over the first 600 logic frames from there, and a quarter
     * more every 1000 frames, so that a long tour tries each of its places. */
    static unsigned long ready, age;
    if (native_mode != NATIVE_CHECK || !force_n) return;
    const uint8_t *z = snes.wram;
    if (!ready && ((z[0x4E] == 0x76 && z[0x4F] == 0x80 && z[0x50] == 0xB3 && (z[0x1963] | z[0x1964])) || snes.frame >= 2600)) ready = 1;
    if (!ready) return;
    age++;
    if (rnd() % 8) return;
    unsigned long most = force_n * 20 * (age < 600 ? age : 600) / 600 + force_n * 5 * (age / 1000);
    static Machine real;
    int kept = 0;
    for (int i = 0; i < native_count; i++) {
        const Native *n = &native_table[i]; Stat *st = &stat[i];
        if (NEVER(n)) continue;                 /* the stack and what the NMI interrupts cannot be made up; each of them has real calls in every play */
        if (st->off == 1 || st->checked >= force_n || st->forced >= most) continue;
        if (!kept) { keep(&real); kept = 1; }
        for (int k = 0; k < 4; k++) {
            put(&real);
            uint16_t obj = 0x0878 + 0x6E * (rnd() % 28), other = 0x0878 + 0x6E * (rnd() % 28);
            cpu.d = 0; cpu.db = n->addr >> 16; cpu.k = n->addr >> 16; cpu.m = n->m8; cpu.xf = n->x8; cpu.dec = 0; cpu.i = 1;
            uint16_t v[3];
            for (int j = 0; j < 3; j++) v[j] = rnd() % 3 == 0 ? rnd() % 64 : rnd() % 3 == 0 ? rnd() : rnd() % 2 ? obj : other;
            cpu.a = v[0]; cpu.x = v[1]; cpu.y = v[2]; cpu.c = rnd() & 1; cpu.z = rnd() & 1; cpu.n = !cpu.z && (rnd() & 1); cpu.v = 0;
            if (cpu.xf) { cpu.x &= 0xFF; cpu.y &= 0xFF; }
            if (rnd() % 4) { snes.wram[0x70] = obj; snes.wram[0x71] = obj >> 8; }
            cpu.s = 0x1F8;
            if (n->ret == 3) { snes.wram[cpu.s--] = 0x80; }
            if (n->ret >= 2) { snes.wram[cpu.s--] = 0xFF; snes.wram[cpu.s--] = 0xFE; }
            else if (n->ret == 0) { snes.wram[OBJ_RETURN] = 0xEC; snes.wram[OBJ_RETURN + 1] = 0xB8; snes.wram[OBJ_RETURN + 2] = 0xBB; }
            fit_object(n);
            g_pc = n->addr;
            keep(&before);
            st->forced++; st->fuzzed++;
            static Machine from; from = before;
            unsigned long failed = st->fails;
            if (compare(n, st, 1) < 0) st->impossible++;
            if (st->fails != failed) print_state(n, &from, &real);
            static Seen seen; note_seen(&seen);
            for (int j = 0; j < 8; j++) {                       /* and from there with what it compares */
                before = from;
                Links *t = &links[i]; static Seen start; Link l; uint16_t d = 0; int one = rnd() % 4;
                if (one == 0 && probe(n, &seen, &l, &d)) start = seen;
                else if (d = 0, !(one == 1 && plant_linked(n, t, &seen)) && !plant_compared(n, &seen)) continue;
                static Machine tried; tried = before;
                st->forced++; st->fuzzed++; failed = st->fails;
                if (compare(n, st, 1) < 0) st->impossible++;
                else if (d) learn(t, l, d, &start);
                if (st->fails != failed) print_state(n, &tried, &real);
                if (new_path) { from = tried; note_seen(&seen); j = 0; }
            }
        }
    }
    if (kept) put(&real);
}

void native_report(void)
{
    if (!stat || native_mode == NATIVE_OFF) return;
    if (getenv("NATIVE_COVER")) {
        FILE *f = fopen(getenv("NATIVE_COVER"), "wb");
        if (f) { fwrite(native_cover, 1, 0x400000, f); fclose(f); }
    }
    for (int i = 0; i < native_count; i++)
        printf("NATIVE %s %s $%06X calls %lu checked %lu changed %lu fuzzed %lu impossible %lu fails %lu forced %lu%s\n", native_table[i].file, native_table[i].name, native_table[i].addr,
               stat[i].calls, stat[i].checked, stat[i].changed, stat[i].fuzzed, stat[i].impossible, stat[i].fails, stat[i].forced, stat[i].off == 2 && stat[i].calls ? " NOCHECK" : "");
}

/* NATIVE_ONLY: names of files or routines with commas between them; a * at the end stands for any rest of a file's name */
static int wanted(const char *list, const Native *n)
{
    for (const char *p = list; *p; p += strcspn(p, ","), p += *p == ',') {
        size_t len = strcspn(p, ",");
        const char *of[2] = {n->file, n->name};
        for (int i = 0; i < 2 && len; i++)
            if (p[len - 1] == '*' ? i == 0 && !strncmp(p, of[i], len - 1) : strlen(of[i]) == len && !strncmp(p, of[i], len)) return 1;
    }
    return 0;
}

void native_init(void)
{
    const char *m = getenv("NATIVE"), *only = getenv("NATIVE_ONLY");
    if (!m || !*m || !strcmp(m, "0")) return;
    stat = calloc(native_count + 1, sizeof *stat);
    links = calloc(native_count + 1, sizeof *links);
    is_native = calloc(0x400000, 1);
    for (int i = 0; i < native_count; i++) is_native[native_table[i].addr & 0x3FFFFF] = native_table[i].ret == GO ? 2 : 1;
    poison = getenv("NATIVE_POISON") != NULL;
    clean = getenv("NATIVE_CLEAN") != NULL;
    every = getenv("NATIVE_EVERY") != NULL;
    if (getenv("NATIVE_SAMPLES")) samples = strtoul(getenv("NATIVE_SAMPLES"), NULL, 10);
    if (getenv("NATIVE_FUZZ")) fuzz_n = strtoul(getenv("NATIVE_FUZZ"), NULL, 10);
    if (getenv("NATIVE_FORCE")) force_n = strtoul(getenv("NATIVE_FORCE"), NULL, 10);
    if (getenv("NATIVE_SEED")) rng = strtoul(getenv("NATIVE_SEED"), NULL, 10) * 2654435761u | 1;
    for (int i = 0; i < native_count; i++)
        if (only && !wanted(only, &native_table[i])) stat[i].off = 1;
    native_mode = !strcmp(m, "check") ? NATIVE_CHECK : NATIVE_ON;
    if (native_mode == NATIVE_CHECK) {
        wr_log[0] = malloc(NWR * sizeof(Wr)); wr_log[1] = malloc(NWR * sizeof(Wr));
        cpu_fail_hook = on_cpu_fail;
#ifdef _WIN32
        signal(SIGSEGV, on_signal); signal(SIGFPE, on_signal);
#else
        /* a stack of its own: an invented call can call itself without end, and then there is no room left to handle the fault */
        static char own_stack[65536];
        sigaltstack(&(stack_t){.ss_sp = own_stack, .ss_size = sizeof own_stack}, NULL);
        struct sigaction act = {.sa_handler = on_signal, .sa_flags = SA_ONSTACK};
        sigaction(SIGSEGV, &act, NULL); sigaction(SIGALRM, &act, NULL); sigaction(SIGFPE, &act, NULL);
#endif
    }
    native_cover = calloc(0x400000, 1);
    atexit(native_report);
}
