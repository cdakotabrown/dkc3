/* Rewind: see rewind.h. After snes-libble (same author): the newest state whole, and for each older one the difference to its successor,
 * XOR of the two, run lengths of the zeroes. */
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "rewind.h"
#include "snes.h"
#include "savestate.h"

enum { WARM_UP = 2 };                             /* frames run to get a whole picture */
/* The same buttons, `n` reads one after the other. Between two checkpoints there is mostly one read, but loading a level takes 250 frames. */
typedef struct { uint16_t joy[2]; uint8_t pad2; uint32_t n; } Pads;
typedef struct { uint8_t *d; size_t n; Pads *pads; int runs; bool jump; } Entry;      /* turns state k + 1 into state k; the pads between the two. jump: no run leads from k to k + 1 */
static Entry *ring;
enum { CAP = 1 << 16 };                           /* 18 minutes; the bytes are used up before that */
static size_t head, len, bytes, most;             /* ring[head - 1] is the newest */
static uint8_t *newest, *past;                    /* past: while going back, the state the next step loads */
static size_t size;
static Pads *pads_now;
static int runs_now, runs_room;
static bool pads_lost;                            /* no memory for them: the frame cannot be run again */

static int running;                               /* checkpoints still to come until the wanted frame */
static size_t ahead;                              /* how many entries lie between `past` and `newest` */
static int replay_run;
static uint32_t replay_read, reads_over;         /* in that run; asked for after the last one */
static Entry *replay;
static uint8_t battery[sizeof snes.sram];         /* the player's saves: running old frames again must not bring old ones back */
unsigned long rewind_wrong;

static Entry *entry(size_t back) { return &ring[(head + CAP - 1 - back) % CAP]; }     /* 0 = the newest */

static size_t weight(const Entry *e) { return e->n + (size_t)e->runs * sizeof *e->pads; }
static void forget(Entry *e)
{
    bytes -= weight(e);
    free(e->d); free(e->pads);
    e->d = NULL; e->pads = NULL; e->runs = 0;
}
static void drop_oldest(void)
{
    Entry *e = entry(len - 1);
    forget(e);
    len--;
}
void rewind_open(size_t m)
{
    if (!ring && m) ring = calloc(CAP, sizeof *ring);
    while (len) drop_oldest();
    free(newest); free(past);
    newest = past = NULL;
    size = 0; running = 0; ahead = 0; runs_now = 0; pads_lost = false;
    most = ring ? m : 0;
}

static void put_number(uint8_t **p, size_t v) { while (v >= 0x80) { *(*p)++ = (uint8_t)(v | 0x80); v >>= 7; } *(*p)++ = (uint8_t)v; }
static size_t get_number(const uint8_t **p)
{
    size_t v = 0;
    for (int s = 0; ; s += 7) { uint8_t c = *(*p)++; v |= (size_t)(c & 0x7F) << s; if (!(c & 0x80)) return v; }
}
static int encode(Entry *e, const uint8_t *a, const uint8_t *b, size_t n)
{
    static uint8_t *room; static size_t room_n;
    if (room_n < n * 2 + 64) { free(room); room = malloc(room_n = n * 2 + 64); if (!room) { room_n = 0; return 0; } }
    uint8_t *p = room;
    for (size_t i = 0; i < n; ) {
        size_t z = i, l;
        for (;;) {                                 /* equal bytes, eight at a time where possible */
            uint64_t x, y;
            if (z + 8 <= n && (memcpy(&x, a + z, 8), memcpy(&y, b + z, 8), x == y)) { z += 8; continue; }
            if (z < n && a[z] == b[z]) { z++; continue; }
            break;
        }
        for (l = z; l < n && (a[l] != b[l] || (l + 1 < n && a[l + 1] != b[l + 1])); l++) {}
        put_number(&p, z - i);
        put_number(&p, l - z);
        for (size_t k = z; k < l; k++) *p++ = a[k] ^ b[k];
        i = l;
    }
    e->n = (size_t)(p - room);
    e->d = malloc(e->n);
    if (e->d) memcpy(e->d, room, e->n);
    return e->d != NULL;
}
static void apply(uint8_t *s, const Entry *e)
{
    const uint8_t *p = e->d, *end = e->d + e->n;
    for (size_t i = 0; p < end; ) {
        i += get_number(&p);
        size_t l = get_number(&p);
        for (size_t k = 0; k < l; k++) s[i + k] ^= p[k];
        p += l; i += l;
    }
}

void rewind_pad(const uint16_t joy[2])
{
    if (running || !most) return;
    Pads *last = runs_now ? &pads_now[runs_now - 1] : NULL;
    if (last && last->joy[0] == joy[0] && last->joy[1] == joy[1] && last->pad2 == snes_pad2) { last->n++; return; }
    if (runs_now == runs_room) {
        Pads *more = realloc(pads_now, (size_t)(runs_room + 64) * sizeof *more);
        if (!more) { pads_lost = true; return; }
        pads_now = more; runs_room += 64;
    }
    pads_now[runs_now++] = (Pads){ { joy[0], joy[1] }, (uint8_t)snes_pad2, 1 };
}

static void keep(uint8_t *b, size_t n, bool jump)
{
    if (newest && size == n) {
        if (len == CAP - 1) drop_oldest();
        Entry *e = &ring[head];
        e->runs = runs_now;
        e->jump = jump;
        e->pads = malloc((size_t)(runs_now + 1) * sizeof *e->pads);
        if (e->pads && runs_now) memcpy(e->pads, pads_now, (size_t)runs_now * sizeof *e->pads);
        bool kept = e->pads && !pads_lost && encode(e, b, newest, n);
        if (!kept) { free(e->pads); e->pads = NULL; e->runs = 0; }
        if (kept) {
            head = (head + 1) % CAP;
            len++; bytes += weight(e);
            while (bytes > most && len) drop_oldest();
        } else while (len) drop_oldest();
    } else while (len) drop_oldest();              /* the first one, or a state of another shape */
    free(newest);
    newest = b; size = n;
    runs_now = 0; pads_lost = false;
}
void rewind_push(uint32_t resume_pc)
{
    if (!most) return;
    uint8_t *b;
    size_t n = state_save(&b, resume_pc);
    if (n) keep(b, n, false);
}
void rewind_jump(const uint8_t *state, size_t n)
{
    uint8_t *b = most ? malloc(n) : NULL;
    if (!b) { rewind_open(most); return; }
    memcpy(b, state, n);
    keep(b, n, true);
}

void rewind_let_go(void)
{
    bool arrived = past && !running;
    if (running) memcpy(snes.sram, battery, sizeof battery);
    running = 0;
    /* front (dkc3): the game goes on from the newest state, but with the present battery memory, and the history must say so: the frames that follow were made with it,
     * and running them again from a state with the older one gives other frames (seen: this game's choice of a file, rewound right after the game wrote the file).
     * So the state as the game really goes on, as a jump behind the newest. */
    uint8_t *in = arrived && newest ? state_battery(newest) : NULL, *b;
    if (in && memcmp(in, snes.sram, sizeof snes.sram) && (b = malloc(size))) {
        memcpy(b, newest, size);
        memcpy(state_battery(b), snes.sram, sizeof snes.sram);
        runs_now = 0;
        keep(b, size, true);
    }
    free(past); past = NULL; ahead = 0;
}

static void replay_begin(void) { replay = entry((size_t)running - 1); replay_run = 0; replay_read = reads_over = 0; }
int rewind_step(void)
{
    /* The wanted frame: the one before the newest. But the frames run up to it must follow each other: the first two behind a jump are left out */
    size_t back = 1;
    while (back + WARM_UP <= len && (entry(back)->jump || entry(back + 1)->jump)) back++;
    if (!newest || back + WARM_UP > len) return 0;
    if (!past) {
        if (!(past = malloc(size))) return 0;
        memcpy(past, newest, size);
        ahead = 0;
    }
    while (ahead < WARM_UP + back) apply(past, entry(ahead++));
    /* `past` is two frames before the wanted one, which becomes the newest */
    while (back--) {
        Entry *gone = entry(0);
        apply(newest, gone);
        forget(gone);
        head = (head + CAP - 1) % CAP; len--; ahead--;
    }
    running = WARM_UP;
    replay_begin();
    memcpy(battery, snes.sram, sizeof battery);
    /* front (dkc3): the frames run again get the battery memory of their time (it is in the state), so that they are the frames they were: this game writes its battery
     * memory when a game begins and reads it in its menus, and with the present one the frames before that write came out otherwise (seen: the clock 8 off, and so
     * every frame before the first level). The present one comes back when the wanted frame is reached (rewind_arrived) or the going back ends (rewind_let_go);
     * until then the front end must not write the file (sdl_main.c, battery_save). */
    return state_load(past, size);                 /* does not return */
}

int rewind_running(void) { return running > 0; }
int rewind_replay(uint16_t joy[2])
{
    if (!running) return 0;
    if (replay_run < replay->runs) {
        const Pads *j = &replay->pads[replay_run];
        joy[0] = j->joy[0]; joy[1] = j->joy[1]; snes_pad2 = j->pad2;
        if (++replay_read == j->n) { replay_run++; replay_read = 0; }
        return 1;
    }
    /* More reads than there were: this is not the history any more, and perhaps the game never gets to a checkpoint. It must not happen;
     * if it does, the player gets the game back as it stands. */
    if (++reads_over < 8) { joy[0] = joy[1] = 0; return 1; }
    if (!rewind_wrong++) fprintf(stderr, "rewind: the game went another way than in the history\n");
    rewind_let_go();
    rewind_open(most);
    return 0;
}

int rewind_arrived(uint32_t resume_pc)
{
    if (!running) return 1;
    if (--running) { replay_begin(); return 0; }
    replay = NULL;
    runs_now = 0;
    memcpy(snes.sram, battery, sizeof battery);
    /* the same buttons from the same state must give the same frame; the battery memory is the present one */
    uint8_t *b;
    size_t n = state_save(&b, resume_pc);
    const char *what = n == size ? state_difference(newest, b, n) : "another size";
    if (what && !rewind_wrong++) fprintf(stderr, "rewind: not the frame it was: %s\n", what);
    free(b);
    return 1;
}

int rewind_is_open(void) { return most > 0; }
size_t rewind_depth(void) { return len; }
size_t rewind_bytes(void) { return bytes; }
