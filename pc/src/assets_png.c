/* PNG pictures with a palette, and the zlib stream in them: tools/assets_forms.py png_read() in C. The unpacking of the zlib stream is taken from
 * ../dkc2/pc/src/assets_png.c (same author, same licence), which has it from umihara-kawase/pc/assets_files.c. */
#include <string.h>
#include "assets_forms.h"

typedef uint16_t u16; typedef uint32_t u32;

static const u16 length_base[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
static const u8 length_bits[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
static const u16 distance_base[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
static const u8 distance_bits[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };

typedef struct { const u8 *p, *end; u32 bits; int count; int bad; } BitReader;
static u32 get_bits(BitReader *r, int n) {
    while (r->count < n) {
        if (r->p == r->end) { r->bad = 1; return 0; }
        r->bits |= (u32)*r->p++ << r->count; r->count += 8;
    }
    u32 v = r->bits & ((1u << n) - 1);
    r->bits >>= n; r->count -= n;
    return v;
}
typedef struct { u16 count[16], symbol[288]; } Code;
static int make_code(Code *c, const u8 *length, int n) {
    memset(c->count, 0, sizeof c->count);
    for (int i = 0; i < n; i++) c->count[length[i]]++;
    c->count[0] = 0;
    int left = 1;
    u16 at[16] = { 0 };
    for (int i = 1; i < 16; i++) { left = left * 2 - c->count[i]; if (left < 0) return 0; }
    for (int i = 1; i < 15; i++) at[i + 1] = at[i] + c->count[i];
    for (int i = 0; i < n; i++) if (length[i]) c->symbol[at[length[i]]++] = i;
    return 1;
}
static int get_symbol(BitReader *r, const Code *c) {
    int code = 0, first = 0, index = 0;
    for (int i = 1; i < 16; i++) {
        code |= get_bits(r, 1);
        int count = c->count[i];
        if (code - count < first) return c->symbol[index + code - first];
        index += count; first = (first + count) << 1; code <<= 1;
    }
    r->bad = 1;
    return 0;
}
/* unpacks exactly `want` bytes and checks the stream's sum; anything else is an error */
static int zlib_unpack(const u8 *p, size_t n, u8 *out, size_t want) {
    if (n < 6 || (p[0] & 15) != 8 || (p[0] << 8 | p[1]) % 31 || p[1] & 0x20) return 0;
    BitReader r = { .p = p + 2, .end = p + n };
    size_t at = 0;
    for (int last = 0; !last; ) {
        last = get_bits(&r, 1);
        int kind = get_bits(&r, 2);
        if (r.bad || kind == 3) return 0;
        if (kind == 0) {
            r.p -= r.count / 8;                              /* whole bytes that were taken ahead */
            r.bits = r.count = 0;
            if (r.end - r.p < 4) return 0;
            size_t size = r.p[0] | r.p[1] << 8;
            if ((size ^ 0xFFFF) != (size_t)(r.p[2] | r.p[3] << 8)) return 0;
            r.p += 4;
            if (size > (size_t)(r.end - r.p) || size > want - at) return 0;
            memcpy(out + at, r.p, size);
            at += size; r.p += size;
            continue;
        }
        u8 length[320] = { 0 };
        Code symbols, distances;
        if (kind == 1) {
            for (int i = 0; i < 288; i++) length[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;
            make_code(&symbols, length, 288);
            memset(length, 5, 30);
            make_code(&distances, length, 30);
        } else {
            static const u8 order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
            int nl = get_bits(&r, 5) + 257, nd = get_bits(&r, 5) + 1, nc = get_bits(&r, 4) + 4;
            if (r.bad || nl > 286 || nd > 30) return 0;
            for (int i = 0; i < nc; i++) length[order[i]] = get_bits(&r, 3);
            if (!make_code(&symbols, length, 19)) return 0;
            memset(length, 0, sizeof length);
            for (int i = 0; i < nl + nd; ) {
                int s = get_symbol(&r, &symbols), times = 1, v = s;
                if (r.bad) return 0;
                if (s == 16) { if (!i) return 0; v = length[i - 1]; times = 3 + get_bits(&r, 2); }
                else if (s == 17) { v = 0; times = 3 + get_bits(&r, 3); }
                else if (s == 18) { v = 0; times = 11 + get_bits(&r, 7); }
                if (r.bad || i + times > nl + nd) return 0;
                while (times--) length[i++] = v;
            }
            u8 second[30] = { 0 };
            memcpy(second, length + nl, nd);
            if (!make_code(&symbols, length, nl) || !make_code(&distances, second, nd)) return 0;
        }
        for (;;) {
            int s = get_symbol(&r, &symbols);
            if (r.bad) return 0;
            if (s == 256) break;
            if (s < 256) { if (at == want) return 0; out[at++] = s; continue; }
            if ((s -= 257) >= 29) return 0;
            size_t size = length_base[s] + get_bits(&r, length_bits[s]);
            int d = get_symbol(&r, &distances);
            if (r.bad || d >= 30) return 0;
            size_t back = distance_base[d] + get_bits(&r, distance_bits[d]);
            if (r.bad || back > at || size > want - at) return 0;
            for (; size--; at++) out[at] = out[at - back];
        }
    }
    if (at != want) return 0;
    r.p -= r.count / 8;
    if (r.end - r.p < 4) return 0;
    u32 a = 1, b = 0;
    for (size_t i = 0; i < want; i++) { a = (a + out[i]) % 65521; b = (b + a) % 65521; }
    return (b << 16 | a) == ((u32)r.p[0] << 24 | (u32)r.p[1] << 16 | (u32)r.p[2] << 8 | r.p[3]);
}

static u32 crc_table[256];
static u32 crc32_more(u32 c, const u8 *p, size_t n) {
    if (!crc_table[1]) for (u32 i = 0; i < 256; i++) { u32 v = i; for (int k = 0; k < 8; k++) v = v & 1 ? v >> 1 ^ 0xEDB88320u : v >> 1; crc_table[i] = v; }
    for (size_t i = 0; i < n; i++) c = crc_table[(c ^ p[i]) & 255] ^ c >> 8;
    return c;
}
static u32 big32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }

Picture png_read(Bytes file) {
    static const u8 magic[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    Picture p = { 0 };
    Bytes packed = { 0 };
    int head = 0;
    if (file.n < 8 || memcmp(file.p, magic, 8)) assets_fail("not a PNG");
    for (size_t at = 8; at + 8 <= file.n; ) {
        u32 n = big32(file.p + at);
        const u8 *tag = file.p + at + 4, *body = tag + 4;
        if (n > file.n - at - 8 || file.n - at - 8 - n < 4) assets_fail("a damaged PNG (it ends in the middle of a part)");
        if ((crc32_more(0xFFFFFFFFu, tag, (size_t)n + 4) ^ 0xFFFFFFFFu) != big32(body + n)) assets_fail("a damaged PNG (a part's sum does not fit)");
        if (!memcmp(tag, "IHDR", 4)) {
            if (n != 13) assets_fail("a damaged PNG");
            if (body[8] != 8 || body[9] != 3 || body[10] || body[11] || body[12]) assets_fail("the PNG is not indexed with 8 bits a dot (a palette, no interlace)");
            u32 w = big32(body), h = big32(body + 4);
            if (!w || !h || w > 4096 || h > 65536) assets_fail("a PNG of %lu x %lu dots", (unsigned long)w, (unsigned long)h);
            p.width = (int)w; p.height = (int)h; head = 1;
        } else if (!memcmp(tag, "PLTE", 4)) {
            if (n > sizeof p.palette) assets_fail("a damaged PNG");
            p.colours = (int)(n / 3);
            memcpy(p.palette, body, n);
        } else if (!memcmp(tag, "IDAT", 4)) bytes_add(&packed, body, n);
        at += (size_t)n + 12;
    }
    if (!head) assets_fail("the PNG is not indexed with 8 bits a dot (a palette, no interlace)");
    size_t row = (size_t)p.width + 1, all = row * p.height;
    u8 *raw = assets_take(all);
    if (!zlib_unpack(packed.p, packed.n, raw, all)) assets_fail("a damaged PNG (its dots cannot be unpacked)");
    p.dots = assets_take((size_t)p.width * p.height + 1);
    for (int y = 0; y < p.height; y++) {
        int f = raw[y * row];
        const u8 *in = raw + y * row + 1, *prev = y ? p.dots + (size_t)(y - 1) * p.width : NULL;
        u8 *o = p.dots + (size_t)y * p.width;
        if (f > 4) assets_fail("a damaged PNG");
        for (int x = 0; x < p.width; x++) {
            int a = x ? o[x - 1] : 0, b = prev ? prev[x] : 0, c = x && prev ? prev[x - 1] : 0, add = 0;
            if (f == 1) add = a;
            else if (f == 2) add = b;
            else if (f == 3) add = (a + b) / 2;
            else if (f == 4) {
                int q = a + b - c, pa = q > a ? q - a : a - q, pb = q > b ? q - b : b - q, pc = q > c ? q - c : c - q;
                add = pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
            }
            o[x] = (u8)(in[x] + add);
        }
    }
    return p;
}

/* ---- writing: the first start makes the files (assets_write.c). The packing is taken from ../dkc1/pc/src/assets_png.c (same author, same licence) ---- */
typedef struct { Bytes *out; u32 bits; int count; } BitWriter;
static void put_bits(BitWriter *w, u32 v, int n) {
    w->bits |= v << w->count;
    for (w->count += n; w->count >= 8; w->count -= 8, w->bits >>= 8) bytes_u8(w->out, w->bits & 255);
}
static void put_code(BitWriter *w, u32 v, int n) {       /* Huffman codes go highest bit first */
    u32 r = 0;
    for (int i = 0; i < n; i++) r |= (v >> i & 1) << (n - 1 - i);
    put_bits(w, r, n);
}
static void put_symbol(BitWriter *w, int s) {            /* the fixed code */
    if (s < 144) put_code(w, 0x30 + s, 8);
    else if (s < 256) put_code(w, 0x190 + s - 144, 9);
    else if (s < 280) put_code(w, s - 256, 7);
    else put_code(w, 0xC0 + s - 280, 8);
}
/* a zlib stream: one block with the fixed code, matches found through chains of equal three-byte beginnings */
static void zlib_pack(Bytes *out, const u8 *p, size_t n) {
    enum { WINDOW = 32768, TRIES = 16 };
    int32_t *head = assets_take(65536 * sizeof *head), *before = assets_take(WINDOW * sizeof *before);
    memset(head, 0xFF, 65536 * sizeof *head);
    bytes_u8(out, 0x78); bytes_u8(out, 0x9C);
    BitWriter w = { .out = out };
    put_bits(&w, 1, 1); put_bits(&w, 1, 2);
#define HASH(i) ((u32)(p[i] | p[(i) + 1] << 8 | p[(i) + 2] << 16) * 2654435761u >> 16)
    for (size_t i = 0; i < n; ) {
        int best = 0, distance = 0;
        if (i + 3 <= n) {
            int32_t at = head[HASH(i)];
            for (int t = 0; t < TRIES && best < 258 && at >= 0 && (int32_t)i - at < WINDOW; t++, at = before[at % WINDOW]) {
                int l = 0;
                while (l < 258 && i + l < n && p[at + l] == p[i + l]) l++;
                if (l > best) { best = l; distance = (int)i - at; }
            }
        }
        size_t step = best >= 3 ? (size_t)best : 1;
        if (best >= 3) {
            int a = 28, b = 29;
            while (length_base[a] > best) a--;
            while (distance_base[b] > distance) b--;
            put_symbol(&w, 257 + a); put_bits(&w, best - length_base[a], length_bits[a]);
            put_code(&w, b, 5); put_bits(&w, distance - distance_base[b], distance_bits[b]);
        } else put_symbol(&w, p[i]);
        for (; step--; i++)
            if (i + 3 <= n) { u32 h = HASH(i); before[i % WINDOW] = head[h]; head[h] = (int32_t)i; }
    }
#undef HASH
    put_symbol(&w, 256);
    if (w.count) put_bits(&w, 0, 8 - w.count);
    u32 a = 1, b = 0;
    for (size_t i = 0; i < n; i++) { a = (a + p[i]) % 65521; b = (b + a) % 65521; }
    for (int i = 3; i >= 0; i--) bytes_u8(out, (b << 16 | a) >> 8 * i & 255);
}
static void png_part(Bytes *out, const char *tag, const u8 *p, size_t n) {
    u8 n4[4] = { n >> 24 & 255, n >> 16 & 255, n >> 8 & 255, n & 255 };
    u32 c = crc32_more(crc32_more(0xFFFFFFFFu, (const u8 *)tag, 4), p, n) ^ 0xFFFFFFFFu;
    u8 c4[4] = { c >> 24, c >> 16 & 255, c >> 8 & 255, c & 255 };
    bytes_add(out, n4, 4); bytes_add(out, tag, 4); bytes_add(out, p, n); bytes_add(out, c4, 4);
}
/* dots: a number of the palette for each, row by row; palette: red, green, blue for each of `colours` */
Bytes png_write(int width, int height, const u8 *dots, const u8 *palette, int colours) {
    static const u8 magic[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };
    Bytes out = { 0 }, rows = { 0 }, packed = { 0 };
    u8 head[13] = { width >> 24 & 255, width >> 16 & 255, width >> 8 & 255, width & 255, height >> 24 & 255, height >> 16 & 255, height >> 8 & 255, height & 255, 8, 3, 0, 0, 0 };
    if (width < 1 || height < 1 || colours < 1 || colours > 256) assets_fail("a picture of %d x %d dots and %d colours cannot be written", width, height, colours);
    bytes_add(&out, magic, 8);
    png_part(&out, "IHDR", head, 13);
    png_part(&out, "PLTE", palette, 3 * (size_t)colours);
    for (int y = 0; y < height; y++) { bytes_u8(&rows, 0); bytes_add(&rows, dots + (size_t)y * width, (size_t)width); }
    zlib_pack(&packed, rows.p, rows.n);
    png_part(&out, "IDAT", packed.p, packed.n);
    png_part(&out, "IEND", NULL, 0);
    return out;
}
