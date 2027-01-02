/* The asset files read in place of the ROM: tools/assets_forms.py build() in C, form by form, with the same refusals. See assets.h, docs/assets.md.
 * The packers are in assets_pack.c, PNG and its zlib stream in assets_png.c, the way from the ROM to the files in assets_write.c, and what the program does
 * with all of it (the first start, the checks at every start) in assets.c. */
#include <setjmp.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "assets.h"
#include "assets_files.h"
#include "assets_forms.h"

/* ---- memory that lives as long as one assets_load, and the way out of it ---- */
typedef struct Block { struct Block *next; } Block;
static Block *blocks;
static jmp_buf out;
static char error_text[600], error_file[200];
static const char *current;                 /* the file being read, for the message */
static const char *packed_data;             /* the data file of the packed block read last */

const char *forms_error(void) { return error_text; }
const char *forms_error_file(void) { return error_file; }
void (*forms_saw)(const char *name, const u8 *p, size_t n);
void assets_fail(const char *format, ...)
{
    char what[400];
    va_list a;
    va_start(a, format); vsnprintf(what, sizeof what, format, a); va_end(a);
    snprintf(error_text, sizeof error_text, "%s", what);
    snprintf(error_file, sizeof error_file, "%s", current ? current : "");
    longjmp(out, 1);
}
void *assets_take(size_t n)
{
    Block *b = calloc(1, sizeof(Block) + n + 1);
    if (!b) assets_fail("out of memory");
    b->next = blocks; blocks = b;
    return b + 1;
}
void forms_free(void) { while (blocks) { Block *b = blocks; blocks = b->next; free(b); } }

void bytes_add(Bytes *b, const void *p, size_t n)
{
    if (b->n + n > b->room) {
        size_t room = (b->n + n) * 2 + 64;
        u8 *q = assets_take(room);
        if (b->n) memcpy(q, b->p, b->n);
        b->p = q; b->room = room;
    }
    if (n) memcpy(b->p + b->n, p, n);
    b->n += n;
}
void bytes_u8(Bytes *b, unsigned v) { u8 c = (u8)v; bytes_add(b, &c, 1); }

static const char *folder_name;
static Bytes read_file(const char *name)
{
    char path[1200];
    Bytes b = { 0 };
    if (snprintf(path, sizeof path, "%s/%s", folder_name, name) >= (int)sizeof path) assets_fail("the name is too long");
    FILE *f = file_open(path, "rb");
    if (!f) assets_fail(file_exists(path) ? "the file cannot be opened" : "the file is missing");
    if (fseek(f, 0, SEEK_END) || ftell(f) < 0) { fclose(f); assets_fail("the file cannot be read"); }
    long n = ftell(f);
    rewind(f);
    b.p = assets_take((size_t)n);
    b.n = b.room = (size_t)n;
    size_t got = fread(b.p, 1, (size_t)n, f);
    fclose(f);
    if (got != (size_t)n) assets_fail("the file cannot be read");
    if (forms_saw) forms_saw(name, b.p, b.n);
    return b;
}

/* ---- text: lines and their words ---- */
/* the next line of a text (ends: \n, \r\n, \r); 0 at the end. A text's last line needs no end */
static int next_line(const Bytes *t, size_t *at, const char **line, size_t *n)
{
    if (*at >= t->n) return 0;
    size_t from = *at, to = from;
    while (to < t->n && t->p[to] != '\n' && t->p[to] != '\r') to++;
    *line = (const char *)t->p + from; *n = to - from;
    if (to < t->n) to += t->p[to] == '\r' && to + 1 < t->n && t->p[to + 1] == '\n' ? 2 : 1;
    *at = to;
    return 1;
}
static int is_space(int c) { return c == ' ' || c == '\t' || c == '\f' || c == '\v'; }
static int hex_digit(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

/* hex and words: numbers with blanks between them, the rest of a line behind # is a remark. digits: 0 = as many as wanted, the value below 256; 4 = exactly four */
static Bytes numbers_read(Bytes text, int digits)
{
    Bytes o = { 0 };
    const char *line; size_t n, at = 0;
    while (next_line(&text, &at, &line, &n)) {
        for (size_t i = 0; i < n && line[i] != '#'; ) {
            if (is_space(line[i])) { i++; continue; }
            size_t from = i; unsigned long v = 0;
            for (; i < n && line[i] != '#' && !is_space(line[i]); i++) {
                int d = hex_digit(line[i]);
                if (d < 0 || i - from >= 8) assets_fail("\"%.*s\" is no hexadecimal number", (int)(i - from + 1 > 20 ? 20 : i - from + 1), line + from);
                v = v << 4 | (unsigned)d;
            }
            if (digits == 4) {
                if (i - from != 4) assets_fail("\"%.*s\" is no word of four digits", (int)(i - from > 20 ? 20 : i - from), line + from);
                bytes_u8(&o, v & 0xFF); bytes_u8(&o, v >> 8);
            } else {
                if (v > 255) assets_fail("\"%.*s\" is no byte", (int)(i - from > 20 ? 20 : i - from), line + from);
                bytes_u8(&o, v);
            }
        }
    }
    return o;
}

/* ---- tiles, colours ---- */
Bytes dots_to_tiles(int width, int height, const u8 *dots, int n, int bits)
{
    Bytes o = { 0 };
    int size = 8 * bits, mask = (1 << bits) - 1;
    if (width != 128 || height < 8 * ((n + 15) / 16)) assets_fail("the sheet is %d x %d, too small for %d tiles", width, height, n);
    o.p = assets_take((size_t)size * n); o.n = o.room = (size_t)size * n;
    for (int t = 0; t < n; t++) {
        u8 *base = o.p + size * t;
        const u8 *from = dots + (size_t)(8 * (t / 16)) * width + 8 * (t % 16);
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int v = from[y * width + x] & mask, s = 7 - x;
                base[2 * y] |= (v & 1) << s; base[2 * y + 1] |= (v >> 1 & 1) << s;
                if (bits == 4) { base[16 + 2 * y] |= (v >> 2 & 1) << s; base[17 + 2 * y] |= (v >> 3 & 1) << s; }
            }
    }
    for (int t = n; t < (height / 8) * 16; t++) {            /* what lies behind the last tile is nothing */
        const u8 *from = dots + (size_t)(8 * (t / 16)) * width + 8 * (t % 16);
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) if (from[y * width + x]) assets_fail("dots behind the last tile");
    }
    return o;
}
static Bytes tiles_read(Bytes file, size_t n, int bits)
{
    Picture p = png_read(file);
    int tiles = (int)(n / (8 * bits)), high = 8 * ((tiles + 15) / 16 > 1 ? (tiles + 15) / 16 : 1);
    if (p.height != high) assets_fail("the sheet is %d dots high, %d tiles need %d", p.height, tiles, high);
    return dots_to_tiles(p.width, p.height, p.dots, tiles, bits);
}
static Bytes colours_read(Bytes file, size_t n)
{
    Picture p = png_read(file);
    Bytes o = { 0 };
    if ((size_t)p.colours != n / 2) assets_fail("%d colours, expected %d", p.colours, (int)(n / 2));
    for (int i = 0; i < p.colours; i++) {
        unsigned v = p.palette[3 * i] >> 3 | (p.palette[3 * i + 1] >> 3) << 5 | (p.palette[3 * i + 2] >> 3) << 10;
        bytes_u8(&o, v & 0xFF); bytes_u8(&o, v >> 8);
    }
    return o;
}

/* ---- samples: the sound must be what the chunk `brr ` decodes to ---- */
static int clamp16(int s) { return s < -32768 ? -32768 : s > 32767 ? 32767 : s; }
static void put_le(Bytes *b, unsigned long v, int n) { for (int i = 0; i < n; i++) bytes_u8(b, v >> 8 * i); }
static void wav_chunk(Bytes *b, const char *tag, const u8 *p, size_t n) { bytes_add(b, tag, 4); put_le(b, n, 4); bytes_add(b, p, n); if (n & 1) bytes_u8(b, 0); }
Bytes sample_write(const u8 *data, size_t n)
{
    if (n < 13) assets_fail("a sample is 4 bytes and blocks of 9");
    const u8 *brr = data + 4;
    size_t count = (n - 4) / 9;
    Bytes pcm = { 0 }, body = { 0 }, file = { 0 }, fmt = { 0 };
    int p1 = 0, p2 = 0;
    for (size_t b = 0; b < count; b++) {
        const u8 *at = brr + 9 * b;
        int shift = at[0] >> 4, filter = at[0] >> 2 & 3;
        for (int k = 0; k < 16; k++) {
            int nib = at[1 + k / 2] >> (k & 1 ? 0 : 4) & 15, s;
            if (nib >= 8) nib -= 16;
            s = shift <= 12 ? (nib * (1 << shift)) >> 1 : nib < 0 ? -2048 : 0;
            if (filter == 1) s += p1 + (-p1 >> 4);
            else if (filter == 2) s += 2 * p1 + (-3 * p1 >> 5) - p2 + (p2 >> 4);
            else if (filter == 3) s += 2 * p1 + (-13 * p1 >> 6) - p2 + (3 * p2 >> 4);
            s = clamp16(s);
            s = (s * 2) & 0xFFFF;
            s = (s & 0x8000 ? s - 0x10000 : s) >> 1;        /* the chip keeps 15 bits */
            p2 = p1; p1 = s;
            put_le(&pcm, (unsigned)clamp16(2 * s) & 0xFFFF, 2);
        }
    }
    put_le(&fmt, 1, 2); put_le(&fmt, 1, 2); put_le(&fmt, 32000, 4); put_le(&fmt, 64000, 4); put_le(&fmt, 2, 2); put_le(&fmt, 16, 2);
    bytes_add(&body, "WAVE", 4);
    wav_chunk(&body, "fmt ", fmt.p, fmt.n); wav_chunk(&body, "data", pcm.p, pcm.n); wav_chunk(&body, "brr ", data, n);
    bytes_add(&file, "RIFF", 4); put_le(&file, body.n, 4); bytes_add(&file, body.p, body.n);
    return file;
}
static Bytes sample_read(Bytes file)
{
    Bytes brr = { 0 };
    int found = 0;
    if (file.n < 12 || memcmp(file.p, "RIFF", 4) || memcmp(file.p + 8, "WAVE", 4)) assets_fail("not a WAV file");
    for (size_t at = 12; at + 8 <= file.n; ) {
        size_t size = file.p[at + 4] | file.p[at + 5] << 8 | file.p[at + 6] << 16 | (size_t)file.p[at + 7] << 24;
        if (!memcmp(file.p + at, "brr ", 4)) {
            size_t have = file.n - at - 8;
            brr.p = file.p + at + 8; brr.n = size < have ? size : have; found = 1;
        }
        if (size > file.n) break;
        at += 8 + size + (size & 1);
    }
    if (!found) assets_fail("the WAV file has no chunk `brr `: the sound alone does not give the chip's bytes back");
    Bytes made = sample_write(brr.p, brr.n);
    if (made.n != file.n || memcmp(made.p, file.p, file.n)) assets_fail("the sound and the chunk `brr ` do not belong together");
    return brr;
}

/* ---- JSON, as far as the files have it ---- */
typedef struct { const char *p, *end; } Reader;
static void blanks(Reader *r) { while (r->p < r->end && (*r->p == ' ' || *r->p == '\n' || *r->p == '\r' || *r->p == '\t')) r->p++; }
static Json *json_value(Reader *r, int depth)
{
    Json *j = assets_take(sizeof *j);
    blanks(r);
    if (r->p >= r->end || depth > 40) assets_fail("the JSON ends early");
    char c = *r->p;
    if (c == '[' || c == '{') {
        char close = c == '[' ? ']' : '}';
        int room = 0;
        j->kind = c == '[' ? JSON_LIST : JSON_OBJECT;
        r->p++; blanks(r);
        if (r->p < r->end && *r->p == close) { r->p++; return j; }
        for (;;) {
            if (j->n == room) {
                int more = room ? room * 2 : 8;
                Json **items = assets_take(sizeof *items * more);
                const char **keys = assets_take(sizeof *keys * more);
                if (room) { memcpy(items, j->items, sizeof *items * room); memcpy(keys, j->keys, sizeof *keys * room); }
                j->items = items; j->keys = keys; room = more;
            }
            if (j->kind == JSON_OBJECT) {
                Json *key = json_value(r, depth + 1);
                if (key->kind != JSON_TEXT) assets_fail("the JSON has a name that is no text");
                j->keys[j->n] = key->text;
                blanks(r);
                if (r->p >= r->end || *r->p++ != ':') assets_fail("the JSON lacks a colon");
            }
            j->items[j->n++] = json_value(r, depth + 1);
            blanks(r);
            if (r->p >= r->end) assets_fail("the JSON ends early");
            if (*r->p == ',') { r->p++; continue; }
            if (*r->p++ == close) return j;
            assets_fail("the JSON is malformed");
        }
    }
    if (c == '"') {
        const char *from = ++r->p;
        while (r->p < r->end && *r->p != '"') { if (*r->p == '\\') assets_fail("the JSON has a text with a backslash"); r->p++; }
        if (r->p >= r->end) assets_fail("the JSON ends early");
        char *s = assets_take((size_t)(r->p - from) + 1);
        memcpy(s, from, (size_t)(r->p - from));
        j->kind = JSON_TEXT; j->text = s; r->p++;
        return j;
    }
    if (c == '-' || (c >= '0' && c <= '9')) {
        int minus = c == '-';
        if (minus) r->p++;
        if (r->p >= r->end || *r->p < '0' || *r->p > '9') assets_fail("the JSON is malformed");
        long long v = 0;
        for (; r->p < r->end && *r->p >= '0' && *r->p <= '9'; r->p++) { if (v > 100000000000LL) assets_fail("the JSON has a number that is too large"); v = v * 10 + (*r->p - '0'); }
        if (r->p < r->end && (*r->p == '.' || *r->p == 'e' || *r->p == 'E')) assets_fail("the JSON has a number that is not whole");
        j->kind = JSON_NUMBER; j->number = minus ? -v : v;
        return j;
    }
    assets_fail("the JSON is malformed");
    return NULL;
}
static Json *json_read(Bytes file)
{
    Reader r = { (const char *)file.p, (const char *)file.p + file.n };
    Json *j = json_value(&r, 0);
    blanks(&r);
    if (r.p != r.end) assets_fail("the JSON has something behind its end");
    return j;
}
Json *json_get(const Json *j, const char *name)
{
    if (j->kind != JSON_OBJECT) assets_fail("the JSON is not what this file should hold");
    for (int i = j->n - 1; i >= 0; i--) if (!strcmp(j->keys[i], name)) return j->items[i];       /* a name given twice: the last one counts */
    assets_fail("the JSON has no \"%s\"", name);
    return NULL;
}
long long json_number(const Json *j) { if (j->kind != JSON_NUMBER) assets_fail("the JSON has something else where a number belongs"); return j->number; }
const char *json_text(const Json *j) { if (j->kind != JSON_TEXT) assets_fail("the JSON has something else where a word belongs"); return j->text; }
const Json *json_list(const Json *j) { if (j->kind != JSON_LIST) assets_fail("the JSON has something else where a list belongs"); return j; }
static unsigned json_byte(const Json *j) { long long v = json_number(j); if (v < 0 || v > 255) assets_fail("a number that is no byte"); return (unsigned)v; }

/* ---- pictures of the objects ---- */
static Bytes pictures_read(Bytes png, const char *png_name, Bytes text)
{
    const char *json_name = current;
    current = png_name;                               /* what is wrong with the sheet is said of the sheet */
    Picture p = png_read(png);
    current = json_name;
    const Json *listed = json_list(json_read(text));
    Bytes o = { 0 };
    long long rows = 0;
    for (int i = 0; i < listed->n; i++) {
        long long n = json_number(json_get(listed->items[i], "tiles"));
        if (n < 0 || n > 100000) assets_fail("a picture of %lld tiles", n);
        rows += (n + 15) / 16;
    }
    if (p.width != 128 || p.height != 8 * (rows > 1 ? rows : 1)) assets_fail("the sheet is %d x %d, the pictures need 128 x %lld", p.width, p.height, 8 * (rows > 1 ? rows : 1));
    if (!rows) for (size_t i = 0; i < (size_t)p.width * p.height; i++) if (p.dots[i]) assets_fail("dots in a sheet whose pictures have no tiles");
    for (int i = 0; i < listed->n; i++) {
        const Json *one = listed->items[i], *head = json_list(json_get(one, "head")), *places = json_list(json_get(one, "places"));
        long long n = json_number(json_get(one, "tiles")), row = json_number(json_get(one, "row"));
        for (int k = 0; k < head->n; k++) bytes_u8(&o, json_byte(head->items[k]));
        for (int k = 0; k < places->n; k++) {
            const Json *xy = json_list(places->items[k]);
            for (int m = 0; m < xy->n; m++) bytes_u8(&o, json_byte(xy->items[m]));
        }
        if (!n) continue;
        long long high = (n + 15) / 16, have = row < 0 ? 0 : p.height / 8 - row;
        if (have > high) have = high;
        if (have < 0) have = 0;
        Bytes tiles = dots_to_tiles(p.width, (int)have * 8, p.dots + (size_t)(row < 0 ? 0 : row) * 8 * p.width, (int)n, 4);
        bytes_add(&o, tiles.p, tiles.n);
    }
    return o;
}

/* ---- packed blocks ---- */
static Bytes packed_read(const char *name)
{
    Bytes note_file = read_file(name);
    const Json *note = json_read(note_file);
    const char *inner = json_text(json_get(note, "data")), *form = json_text(json_get(note, "form"));
    long long size = json_number(json_get(note, "bytes"));
    char other[1100];
    size_t stem = strlen(name);
    int tiles = !strcmp(inner, "tiles") || !strcmp(inner, "tiles2");
    if (stem < 5 || strcmp(name + stem - 5, ".json")) assets_fail("a packed block's first file is its .json");
    if (!tiles && strcmp(inner, "words") && strcmp(inner, "plain")) assets_fail("the data's form %s is not known", inner);
    if (strcmp(form, "blocks") && strcmp(form, "tilemap")) assets_fail("the packed form %s is not known", form);
    if (size < 0 || size > 0x100000) assets_fail("a block of %lld bytes", size);
    snprintf(other, sizeof other, "%.*s%s", (int)(stem - 5), name, tiles ? ".png" : !strcmp(inner, "words") ? ".txt" : ".bin");
    const char *json_name = current;
    char *other_name = assets_take(strlen(other) + 1);
    strcpy(other_name, other);
    current = other_name;
    Bytes file = read_file(other), data;
    if (tiles) data = tiles_read(file, (size_t)size, strcmp(inner, "tiles") ? 2 : 4);
    else if (!strcmp(inner, "words")) data = numbers_read(file, 4);
    else data = file;
    current = json_name;
    packed_data = other_name;
    return pack_block(note, data);
}

/* ---- texts ---- */
typedef struct { Bytes chars; unsigned long long tail; } Group;
static int text_read(Bytes file, Group **groups)
{
    int n = 0, room = 0;
    const char *line; size_t len, at = 0;
    *groups = NULL;
    while (next_line(&file, &at, &line, &len)) {
        if (len && line[0] == '#' && !n) continue;
        if (len >= 4 && !memcmp(line, "=== ", 4)) {
            /* === <number> last bits <hex>/<count> */
            const char *words[8]; size_t sizes[8]; int count = 0;
            for (size_t i = 0; i < len && count < 8; ) {
                while (i < len && is_space(line[i])) i++;
                if (i == len) break;
                words[count] = line + i;
                while (i < len && !is_space(line[i])) i++;
                sizes[count] = (size_t)(line + i - words[count]); count++;
            }
            if (count < 5) assets_fail("a line with === is `=== <number> last bits <bits>/<how many>`");
            unsigned long long tail = 0; size_t i = 0;
            for (; i < sizes[4] && words[4][i] != '/'; i++) {
                int d = hex_digit(words[4][i]);
                if (d < 0 || i >= 16) assets_fail("the last bits of a group are a hexadecimal number");
                tail = tail << 4 | (unsigned)d;
            }
            if (!i || i == sizes[4]) assets_fail("the last bits of a group are <bits>/<how many>");
            for (i++; i < sizes[4]; i++) if (words[4][i] < '0' || words[4][i] > '9') assets_fail("the last bits of a group are <bits>/<how many>");
            if (words[4][sizes[4] - 1] == '/') assets_fail("the last bits of a group are <bits>/<how many>");
            if (n == room) {
                int more = room ? 2 * room : 32;
                Group *g = assets_take(sizeof *g * more);
                if (room) memcpy(g, *groups, sizeof *g * room);
                *groups = g; room = more;
            }
            (*groups)[n].chars = (Bytes){ 0 }; (*groups)[n++].tail = tail;
            continue;
        }
        if (!n) assets_fail("a line before the first group");
        Bytes *c = &(*groups)[n - 1].chars;
        int end = 1;
        if (len >= 2 && line[len - 2] == '\\' && line[len - 1] == '-') { len -= 2; end = 0; }
        for (size_t i = 0; i < len; ) {
            if (line[i] == '\\') {
                int a = i + 1 < len ? hex_digit(line[i + 1]) : -1, b = i + 2 < len ? hex_digit(line[i + 2]) : -1;
                if (a < 0 || b < 0) assets_fail("after a backslash come two hexadecimal digits");
                bytes_u8(c, a << 4 | b); i += 3;
            } else {
                if (line[i] < 32 || line[i] >= 127) assets_fail("the character with the number %d: write it as \\XX", (unsigned char)line[i]);
                bytes_u8(c, line[i]); i++;
            }
        }
        if (end) bytes_u8(c, 0);
    }
    return n;
}

/* ---- contents.txt and the whole ---- */
typedef struct { unsigned long at, n; } Place;
typedef struct { const char *name, *form, *extra; Place *places; int count; unsigned long total; } Entry;

static char *word_copy(const char *p, size_t n) { char *s = assets_take(n + 1); memcpy(s, p, n); return s; }
static unsigned long hex_number(const char *p, size_t n)
{
    unsigned long v = 0;
    if (!n || n > 8) assets_fail("contents.txt: a place is <offset>+<bytes> in hexadecimal");
    for (size_t i = 0; i < n; i++) { int d = hex_digit(p[i]); if (d < 0) assets_fail("contents.txt: a place is <offset>+<bytes> in hexadecimal"); v = v << 4 | (unsigned)d; }
    return v;
}
static void (*list_line)(const char *file, unsigned long bytes, unsigned long sum);
static int list_version;
static int contents(Entry **entries)
{
    current = "contents.txt";
    Bytes text = read_file("contents.txt");
    const char *line; size_t len, at = 0, before = 0;
    int n = 0, room = 0, first = 1;
    *entries = NULL;
    for (; before = at, next_line(&text, &at, &line, &len); first = 0) {
        /* version 1: as tools/assets_extract.py writes it. Version 2, the program's own (assets.c): remarks behind #, and for each file a line
         * `= <file> <bytes> <sum>` that says what the file was when it was made */
        if (first) { if (len != 13 || memcmp(line, "dkc3 assets ", 12) || (line[12] != '1' && line[12] != '2')) assets_fail("not a list of this program"); list_version = line[12] - '0'; continue; }
        if (len && line[0] == '#') continue;
        const char *words[4]; size_t sizes[4]; int count = 0;
        for (size_t i = 0; i < len && count < 4; ) {
            while (i < len && is_space(line[i])) i++;
            if (i == len) break;
            words[count] = line + i;
            while (i < len && !is_space(line[i])) i++;
            sizes[count] = (size_t)(line + i - words[count]); count++;
        }
        if (count >= 2 && sizes[0] == 3 && !memcmp(words[0], "end", 3)) {
            /* the sum is over everything before this line, without the line end before it */
            size_t body = before;
            if (body && text.p[body - 1] == '\n') body--;
            if (body && text.p[body - 1] == '\r') body--;
            if (hex_number(words[1], sizes[1]) != crc32_of(text.p, body)) assets_fail("the list is damaged (its sum does not fit)");
            current = NULL;
            return n;
        }
        if (count == 4 && sizes[0] == 1 && words[0][0] == '=') {
            const char *file = word_copy(words[1], sizes[1]);
            unsigned long bytes = 0;
            for (size_t i = 0; i < sizes[2]; i++) { if (words[2][i] < '0' || words[2][i] > '9' || i > 9) assets_fail("a line with = is `= <file> <bytes> <sum>`"); bytes = bytes * 10 + (unsigned long)(words[2][i] - '0'); }
            if (list_line) list_line(file, bytes, hex_number(words[3], sizes[3]));
            continue;
        }
        if (count < 3) assets_fail("a line is <file> <form> <places>");
        if (n == room) {
            int more = room ? 2 * room : 256;
            Entry *e = assets_take(sizeof *e * more);
            if (room) memcpy(e, *entries, sizeof *e * room);
            *entries = e; room = more;
        }
        Entry *e = &(*entries)[n++];
        e->name = word_copy(words[0], sizes[0]); e->form = word_copy(words[1], sizes[1]); e->extra = count > 3 ? word_copy(words[3], sizes[3]) : "";
        if (strstr(e->name, "..") || e->name[0] == '/' || strchr(e->name, '\\') || strchr(e->name, ':')) assets_fail("the name %s leads out of the folder", e->name);
        int places = 1;
        for (size_t i = 0; i < sizes[2]; i++) places += words[2][i] == ',';
        e->places = assets_take(sizeof *e->places * places);
        for (size_t i = 0; i < sizes[2]; ) {
            size_t from = i, plus;
            while (i < sizes[2] && words[2][i] != ',') i++;
            for (plus = from; plus < i && words[2][plus] != '+'; plus++) ;
            if (plus == i) assets_fail("contents.txt: a place is <offset>+<bytes> in hexadecimal");
            e->places[e->count].at = hex_number(words[2] + from, plus - from);
            e->places[e->count].n = hex_number(words[2] + plus + 1, i - plus - 1);
            e->total += e->places[e->count++].n;
            i++;
        }
    }
    assets_fail("the list has no end");
    return 0;
}

static u8 *rom, *have;
static void place(const Entry *e, Bytes data)
{
    size_t at = 0;
    if (data.n != e->total) assets_fail("gives %lu bytes, its places hold %lu", (unsigned long)data.n, e->total);
    for (int i = 0; i < e->count; i++) {
        unsigned long o = e->places[i].at, n = e->places[i].n;
        if (o > ASSETS_ROM || n > ASSETS_ROM - o) assets_fail("a place outside the ROM");
        for (unsigned long k = 0; k < n; k++) if (have[o + k]) assets_fail("a place taken twice");
        memcpy(rom + o, data.p + at, n); memset(have + o, 1, n); at += n;
    }
}

int forms_try(void (*job)(void *), void *arg)
{
    current = NULL; error_text[0] = error_file[0] = 0;
    if (setjmp(out)) return 0;
    job(arg);
    return 1;
}

/* is the folder's list the one this program would write: the same files, forms and places in the same order */
static int as_ours(const Entry *list, int n)
{
    if (n != table_entries()) return 0;
    for (int i = 0; i < n; i++) {
        const AssetEntry *t = table_entry(i);
        if (strcmp(list[i].name, t->name) || strcmp(list[i].form, form_names[t->form]) || list[i].count != t->places) return 0;
        for (int k = 0; k < t->places; k++) if (list[i].places[k].at != table_place(t->place + k)->at || list[i].places[k].n != table_place(t->place + k)->size) return 0;
        if (t->form == FORM_TEXT && atoi(list[i].extra) != t->language) return 0;
    }
    return 1;
}

int forms_build(const char *folder, u8 *to, void (*line)(const char *file, unsigned long bytes, unsigned long sum), int *version, int *entries_as_ours)
{
    int ok = 0;
    folder_name = folder; current = NULL; error_text[0] = error_file[0] = 0; list_line = line; list_version = 0;
    if (!setjmp(out)) {
        Entry *list;
        rom = assets_take(ASSETS_ROM); have = assets_take(ASSETS_ROM);
        int n = contents(&list);
        if (version) *version = list_version;
        if (entries_as_ours) *entries_as_ours = as_ours(list, n);
        for (int i = 0; i < n; i++) {
            const Entry *e = &list[i];
            const char *f = e->form;
            Bytes data;
            current = e->name;
            if (!strcmp(f, "text")) continue;
            if (!strcmp(f, "plain")) data = read_file(e->name);
            else if (!strcmp(f, "hex")) data = numbers_read(read_file(e->name), 0);
            else if (!strcmp(f, "words")) data = numbers_read(read_file(e->name), 4);
            else if (!strcmp(f, "tiles")) data = tiles_read(read_file(e->name), e->total, 4);
            else if (!strcmp(f, "tiles2")) data = tiles_read(read_file(e->name), e->total, 2);
            else if (!strcmp(f, "colours")) data = colours_read(read_file(e->name), e->total);
            else if (!strcmp(f, "sample")) data = sample_read(read_file(e->name));
            else if (!strcmp(f, "packed")) {
                data = packed_read(e->name);
                current = packed_data;                      /* the data is what does not fit: the .json only says how it was packed */
                if (data.n > e->total) assets_fail("the block has %lu bytes packed, its place holds %lu", (unsigned long)data.n, e->total);
                while (data.n < e->total) bytes_u8(&data, 0);
            } else if (!strcmp(f, "pictures")) {
                size_t stem = strlen(e->name);
                char png[1100];
                if (stem < 5 || strcmp(e->name + stem - 5, ".json")) assets_fail("pictures are named by their .json");
                snprintf(png, sizeof png, "%.*s.png", (int)(stem - 5), e->name);
                Bytes text = read_file(e->name);
                current = png;
                Bytes sheet = read_file(png);
                current = e->name;
                data = pictures_read(sheet, png, text);
            } else { assets_fail("the form %s is not known", f); return 0; }
            place(e, data);
        }
        for (int i = 0; i < n; i++) {                       /* texts are packed with the trees, which are among the files placed above */
            const Entry *e = &list[i];
            if (strcmp(e->form, "text")) continue;
            current = e->name;
            Group *groups;
            int count = text_read(read_file(e->name), &groups);
            Bytes data = { 0 };
            if (count != e->count) assets_fail("%d groups, expected %d", count, e->count);
            for (int g = 0; g < count; g++) {
                Bytes packed = pack_text(rom, atoi(e->extra), groups[g].chars, groups[g].tail);
                if (packed.n < e->places[g].n) assets_fail("group %d of %lu characters packs to %lu bytes, its place holds %lu", g + 1, (unsigned long)groups[g].chars.n, (unsigned long)packed.n, e->places[g].n);
                bytes_add(&data, packed.p, e->places[g].n);  /* what is read behind the place belongs to the next group */
            }
            place(e, data);
        }
        current = NULL;
        unsigned long missing = 0;
        for (unsigned long i = 0; i < ASSETS_ROM; i++) missing += !have[i];
        if (missing) assets_fail("%lu bytes of the game are in no file of the list contents.txt", missing);
        memcpy(to, rom, ASSETS_ROM);
        ok = 1;
    }
    forms_free();
    return ok;
}
