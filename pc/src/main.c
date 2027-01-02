/* Headless program for tests. After snes-libble (same author).
 *
 *   dkc3_headless [--parity|--enhanced] <rom.sfc> [replay.txt]
 *
 * With a replay file (tools/pclockstep.py makes it from a run in Mesen) the game reads exactly the joypad values the real game read, and the
 * program prints for each logic frame a fingerprint ("LS <n> 0 <hash> [<hashes>]", as tools/lua/lockstep.lua) and the beam position ("TM <n>
 * <line> <h clocks> <frame>"). Without one it runs freely: FRAMES=n (video frames) and SEED=n (random input as tools/lua/random_input.lua
 * makes it), LEVEL=n, RIGHT=1; it prints a fingerprint every 60 logic frames. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "cpu.h"
#include "assets.h"
#include "assets_files.h"
#include "snes.h"
#include "profile.h"
#include "savestate.h"
#include "native.h"
#include "video.h"
#include "early.h"                      /* front: tools/check_early.py, see "front:" below */
#include "video_wide.h"
#include "game_port.h"

#ifdef PC_COVER
uint8_t cover[0x400000];
static void cover_write(void)               /* COVER=file: ORed into what is there */
{
    const char *p = getenv("COVER");
    if (!p) return;
    static uint8_t old[0x400000];
    FILE *f = fopen(p, "rb");
    if (f) { size_t n = fread(old, 1, sizeof old, f); (void)n; fclose(f); }
    for (size_t i = 0; i < sizeof old; i++) old[i] |= cover[i];
    if ((f = fopen(p, "wb"))) { fwrite(old, 1, sizeof old, f); fclose(f); }
}
#endif
#ifdef PC_TRACE
static uint32_t trace_ring[64];
static unsigned trace_pos;
static unsigned long long trace_from, trace_to;      /* TRACE=from,to (master clocks): every instruction */
void trace_step(uint32_t pc)
{
    trace_ring[trace_pos++ & 63] = pc;
    if (mclk >= trace_from && mclk < trace_to)
        printf("T %06X %llu A%04X X%04X Y%04X S%04X D%04X B%02X P%02X %d %d next %d\n", pc, (unsigned long long)mclk, cpu.a, cpu.x, cpu.y, cpu.s, cpu.d, cpu.db, get_p(), snes.line, (int)(mclk - snes.line_start), (int)(next_event - snes.line_start));
}
void trace_dump(void)
{
    fprintf(stderr, "last instructions:");
    for (unsigned k = 0; k < 64; k++) fprintf(stderr, "%s%06X", k % 12 ? " " : "\n  ", trace_ring[(trace_pos + k) & 63]);
    fprintf(stderr, "\n");
}
#endif

#define FULL_EVERY 30

unsigned long logic_frames_now(void);
static FILE *replay;
static unsigned long replay_logic;          /* stop after this many logic frames */
static long dump_at = -1;          /* env DUMP_AT=n: print "DUMP <hex low WRAM>" at logic frame n */
static long level = -1;                     /* LEVEL, below */
static unsigned long logic_frames, frames_max, hash_every, waits;
static int logic_over, counted;       /* logic_over: a frame's logic is done and no video frame has ended since: the next one ends it, by its wai or because the time was up. counted: this one */
extern int frame_by_wai;                    /* timing.c */
static int replay_still;               /* env STILL=1: FRAMES ends a replay, too (pclockstep: does the program stand still where the original does?) */
/* SHOT_AT=n,n,... / SHOT_EVERY=k (env) + SHOT_DIR: after logic frame n, write the next completed frame to
 * SHOT_DIR/<n>.ppm (tools/pclockstep.py --shots compares them with Mesen's screenshots) */
static unsigned long shot_at[256]; static int nshot_at; static unsigned long shot_every, shot_pending;
static const char *shot_dir;
unsigned long logic_frames_now(void) { return logic_frames; }

static uint32_t hash(const uint8_t *p, size_t from, size_t to)
{
    uint32_t h = 0;
    for (size_t i = from; i <= to; i += 4) h = h * 31 + (p[i] | p[i + 1] << 8 | p[i + 2] << 16 | (uint32_t)p[i + 3] << 24);
    return h;
}

static void dump(const char *area, const uint8_t *p, int n)
{
    for (int off = 0; off < n; off += 0x2000) {
        printf("DUMP %s %05X ", area, off);
        for (int i = off; i < n && i < off + 0x2000; i++) printf("%02X", p[i]);
        printf("\n");
    }
}

static void fingerprint(void)
{
    uint32_t h = 0;
    h = hash(snes.wram, 0, 0x1FFF);         /* all of it, the stack too: the program's CPU is the original's */
    printf("LS %lu 0 %08X", logic_frames, h);
    if (logic_frames % FULL_EVERY == 0)
        printf(" %08X %08X %08X %08X %08X", hash(snes.wram, 0x2000, 0x1FFFF), hash(snes.vram, 0, 0xFFFF),
               hash(snes.cgram, 0, 0x1FF), hash(snes.oam, 0, 0x21F), hash(snes.sram, 0, 0x7FF));
    printf("\n");
}

/* STATE_TEST=n[,k] (env): at the wait point after logic frame n save a state, record k (default 300)
 * frames of fingerprints, load the state, replay the same frames and require identical fingerprints */
static unsigned long st_at, st_len = 300;
static int st_pass;                      /* 0 before the save, 1 recording, 2 replaying */
static uint8_t *st_blob; static size_t st_n;
static long st_replay_pos;
static uint32_t st_hash[4096];
static int st_fail;
static struct { uint32_t state; uint16_t held; int left; } rnd_in, st_rnd;      /* random_input(): not in the saved state, so the test keeps it beside */
static unsigned long st_waits;
static int level_step, st_level_step;       /* hook_mode_change(): 0 no new game yet; 1 level 41 is being loaded, for a room; 2 done */
static size_t st_lpoke_next, lpoke_next;

static uint32_t full_hash(void)
{
    uint32_t h = 0;
    for (int i = 0; i < 0x20000; i++) h = h * 31 + snes.wram[i];
    return h * 7 + hash(snes.vram, 0, 0xFFFF) * 3 + hash(snes.cgram, 0, 0x1FF) + hash(snes.oam, 0, 0x21F);
}

static void state_test_checkpoint(uint32_t resume_pc)
{
    if (st_pass == 0 && logic_frames == st_at) {
        st_n = state_save(&st_blob, resume_pc);
        st_replay_pos = replay ? ftell(replay) : 0;
        st_rnd = rnd_in; st_waits = waits; st_lpoke_next = lpoke_next; st_level_step = level_step;
        st_pass = 1;
        fprintf(stderr, "state test: saved at logic frame %lu (%zu bytes)\n", logic_frames, st_n);
    } else if (st_pass && logic_frames > st_at) {
        unsigned long k = logic_frames - st_at - 1;
        uint32_t h = full_hash();
        if (st_pass == 1) st_hash[k] = h;
        else if (st_hash[k] != h && !st_fail) { st_fail = 1; fprintf(stderr, "state test: FAIL, differs %lu frames after the load\n", k + 1); }
        if (k + 1 == st_len) {
            if (st_pass == 1) {
                st_pass = 2;
                if (replay) fseek(replay, st_replay_pos, SEEK_SET);
                logic_frames = st_at;
                rnd_in = st_rnd; waits = st_waits; lpoke_next = st_lpoke_next; level_step = st_level_step;
                state_load(st_blob, st_n);
                fprintf(stderr, "state test: load failed\n");
                exit(1);
            }
            fprintf(stderr, "state test: %s over %lu logic frames\n", st_fail ? "FAIL" : "OK", st_len);
            exit(st_fail);
        }
    }
}

static void random_input(unsigned long frame);
static void apply_lpokes(void);
static void level_to_room(void);
/* logic frames of a level, and the video frame of the last one: tools/playcheck.py and a sweep over all levels want to know that a level was really played (LEVEL_LOG=1) */
static unsigned long level_frames, level_last;
static unsigned long logic_last;           /* video frame of the last logic frame: a play that hangs shows here */
static void level_log(void) { printf("LOGIC last in video frame %lu of %lu\n", logic_last, (unsigned long)snes.frame); printf("PLAYED %lu level frames, last in video frame %lu of %lu\n", level_frames, level_last, (unsigned long)snes.frame); }
/* a time limit ended the run (`timeout`): say where, a loop without end is found at once */
static void stopped(int sig)
{
    fprintf(stderr, "stopped by signal %d at $%06X, video frame %lu, logic frame %lu, S=%04X, mode $%02X%02X%02X\n", sig, (unsigned)g_pc, (unsigned long)snes.frame, logic_frames, cpu.s,
            snes.wram[0x50], snes.wram[0x4F], snes.wram[0x4E]);
    if (getenv("LEVEL_LOG")) level_log();
    fflush(stdout);
    _Exit(128 + sig);
}
static uint16_t w16_at(uint16_t a) { return snes.wram[a] | snes.wram[a + 1] << 8; }
/* front: PEEK=a:n,a:n (hex:decimal), as in ../dkc1's main.c: "F <logic frame> <video frame> <hex>" of these bytes of WRAM after every logic frame, with any input.
 * For tests that count in the game's memory, apart from the program, what a feature of the front end claims to see (tools/check_window.py, rumble). */
static struct { unsigned a, n; } peek_at[64];
static int peeks;
static void peek(void)
{
    printf("F %lu %lu ", logic_frames, snes.frame);
    for (int i = 0; i < peeks; i++) for (unsigned k = 0; k < peek_at[i].n; k++) printf("%02X", snes.wram[(peek_at[i].a + k) & 0x1FFFF]);
    printf("\n");
}
void hook_logic_done(uint32_t pc)
{
    (void)pc;
    if (!bus_watch) logic_last = snes.frame;
    if (bus_watch) return;                                   /* a call that native.c compares, not the game: the level's jump would be used up, a frame counted */
    if (early_running) { int step = level_step; level_to_room(); level_step = step; wide_logic_done(); return; }      /* front: early.c's copy of the machine: nothing is counted or kept; it gets the level, too, but does not use it up */
    extern uint8_t logic_fresh;
    logic_fresh = 1;
    native_force();
    level_to_room();
    logic_frames++; logic_over = 1;
    if (peeks && !replay) peek();                            /* front; with a recording after what the recording writes, as the window program's checkpoint sees it */
    /* tools/playcheck.py: the count of NMIs differs after a load, which takes less console time with C in place, and some light flickers by its lowest bit
     * ($7EA19A in levels 100 and 135). Both plays get the same count after each logic frame, so that all that hangs on it can be compared. */
    if (hash_every) { snes.wram[0x5A] = logic_frames; snes.wram[0x5B] = logic_frames >> 8; }
    static uint32_t mode_was; uint32_t mode = snes.wram[0x50] << 16 | w16_at(0x4E);
    if (mode != mode_was && getenv("LEVEL_LOG")) printf("MODE $%06X from video frame %lu, logic frame %lu\n", (unsigned)(mode_was = mode), (unsigned long)snes.frame, logic_frames);
    if (w16_at(0x4E) == 0x8076 && snes.wram[0x50] == 0xB3 /* the mode is a level's frame, $B38076 */ && (level_last = snes.frame, ++level_frames == 60) && hash_every) printf("LEVEL FRAMES\n");
    if (shot_dir && !shot_pending) {
        int want = shot_every && logic_frames % shot_every == 0;
        for (int i = 0; i < nshot_at && !want; i++) want = shot_at[i] == logic_frames;
        if (want) shot_pending = logic_frames;
    }
    if ((long)logic_frames == dump_at) {
        dump("W", snes.wram, getenv("FULL_DUMP") ? 0x20000 : 0x2000);
        if (getenv("FULL_DUMP")) { dump("V", snes.vram, 0x10000); dump("C", snes.cgram, 0x200); dump("O", snes.oam, 0x220); dump("S", snes.sram, 0x800); }
    }
    if (replay && logic_frames > replay_logic) { fflush(stdout); exit(0); }
    if (hash_every) {                           /* tools/playcheck.py, also with a replay: everything but the stack page */
        if (logic_frames % hash_every) { if (replay) { apply_lpokes(); if (peeks) peek(); } return; }
        /* without $5A/$5B: the NMI counter also counts the NMIs during a load, and a load with C in place takes fewer of them. Nothing but the NMI handler reads it:
         * docs/kernel.md, "The NMI counter" */
        uint8_t page[0x100];
        memcpy(page, snes.wram, sizeof page);
        page[0x5A] = page[0x5B] = 0;
        printf("LS %lu %08X %08X %08X %08X %08X %08X %08X\n", logic_frames, hash(page, 0, 0xFF), hash(snes.wram, 0x200, 0x1FFF), hash(snes.wram, 0x2000, 0x1FFFF),
               hash(snes.vram, 0, 0xFFFF), hash(snes.cgram, 0, 0x1FF), hash(snes.oam, 0, 0x21F), hash(snes.sram, 0, 0x7FF));
        if (replay) { apply_lpokes(); if (peeks) peek(); }
    } else if (replay) {
        fingerprint();
        uint64_t at = mclk;                     /* the hook runs as the stz starts, like Mesen's exec callback */
        printf("TM %lu %d %lld %lu\n", logic_frames, snes.line, (long long)(at - snes.line_start), snes.frame);
        apply_lpokes();
        if (peeks) peek();
    } else if (logic_frames % 60 == 0) fingerprint();
}

static void apu_show(void);
/* front: taken from ../dkc1's main.c (there from ../dkc2), as it is. Never with --parity. EARLY=1 (or 2) switches "less button delay" on, 3 without early_go_on (early.h).
 * PICTURES=1 prints at each vertical blank the picture a player would now be shown; MEMORY=1 a fingerprint of the whole machine and of the sound made; QUIET=n: no buttons from
 * the n-th reading of the pads on; COST=1: processor time per picture; PRESS=n:hex: these buttons are held from the n-th on; ALL_SPRITES=1: without the console's limit of sprites. */
/* ---- tools/check_early.py ---- */
static int show_pictures, show_memory;
static unsigned long pads_read, quiet_from = -1ul, press_from = -1ul;
static unsigned press_what;
static uint64_t mix(uint64_t h, const void *p, size_t n)
{
    const uint8_t *b = p;
    for (; n >= 8; b += 8, n -= 8) { uint64_t v; memcpy(&v, b, 8); h = (h ^ v) * 0x9E3779B97F4A7C15ull; h ^= h >> 29; }
    while (n--) h = (h ^ *b++) * 0x100000001B3ull;
    return h;
}
static void press_buttons(void)
{
    if (++pads_read >= quiet_from) snes.joy[0] = snes.joy[1] = 0;
    if (pads_read >= press_from) snes.joy[0] |= press_what;
    if (pads_read == press_from) printf("PRESSED %lu %02X%02X %d\n", snes.frame, snes.wram[GAME_AT_FRAME + 1], snes.wram[GAME_AT_FRAME], game_where());     /* and what runs: game_port.h */
    static uint16_t before[2];
    if (show_pictures && memcmp(before, snes.joy, sizeof before)) printf("BUTTONS %lu %04X %04X\n", snes.frame, snes.joy[0], snes.joy[1]);
    memcpy(before, snes.joy, sizeof before);
}
/* COST=1: the processor time this program needs from one vertical blank to the next, in microseconds, printed at the end */
static unsigned *cost, cost_n;
static int by_size(const void *a, const void *b) { unsigned x = *(const unsigned *)a, y = *(const unsigned *)b; return (x > y) - (x < y); }
static void cost_report(void)
{
    double sum = 0;
    if (cost_n < 101) return;
    unsigned *c = cost + 100, n = cost_n - 100;         /* without the first ones: the program's pages come in */
    for (unsigned i = 0; i < n; i++) sum += c[i];
    qsort(c, n, sizeof *c, by_size);
    printf("COST %u blanks: mean %.0f, median %u, 99 %% below %u, most %u microseconds; coming pictures %lu, none %lu\n", n, sum / n, c[n / 2], c[n - 1 - n / 100], c[n - 1], early_made, early_missed);
}
static void cost_note(void)
{
    static struct timespec before;
    struct timespec now;
    clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &now);
    if (before.tv_sec | before.tv_nsec) {
        if (!(cost_n & 4095) && !(cost = realloc(cost, (cost_n + 4096) * sizeof *cost))) exit(1);
        cost[cost_n++] = (unsigned)((now.tv_sec - before.tv_sec) * 1000000 + (now.tv_nsec - before.tv_nsec) / 1000);
    }
    before = now;
}
static int show_cost;
static void check_early(void)
{
    if (show_pictures) {
        const VideoPicture *p = early_picture();
        static int after;
        if (pads_read >= press_from && ++after > 24) { fflush(stdout); exit(0); }
        if (early_port_reads > 1000) printf("NOANSWER %lu\n", snes.frame);
        if (level >= 0 && snes.wram[GAME_AT_LEVEL] == (level & 0xFF) && game_where() == WHERE_LEVEL) printf("INLEVEL %lu\n", snes.frame);
        if (!logic_over) printf("LATE %lu\n", snes.frame);          /* loading, or the game lags */
        if (video_dropped) printf("DROPPED %lu %d\n", snes.frame, video_dropped);      /* front: the console's limit of sprites was reached in this picture (1 sprites, 2 tiles) */
        uint64_t h = 0;
        if (p) for (int y = 0; y < VIDEO_H_LINES; y++) h = mix(h, p->px[y], (size_t)p->w * 4);
        if (p) printf("PIC %lu %016llX", snes.frame, (unsigned long long)h); else printf("PIC %lu same", snes.frame);
        if (p) {                                             /* what it looks like: the mean brightness of 16 x 14 blocks */
            printf(" ");
            for (int b = 0; b < 224; b++) {
                unsigned sum = 0, w = (unsigned)p->w / 16;
                for (int y = 0; y < 16; y++) for (unsigned x = 0; x < w; x++) {
                    uint32_t c = p->px[b / 16 * 16 + y][(unsigned)b % 16 * w + x];
                    sum += (c >> 16 & 255) + (c >> 8 & 255) + (c & 255);
                }
                printf("%02X", sum / (16 * w * 3));
            }
        }
        if (p && show_pictures > 1) {
            printf(" ");
            for (int y = 0; y < VIDEO_H_LINES; y++) printf("%04X", (unsigned)(mix(0, p->px[y], (size_t)p->w * 4) >> 48));
        }
        printf("\n");
        if (p && wide_extra) {                               /* and the wide one */
            const WidePicture *q = early_wide_picture();
            h = 0;
            for (int y = 0; y < q->h; y++) h = mix(h, q->px[y], (size_t)q->w * 4);
            printf("WIDE %lu %016llX\n", snes.frame, (unsigned long long)h);
        }
    }
    if (show_memory) {
        static int16_t sound[2 * 1024];
        uint8_t *b;
        int n = apu_take_samples(sound, 1024);
        uint64_t s = mix(0, sound, (size_t)n * 4);
        /* We are inside run_events() (timing.c), which works out next_event anew when it is done; until then the variable holds what is left of the
         * last time. So the hash gets the value it stands for. */
        extern uint64_t beam_event, irq_at;
        uint64_t left = next_event;
        next_event = beam_event < irq_at ? beam_event : irq_at;
        size_t size = state_save(&b, 0);
        next_event = left;
        printf("MEM %lu %016llX %d %016llX\n", snes.frame, (unsigned long long)mix(0, b, size), n, (unsigned long long)s);
        free(b);
    }
}

void frontend_vblank(void)
{
    if (show_pictures | show_memory) check_early();        /* front */
    if (show_cost) cost_note();
    apu_show();
    static int span;
    if (hash_every && (frame_by_wai || logic_over)) { waits++; counted = 1; } else counted = 0;
    logic_over = 0;
    if (frames_max && (hash_every ? waits : snes.frame) >= frames_max && (!replay || replay_still)) { fflush(stdout); exit(0); }
    /* A replay whose game never ends a frame of logic again would run for ever (m_lang2 outside parity mode: the game runs bytes that are no code, and where
     * that leads depends on the clock at which the NMI cuts it off, which only parity mode has). Ten minutes of the game's time without logic end the run. */
    if (replay && !replay_still && snes.frame > logic_last + 36000) {
        fflush(stdout);
        fprintf(stderr, "no frame of logic since video frame %lu (now %lu, logic frame %lu): the game runs astray or stands still; the run ends here\n", logic_last, (unsigned long)snes.frame, logic_frames);
        exit(3);
    }
    if (!shot_pending) return;
    char path[512];
    if (span) snprintf(path, sizeof path, "%s/%lu_%d.ppm", shot_dir, shot_pending, span);
    else snprintf(path, sizeof path, "%s/%lu.ppm", shot_dir, shot_pending);
    if (!video_write_ppm(path)) perror(path);
    if (getenv("SHOT_SPAN") && ++span < atoi(getenv("SHOT_SPAN"))) return;   /* debug: also the next frames */
    span = 0;
    shot_pending = 0;
}

/* the input of tools/lua/random_input.lua, for runs without Mesen */
static int use_random, lean_right, start_every = 180;
static uint32_t rnd(void) { rnd_in.state = (uint32_t)(((uint64_t)rnd_in.state * 1103515245u + 12345u) % 2147483648u); return rnd_in.state >> 16; }      /* the low bits repeat every 4 calls */
static void random_input(unsigned long frame)
{
    static const uint16_t bit[10] = {0x0080, 0x8000, 0x0040, 0x4000, 0x0020, 0x0010, 0x0800, 0x0400, 0x0200, 0x0100};   /* a b x y l r up down left right */
    if (replay || !use_random) return;
    if (rnd_in.left <= 0) {
        rnd_in.held = 0;
        for (int i = 0; i < 10; i++) if (rnd() % 4 == 0) rnd_in.held |= bit[i];
        if ((rnd_in.held & 0x0C00) == 0x0C00) rnd_in.held &= ~0x0400;
        if ((rnd_in.held & 0x0300) == 0x0300) rnd_in.held &= ~0x0100;
        if (lean_right && rnd() % 4 != 0) rnd_in.held = (rnd_in.held & ~0x0200) | 0x4100;
        rnd_in.left = 4 + (int)(rnd() % 30);
    }
    rnd_in.left--;
    snes.joy[0] = rnd_in.held | (start_every && frame % (unsigned)start_every < 3 ? 0x1000 : 0);
}
/* tools/playcheck.py (HASH_EVERY): input and length count the times the game has waited for a frame, since a load takes less console time with readable C in place and may
 * end a video frame sooner */
void frontend_joypad(void) { if (!hash_every) random_input(snes.frame); else if (counted) random_input(waits); if (!replay) press_buttons(); }      /* front: press_buttons */
/* LEVEL (tools/lua/random_input.lua): the first time a game that is no demonstration ($0523) has loaded the map and is about to run it ($4E/$50 = $B4B179),
 * it goes to level n instead: $C0 = n, $4E/$50 = $808493, which loads a level. The map must have loaded: the sound of choosing a game (07 69) sends the sound driver astray 13 frames later unless the map's own sound data arrive first (docs/TRAPS.md). */
/* 0, or the level to load first */
static int level_is_room(long n)
{
    const uint8_t *fd = snes.rom + 0x3D0000, *rec = fd + (fd[2 * n] | fd[2 * n + 1] << 8);
    if (n >= 256 || rec[1]) return 0;
    return rec[0] == 6 ? (int)n + 27 : rec[0] == 2 || rec[0] == 5 ? 41 : 0;
}
static void go_to_level(long n)
{
    uint8_t *w = snes.wram;
    w[0xC0] = n & 0xFF; w[0xC1] = n >> 8 & 0xFF; w[0x4E] = 0x93; w[0x4F] = 0x84; w[0x50] = 0x80;
}
/* Rooms have no song of their own and keep the one that plays ($08). Entered from the map (song $25: one tune and no table of tunes, sound memory $1312) they ask
 * for a tune that is not there, the sound CPU leaves its driver and the next upload waits for ever at $B28485, in the original, too (docs/runtime.md). So a level
 * with a song is loaded first and, before its first frame, the room:
 * kind 2 (80-160): level 41 (song $0E).
 * kind 6 (26-28): the level whose fifth exit leads there, 53-55 = the room + 27 (song 6): what the game's own way has loaded.
 * kind 5 (77, the sideshow): level 41. The game's own way is the booths' screen, which loads song 9; no level does, so this is not a state the game makes:
 *   the tunes for won and lost are song $0E's. The game's way: TOUR s2 (scenarios th_tent0 to th_tent2). */
static void level_to_room(void)
{
    if (level_step != 1 || w16_at(0x4E) != 0x8076 || snes.wram[0x50] != 0xB3) return;
    level_step = 2;
    go_to_level(level);
}
static void mode_change(void);
void hook_mode_change(void) { int step = level_step; mode_change(); if (early_running) level_step = step; }      /* front: early.c's copy does not use the level up */
static void mode_change(void)
{
    if (bus_watch) return;                                   /* a call that native.c compares, not the game: the level's jump would be used up, a frame counted */
    uint8_t *w = snes.wram;
    if (level < 0 || level_step || w[0x523] || w[0x4E] != 0x79 || w[0x4F] != 0xB1 || w[0x50] != 0xB4) return;
    level_step = level_is_room(level) ? 1 : 2;
    long first = level_step == 1 ? level_is_room(level) : level;
    if (!getenv("START_EVERY")) start_every = 0;             /* in a level Start is the pause */
    go_to_level(first);
    if (getenv("LEVEL_LOG")) printf("LEVEL %ld at frame %lu\n", level, snes.frame);
}

/* replay "POKE <from frame> <wram addr> <value>" lines: the RAM pokes the Mesen scenario applied at the
 * start of every frame from <from> on (tools/lua/random_input.lua POKES / POKE_FROM) */
/* "RPOKE <pad reads> <wram addr> <value>": the same, from the first frame's start after that many reads of the pads that the game meant. A video frame is no moment of
 * the game when readable C is in place: C takes no console time, so the same frame comes at another place of the play, and a POKE by frames makes the play with C differ
 * from the play without (th_bird, logic frame 2472: `lda $1C71` at $B2DD3C got $8040 without C and $8050 with reset_registers in C). tools/pads.py turns POKE into RPOKE:
 * with JOY_LOG the file <JOY_LOG>.pokes gets "<number of the POKE> <pad reads>" when a POKE is first applied. */
static struct { unsigned long from; unsigned addr, val; int by_reads, said; } pokes[16];
static int npokes;
static unsigned long pad_reads;
/* "LP <logic frame> <wram addr> <byte>" lines: what a scenario's steps wrote after that logic frame (tools/lua/steps.lua) */
static struct { unsigned long at; unsigned addr, val; } *lpokes;
static size_t nlpokes;
static void apply_lpokes(void)
{
    for (; lpoke_next < nlpokes && lpokes[lpoke_next].at <= logic_frames; lpoke_next++)
        snes.wram[lpokes[lpoke_next].addr & 0x1FFFF] = lpokes[lpoke_next].val;
}
/* APU_LOG=n (env): every n frames, "APU <frame> <SPC RAM hash> <DSP register hash> <echo buffer hash> <hash of the RAM that has never been echo buffer>":
 * the sound driver's state (RAM without the I/O registers and the echo buffer), all 128 registers of the DSP, and separately what the DSP writes by itself, the
 * echo buffer (the same as tools/lua/apu_log.lua). Shown when line 225 begins (frontend_vblank): with --parity the SPC has just been caught up to the clock of
 * that line's start, as Mesen2's has (apu_glue.c, apu_sync_line); it is the one moment of a frame at which both stand at the same clock without the game having
 * touched a port (found by dkc1). Without --parity: as far as the SPC has been run by then. The frame's number is the one that line 0 behind it has. */
const uint8_t *apu_debug_ram(void), *apu_debug_dsp(void);
uint8_t *apu_debug_ram_w(void);
static unsigned long apu_log;
static long apu_dump[64], apu_dumps;      /* APU_DUMP=frame[,frame...]: "APUDUMP <hex SPC RAM><hex DSP regs>" in each, in rising order */
static int apu_dump_next;
/* APU_POKE=frame:kind:address:value[,...] (kind r = the sound CPU's memory, d = a register of the sound chip, through the chip's write): written at the
 * moment of the look in that frame, behind the look; tools/lua/apu_log.lua does the same in Mesen2 at the same clock of the sound CPU. For constructed cases only. */
static struct { long frame; int kind; unsigned addr, val; } apu_poke[1024];
static int apu_pokes;
void apu_debug_dsp_write(uint8_t adr, uint8_t val);
static void apu_show(void)          /* frontend_vblank: line 225 has begun */
{
    if (!apu_log && !apu_dumps && !apu_pokes) return;
    long frame = (long)snes.frame + (sw[SW_CYCLE_TIMING] != 0);       /* parity: the counter goes on at line 0; otherwise it has already */
    while (apu_dump_next < apu_dumps && apu_dump[apu_dump_next] < frame) apu_dump_next++;
    if (apu_dump_next < apu_dumps && apu_dump[apu_dump_next] == frame) {
        printf("APUDUMP ");
        for (int i = 0; i < 0x10000; i++) printf("%02X", apu_debug_ram()[i]);
        for (int i = 0; i < 0x80; i++) printf("%02X", apu_debug_dsp()[i]);
        printf("\n");
    }
    if (apu_log) {
        static uint8_t was_echo[0x10000];           /* every frame: where the sound chip may write now */
        const uint8_t *r = apu_debug_ram(), *d = apu_debug_dsp();
        unsigned echo = d[0x6D] << 8, echo_end = echo + (d[0x7D] & 15 ? (d[0x7D] & 15) * 2048 : 4);
        if (!(d[0x6C] & 0x20)) for (unsigned i = echo; i < echo_end; i++) was_echo[i & 0xFFFF] = 1;
        if (frame % (long)apu_log == 0) {
            uint32_t hr = 0, he = 0, hd = 0, hn = 0;
            for (unsigned i = 0; i < 0x10000; i++) {
                if (i >= 0xF0 && i <= 0xFF) continue;               /* I/O registers */
                int in_echo = (i >= echo && i < echo_end) || (echo_end > 0x10000 && i < echo_end - 0x10000);
                if (!was_echo[i]) hn = hn * 31 + r[i];
                if (in_echo) he = he * 31 + r[i]; else hr = hr * 31 + r[i];
            }
            for (int i = 0; i < 0x80; i++) hd = hd * 31 + d[i];     /* ENVX and OUTX, too */
            printf("APU %ld %08X %08X %08X %08X\n", frame, hr, hd, he, hn);
        }
    }
    for (int i = 0; i < apu_pokes; i++) if (apu_poke[i].frame == frame) {
        if (apu_poke[i].kind == 'r') apu_debug_ram_w()[apu_poke[i].addr & 0xFFFF] = (uint8_t)apu_poke[i].val;
        else apu_debug_dsp_write(apu_poke[i].addr & 0x7F, (uint8_t)apu_poke[i].val);
    }
}
static void apply_pokes(void);
static void line0_hook(void)
{
    if (npokes) apply_pokes();
}

static void apply_pokes(void)
{
    for (int i = 0; i < npokes; i++) {
        if ((pokes[i].by_reads ? pad_reads : snes.frame) < pokes[i].from) continue;
        snes.wram[pokes[i].addr & 0x1FFFF] = pokes[i].val;
        if (!pokes[i].said && !pokes[i].by_reads && getenv("JOY_LOG")) {
            char name[1024];
            snprintf(name, sizeof name, "%s.pokes", getenv("JOY_LOG"));
            FILE *f = fopen(name, "a");
            if (f) { fprintf(f, "%d %lu\n", i, pad_reads); fclose(f); }
        }
        pokes[i].said = 1;
    }
}

/* a line the program does not know: never play on with other input than the original had */
static void replay_unknown(void)
{
    char line[64] = "";
    if (!fgets(line, sizeof line, replay)) return;
    line[strcspn(line, "\n")] = 0;
    fprintf(stderr, "replay file: not understood at \"%s\" (is the program older than tools/pclockstep.py?)\n", line);
    fflush(stdout);
    exit(1);
}

/* replay: the joypad values the real game read, in order (one per read of JOY1L).
 * The original also reads $4218 by accident, with a 16-bit read of a product at $4217. Readable C need not do that, and would get the wrong pads from then on. So tools/pads.py makes
 * a copy of the replay without those: env JOY_LOG=<file> writes p or s (accident) for each read, REPLAY_PADS=1 plays such a copy: accidents take no value. */
extern int joy_side;
static FILE *joy_log;
static int replay_pads;
static void replay_joy(void)
{
    unsigned j1, j2;
    if (joy_log) fputc(joy_side ? 's' : 'p', joy_log);
    if (replay_pads && joy_side) return;
    if (!joy_side) pad_reads++;
    if (fscanf(replay, " J %x %x", &j1, &j2) == 2) { snes.joy[0] = j1; snes.joy[1] = j2; press_buttons(); }      /* front: press_buttons */
    else if (!feof(replay)) replay_unknown();
}

/* start: on Windows main()'s arguments come in the system's old code page, and the file functions of assets_files.c take UTF-8: a folder with a letter outside
 * that page was "missing" (seen under Wine with a folder "dkc3 é": packaging/make_packages.py). The arguments are taken from the wide command line instead. */
#ifdef _WIN32
#include <windows.h>
#include <shellapi.h>
static char **utf8_arguments(int *argc, char **argv)
{
    int n = 0;
    wchar_t **wide = CommandLineToArgvW(GetCommandLineW(), &n);
    if (!wide || n != *argc) return argv;
    char **out = calloc((size_t)n + 1, sizeof *out);
    for (int i = 0; out && i < n; i++) {
        int size = WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, NULL, 0, NULL, NULL);
        if (size <= 0 || !(out[i] = malloc((size_t)size)) || !WideCharToMultiByte(CP_UTF8, 0, wide[i], -1, out[i], size, NULL, NULL)) return argv;
    }
    return out ? out : argv;
}
#endif
/* end of start */

int main(int argc, char **argv)
{
#ifdef _WIN32
    argv = utf8_arguments(&argc, argv);     /* start */
#endif
    profile_init(&argc, argv, 0);           /* headless: parity unless asked otherwise */
    if (argc < 2) { fprintf(stderr, "usage: %s [--parity|--enhanced] <rom.sfc or folder of asset files> [replay.txt]\n       %s --import <rom.sfc> <folder>\n", argv[0], argv[0]); return 1; }
    static uint8_t rom[0x400000];
    static char sram_hex[4097];             /* replay: "SRAM <hex>", the battery memory at the start */
    /* start (after ../dkc1/pc/src/main.c): the game's data from a folder of asset files, or those files written from a ROM. With a ROM as before nothing of this runs.
     *   dkc3_headless --import <rom.sfc> <folder>      writes the asset files (docs/assets.md), as the window program does at its first start
     *   dkc3_headless --image <folder> <file>          for tools/check_start.py: the 4 MiB that the program makes of the asset files */
    char why[1400];
    int import = argc == 4 && !strcmp(argv[1], "--import");
    int image = argc == 4 && !strcmp(argv[1], "--image");
    if (import || image) argv++;
    if (!import && folder_is_there(argv[1])) {
        if (!assets_load(argv[1], rom, why, sizeof why)) { fprintf(stderr, "%s\n", why); return 1; }
        assets_changed_text(why, sizeof why);
        if (*why) fprintf(stderr, "%s\n", why);
    } else {
        FILE *f = file_open(argv[1], "rb");
        if (!f) { perror(argv[1]); return 1; }
        size_t size = fread(rom, 1, sizeof rom, f);
        uint8_t rest[513];
        size_t more = import ? fread(rest, 1, sizeof rest, f) : 0;
        fclose(f);
        if (more == 512) { memmove(rom, rom + 512, sizeof rom - 512); memcpy(rom + sizeof rom - 512, rest, 512); }      /* a copier's header */
        else if (more) size += more;
        if (size != sizeof rom) { fprintf(stderr, import ? "%s is not the game: it has another size.\n" : "expected a 4 MiB ROM without a copier header\n", argv[1]); return 1; }
    }
    if (image) {
        FILE *f = file_open(argv[2], "wb");
        if (!f || fwrite(rom, 1, sizeof rom, f) != sizeof rom || fclose(f)) { perror(argv[2]); return 1; }
        return 0;
    }
    if (import) {                           /* only the ROM this program is for: what is written must be the game */
        char sum[41];
        sha1_text(rom, sizeof rom, sum);
        if (strcmp(sum, GAME_ROM_SHA1)) { game_rom_trouble(rom, argv[1], why, sizeof why); fprintf(stderr, "%s\n", why); return 1; }
        if (assets_install(rom, argv[2], why, sizeof why)) return 0;
        fprintf(stderr, "%s\n", why); return 1;
    }
    /* end of start */
    if (getenv("ROM_OUT")) {                /* the 4 MiB the game will read, for tools/check_assets_load.py; the path must lie in an ignored folder */
        FILE *o = fopen(getenv("ROM_OUT"), "wb");
        if (!o || fwrite(rom, 1, sizeof rom, o) != sizeof rom || fclose(o)) { perror(getenv("ROM_OUT")); return 1; }
        return 0;
    }
    if (argc > 2) {
        if (!(replay = file_open(argv[2], "r"))) { perror(argv[2]); return 1; }      /* start: file_open, for a name that is not plain ASCII on Windows */
        if (fscanf(replay, "LOGIC %lu", &replay_logic) != 1) { fprintf(stderr, "bad replay file\n"); return 1; }
        if (fscanf(replay, " LEVEL %ld", &level) != 1) { fprintf(stderr, "bad replay file\n"); return 1; }
        while (npokes < 16 && fscanf(replay, " POKE %lu %x %x", &pokes[npokes].from, &pokes[npokes].addr, &pokes[npokes].val) == 3)
            npokes++;
        while (npokes < 16 && fscanf(replay, " RPOKE %lu %x %x", &pokes[npokes].from, &pokes[npokes].addr, &pokes[npokes].val) == 3)
            pokes[npokes++].by_reads = 1;
        unsigned pads;
        if (fscanf(replay, " CONTROLLERS %u", &pads) == 1) snes_pad2 = pads == 2;
        if (fscanf(replay, " SRAM %4096s", sram_hex) == 1 && strlen(sram_hex) != 4096) { fprintf(stderr, "bad replay file\n"); return 1; }
        size_t room = 0;
        for (;;) {
            if (nlpokes == room) lpokes = realloc(lpokes, (room = room * 2 + 1024) * sizeof *lpokes);
            if (!lpokes || fscanf(replay, " LP %lu %x %x", &lpokes[nlpokes].at, &lpokes[nlpokes].addr, &lpokes[nlpokes].val) != 3) break;
            nlpokes++;
        }
        int c = fgetc(replay);                              /* only pads from here on */
        while (c == '\n' || c == ' ') c = fgetc(replay);
        if (c != EOF) { ungetc(c, replay); if (c != 'J') replay_unknown(); }
        frame_start_hook = line0_hook;
        joy_read_hook = replay_joy;
        replay_pads = getenv("REPLAY_PADS") != NULL;
        if (getenv("JOY_LOG") && !(joy_log = fopen(getenv("JOY_LOG"), "w"))) { perror(getenv("JOY_LOG")); return 1; }
    }

#ifdef PC_TRACE
    if (getenv("TRACE")) sscanf(getenv("TRACE"), "%llu,%llu", &trace_from, &trace_to);
#endif
#ifdef PC_COVER
    atexit(cover_write);
#endif
    if (getenv("SEED")) { rnd_in.state = strtoul(getenv("SEED"), NULL, 10); use_random = 1; }
    if (getenv("RIGHT")) lean_right = 1;
    if (getenv("START_EVERY")) start_every = atoi(getenv("START_EVERY"));      /* set: also in levels, to pause them */
    if (getenv("LEVEL") && !replay) level = atol(getenv("LEVEL"));
    replay_still = getenv("STILL") != NULL;
    signal(SIGTERM, stopped);
    if (getenv("LEVEL_LOG")) atexit(level_log);
    if (getenv("FRAMES")) frames_max = strtoul(getenv("FRAMES"), NULL, 10);
    if (!profile_parity) {                      /* front: tools/check_early.py; nothing of it exists in parity mode */
        early_on = (getenv("EARLY") && atoi(getenv("EARLY")));
        early_go_on = !early_on || atoi(getenv("EARLY")) != 3;
        video_all_sprites = getenv("ALL_SPRITES") && atoi(getenv("ALL_SPRITES"));
    }
    for (char *p = getenv("PEEK"); p && peeks < 64 && sscanf(p, "%x:%u", &peek_at[peeks].a, &peek_at[peeks].n) == 2; ) {
        peeks++;
        if (!(p = strchr(p, ','))) break;
        p++;
    }
    show_memory = getenv("MEMORY") != NULL;
    if (getenv("COST")) { show_cost = video_on = 1; atexit(cost_report); }
    if (getenv("PICTURES")) { video_on = 1; show_pictures = atoi(getenv("PICTURES")); }
    if (getenv("QUIET")) quiet_from = strtoul(getenv("QUIET"), NULL, 10);
    if (getenv("PRESS")) { char *p = getenv("PRESS"); press_from = strtoul(p, &p, 10); if (*p == ':') press_what = (unsigned)strtoul(p + 1, NULL, 16); }
    if (getenv("HASH_EVERY")) hash_every = strtoul(getenv("HASH_EVERY"), NULL, 10);
    if (getenv("DUMP_AT")) dump_at = atol(getenv("DUMP_AT"));
    if (getenv("APU_LOG")) apu_log = atol(getenv("APU_LOG"));
    for (char *p = getenv("APU_DUMP"); p && *p && apu_dumps < 64; ) {
        apu_dump[apu_dumps++] = strtol(p, &p, 10);
        if (*p == ',') p++; else break;
    }
    for (char *p = getenv("APU_POKE"); p && *p; ) {         /* a write that is not understood or has no room is an error, never a shorter test */
        char *q = p;
        if (apu_pokes == 1024) { fprintf(stderr, "APU_POKE: more than 1024 writes\n"); return 2; }
        apu_poke[apu_pokes].frame = strtol(p, &p, 10);
        if (p == q || *p != ':' || (p[1] != 'r' && p[1] != 'd') || p[2] != ':') { fprintf(stderr, "APU_POKE: not understood at \"%.20s\"\n", q); return 2; }
        apu_poke[apu_pokes].kind = p[1];
        apu_poke[apu_pokes].addr = (unsigned)strtoul(p + 3, &p, 16);
        if (*p != ':') { fprintf(stderr, "APU_POKE: not understood at \"%.20s\"\n", q); return 2; }
        apu_poke[apu_pokes].val = (unsigned)strtoul(p + 1, &p, 16);
        apu_pokes++;
        if (*p == ',') p++; else if (*p) { fprintf(stderr, "APU_POKE: not understood at \"%.20s\"\n", q); return 2; }
    }
    if (getenv("STATE_TEST")) {
        char *p = getenv("STATE_TEST");
        st_at = strtoul(p, &p, 10);
        if (*p == ',') st_len = strtoul(p + 1, NULL, 10);
        if (st_len > 4096) st_len = 4096;
        checkpoint_hook = state_test_checkpoint;
    }
    if ((shot_dir = getenv("SHOT_DIR"))) {
        video_on = 1;
        if (getenv("SHOT_EVERY")) shot_every = atol(getenv("SHOT_EVERY"));
        for (char *p = getenv("SHOT_AT"); p && *p && nshot_at < 256; ) {
            shot_at[nshot_at++] = strtoul(p, &p, 10);
            if (*p == ',') p++; else break;
        }
    }
    native_init();
    if (native_mode && sw[SW_CYCLE_TIMING]) { fprintf(stderr, "NATIVE needs --enhanced: readable C takes no console time\n"); return 1; }
    snes_init(rom, sizeof rom);
    if (getenv("APU_VOLUMES")) {                /* front: APU_VOLUMES=music,effects in %: the two volumes of the window program, to show that nothing the console can read knows of them */
        void apu_set_volumes(double tune, double effects);
        double tune, effects;
        if (sscanf(getenv("APU_VOLUMES"), "%lf,%lf", &tune, &effects) != 2) { fprintf(stderr, "APU_VOLUMES: two numbers with a comma\n"); return 2; }
        apu_set_volumes(tune / 100, effects / 100);
    }
    for (int i = 0; i < 2048 && *sram_hex; i++) sscanf(sram_hex + 2 * i, "%2hhx", &snes.sram[i]);
    timing_set_mode(sw[SW_CYCLE_TIMING]);
    game_top(rom[0xFFFC] | rom[0xFFFD] << 8);            /* the reset vector */
    return 0;
}
