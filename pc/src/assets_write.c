/* The asset files written from the ROM: what tools/assets_extract.py and the write side of tools/assets_forms.py do, in C, so that the program itself makes the
 * player's files at the first start (assets.c, docs/assets.md). Which files there are, of which form, from which places of the ROM, and which line of
 * colours a tile is shown in, says assets_table.h (tools/asset_files.py): places only. Everything else is read from the ROM here, as the game reads it.
 * tools/check_start.py compares the files with those of the Python tools: the same bytes, and in a PNG the same dots and colours. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "assets.h"
#include "assets_forms.h"
#include "assets_table.h"

enum { ENTRIES = sizeof asset_entries / sizeof *asset_entries, ROM_MASK = 0x3FFFFF };
const char *const form_names[FORMS] = { "plain", "hex", "words", "tiles", "tiles2", "colours", "sample", "text", "packed", "pictures" };
static const char *const endings[FORMS] = { ".bin", ".txt", ".txt", ".png", ".png" };

int table_entries(void) { return ENTRIES; }
const AssetEntry *table_entry(int i) { return &asset_entries[i]; }
const AssetPlace *table_place(int i) { return &asset_places[i]; }

int entry_names(int i, char names[2][ASSET_NAME])
{
    const AssetEntry *e = &asset_entries[i];
    size_t stem = strlen(e->name);
    snprintf(names[0], ASSET_NAME, "%s", e->name);
    if (e->form != FORM_PACKED && e->form != FORM_PICTURES) return 1;
    snprintf(names[1], ASSET_NAME, "%.*s%s", (int)(stem > 5 ? stem - 5 : 0), e->name, e->form == FORM_PICTURES ? ".png" : endings[e->inner]);
    return 2;
}

static const u8 *rom;
static unsigned b(size_t a) { return rom[a & ROM_MASK]; }
static unsigned w(size_t a) { return b(a) | b(a + 1) << 8; }
static void text(Bytes *o, const char *format, ...)
{
    char s[200];
    va_list a;
    va_start(a, format); int n = vsnprintf(s, sizeof s, format, a); va_end(a);
    bytes_add(o, s, (size_t)n);
}

/* ---- numbers as text ---- */
static Bytes hex_write(const u8 *p, size_t n)
{
    Bytes o = { 0 };
    for (size_t i = 0; i < n; i++) text(&o, i % 16 == 15 || i == n - 1 ? "%02X\n" : "%02X ", p[i]);
    return o;
}
static Bytes words_write(const u8 *p, size_t n)
{
    Bytes o = { 0 };
    if (n % 2) assets_fail("words are two bytes each");
    for (size_t i = 0; i < n / 2; i++) text(&o, i % 16 == 15 || i == n / 2 - 1 ? "%04X\n" : "%04X ", p[2 * i] | p[2 * i + 1] << 8);
    return o;
}

/* ---- colours and tiles ---- */
static void rgb(u8 *to, unsigned word)
{
    for (int k = 0; k < 3; k++) { unsigned v = word >> 5 * k & 31; to[k] = (u8)(v << 3 | v >> 2); }
}
static Bytes colours_write(const u8 *p, size_t n)
{
    int count = (int)(n / 2), rows = (count + 15) / 16;
    u8 palette[768];
    if (n % 2 || !n || n > 512) assets_fail("colours are words, at most 256");
    u8 *dots = assets_take((size_t)128 * 8 * rows);
    for (int i = 0; i < count; i++) {
        unsigned v = p[2 * i] | p[2 * i + 1] << 8;
        if (v & 0x8000) assets_fail("a colour with bit 15");
        rgb(palette + 3 * i, v);
        for (int y = 0; y < 8; y++) memset(dots + (size_t)(8 * (i / 16) + y) * 128 + 8 * (i % 16), i, 8);
    }
    return png_write(128, 8 * rows, dots, palette, count);
}
/* the PNG's colours: the grey steps of line 0, then for each line of the entry the see-through colour and the colours that lie in the ROM at the line's place */
static int palette_of(const AssetEntry *e, int bits, u8 palette[768])
{
    int each = 1 << bits, n = each;
    if ((e->colours + 1) * each > 256) assets_fail("more lines of colours than a PNG has room for");
    for (int i = 0; i < each; i++) memset(palette + 3 * i, (bits == 4 ? 17 : 85) * i, 3);
    for (int l = 0; l < e->colours; l++) {
        size_t at = asset_colours[e->colour + l];
        memset(palette + 3 * n++, 0, 3);
        for (int i = 0; i < each - 1; i++) rgb(palette + 3 * n++, w(at + 2 * (size_t)i));
    }
    return n;
}
/* the line of each of `count` tiles (or pictures), from the entry's runs */
static u8 *lines_of(const AssetEntry *e, size_t count)
{
    u8 *lines = assets_take(count + 1);
    size_t at = 0;
    for (int r = 0; r < e->runs; r++) {
        uint32_t run = asset_runs[e->run + r];
        size_t n = run & 0xFFFFFF;
        if (n > count - at || (int)(run >> 24) > e->colours) assets_fail("the program's list does not fit this ROM");
        memset(lines + at, (int)(run >> 24), n); at += n;
    }
    if (e->runs && at != count) assets_fail("the program's list does not fit this ROM");
    return lines;
}
/* tiles as the picture chip keeps them -> dots, 16 tiles in a row; a dot is its value and above it the line of colours */
static void tiles_to_dots(u8 *dots, const u8 *data, size_t tiles, int bits, const u8 *lines, int line)
{
    int size = 8 * bits;
    for (size_t t = 0; t < tiles; t++) {
        const u8 *base = data + size * t;
        u8 *to = dots + (8 * (t / 16)) * 128 + 8 * (t % 16);
        int add = (lines ? lines[t] : line) << bits;
        for (int y = 0; y < 8; y++) {
            int p0 = base[2 * y], p1 = base[2 * y + 1], p2 = bits == 4 ? base[16 + 2 * y] : 0, p3 = bits == 4 ? base[17 + 2 * y] : 0;
            for (int x = 0; x < 8; x++) {
                int s = 7 - x;
                to[y * 128 + x] = (u8)(add | (p0 >> s & 1) | (p1 >> s & 1) << 1 | (p2 >> s & 1) << 2 | (p3 >> s & 1) << 3);
            }
        }
    }
}
static Bytes tiles_write(const AssetEntry *e, const u8 *data, size_t n, int bits)
{
    size_t tiles = n / (8 * bits), rows = (tiles + 15) / 16;
    u8 palette[768];
    if (n % (8 * bits) || !n) assets_fail("tiles are %d bytes each", 8 * bits);
    u8 *dots = assets_take(128 * 8 * rows);
    tiles_to_dots(dots, data, tiles, bits, lines_of(e, tiles), 0);
    int colours = palette_of(e, bits, palette);
    return png_write(128, (int)(8 * rows), dots, palette, colours);
}

/* ---- the objects' pictures: a sheet of their tiles and a list of their heads. The game's list of pictures (5 bytes each, `draw_object`) says which numbers
 * a picture has; from this number on a picture's head is 8 bytes and brings its tiles ---- */
enum { PICTURES = 0x3C8000, PICTURES_END = 0x43F8 + 5, FIRST_WITH_TILES = 0x0673 };
static void pictures_write(const AssetEntry *e, Made made[2])
{
    Bytes js = { 0 };
    size_t rows = 0, row = 0;
    u8 palette[768];
    const u8 *lines = lines_of(e, (size_t)e->places);
    for (int i = 0; i < e->places; i++) {
        const AssetPlace *p = &asset_places[e->place + i];
        int first = -1;
        for (int number = 0; number < PICTURES_END && first < 0; number += 5)
            if ((w(PICTURES + number) | b(PICTURES + number + 2) << 16) == (0xC00000 | p->at)) first = number;
        if (first < 0) assets_fail("the program's list does not fit this ROM");
        size_t head = (first >= FIRST_WITH_TILES ? 8 : 5) + 2 * (b(p->at) + b(p->at + 1) + b(p->at + 3));
        if (head > p->size || (p->size - head) % 32) assets_fail("the program's list does not fit this ROM");
        rows += (p->size - head) / 32 ? ((p->size - head) / 32 + 15) / 16 : 0;
    }
    u8 *dots = assets_take(128 * 8 * (rows ? rows : 1));
    bytes_u8(&js, '[');
    for (int i = 0; i < e->places; i++) {
        const AssetPlace *p = &asset_places[e->place + i];
        int count = 0, first = 0;
        text(&js, i ? ",\n{\"numbers\":[" : "{\"numbers\":[");
        for (int number = 0; number < PICTURES_END; number += 5)
            if ((w(PICTURES + number) | b(PICTURES + number + 2) << 16) == (0xC00000 | p->at)) { text(&js, count ? ",%d" : "%d", number); if (!count++) first = number; }
        size_t hl = first >= FIRST_WITH_TILES ? 8 : 5, head = hl + 2 * (b(p->at) + b(p->at + 1) + b(p->at + 3)), tiles = (p->size - head) / 32;
        text(&js, "],\"head\":[");
        for (size_t k = 0; k < hl; k++) text(&js, k ? ",%d" : "%d", rom[p->at + k]);
        text(&js, "],\"places\":[");
        for (size_t k = hl; k < head; k += 2) text(&js, k > hl ? ",[%d,%d]" : "[%d,%d]", rom[p->at + k], rom[p->at + k + 1]);
        text(&js, "],\"row\":%d,\"tiles\":%d,\"colours\":", (int)row, (int)tiles);
        if (lines[i]) text(&js, "\"line %d\"}", lines[i]); else text(&js, "\"not known\"}");
        if (tiles) { tiles_to_dots(dots + row * 8 * 128, rom + p->at + head, tiles, 4, NULL, lines[i]); row += (tiles + 15) / 16; }
    }
    text(&js, "]\n");
    made[0].body = js;
    made[1].body = png_write(128, (int)(8 * (rows ? rows : 1)), dots, palette, palette_of(e, 4, palette));
}

/* ---- packed blocks: the data, and beside it the commands of the ROM's packer, so that an unchanged block packs to the ROM's bytes again (assets_pack.c).
 * The two forms as tools/unpack.py reads them (docs/compression.md) ---- */
enum { HEAD = 0x27 };
typedef struct { size_t at; } Nibbles;
static unsigned nibble(Nibbles *s)
{
    if (s->at >> 1 >= ASSETS_ROM) assets_fail("a packed block runs out of the ROM");
    unsigned v = rom[s->at >> 1];
    s->at++;
    return s->at & 1 ? v >> 4 : v & 15;
}
static unsigned nib_byte(Nibbles *s) { unsigned h = nibble(s); return h << 4 | nibble(s); }
static void back(Bytes *out, size_t n, size_t distance, unsigned c)
{
    if (!distance || distance > out->n) assets_fail("command %X at output %lu reaches %lu back", c, (unsigned long)out->n, (unsigned long)distance);
    for (size_t i = 0; i < n; i++) bytes_u8(out, out->p[out->n - distance]);
}
static Bytes blocks_unpack(size_t base, Bytes *record, size_t *packed)
{
    enum { LIMIT = 0x10000 };
    Bytes out = { 0 };
    Nibbles s = { 2 * (base + HEAD) };
    unsigned run_a = b(base + 1), run_b = b(base + 2), byte_a = b(base + 3), byte_b = b(base + 4);
    for (int first = 1; out.n <= LIMIT; first = 0) {
        unsigned c = nibble(&s), n, d;
        if (!first) bytes_u8(record, ',');
        switch (c) {
        case 0:
            n = nibble(&s);
            text(record, "[0,%u]", n);
            if (!n) { *packed = ((s.at + 1) >> 1) - base; return out; }
            while (n--) bytes_u8(&out, nib_byte(&s));
            continue;
        case 1: bytes_u8(&out, nib_byte(&s)); break;
        case 2: bytes_u8(&out, nib_byte(&s)); bytes_u8(&out, nib_byte(&s)); break;
        case 3: n = nibble(&s) + 3; d = nib_byte(&s); for (unsigned i = 0; i < n; i++) bytes_u8(&out, d); text(record, "[3,%u]", n); continue;
        case 4: n = nibble(&s) + 3; for (unsigned i = 0; i < n; i++) bytes_u8(&out, run_a); text(record, "[4,%u]", n); continue;
        case 5: n = nibble(&s) + 3; for (unsigned i = 0; i < n; i++) bytes_u8(&out, run_b); text(record, "[5,%u]", n); continue;
        case 6: bytes_u8(&out, b(base + 5)); bytes_u8(&out, b(base + 6)); break;
        case 7: bytes_u8(&out, byte_a); break;
        case 8: bytes_u8(&out, byte_b); break;
        case 9: d = nibble(&s) + 2; back(&out, 2, d, c); text(record, "[9,%u]", d); continue;
        case 10: n = nibble(&s) + 3; d = n + nib_byte(&s); back(&out, n, d, c); text(record, "[10,%u,%u]", n, d); continue;
        case 11: n = nibble(&s) + 3; d = nibble(&s) << 8; d = 0x103 + (d | nib_byte(&s)); back(&out, n, d, c); text(record, "[11,%u,%u]", n, d); continue;
        case 12: n = nibble(&s) + 3; d = nib_byte(&s) << 8; d |= nib_byte(&s); back(&out, n, d, c); text(record, "[12,%u,%u]", n, d); continue;
        case 13: back(&out, 1, 1, c); break;
        case 14: back(&out, 2, 2, c); break;
        default: n = nibble(&s); bytes_u8(&out, b(base + 7 + 2 * n)); bytes_u8(&out, b(base + 8 + 2 * n)); text(record, "[15,%u]", n); continue;
        }
        text(record, "[%u]", c);
    }
    assets_fail("a packed block has no end within %d bytes", LIMIT);
    return out;
}

typedef struct { size_t stream; unsigned position, high; uint16_t *words; size_t top; Bytes *record; int any; } Map;
static unsigned map_bits(Map *m, int n)
{
    size_t at = m->stream + (((m->position + (m->high >> 2)) & 0xFFFF) >> 3);
    unsigned v = (b(at) << 8 | b(at + 1)) >> (16 - (m->position & 6) - n) & ((1u << n) - 1);
    if (m->position + n > 0xFFFF) m->high++;
    m->position = (m->position + n) & 0xFFFF;
    return v;
}
static size_t map_add(Map *m, size_t at, unsigned value, size_t n)
{
    if (at + n > 0x8000) assets_fail("a pass of a packed map leaves the bank");
    for (size_t i = at; i < at + n; i++) m->words[i] |= (uint16_t)value;
    if (at + n > m->top) m->top = at + n;
    return at + n;
}
static void map_note(Map *m, const char *name, const char *kind, unsigned value, unsigned n)
{
    text(m->record, m->any ? ",[\"%s\",\"%s\",%u,%u]" : "[\"%s\",\"%s\",%u,%u]", name, kind, value, n);
    m->any = 1;
}
static void map_field(Map *m, const char *name, int value_bits, int shift, int count_bits)
{
    size_t at = 0;
    unsigned run = 1u << value_bits;
    for (;;) {
        unsigned command = map_bits(m, value_bits + 1), value = (command & (run - 1)) << shift;
        if (!(command & run)) { at = map_add(m, at, value, 1); map_note(m, name, "one", value >> shift, 1); continue; }
        unsigned n = map_bits(m, count_bits);
        map_note(m, name, "run", value >> shift, n);
        if (!n) return;
        at = map_add(m, at, value, n);
    }
}
static Bytes tilemap_unpack(size_t base, Bytes *record, size_t *packed)
{
    unsigned flags = b(base), count = b(base + 1) | b(base + 2) << 8;
    Map m = { .stream = base + 3, .words = assets_take(0x8000 * sizeof(uint16_t)), .record = record };
    Bytes out = { 0 };
    if (!count) assets_fail("a packed map without words");
    if (count > 0x8000) assets_fail("a packed map of %u words", count);
    for (unsigned i = 0; i < count; i++) m.words[i] = (uint16_t)((flags & 0xE0) << 8);
    m.top = count;
    if (flags & 1) map_field(&m, "bit13", 1, 13, 6);
    if (flags & 2) map_field(&m, "bit14", 1, 14, 6);
    if (flags & 4) map_field(&m, "bit15", 1, 15, 6);
    map_field(&m, "palette", 3, 10, 4);
    for (size_t at = 0;;) {
        unsigned command = map_bits(&m, 4) << 8;
        command |= map_bits(&m, 8);
        unsigned number = command & 0x3FF;
        if (!(command & 0xC00)) { at = map_add(&m, at, number, 1); map_note(&m, "tile", "one", number, 1); continue; }
        unsigned n = map_bits(&m, command & 0x800 ? 4 : 6);
        if (!(command & 0x800)) {
            map_note(&m, "tile", "run", number, n);
            if (!n) break;
            at = map_add(&m, at, number, n);
            continue;
        }
        if (!n) assets_fail("a packed map with a counting run of 0 tiles");
        map_note(&m, "tile", command & 0x400 ? "down" : "up", number, n);
        while (n--) { at = map_add(&m, at, number, 1); number = (number + (command & 0x400 ? 0xFFFF : 1)) & 0xFFFF; }
    }
    if (m.high) assets_fail("a packed map of more than 8 KiB");
    for (size_t i = 0; i < m.top; i++) { bytes_u8(&out, m.words[i] & 255); bytes_u8(&out, m.words[i] >> 8); }
    *packed = 3 + (m.position + 7) / 8;
    return out;
}
static void packed_write(const AssetEntry *e, Made made[2])
{
    size_t o = asset_places[e->place].at, n = 0;
    Bytes record = { 0 }, note = { 0 };
    Bytes data = e->pack == PACK_BLOCKS ? blocks_unpack(o, &record, &n) : tilemap_unpack(o, &record, &n);
    if (n > asset_places[e->place].size) assets_fail("the program's list does not fit this ROM");
    text(&note, "{\"form\":\"%s\",\"data\":\"%s\",\"bytes\":%lu,\"commands\":[", e->pack == PACK_BLOCKS ? "blocks" : "tilemap", form_names[e->inner], (unsigned long)data.n);
    bytes_add(&note, record.p, record.n);
    if (e->pack == PACK_BLOCKS) {
        text(&note, "],\"head\":[");
        for (int i = 0; i < HEAD; i++) text(&note, i ? ",%u" : "%u", b(o + i));
        text(&note, "],\"last\":%u}\n", b(o + n - 1) & 15);
    } else text(&note, "],\"flags\":%u,\"count\":%u,\"last\":%u}\n", b(o), b(o + 1) | b(o + 2) << 8, b(o + n - 1));
    made[0].body = note;
    if (e->inner == FORM_TILES || e->inner == FORM_TILES2) made[1].body = tiles_write(e, data.p, data.n, e->inner == FORM_TILES ? 4 : 2);
    else if (e->inner == FORM_WORDS) made[1].body = words_write(data.p, data.n);
    else made[1].body = data;
}

/* ---- the texts: a tree of characters for each language, the bits of a group as words, the highest bit first (`show_text`'s unpacker; tools/unpack.py text) ---- */
enum { TEXT_TREES = 0x379DE6, TEXT_BASES = 0x379DEC, TEXT_FIRST = 0x379DF2, TEXT_GROUPS = 0x379DF5, TEXT_NODES = 0x379EE5, TEXT_BANK = 0x3A0000 };
static Bytes text_write(const AssetEntry *e)
{
    Bytes o = { 0 };
    size_t tree = TEXT_NODES + w(TEXT_TREES + 2 * e->language), root = w(tree);
    static const char head[] = "# The texts of one language, group by group. Each line is a line of the game; \\XX is the character with that number.\n";
    bytes_add(&o, head, sizeof head - 1);
    for (int g = 0; g < e->places; g++) {
        size_t entry = TEXT_GROUPS + b(TEXT_FIRST + e->language) + 4 * (size_t)g;
        size_t start = TEXT_BANK + ((w(entry + 2) + w(TEXT_BASES + 2 * e->language)) & 0xFFFF), at = start, left = w(entry), node = root, used = 0;
        Bytes chars = { 0 };
        if (start != asset_places[e->place + g].at || !left) assets_fail("the program's list does not fit this ROM");
        while (left) {
            unsigned word = w(at);
            for (int k = 0; k < 16 && left; k++) {
                unsigned bit = word >> (15 - k) & 1;
                for (;;) {                                  /* a character is found by the bit that does not lead on: that bit belongs to the next one */
                    size_t next = w(tree + 2 + node + (bit ? 0 : 2));
                    if (next) { node = next; break; }
                    bytes_u8(&chars, b(tree + 1 + node));
                    node = root;
                    if (!--left) break;
                }
                if (left) used++;
            }
            at += 2;
            if (at - start > 0x10000) assets_fail("a group of texts has no end");
        }
        size_t bits = 8 * (at - start) - used;
        unsigned long long tail = 0;
        if (bits > 60) assets_fail("a group of texts with %lu bits behind its end", (unsigned long)bits);
        for (size_t k = 8 * (at - start) - bits; k < 8 * (at - start); k++) tail = tail << 1 | (w(start + 2 * (k / 16)) >> (15 - k % 16) & 1);
        text(&o, "=== %d last bits %llX/%d\n", g + 1, tail, (int)bits);
        for (size_t i = 0, from = 0; i <= chars.n; i++) {
            if (i < chars.n && chars.p[i]) continue;
            for (size_t k = from; k < i; k++) {
                unsigned v = chars.p[k];
                if (v >= 32 && v < 127 && v != 92) bytes_u8(&o, v); else text(&o, "\\%02X", v);
            }
            if (i < chars.n) bytes_u8(&o, '\n'); else if (i > from) text(&o, "\\-\n");
            from = i + 1;
        }
    }
    return o;
}

int entry_write(int index, const u8 *image, Made made[2])
{
    const AssetEntry *e = &asset_entries[index];
    char names[2][ASSET_NAME];
    int files = entry_names(index, names);
    Bytes raw = { 0 };
    rom = image;
    for (int i = 0; i < files; i++) { memcpy(made[i].name, names[i], ASSET_NAME); made[i].body = (Bytes){ 0 }; }
    for (int i = 0; i < e->places; i++) {
        const AssetPlace *p = &asset_places[e->place + i];
        if (p->at >= ASSETS_ROM || p->size > ASSETS_ROM - p->at) assets_fail("the program's list names a place outside the ROM");
        if (e->form != FORM_PACKED && e->form != FORM_PICTURES && e->form != FORM_TEXT) bytes_add(&raw, rom + p->at, p->size);
    }
    switch (e->form) {
    case FORM_PLAIN: made[0].body = raw; break;
    case FORM_HEX: made[0].body = hex_write(raw.p, raw.n); break;
    case FORM_WORDS: made[0].body = words_write(raw.p, raw.n); break;
    case FORM_TILES: made[0].body = tiles_write(e, raw.p, raw.n, 4); break;
    case FORM_TILES2: made[0].body = tiles_write(e, raw.p, raw.n, 2); break;
    case FORM_COLOURS: made[0].body = colours_write(raw.p, raw.n); break;
    case FORM_SAMPLE: made[0].body = sample_write(raw.p, raw.n); break;
    case FORM_TEXT: made[0].body = text_write(e); break;
    case FORM_PACKED: packed_write(e, made); break;
    case FORM_PICTURES: pictures_write(e, made); break;
    default: assets_fail("the program's list names a form that is not known");
    }
    return files;
}
