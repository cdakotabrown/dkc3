/* Files of the player: where they live, finding a ROM, the "open file" dialog. Reading and writing single files: assets_files.c.
 * After umihara-kawase/pc/ui_files.c (same author). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#include <commdlg.h>
#define getcwd _getcwd
#else
#include <dirent.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
#include "ui_api.h"

char program_folder[1024], player_folder[1024], user_folder[1024];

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
    snprintf(path, sizeof path, "%s" GAME_FILE ".test~", folder);
    FILE *f = file_open(path, "wb");
    if (!f) return false;
    bool ok = fputc('x', f) != EOF;
    ok = !fclose(f) && ok;
    file_remove(path);
    return ok;
}
/* did the program write here before? A battery memory or a ROM beside the program may be an emulator's, so there they do not count */
static bool has(const char *folder, const char *name) {
    char path[1200];
    snprintf(path, sizeof path, "%s%s", folder, name);
    return file_exists(path) || folder_is_there(path);
}
static bool used_beside_program(void) {
    return has(program_folder, GAME_FILE ".ini") || has(program_folder, "assets/contents.txt") || has(program_folder, "states") || has(program_folder, GAME_FILE ".srm.bak");
}
static bool used_by_user(void) {
    return has(user_folder, GAME_FILE ".ini") || has(user_folder, GAME_FILE ".srm") || has(user_folder, GAME_FILE ".srm.bak") || has(user_folder, GAME_FILE ".sfc") || has(user_folder, "states") || has(user_folder, "assets");
}

/* ---- the files of earlier versions come to the program ----
 * Versions until 2026-12-25 kept the player's files in the system's usual folder once they had been there. Now they belong beside the program, so what is there
 * moves over, once and whole: everything is copied into <game>-moving/files beside the program and compared with what it was copied from; the file
 * <game>-moving/complete, with the names, says that the copy is whole; then each thing gets its name beside the program (a rename: there or not there), the old
 * ones go, and <game>-moving goes last. A start that finds <game>-moving without `complete` throws the copy away and begins again; one that finds it with
 * `complete` goes on where the last one stopped. So at every moment one of the two sets is whole, and the program knows which.
 * Nothing beside the program is ever replaced: a thing whose name is taken there stays where it was. Links and other things that are neither files nor
 * folders are not followed: with one of them in the old folder nothing moves at all. */
enum { NOTHING, A_FILE, A_FOLDER, OTHER };
static int move_step, move_stop, move_full;            /* for the tests: <GAME>_MOVE_STOP=n ends the program at the n-th step, <GAME>_MOVE_FULL=n has no room from the n-th on */
static void step(void) { if (++move_step == move_stop) _exit(9); }
#ifdef _WIN32
static int kind_of(const char *path) {
    DWORD a = GetFileAttributesW(file_wide(path, 0));
    return a == INVALID_FILE_ATTRIBUTES ? NOTHING : a & FILE_ATTRIBUTE_REPARSE_POINT ? OTHER : a & FILE_ATTRIBUTE_DIRECTORY ? A_FOLDER : A_FILE;
}
#else
static int kind_of(const char *path) { struct stat s; return lstat(path, &s) ? NOTHING : S_ISREG(s.st_mode) ? A_FILE : S_ISDIR(s.st_mode) ? A_FOLDER : OTHER; }
#endif
/* the names in a folder, one after the other in `names` with a 0 behind each and one more at the end; NULL = cannot be read */
static char *names_in(const char *folder) {
    size_t size = 0, room = 4096;
    char *names = malloc(room);
    bool ok = names != NULL;
#ifdef _WIN32
    char pattern[1300], name[MAX_PATH * 3];
    WIN32_FIND_DATAW e;
    snprintf(pattern, sizeof pattern, "%s/*", folder);
    HANDLE d = FindFirstFileW(file_wide(pattern, 0), &e);
    if (d == INVALID_HANDLE_VALUE) { free(names); return NULL; }
    do {
        if (!WideCharToMultiByte(CP_UTF8, 0, e.cFileName, -1, name, sizeof name, NULL, NULL)) { ok = false; break; }
#else
    DIR *d = opendir(folder);
    if (!d) { free(names); return NULL; }
    for (struct dirent *e; ok && (e = readdir(d)); ) {
        const char *name = e->d_name;
#endif
        size_t n = strlen(name) + 1;
        if (!strcmp(name, ".") || !strcmp(name, "..")) continue;
        if (size + n + 1 > room) { char *more = realloc(names, room = (room + n) * 2); if (!more) { ok = false; break; } names = more; }
        memcpy(names + size, name, n);
        size += n;
#ifdef _WIN32
    } while (FindNextFileW(d, &e));
    FindClose(d);
#else
    }
    closedir(d);
#endif
    if (!ok) { free(names); return NULL; }
    names[size] = 0;
    return names;
}
static bool same_files(const char *one, const char *other) {
    static char a[1 << 16], b[1 << 16];
    FILE *f = file_open(one, "rb"), *g = file_open(other, "rb");
    bool same = f && g;
    for (size_t n = 1; same && n; ) {
        n = fread(a, 1, sizeof a, f);
        same = fread(b, 1, sizeof b, g) == n && !memcmp(a, b, n) && !ferror(f) && !ferror(g);
    }
    if (f) fclose(f);
    if (g) fclose(g);
    return same;
}
static bool copy_file(const char *from, const char *to) {
    static char part[1 << 16];
    FILE *f = file_open(from, "rb"), *g = f && !(move_full && move_step + 1 >= move_full) ? file_open(to, "wb") : NULL;
    bool ok = f && g;
    for (size_t n = 1; ok && n; ) {
        n = fread(part, 1, sizeof part, f);
        ok = !ferror(f) && fwrite(part, 1, n, g) == n;
    }
    if (f) fclose(f);
    if (g) ok = !fclose(g) && ok;
    return ok && file_to_disk(to) && same_files(from, to);       /* read again from the disk: what is there is what was meant */
}
static bool copy_tree(const char *from, const char *to) {
    char *names = names_in(from), a[1300], b[1300];
    bool ok = names != NULL;
    folder_create(to);
    for (const char *name = names; ok && *name; name += strlen(name) + 1) {
        if (snprintf(a, sizeof a, "%s/%s", from, name) >= (int)sizeof a || snprintf(b, sizeof b, "%s/%s", to, name) >= (int)sizeof b) { ok = false; break; }
        int kind = kind_of(a);
        ok = kind == A_FILE ? copy_file(a, b) : kind == A_FOLDER && copy_tree(a, b);
        step();
    }
    free(names);
    return ok;
}
static void remove_tree(const char *path) {           /* a link goes as a link: what it points to is not touched */
    char *names = kind_of(path) == A_FOLDER ? names_in(path) : NULL, inside[1300];
    for (const char *name = names; name && *name; name += strlen(name) + 1)
        if (snprintf(inside, sizeof inside, "%s/%s", path, name) < (int)sizeof inside) remove_tree(inside);
    free(names);
    if (kind_of(path) == A_FOLDER) folder_remove(path); else file_remove(path);
}
/* -> false: there are files from before and they could not be moved (no room, a link among them, a file that cannot be read) */
static bool move_to_program(void) {
    char moving[1100], files[1200], complete[1200], from[1300], to[1300], staged[1300];
    size_t size = 0;
    move_stop = getenv(GAME_ENV("MOVE_STOP")) ? atoi(getenv(GAME_ENV("MOVE_STOP"))) : 0;
    move_full = getenv(GAME_ENV("MOVE_FULL")) ? atoi(getenv(GAME_ENV("MOVE_FULL"))) : 0;
    snprintf(moving, sizeof moving, "%s" GAME_FILE "-moving", program_folder);
    snprintf(files, sizeof files, "%s/files", moving);
    snprintf(complete, sizeof complete, "%s/complete", moving);
    char *list = file_exists(complete) ? player_read(complete, 1 << 20, &size) : NULL;
    if (!list) {
        if (kind_of(moving) != NOTHING) remove_tree(moving);                    /* a copy that did not get to its end */
        if (used_beside_program() || !used_by_user()) return true;              /* files in both places: those beside the program count, the others are left alone */
        char *names = names_in(user_folder), *wanted = NULL;
        bool ok = names != NULL;
        for (const char *name = names; ok && *name; name += strlen(name) + 1) size += strlen(name) + 1;
        ok = ok && (wanted = malloc(size + 1));
        size = 0;
        folder_create(moving);
        folder_create(files);
        for (const char *name = names; ok && *name; name += strlen(name) + 1) {
            snprintf(from, sizeof from, "%s%s", user_folder, name);
            snprintf(to, sizeof to, "%s%s", program_folder, name);
            snprintf(staged, sizeof staged, "%s/%s", files, name);
            int kind = kind_of(from);
            if (kind_of(to) != NOTHING) continue;                               /* the name is taken beside the program: this one stays where it is */
            ok = kind == A_FILE ? copy_file(from, staged) : kind == A_FOLDER && copy_tree(from, staged);
            size += (size_t)sprintf(wanted + size, "%s\n", name);
            step();
        }
        free(names);
        folder_to_disk(moving);
        ok = ok && !(move_full && move_step + 1 >= move_full) && (!size || player_write(complete, wanted, size));
        free(wanted);
        step();
        if (ok && !size) {                            /* every name is taken beside the program: nothing to move */
            remove_tree(moving);
            if (has(user_folder, GAME_FILE ".srm")) say("The saves of an earlier version are still in %s: a " GAME_FILE ".srm was beside the program already, and that one is used", user_folder);
            return true;
        }
        if (!ok || !(list = player_read(complete, 1 << 20, &size))) {           /* no room, a link, a file that cannot be read: all stays as it was */
            remove_tree(moving);
            say("Your files from earlier versions could not be moved to the program. They are still in %s", user_folder);
            return false;
        }
    }
    for (size_t i = 0; i < size; i++) if (list[i] == '\n') list[i] = 0;
    for (const char *name = list; name < list + size; name += strlen(name) + 1) {              /* first all names, so that the old set is whole until the new one is */
        snprintf(to, sizeof to, "%s%s", program_folder, name);
        snprintf(staged, sizeof staged, "%s/%s", files, name);
        if (kind_of(staged) != NOTHING && kind_of(to) == NOTHING) folder_rename(staged, to);
        step();
    }
    folder_to_disk(program_folder);
    for (const char *name = list; name < list + size; name += strlen(name) + 1) {
        snprintf(from, sizeof from, "%s%s", user_folder, name);
        snprintf(to, sizeof to, "%s%s", program_folder, name);
        snprintf(staged, sizeof staged, "%s/%s", files, name);
        if (kind_of(staged) == NOTHING && kind_of(to) != NOTHING) remove_tree(from);            /* it got its name beside the program; else the old one stays */
        step();
    }
    free(list);
    file_remove(complete);
    remove_tree(moving);
    if (getenv(GAME_ENV("LOG"))) { printf("folder: moved in %d steps\n", move_step); fflush(stdout); }
    char *stayed = names_in(user_folder);             /* what did not move because its name is taken here: the player must hear of it, a save above all */
    if (stayed && *stayed) {
        bool save = false;
        for (const char *name = stayed; *name; name += strlen(name) + 1) if (!strcmp(name, GAME_FILE ".srm")) save = true;
        say("Your files from earlier versions are beside the program now, but not %s: a file of that name was here already. The old one is still in %s",
            save ? GAME_FILE ".srm, the game's own saves" : stayed, user_folder);
    } else say("Your files from earlier versions are beside the program now: %s", program_folder);
    free(stayed);
    return true;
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
    /* Beside the program, if one can write there, whether or not there are files from before in the system's usual place: those move over (above). Only a
     * program in a folder that cannot be written keeps its files in the usual place. */
    char *own = SDL_GetPrefPath("", GAME_FILE);          /* makes it */
    snprintf(user_folder, sizeof user_folder, "%s", own ? own : "");
    SDL_free(own);
    bool beside = *program_folder && writable(program_folder);
    if (beside && *user_folder && strcmp(user_folder, program_folder) && !move_to_program()) beside = false;      /* this once the old place, with all that is there */
    if (beside) {
        strcpy(player_folder, program_folder);
        if (*user_folder) folder_remove(user_folder);  /* goes only if it is empty: it was made just now */
        return true;
    }
    snprintf(player_folder, sizeof player_folder, "%s", *user_folder ? user_folder : program_folder);
    return writable(player_folder);
}
const char *files_assets_folder(void) {               /* beside the program is enough, for a copy that lies where one cannot write */
    static char path[1200];
    const char *const base[2] = { player_folder, program_folder };
    for (int i = 0; i < 2; i++) {
        snprintf(path, sizeof path, "%sassets", base[i]);
        if (folder_is_there(path)) return path;
    }
    return NULL;
}

/* ---- a ROM lying about ---- */
static bool maybe_rom(const char *folder, const char *name, bool (*each)(const char *path)) {
    const char *dot = strrchr(name, '.');
    char path[1400];
    int64_t size;
    if (!dot || (SDL_strcasecmp(dot, ".sfc") && SDL_strcasecmp(dot, ".smc"))) return false;
    snprintf(path, sizeof path, "%s%s", folder, name);
    return file_is_there(path, &size) && (size == 0x400000 || size == 0x400200) && each(path);
}
bool files_find_roms(const char *folder, bool (*each)(const char *path)) {
    bool taken = false;
#ifdef _WIN32
    char pattern[1200], name[MAX_PATH * 3];
    WIN32_FIND_DATAW e;
    snprintf(pattern, sizeof pattern, "%s*", folder);
    HANDLE d = FindFirstFileW(file_wide(pattern, 0), &e);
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
    OPENFILENAMEW o = { .lStructSize = sizeof o, .lpstrFile = file, .nMaxFile = 1024, .lpstrTitle = L"Your " GAME_NAME " ROM",
                        .lpstrFilter = L"SNES ROM (*.sfc, *.smc)\0*.sfc;*.smc\0All files\0*.*\0", .Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR | OFN_HIDEREADONLY };
    *file = 0;
    state = DIALOG_CANCELLED;
    if (GetOpenFileNameW(&o) && WideCharToMultiByte(CP_UTF8, 0, file, -1, dialog_path, sizeof dialog_path, NULL, NULL)) state = DIALOG_CHOSEN;
#else
    static const char *const commands[] = {
#ifdef __APPLE__
        "osascript -e 'POSIX path of (choose file with prompt \"Your " GAME_NAME " ROM\")' 2>/dev/null",
#endif
        "zenity --file-selection --title='Your " GAME_NAME " ROM' --file-filter='SNES ROM | *.sfc *.smc *.SFC *.SMC' --file-filter='All files | *' 2>/dev/null",
        "kdialog --title 'Your " GAME_NAME " ROM' --getopenfilename . 'SNES ROM (*.sfc *.smc *.SFC *.SMC)' 2>/dev/null",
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
    if (getenv(GAME_ENV("NO_DIALOG"))) { SDL_AtomicSet(&dialog_state, DIALOG_MISSING); return; }     /* tests: never a window on somebody's screen */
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

/* ---- PNG, not compressed ---- */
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
    bool ok = player_write_soon(path, file, (size_t)(p - file));
    free(file);
    return ok;
}
