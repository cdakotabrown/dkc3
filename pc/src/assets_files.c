/* Single files and folders, safe writing, checksums: for the asset files and for the window program's own (ui_files.c). Names are UTF-8.
 * After umihara-kawase/pc/ui_files.c and assets_files.c (same author). */
#define _GNU_SOURCE                                   /* syncfs */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif
#include "assets_files.h"

/* ---- what differs between the systems ---- */
#ifdef _WIN32                                         /* the plain functions would take UTF-8 only from Windows 10 on */
const wchar_t *file_wide(const char *path, int which) {
    static wchar_t text[2][1400];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, text[which], 1400)) *text[which] = 0;
    return text[which];
}
FILE *file_open(const char *path, const char *mode) { return _wfopen(file_wide(path, 0), file_wide(mode, 1)); }
bool file_rename(const char *from, const char *to) { return MoveFileExW(file_wide(from, 0), file_wide(to, 1), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); }
void file_remove(const char *path) { _wremove(file_wide(path, 0)); }
void folder_create(const char *path) { _wmkdir(file_wide(path, 0)); }
void folder_remove(const char *path) { _wrmdir(file_wide(path, 0)); }
bool folder_is_there(const char *path) { DWORD a = GetFileAttributesW(file_wide(path, 0)); return a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY; }
bool folder_rename(const char *from, const char *to) {
    for (int i = 0; ; i++) {                          /* a virus scanner or the Explorer may hold a file of it open for a moment */
        if (MoveFileExW(file_wide(from, 0), file_wide(to, 1), MOVEFILE_WRITE_THROUGH)) return true;
        if (i == 20) return false;
        Sleep(100);
    }
}
static bool to_disk(FILE *f) { return !_commit(_fileno(f)); }
bool file_is_there(const char *path, int64_t *size) { struct _stat64 s; if (_wstat64(file_wide(path, 0), &s) || !(s.st_mode & _S_IFREG)) return false; *size = s.st_size; return true; }
#else
FILE *file_open(const char *path, const char *mode) { return fopen(path, mode); }
bool file_rename(const char *from, const char *to) {
    if (rename(from, to)) return false;
    char folder[1200];                                /* the new name itself is on the disk only when its folder is */
    snprintf(folder, sizeof folder, "%s", to);
    char *slash = strrchr(folder, '/');
    if (slash) { slash[1] = 0; FILE *d = fopen(folder, "r"); if (d) { fsync(fileno(d)); fclose(d); } }
    return true;
}
void file_remove(const char *path) { remove(path); }
void folder_create(const char *path) { mkdir(path, 0777); }
void folder_remove(const char *path) { rmdir(path); }
bool folder_is_there(const char *path) { struct stat s; return !stat(path, &s) && S_ISDIR(s.st_mode); }
bool folder_rename(const char *from, const char *to) { return file_rename(from, to); }
static bool to_disk(FILE *f) { return !fsync(fileno(f)); }
bool file_is_there(const char *path, int64_t *size) { struct stat s; if (stat(path, &s) || !S_ISREG(s.st_mode)) return false; *size = s.st_size; return true; }
#endif

/* ---- single files ---- */
bool file_exists(const char *path) { int64_t size; return file_is_there(path, &size); }
char *player_read(const char *path, size_t limit, size_t *size) {
    int64_t long_is;
    *size = 0;
    if (!file_is_there(path, &long_is) || long_is < 0 || (uint64_t)long_is > limit) return NULL;
    FILE *f = file_open(path, "rb");
    char *data = f ? malloc((size_t)long_is + 1) : NULL;
    size_t got = data ? fread(data, 1, (size_t)long_is, f) : 0;
    bool bad = !data || ferror(f);
    if (f) fclose(f);
    if (bad) { free(data); return NULL; }
    data[got] = 0;
    *size = got;
    return data;
}
static bool write_file(const char *path, const void *data, size_t size, bool wait) {
    char temporary[1300];
    if (snprintf(temporary, sizeof temporary, "%s.new", path) >= (int)sizeof temporary) return false;
    FILE *f = file_open(temporary, "wb");
    if (!f) { fprintf(stderr, "%s cannot be written: %s\n", path, strerror(errno)); return false; }
    bool ok = fwrite(data, 1, size, f) == size && !fflush(f) && (!wait || to_disk(f));
    if (fclose(f)) ok = false;
    if (ok && file_rename(temporary, path)) return true;
    fprintf(stderr, "%s cannot be written: %s\n", path, strerror(errno));
    file_remove(temporary);
    return false;
}
bool player_write(const char *path, const void *data, size_t size) { return write_file(path, data, size, true); }
bool player_write_soon(const char *path, const void *data, size_t size) { return write_file(path, data, size, false); }
bool file_put(const char *path, const void *data, size_t size) {
    FILE *f = file_open(path, "wb");
    if (!f) return false;
    bool ok = fwrite(data, 1, size, f) == size;
    return !fclose(f) && ok;
}
void folder_to_disk(const char *path) {
#ifdef __linux__                                      /* one journal entry for all instead of one each: 0.2 s instead of 3 for 450 files */
    int f = open(path, O_RDONLY);
    if (f >= 0) { syncfs(f); close(f); }
#else
    (void)path;
#endif
}
bool file_to_disk(const char *path) {
    FILE *f = file_open(path, "rb+");                 /* Windows wants to be allowed to write for this */
    if (!f) return false;
    bool ok = to_disk(f);
    return !fclose(f) && ok;
}

/* ---- checksums ---- */
uint32_t crc32_of(const void *data, size_t n) {
    static uint32_t table[256];
    if (!table[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1;
            table[i] = c;
        }
    uint32_t crc = ~0u;
    for (const uint8_t *p = data; n--; p++) crc = table[(crc ^ *p) & 0xFF] ^ crc >> 8;
    return ~crc;
}
static uint32_t turn(uint32_t v, int by) { return v << by | v >> (32 - by); }
static void sha1_block(uint32_t h[5], const uint8_t *p) {
    uint32_t w[80], a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
    for (int i = 0; i < 16; i++, p += 4) w[i] = (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3];
    for (int i = 16; i < 80; i++) w[i] = turn(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);
    for (int i = 0; i < 80; i++) {
        uint32_t f = i < 20 ? (b & c) | (~b & d) : i < 40 || i >= 60 ? b ^ c ^ d : (b & c) | (b & d) | (c & d);
        static const uint32_t k[4] = { 0x5A827999, 0x6ED9EBA1, 0x8F1BBCDC, 0xCA62C1D6 };
        uint32_t t = turn(a, 5) + f + e + k[i / 20] + w[i];
        e = d; d = c; c = turn(b, 30); b = a; a = t;
    }
    h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
}
static void sha1(const void *data, size_t n, uint32_t h[5]) {
    static const uint32_t begin[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
    memcpy(h, begin, sizeof begin);
    const uint8_t *p = data;
    uint64_t bits = (uint64_t)n * 8;
    for (; n >= 64; n -= 64, p += 64) sha1_block(h, p);
    uint8_t last[128] = { 0 };
    if (n) memcpy(last, p, n);
    last[n] = 0x80;
    size_t size = n < 56 ? 64 : 128;
    for (int i = 0; i < 8; i++) last[size - 1 - i] = (uint8_t)(bits >> (8 * i));
    sha1_block(h, last);
    if (size == 128) sha1_block(h, last + 64);
}
void sha1_text(const void *data, size_t n, char text[41]) {
    uint32_t h[5];
    sha1(data, n, h);
    for (int i = 0; i < 5; i++) snprintf(text + 8 * i, 9, "%08x", (unsigned)h[i]);
}
uint64_t sha1_begin(const void *data, size_t n) { uint32_t h[5]; sha1(data, n, h); return (uint64_t)h[0] << 32 | h[1]; }
