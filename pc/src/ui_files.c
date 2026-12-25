/* Files of the player: where they live, safe writing, finding a ROM, the "open file" dialog. After umihara-kawase/pc/ui_files.c and
 * assets_files.c (same author). */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#include <io.h>
#include <windows.h>
#include <commdlg.h>
#define getcwd _getcwd
#else
#include <dirent.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
#include "ui_api.h"

char program_folder[1024], player_folder[1024];

/* ---- what differs between the systems ---- */
#ifdef _WIN32                                         /* the plain functions would take UTF-8 only from Windows 10 on */
static const wchar_t *wide(const char *path, int which) {
    static wchar_t text[2][1400];
    if (!MultiByteToWideChar(CP_UTF8, 0, path, -1, text[which], 1400)) *text[which] = 0;
    return text[which];
}
static FILE *file_open(const char *path, const char *mode) { return _wfopen(wide(path, 0), wide(mode, 1)); }
bool file_rename(const char *from, const char *to) { return MoveFileExW(wide(from, 0), wide(to, 1), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH); }
void file_remove(const char *path) { _wremove(wide(path, 0)); }
void folder_create(const char *path) { _wmkdir(wide(path, 0)); }
static bool to_disk(FILE *f) { return !_commit(_fileno(f)); }
static bool is_file(const char *path, int64_t *size) { struct _stat64 s; if (_wstat64(wide(path, 0), &s) || !(s.st_mode & _S_IFREG)) return false; *size = s.st_size; return true; }
#else
static FILE *file_open(const char *path, const char *mode) { return fopen(path, mode); }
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
static bool to_disk(FILE *f) { return !fsync(fileno(f)); }
static bool is_file(const char *path, int64_t *size) { struct stat s; if (stat(path, &s) || !S_ISREG(s.st_mode)) return false; *size = s.st_size; return true; }
#endif

/* ---- single files ---- */
bool file_exists(const char *path) { int64_t size; return is_file(path, &size); }
char *player_read(const char *path, size_t limit, size_t *size) {
    int64_t long_is;
    *size = 0;
    if (!is_file(path, &long_is) || long_is < 0 || (uint64_t)long_is > limit) return NULL;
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
bool player_write(const char *path, const void *data, size_t size) {
    char temporary[1300];
    if (snprintf(temporary, sizeof temporary, "%s.new", path) >= (int)sizeof temporary) return false;
    FILE *f = file_open(temporary, "wb");
    if (!f) { fprintf(stderr, "%s cannot be written: %s\n", path, strerror(errno)); return false; }
    bool ok = fwrite(data, 1, size, f) == size && !fflush(f) && to_disk(f);
    if (fclose(f)) ok = false;
    if (ok && file_rename(temporary, path)) return true;
    fprintf(stderr, "%s cannot be written: %s\n", path, strerror(errno));
    file_remove(temporary);
    return false;
}

/* ---- the folders ---- */
char *player_path(const char *name) {
    static char paths[4][1200];
    static int n;
    char *p = paths[n = (n + 1) % 4];
    snprintf(p, sizeof paths[0], "%s%s", player_folder, name);
    return p;
}
static bool writable(const char *folder) {
    char path[1200];
    snprintf(path, sizeof path, "%sdkc3.test~", folder);
    FILE *f = file_open(path, "wb");
    if (!f) return false;
    bool ok = fputc('x', f) != EOF;
    ok = !fclose(f) && ok;
    file_remove(path);
    return ok;
}
bool files_choose_folder(const char *forced) {
    char *base = SDL_GetBasePath();
    if (base) snprintf(program_folder, sizeof program_folder, "%s", base);
    SDL_free(base);
    if (forced) {
        size_t n = strlen(forced);
        folder_create(forced);
        char here[512] = "";
        bool whole = *forced == '/' || *forced == '\\' || (n > 1 && forced[1] == ':');
        if (!whole && !getcwd(here, sizeof here - 1)) *here = 0;
        if (*here) strcat(here, "/");
        snprintf(player_folder, sizeof player_folder, "%s%s%s", here, forced, n && forced[n - 1] != '/' && forced[n - 1] != '\\' ? "/" : "");
        return writable(player_folder);
    }
    char *own = SDL_GetPrefPath("", "dkc3");          /* the usual place of the system; makes it */
    snprintf(player_folder, sizeof player_folder, "%s", own ? own : program_folder);
    SDL_free(own);
    return writable(player_folder);
}

/* ---- a ROM lying about ---- */
static bool maybe_rom(const char *folder, const char *name, bool (*each)(const char *path)) {
    const char *dot = strrchr(name, '.');
    char path[1400];
    int64_t size;
    if (!dot || (SDL_strcasecmp(dot, ".sfc") && SDL_strcasecmp(dot, ".smc"))) return false;
    snprintf(path, sizeof path, "%s%s", folder, name);
    return is_file(path, &size) && (size == 0x400000 || size == 0x400200) && each(path);
}
bool files_find_roms(const char *folder, bool (*each)(const char *path)) {
    bool taken = false;
#ifdef _WIN32
    char pattern[1200], name[MAX_PATH * 3];
    WIN32_FIND_DATAW e;
    snprintf(pattern, sizeof pattern, "%s*", folder);
    HANDLE d = FindFirstFileW(wide(pattern, 0), &e);
    if (d == INVALID_HANDLE_VALUE) return false;
    do if (WideCharToMultiByte(CP_UTF8, 0, e.cFileName, -1, name, sizeof name, NULL, NULL)) taken = maybe_rom(folder, name, each);
    while (!taken && FindNextFileW(d, &e));
    FindClose(d);
#else
    DIR *d = opendir(*folder ? folder : ".");
    for (struct dirent *e; d && !taken && (e = readdir(d)); ) taken = maybe_rom(folder, e->d_name, each);
    if (d) closedir(d);
#endif
    return taken;
}

/* ---- "open file", in a thread of its own so that the window stays alive ---- */
static SDL_atomic_t dialog_state;
static char dialog_path[1024];
static int SDLCALL dialog_run(void *unused) {
    int state = DIALOG_MISSING;
    (void)unused;
    *dialog_path = 0;
#ifdef _WIN32
    static wchar_t file[1024];
    OPENFILENAMEW o = { .lStructSize = sizeof o, .lpstrFile = file, .nMaxFile = 1024, .lpstrTitle = L"Your Donkey Kong Country 3 ROM",
                        .lpstrFilter = L"SNES ROM (*.sfc, *.smc)\0*.sfc;*.smc\0All files\0*.*\0", .Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY };
    *file = 0;
    state = DIALOG_CANCELLED;
    if (GetOpenFileNameW(&o) && WideCharToMultiByte(CP_UTF8, 0, file, -1, dialog_path, sizeof dialog_path, NULL, NULL)) state = DIALOG_CHOSEN;
#else
    static const char *const commands[] = {
#ifdef __APPLE__
        "osascript -e 'POSIX path of (choose file with prompt \"Your Donkey Kong Country 3 ROM\")' 2>/dev/null",
#endif
        "zenity --file-selection --title='Your Donkey Kong Country 3 ROM' --file-filter='SNES ROM | *.sfc *.smc *.SFC *.SMC' --file-filter='All files | *' 2>/dev/null",
        "kdialog --title 'Your Donkey Kong Country 3 ROM' --getopenfilename . 'SNES ROM (*.sfc *.smc *.SFC *.SMC)' 2>/dev/null",
    };
    for (size_t i = 0; i < sizeof commands / sizeof *commands && state == DIALOG_MISSING; i++) {
        FILE *p = popen(commands[i], "r");
        if (!p) continue;
        if (!fgets(dialog_path, sizeof dialog_path, p)) *dialog_path = 0;
        int status = pclose(p);
        dialog_path[strcspn(dialog_path, "\n")] = 0;
        if (*dialog_path) state = DIALOG_CHOSEN;
        else if (WIFEXITED(status) && WEXITSTATUS(status) == 1) state = DIALOG_CANCELLED;      /* 127: there is no such program */
    }
#endif
    SDL_AtomicSet(&dialog_state, state);
    return 0;
}
void dialog_start(void) {
    if (SDL_AtomicGet(&dialog_state) == DIALOG_OPEN) return;
    if (getenv("DKC3_NO_DIALOG")) { SDL_AtomicSet(&dialog_state, DIALOG_MISSING); return; }     /* tests: never a window on somebody's screen */
    SDL_AtomicSet(&dialog_state, DIALOG_OPEN);
    SDL_Thread *t = SDL_CreateThread(dialog_run, "open file", NULL);
    if (t) SDL_DetachThread(t); else SDL_AtomicSet(&dialog_state, DIALOG_MISSING);
}
int dialog_result(char *path, size_t n) {             /* an answer is given once */
    int state = SDL_AtomicGet(&dialog_state);
    if (state == DIALOG_CHOSEN) snprintf(path, n, "%s", dialog_path);
    if (state != DIALOG_OPEN) SDL_AtomicSet(&dialog_state, DIALOG_NONE);
    return state;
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
void sha1_text(const void *data, size_t n, char text[41]) {
    uint32_t h[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };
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
    for (int i = 0; i < 5; i++) snprintf(text + 8 * i, 9, "%08x", (unsigned)h[i]);
}

/* ---- PNG, not compressed: only the tests write pictures ---- */
static uint8_t *big32(uint8_t *p, uint32_t v) { for (int i = 3; i >= 0; i--) *p++ = (uint8_t)(v >> (8 * i)); return p; }
static uint8_t *chunk(uint8_t *start, const char *name, uint8_t *end) {      /* start: room for size and name, already followed by the content */
    big32(start, (uint32_t)(end - start - 8));
    memcpy(start + 4, name, 4);
    return big32(end, crc32_of(start + 4, (size_t)(end - start - 4)));
}
bool picture_write(const char *path, const uint32_t *xrgb, int w, int h) {
    size_t row = 1 + (size_t)w * 3, body = row * (size_t)h, blocks = body / 65535 + 1;
    uint8_t *file = malloc(body + blocks * 5 + 200), *p = file;
    if (!file) return false;
    memcpy(p, "\x89PNG\r\n\x1a\n", 8); p += 8;
    uint8_t *begin = p;
    p = big32(big32(p + 8, (uint32_t)w), (uint32_t)h);
    memcpy(p, "\x08\x02\0\0\0", 5);
    p = chunk(begin, "IHDR", p + 5);
    begin = p; p += 8;
    *p++ = 0x78; *p++ = 0x01;
    uint32_t a = 1, b = 0;
    size_t left = body, room = 0;
    #define OUT(v) do { \
        if (!room) { room = left < 65535 ? left : 65535; *p++ = left == room; *p++ = (uint8_t)room; *p++ = (uint8_t)(room >> 8); *p++ = (uint8_t)~room; *p++ = (uint8_t)(~room >> 8); } \
        *p = (uint8_t)(v); a = (a + *p++) % 65521; b = (b + a) % 65521; room--; left--; } while (0)
    for (int y = 0; y < h; y++) {
        OUT(0);
        for (int x = 0; x < w; x++, xrgb++) { OUT(*xrgb >> 16); OUT(*xrgb >> 8); OUT(*xrgb); }
    }
    p = big32(p, b << 16 | a);
    p = chunk(begin, "IDAT", p);
    p = chunk(p, "IEND", p + 8);
    bool ok = player_write(path, file, (size_t)(p - file));
    free(file);
    return ok;
}
