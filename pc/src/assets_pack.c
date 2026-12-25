/* The game's packed forms, made from data: tools/pack.py in C (docs/compression.md). A block comes with the commands that the ROM's block has (its .json);
 * if they still give the data, the ROM's bytes come out again. If the data was changed, our own packer makes a block that the game's unpacker reads: the same
 * choice of commands as tools/pack.py blocks() and tilemap(), so that both give the same bytes. */
#include <setjmp.h>
#include <string.h>
#include "assets_forms.h"

enum { HEAD = 0x27 };

/* the commands do not give the data: no error, the other packer's turn */
static jmp_buf not_so;
static void no(void) { longjmp(not_so, 1); }

/* ---- blocks of nibbles ---- */
typedef struct { Bytes b; int half, odd; } Nibbles;
static void nib(Nibbles *o, long long v)
{
    if (v < 0 || v > 15) no();
    if (o->odd) bytes_u8(&o->b, o->half << 4 | (int)v); else o->half = (int)v;
    o->odd ^= 1;
}
static void nib_byte(Nibbles *o, long long v) { nib(o, v >> 4); nib(o, v & 15); }

typedef struct { int c; long long a, b; } Command;

static void expect(Bytes data, size_t *at, const u8 *what, size_t n)
{
    if (*at + n > data.n || memcmp(data.p + *at, what, n)) no();
    *at += n;
}
static void back(Bytes data, size_t *at, long long n, long long d)
{
    u8 piece[64];
    if (d <= 0 || (unsigned long long)d > *at || n < 0 || n > 18) no();
    for (long long k = 0; k < n; k++) piece[k] = k < d ? data.p[*at - d + k] : piece[k - d];
    expect(data, at, piece, (size_t)n);
}
static void fill(u8 *p, int v, long long n) { if (n < 0 || n > 18) no(); memset(p, v, (size_t)n); }

static Bytes blocks_from_record(Bytes data, const u8 *head, const Command *record, int count, int pad)
{
    Nibbles o = { { 0 }, 0, 0 };
    size_t at = 0;
    int ended = 0;
    u8 run[18];
    bytes_add(&o.b, head, HEAD);
    for (int i = 0; i < count && !ended; i++) {
        long long n = record[i].a, d = record[i].b;
        switch (record[i].c) {
        case 0:
            nib(&o, 0); nib(&o, n);
            if (n == 0) { ended = 1; break; }
            if (at + n > data.n) no();
            for (long long k = 0; k < n; k++) nib_byte(&o, data.p[at + k]);
            at += n;
            break;
        case 1: case 2:
            nib(&o, record[i].c);
            if (at + record[i].c > data.n) no();
            for (int k = 0; k < record[i].c; k++) nib_byte(&o, data.p[at + k]);
            at += record[i].c;
            break;
        case 3:
            if (at >= data.n) no();
            nib(&o, 3); nib(&o, n - 3); nib_byte(&o, data.p[at]);
            fill(run, data.p[at], n); expect(data, &at, run, (size_t)n);
            break;
        case 4: case 5: nib(&o, record[i].c); nib(&o, n - 3); fill(run, head[record[i].c == 4 ? 1 : 2], n); expect(data, &at, run, (size_t)n); break;
        case 6: nib(&o, 6); expect(data, &at, head + 5, 2); break;
        case 7: nib(&o, 7); expect(data, &at, head + 3, 1); break;
        case 8: nib(&o, 8); expect(data, &at, head + 4, 1); break;
        case 9: nib(&o, 9); nib(&o, n - 2); back(data, &at, 2, n); break;
        case 10: nib(&o, 10); nib(&o, n - 3); if (d - n < 0 || d - n > 255) no(); nib_byte(&o, d - n); back(data, &at, n, d); break;
        case 11: nib(&o, 11); nib(&o, n - 3); nib(&o, (d - 0x103) >> 8); nib_byte(&o, (d - 0x103) & 0xFF); back(data, &at, n, d); break;
        case 12: nib(&o, 12); nib(&o, n - 3); if (d < 0 || d > 0xFFFF) no(); nib_byte(&o, d >> 8); nib_byte(&o, d & 0xFF); back(data, &at, n, d); break;
        case 13: nib(&o, 13); back(data, &at, 1, 1); break;
        case 14: nib(&o, 14); back(data, &at, 2, 2); break;
        case 15: nib(&o, 15); nib(&o, n); expect(data, &at, head + 7 + 2 * n, 2); break;
        default: no();
        }
    }
    if (!ended || at != data.n) no();
    if (o.odd) bytes_u8(&o.b, o.half << 4 | (pad & 15));
    return o.b;
}

/* the bytes and words that the short commands stand for: the most frequent ones; among equals the one met first */
static void most(const unsigned *count, const unsigned *first, int values, int n, int *picked)
{
    for (int k = 0; k < n; k++) {
        int best = -1;
        for (int v = 0; v < values; v++) {
            if (!count[v]) continue;
            int taken = 0;
            for (int j = 0; j < k; j++) taken |= picked[j] == v;
            if (taken) continue;
            if (best < 0 || count[v] > count[best] || (count[v] == count[best] && first[v] < first[best])) best = v;
        }
        picked[k] = best;                                   /* -1: there are not that many */
    }
}
static void choose_head(Bytes data, u8 *head)
{
    unsigned *count = assets_take(sizeof *count * 65536), *first = assets_take(sizeof *first * 65536);
    int picked[17];
    unsigned order = 0;
    memset(head, 0, HEAD);
    for (size_t at = 0; at < data.n; ) {                    /* runs */
        size_t end = at;
        while (end < data.n && data.p[end] == data.p[at]) end++;
        if (end - at >= 3) { if (!count[data.p[at]]) first[data.p[at]] = order++; count[data.p[at]] += (unsigned)((end - at + 17) / 18); }
        at = end;
    }
    most(count, first, 256, 2, picked);
    head[1] = picked[0] < 0 ? 0 : picked[0]; head[2] = picked[1] < 0 ? 0 : picked[1];
    memset(count, 0, sizeof *count * 256); order = 0;
    for (size_t i = 0; i < data.n; i++) { if (!count[data.p[i]]) first[data.p[i]] = order++; count[data.p[i]]++; }
    most(count, first, 256, 2, picked);
    head[3] = picked[0] < 0 ? 0 : picked[0]; head[4] = picked[1] < 0 ? 0 : picked[1];
    memset(count, 0, sizeof *count * 256); order = 0;
    for (size_t i = 0; i + 1 < data.n; i++) { unsigned w = data.p[i] << 8 | data.p[i + 1]; if (!count[w]) first[w] = order++; count[w]++; }
    most(count, first, 65536, 17, picked);
    for (int k = 0; k < 17; k++) if (picked[k] >= 0) { head[5 + 2 * k] = picked[k] >> 8; head[6 + 2 * k] = picked[k] & 0xFF; }
}

/* our own packer: the shortest row of commands among those it looks at (the nearest place of each length to repeat from) */
static Bytes blocks_own(Bytes data)
{
    u8 head[HEAD];
    size_t n = data.n;
    const u8 *d = data.p;
    if (n > 0x10000) assets_fail("a block holds at most 65536 bytes, this data has %lu", (unsigned long)n);
    choose_head(data, head);
    int run_a = head[1], run_b = head[2], byte_a = head[3], byte_b = head[4];
    unsigned *cost = assets_take(sizeof *cost * (n + 1));
    unsigned *from = assets_take(sizeof *from * (n + 1));
    Command *how = assets_take(sizeof *how * (n + 1));
    u8 *same = assets_take(n + 1);                           /* how many bytes at p are those at i, up to 18 */
    const unsigned INF = 0xFFFFFFFFu;
    for (size_t i = 1; i <= n; i++) cost[i] = INF;
#define RELAX(len, nibbles, cc, aa, bb) do { size_t to_ = i + (len); if (cost[i] + (nibbles) < cost[to_]) { cost[to_] = cost[i] + (nibbles); from[to_] = (unsigned)i; how[to_] = (Command){ cc, aa, bb }; } } while (0)
    for (size_t i = 0; i < n; i++) {
        if (cost[i] == INF) continue;
        size_t left = n - i;
        int v = d[i];
        RELAX(1, 3, 1, 0, 0);
        if (left >= 2) RELAX(2, 5, 2, 0, 0);
        for (size_t k = 3; k <= (left < 15 ? left : 15); k++) RELAX(k, 2 + 2 * (unsigned)k, 0, (long long)k, 0);
        if (v == byte_a) RELAX(1, 1, 7, 0, 0);
        if (v == byte_b) RELAX(1, 1, 8, 0, 0);
        if (i >= 1 && v == d[i - 1]) RELAX(1, 1, 13, 0, 0);
        size_t run = 1;
        while (run < 18 && run < left && d[i + run] == v) run++;
        for (size_t k = 3; k <= run; k++) {
            RELAX(k, 4, 3, (long long)k, 0);
            if (v == run_a) RELAX(k, 2, 4, (long long)k, 0);
            if (v == run_b) RELAX(k, 2, 5, (long long)k, 0);
        }
        if (left >= 2) {
            if (d[i] == head[5] && d[i + 1] == head[6]) RELAX(2, 1, 6, 0, 0);
            for (int t = 0; t < 16; t++) if (d[i] == head[7 + 2 * t] && d[i + 1] == head[8 + 2 * t]) { RELAX(2, 2, 15, t, 0); break; }
            if (i >= 2 && d[i] == d[i - 2] && d[i + 1] == d[i - 1]) RELAX(2, 1, 14, 0, 0);
            for (size_t b = 3; b <= (i < 17 ? i : 17); b++) if (d[i] == d[i - b] && d[i + 1] == d[i - b + 1]) { RELAX(2, 2, 9, (long long)b, 0); break; }
        }
        if (left >= 3 && i >= 1) {
            size_t most_k = left < 18 ? left : 18, low = i > 0xFFFF ? i - 0xFFFF : 0;
            long where[19];
            int longest = 2;
            for (int k = 3; k <= 18; k++) where[k] = -1;
            for (size_t p = i; p-- > low; ) {               /* the nearest place before i for each length; a piece may run into itself */
                size_t k = 0;
                if (d[p] == v) while (k < most_k && d[p + k] == d[i + k]) k++;
                same[p] = (u8)k;
                for (size_t j = longest + 1; j <= k; j++) where[j] = (long)p;
                if ((int)k > longest) longest = (int)k;
                if (longest == (int)most_k && i - p > 0x1102 + 18) break;      /* nothing nearer is left to find, and what is farther no command but C reaches */
            }
            for (int k = 3; k <= longest; k++) {
                RELAX((size_t)k, 6, 12, k, (long long)(i - (size_t)where[k]));
                long p = -1;
                if (i >= (size_t)k) {
                    size_t lo = i > (size_t)k + 255 ? i - k - 255 : 0;
                    for (size_t q = i - k + 1; q-- > lo; ) if (same[q] >= k) { p = (long)q; break; }
                }
                if (p >= 0) RELAX((size_t)k, 4, 10, k, (long long)(i - (size_t)p));
                else if (i >= 0x103) {
                    size_t lo = i > 0x1102 ? i - 0x1102 : 0;
                    for (size_t q = i - 0x103 + 1; q-- > lo; ) if (same[q] >= k) { p = (long)q; break; }
                    if (p >= 0) RELAX((size_t)k, 5, 11, k, (long long)(i - (size_t)p));
                }
            }
        }
    }
#undef RELAX
    int count = 0;
    for (size_t at = n; at; at = from[at]) count++;
    Command *record = assets_take(sizeof *record * (count + 1));
    int k = count;
    for (size_t at = n; at; at = from[at]) record[--k] = how[at];
    record[count] = (Command){ 0, 0, 0 };
    return blocks_from_record(data, head, record, count + 1, 0);
}

/* ---- bits, the highest first ---- */
typedef struct { Bytes b; unsigned acc; int have; size_t n; } Bits;
static void bit(Bits *o, int v)
{
    o->acc = o->acc << 1 | (v & 1); o->n++;
    if (++o->have == 8) { bytes_u8(&o->b, o->acc); o->acc = 0; o->have = 0; }
}
static void bits_put(Bits *o, long long value, int n)
{
    if (value < 0 || (n < 62 && value >= 1LL << n)) no();
    for (int i = n - 1; i >= 0; i--) bit(o, (int)(value >> i & 1));
}
/* the last byte's free bits come from the lowest bits of pad */
static Bytes bits_bytes(Bits *o, unsigned pad)
{
    int free_bits = (int)((8 - o->n % 8) % 8);
    for (int i = free_bits - 1; i >= 0; i--) bit(o, (int)(pad >> i & 1));
    return o->b;
}

/* ---- maps of tiles ---- */
typedef struct { const char *name, *kind; long long value, n; } Step;
static int field(const char *name, int *value_bits, int *shift, int *count_bits)
{
    static const struct { const char *name; int vb, shift, cb; } fields[] = { { "bit13", 1, 13, 6 }, { "bit14", 1, 14, 6 }, { "bit15", 1, 15, 6 }, { "palette", 3, 10, 4 } };
    for (int i = 0; i < 4; i++) if (!strcmp(name, fields[i].name)) { *value_bits = fields[i].vb; *shift = fields[i].shift; *count_bits = fields[i].cb; return 1; }
    return 0;
}
typedef struct { unsigned *w; size_t n, room; } Words;
static void words_or(Words *w, size_t *at, unsigned value, long long n)
{
    if (n < 0 || *at + (size_t)n > 0x100000) no();
    if (*at + (size_t)n > w->room) {
        size_t room = (*at + (size_t)n) * 2 + 64;
        unsigned *q = assets_take(sizeof *q * room);
        if (w->n) memcpy(q, w->w, sizeof *q * w->n);
        w->w = q; w->room = room;
    }
    for (long long i = 0; i < n; i++) w->w[*at + i] |= value;
    *at += (size_t)n;
    if (*at > w->n) w->n = *at;
}
static Bytes tilemap_from_record(Bytes data, unsigned flags, unsigned count, const Step *record, int steps, unsigned pad)
{
    Bits o = { { 0 }, 0, 0, 0 };
    Words words = { 0 };
    size_t at = 0;
    const char *last = NULL;
    words_or(&words, &at, (flags & 0xE0) << 8, count);
    bytes_u8(&o.b, flags); bytes_u8(&o.b, count & 0xFF); bytes_u8(&o.b, count >> 8);
    for (int i = 0; i < steps; i++) {
        const Step *s = &record[i];
        int vb, shift, cb;
        long long value = s->value;
        if (!last || strcmp(s->name, last)) { at = 0; last = s->name; }
        if (value < 0 || value > 0xFFFF) no();
        if (field(s->name, &vb, &shift, &cb)) {
            if (!strcmp(s->kind, "one")) { bits_put(&o, value, vb + 1); words_or(&words, &at, (unsigned)value << shift, 1); }
            else { bits_put(&o, 1LL << vb | value, vb + 1); bits_put(&o, s->n, cb); words_or(&words, &at, (unsigned)value << shift, s->n); }
        } else if (!strcmp(s->kind, "one")) { bits_put(&o, value, 12); words_or(&words, &at, (unsigned)value, 1); }
        else if (!strcmp(s->kind, "run")) { bits_put(&o, 0x400 | value, 12); bits_put(&o, s->n, 6); words_or(&words, &at, (unsigned)value, s->n); }
        else {
            int down = !strcmp(s->kind, "down");
            bits_put(&o, (down ? 0xC00 : 0x800) | value, 12); bits_put(&o, s->n, 4);
            for (long long k = 0; k < s->n; k++) { words_or(&words, &at, (unsigned)value, 1); value = (value + (down ? -1 : 1)) & 0xFFFF; }
        }
    }
    if (words.n * 2 != data.n) no();
    for (size_t i = 0; i < words.n; i++) if (data.p[2 * i] != (words.w[i] & 0xFF) || data.p[2 * i + 1] != (words.w[i] >> 8 & 0xFF) || words.w[i] > 0xFFFF) no();
    return bits_bytes(&o, pad);
}

typedef struct { Step *s; int n, room; } Steps;
static void step(Steps *r, const char *name, const char *kind, long long value, long long n)
{
    if (r->n == r->room) {
        int room = r->room ? 2 * r->room : 256;
        Step *q = assets_take(sizeof *q * room);
        if (r->n) memcpy(q, r->s, sizeof *q * r->n);
        r->s = q; r->room = room;
    }
    r->s[r->n++] = (Step){ name, kind, value, n };
}
/* one field of all words: runs of `worth` and more of the same value as a run, the others one by one; a run of 0 ends the pass */
static void plain_runs(Steps *r, const char *name, const unsigned *words, size_t count, int shift, unsigned mask, size_t longest, size_t worth)
{
    for (size_t at = 0; at < count; ) {
        unsigned v = words[at] >> shift & mask;
        size_t n = 1;
        while (at + n < count && n < longest && (words[at + n] >> shift & mask) == v) n++;
        if (n >= worth) { step(r, name, "run", v, (long long)n); at += n; }
        else { step(r, name, "one", v, 1); at++; }
    }
    step(r, name, "run", 0, 0);
}
static Bytes tilemap_own(Bytes data)
{
    static const char *names[3] = { "bit13", "bit14", "bit15" };
    Steps r = { 0 };
    size_t count = data.n / 2;
    unsigned flags = 0;
    if (data.n % 2 || !data.n) assets_fail("a map of tiles is a row of words");
    if (count > 0x8000) assets_fail("a map of tiles holds at most 32768 words, this one has %lu", (unsigned long)count);
    unsigned *words = assets_take(sizeof *words * count);
    for (size_t i = 0; i < count; i++) words[i] = data.p[2 * i] | data.p[2 * i + 1] << 8;
    for (int k = 0; k < 3; k++) {
        int all = 1, any = 0;
        for (size_t i = 0; i < count; i++) { int v = words[i] >> (13 + k) & 1; all &= v; any |= v; }
        if (all) flags |= 0x20u << k;
        else if (any) { flags |= 1u << k; plain_runs(&r, names[k], words, count, 13 + k, 1, 63, 5); }
    }
    plain_runs(&r, "palette", words, count, 10, 7, 15, 3);
    for (size_t at = 0; at < count; ) {
        long v = words[at] & 0x3FF;
        size_t same = 1, up = 1, down = 1;
        while (at + same < count && same < 63 && (long)(words[at + same] & 0x3FF) == v) same++;
        while (at + up < count && up < 15 && (long)(words[at + up] & 0x3FF) == v + (long)up) up++;
        while (at + down < count && down < 15 && (long)(words[at + down] & 0x3FF) == v - (long)down) down++;
        /* bits for each tile: one 12; a run of the same 18 for up to 63; a counting run 16 for up to 15. The most tiles for a bit wins; among equals the kind
         * whose name comes last in the alphabet (up, run, one, down), as tools/pack.py's max() of tuples has it. Compared in 144ths. */
        struct { size_t worth; const char *kind; size_t n; } c[4] = { { down * 9, "down", down }, { 12, "one", 1 }, { same * 8, "run", same }, { up * 9, "up", up } }, best = c[0];
        for (int k = 1; k < 4; k++) if (c[k].worth >= best.worth) best = c[k];
        step(&r, "tile", best.kind, v, (long long)best.n); at += best.n;
    }
    step(&r, "tile", "run", 0, 0);
    return tilemap_from_record(data, flags, (unsigned)count, r.s, r.n, 0);
}

/* ---- a block and its .json ---- */
Bytes pack_block(const Json *note, Bytes data)
{
    int blocks = !strcmp(json_text(json_get(note, "form")), "blocks");
    const Json *commands = json_list(json_get(note, "commands"));
    long long last = json_number(json_get(note, "last"));
    /* everything is taken from the .json before the jump is set: assets_fail must not come back here */
    if (blocks) {
        const Json *head_list = json_list(json_get(note, "head"));
        u8 head[HEAD];
        Command *record = assets_take(sizeof *record * (commands->n + 1));
        if (head_list->n != HEAD) assets_fail("the head has %d bytes, a block's has %d", head_list->n, HEAD);
        for (int i = 0; i < HEAD; i++) { long long v = json_number(head_list->items[i]); if (v < 0 || v > 255) assets_fail("the head has a number that is no byte"); head[i] = (u8)v; }
        for (int i = 0; i < commands->n; i++) {
            const Json *c = json_list(commands->items[i]);
            if (c->n < 1 || c->n > 3) assets_fail("a command with %d numbers", c->n);
            record[i].c = (int)json_number(c->items[0]);
            record[i].a = c->n > 1 ? json_number(c->items[1]) : 0;
            record[i].b = c->n > 2 ? json_number(c->items[2]) : 0;
            if (record[i].c == 15 && (record[i].a < 0 || record[i].a > 15)) assets_fail("command F names word %lld of 16", record[i].a);
        }
        if (!setjmp(not_so)) return blocks_from_record(data, head, record, commands->n, (int)last);
        return blocks_own(data);
    }
    long long flags = json_number(json_get(note, "flags")), count = json_number(json_get(note, "count"));
    Step *record = assets_take(sizeof *record * (commands->n + 1));
    if (flags < 0 || flags > 255 || count < 0 || count > 0xFFFF) assets_fail("the map's first bytes are not bytes");
    for (int i = 0; i < commands->n; i++) {
        const Json *c = json_list(commands->items[i]);
        if (c->n != 4) assets_fail("a command with %d parts", c->n);
        record[i] = (Step){ json_text(c->items[0]), json_text(c->items[1]), json_number(c->items[2]), json_number(c->items[3]) };
    }
    if (!setjmp(not_so)) return tilemap_from_record(data, (unsigned)flags, (unsigned)count, record, commands->n, (unsigned)last);
    return tilemap_own(data);
}

/* ---- texts: the bits of each character by the language's tree, which lies in the ROM ---- */
enum { TEXT_TREES = 0xB79DE6, TEXT_NODES = 0xB79EE5 };
static unsigned word_at(const u8 *rom, unsigned long a) { return rom[a & 0x3FFFFF] | rom[(a + 1) & 0x3FFFFF] << 8; }
Bytes pack_text(const u8 *rom, int language, Bytes characters, unsigned long long tail)
{
    struct { unsigned long long bits; int n, known; } codes[256];
    struct { unsigned node; unsigned long long bits; int n; } todo[160];
    int top = 0, visited = 0;
    if (language < 0 || language > 2) assets_fail("language %d", language);
    unsigned long tree = TEXT_NODES + word_at(rom, TEXT_TREES + 2 * (unsigned)language);
    memset(codes, 0, sizeof codes);
    todo[top].node = word_at(rom, tree); todo[top].bits = 0; todo[top++].n = 0;
    while (top) {
        unsigned node = todo[--top].node;
        unsigned long long bits = todo[top].bits;
        int n = todo[top].n;
        unsigned one = word_at(rom, tree + 2 + node), zero = word_at(rom, tree + 4 + node);
        if (++visited > 100000) assets_fail("the tree of language %d goes round", language);
        if (!one && !zero) {
            int c = rom[(tree + 1 + node) & 0x3FFFFF];
            if (!codes[c].known) { codes[c].known = 1; codes[c].bits = bits; codes[c].n = n; }
            continue;
        }
        if (n >= 60 || top + 2 > 160) assets_fail("the tree of language %d goes round", language);
        if (one) { todo[top].node = one; todo[top].bits = bits << 1 | 1; todo[top++].n = n + 1; }
        if (zero) { todo[top].node = zero; todo[top].bits = bits << 1; todo[top++].n = n + 1; }
    }
    Bits o = { { 0 }, 0, 0, 0 };
    for (size_t i = 0; i < characters.n; i++) {
        int c = characters.p[i];
        if (!codes[c].known) assets_fail("the tree of language %d has no character \\%02X", language, c);
        for (int k = codes[c].n - 1; k >= 0; k--) bit(&o, (int)(codes[c].bits >> k & 1));
    }
    /* one more bit behind the last character, then up to a whole word: these bits are the lowest ones of tail. The game reads words, the low byte first */
    int more = 1 + (int)((16 - (o.n + 1) % 16) % 16);
    for (int k = more - 1; k >= 0; k--) bit(&o, k < 64 ? (int)(tail >> k & 1) : 0);
    for (size_t i = 0; i + 1 < o.b.n; i += 2) { u8 t = o.b.p[i]; o.b.p[i] = o.b.p[i + 1]; o.b.p[i + 1] = t; }
    return o.b;
}
