/* The asset files: writing them from the ROM, reading them back, checking them at every start. docs/assets.md, "The first start".
 * The order of events is ../dkc1/pc/src/assets.c's (same author; there after umihara-kawase/pc/assets.c): everything goes into <folder>.new, waits for the disk,
 * the list contents.txt comes last, all of it is read back and compared with the ROM, and only then the folder gets its name. What the files are and how
 * each is read and written is this game's own: assets_write.c (ROM -> files, after the program's list assets_table.h), assets_read.c (files -> ROM, after
 * the folder's own list contents.txt), assets_pack.c, assets_png.c.
 *
 * contents.txt, version 2: a line for each entry (file, form, places in the ROM), as tools/assets_extract.py writes it, and for each file a line
 * `= <file> <bytes> <CRC-32>` of the file as it was made. A file that no longer is that, but still reads in its form, has been changed on purpose or by
 * a fault of the disk: the program cannot tell which, takes it and names it. If no file is changed, the whole must be the ROM (its SHA-1). */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "assets.h"
#include "assets_files.h"
#include "assets_forms.h"
#include "game_port.h"

enum { CONTENTS_LIMIT = 8 << 20, PATH = 1500 };
static const char contents_name[] = "contents.txt", first_line[] = "dkc3 assets 2";

void (*assets_progress)(int done, int of);
bool assets_held(uint32_t at) { (void)at; return true; }

static bool fail(char *err, size_t n, const char *format, ...) {
    va_list a;
    va_start(a, format);
    vsnprintf(err, n, format, a);
    va_end(a);
    return false;
}
static void path_of(char path[PATH], const char *folder, const char *name) { snprintf(path, PATH, "%.1200s/%s", folder, name); }
static const char *last_part(const char *path) {      /* "assets", for the messages */
    const char *name = path;
    for (const char *p = path; *p; p++) if (*p == '/' || *p == '\\') name = p + 1;
    return name;
}
bool assets_there(const char *folder) {
    char path[PATH], names[2][ASSET_NAME];
    path_of(path, folder, contents_name);
    if (file_exists(path)) return true;
    for (int i = 0; i < table_entries(); i++) { entry_names(i, names); path_of(path, folder, names[0]); if (file_exists(path)) return true; }
    return false;
}

/* ---- reading ---- */

typedef struct { char *name; unsigned long bytes, sum; bool seen; } Listed;
static Listed *listed;
static int listed_count, listed_room;
static char **changed;
static int changed_count, changed_room;
static bool no_memory, as_we_write, older;

static void forget(void) {
    for (int i = 0; i < listed_count; i++) free(listed[i].name);
    free(listed); listed = NULL; listed_count = listed_room = 0;
}
static void forget_changed(void) {
    for (int i = 0; i < changed_count; i++) free(changed[i]);
    free(changed); changed = NULL; changed_count = changed_room = 0;
}
static char *copy(const char *s) { char *c = malloc(strlen(s) + 1); if (c) strcpy(c, s); else no_memory = true; return c; }
static void list_line(const char *file, unsigned long bytes, unsigned long sum) {
    if (listed_count == listed_room) {
        Listed *more = realloc(listed, sizeof *more * (size_t)(listed_room * 2 + 256));
        if (!more) { no_memory = true; return; }
        listed = more; listed_room = listed_room * 2 + 256;
    }
    listed[listed_count++] = (Listed){ copy(file), bytes, sum, false };
}
static void note_changed(const char *name) {
    for (int i = 0; i < changed_count; i++) if (!strcmp(changed[i], name)) return;
    if (changed_count == changed_room) {
        char **more = realloc(changed, sizeof *more * (size_t)(changed_room * 2 + 16));
        if (!more) { no_memory = true; return; }
        changed = more; changed_room = changed_room * 2 + 16;
    }
    changed[changed_count++] = copy(name);
}
static int next_listed;                               /* files are read in the order of the list: look there first */
static void saw(const char *name, const uint8_t *p, size_t n) {
    if (!strcmp(name, contents_name)) return;
    if (!listed_count) return;                        /* a list of version 1 (tools/assets_extract.py) says of no file what it was: nothing is called changed */
    for (int k = 0; k < listed_count; k++) {
        Listed *l = &listed[(next_listed + k) % listed_count];
        if (!l->name || strcmp(l->name, name)) continue;
        next_listed = (next_listed + k + 1) % listed_count;
        l->seen = true;
        if (l->bytes != n || l->sum != crc32_of(p, n)) note_changed(name);
        return;
    }
    note_changed(name);                               /* in no line with =: nothing says that it is what was made */
}
int assets_changed(void) { return changed_count; }
const char *assets_changed_name(int i) { return i >= 0 && i < changed_count ? changed[i] : ""; }
void assets_changed_text(char *text, size_t n) {
    if (!n) return;
    *text = 0;
    if (!changed_count) return;
    size_t at = (size_t)snprintf(text, n, changed_count == 1 ? "1 file is not as it was made from your ROM, and the game uses it as it is now: " : "%d files are not as they were made from your ROM, and the game uses them as they are now: ", changed_count);
    for (int i = 0; i < changed_count && i < 5 && at < n; i++) at += (size_t)snprintf(text + at, n - at, i ? ", %s" : "%s", changed[i]);
    if (changed_count > 5 && at < n) at += (size_t)snprintf(text + at, n - at, " and %d more", changed_count - 5);
    if (at < n) snprintf(text + at, n - at, ". To get the original back, delete the folder and start the program with your ROM.");
}

/* the sentence for what a form refused */
static bool explain(const char *folder, char *err, size_t n) {
    const char *file = forms_error_file(), *what = forms_error(), *base = last_part(folder);
    /* Two files that belong together (a sheet and its .json, a packed block's data and its .json): what does not fit is found when both are read. The one that is
     * not what was made is the one to name; if the list does not know, the reader's choice stands. */
    const char *dot = strrchr(file, '.'), *other = NULL;
    for (int i = 0; dot && i < changed_count; i++) {
        size_t stem = (size_t)(dot - file) + 1;
        if (!strcmp(changed[i], file)) { other = NULL; break; }       /* the named one is changed itself: it stays */
        if (!other && !strncmp(changed[i], file, stem) && !strchr(changed[i] + stem, '.') && !strchr(changed[i] + stem, '/')) other = changed[i];
    }
    if (other && strcmp(what, "the file is missing")) file = other;
    if (!strcmp(what, "out of memory")) return fail(err, n, "There is not enough memory.");
    if (!*file) return fail(err, n, "The folder %s cannot be used: %s.", base, what);
    if (!strcmp(what, "the file is missing")) return fail(err, n, "The file %s/%s is missing.", base, file);
    if (!strcmp(file, contents_name)) return fail(err, n, "The file %s/%s is damaged: %s.", base, file, what);
    return fail(err, n, "The file %s/%s is damaged, or was changed in a way the game cannot use: %s.", base, file, what);
}

/* the folder -> rom; *whole: no file is changed and together they are the ROM */
static bool read_folder(const char *folder, uint8_t *rom, bool *ours, bool *whole, char *err, size_t n) {
    int version = 0, same_list = 0;
    forget(); forget_changed();
    no_memory = false; next_listed = 0;
    forms_saw = saw;
    bool ok = forms_build(folder, rom, list_line, &version, &same_list) != 0;
    forms_saw = NULL;
    if (!ok) { explain(folder, err, n); forget(); forget_changed(); return false; }
    if (no_memory) { forget(); forget_changed(); return fail(err, n, "There is not enough memory."); }
    char sum[41];
    sha1_text(rom, ASSETS_ROM, sum);
    bool rom_again = !strcmp(sum, GAME_ROM_SHA1);
    forget();
    /* Version 2 says what each file was. If none is changed and the whole is still not the ROM, the folder was not made of the right ROM or its list was
     * written by something else: the game would run on data nobody chose. (Version 1 has no such lines: the developers' folder, taken as it reads.) */
    if (version == 2 && !changed_count && !rom_again)
        return fail(err, n, "The files in %s are damaged: together they are not the game that was in the ROM.", last_part(folder));
    *ours = version == 2 && same_list;
    *whole = !changed_count && rom_again;
    return true;
}

bool assets_older(void) { return older; }
bool assets_load(const char *folder, uint8_t *rom, char *err, size_t n) {
    uint8_t *image = malloc(ASSETS_ROM);
    bool ours = false, whole = false;
    if (!image) return fail(err, n, "There is not enough memory.");
    bool ok = read_folder(folder, image, &ours, &whole, err, n);
    if (ok) { memcpy(rom, image, ASSETS_ROM); as_we_write = ours; older = !ours && whole; }
    free(image);
    return ok;
}

/* ---- writing ---- */

typedef struct { char *text; size_t size, room; } Text;
static bool add(Text *t, const char *format, ...) {
    if (t->room - t->size < 400) {
        char *more = realloc(t->text, t->room * 2 + 4096);
        if (!more) return false;
        t->text = more; t->room = t->room * 2 + 4096;
    }
    va_list a;
    va_start(a, format);
    t->size += (size_t)vsnprintf(t->text + t->size, t->room - t->size, format, a);
    va_end(a);
    return true;
}
typedef struct { int index; const uint8_t *rom; Made made[2]; int files; } Job;
static void make_entry(void *arg) { Job *j = arg; j->files = entry_write(j->index, j->rom, j->made); }

static bool write_files(const uint8_t *rom, const char *folder, char *err, size_t n) {
    char path[PATH], names[2][ASSET_NAME];
    const int entries = table_entries();
    Text t = { 0 };
    bool ok = add(&t, "%s\n"
        "# These files were made from your own ROM of " GAME_NAME ". The program needs all of them: keep them, and do not pass them on.\n"
        "# A line for each part of the game: file, form, places in the ROM. A line with = says how many bytes a file had when it was made, and its checksum.\n", first_line);
    folder_create(folder);
    for (int i = 0; ok && i < entries; i++) {
        const AssetEntry *e = table_entry(i);
        Job job = { .index = i, .rom = rom };
        if (!forms_try(make_entry, &job)) {
            ok = strcmp(forms_error(), "out of memory") ? fail(err, n, "%s/%s cannot be made: %s.", folder, e->name, forms_error()) : fail(err, n, "There is not enough memory.");
            forms_free();
            break;
        }
        ok = add(&t, "%s %s ", e->name, form_names[e->form]);
        for (int k = 0; ok && k < e->places; k++) ok = add(&t, k ? ",%X+%X" : "%X+%X", (unsigned)table_place(e->place + k)->at, (unsigned)table_place(e->place + k)->size);
        if (ok && e->form == FORM_TEXT) ok = add(&t, " %d", e->language);
        ok = ok && add(&t, "\n");
        for (int f = 0; ok && f < job.files; f++) {
            char name[ASSET_NAME];
            snprintf(name, sizeof name, "%s", job.made[f].name);
            for (char *slash = name; (slash = strchr(slash, '/')); *slash++ = '/') { *slash = 0; path_of(path, folder, name); folder_create(path); }
            path_of(path, folder, job.made[f].name);
            if (!file_put(path, job.made[f].body.p, job.made[f].body.n)) ok = fail(err, n, "%s cannot be written. Is the disk full?", path);
            ok = ok && add(&t, "= %s %lu %08X\n", job.made[f].name, (unsigned long)job.made[f].body.n, (unsigned)crc32_of(job.made[f].body.p, job.made[f].body.n));
        }
        forms_free();
        if (ok && assets_progress) assets_progress(i + 1, 2 * entries);
    }
    if (ok) folder_to_disk(folder);
    for (int i = 0; ok && i < entries; i++) {         /* only now wait for the disk: it has been writing in the meantime, and this way it is many times faster */
        int files = entry_names(i, names);
        for (int f = 0; ok && f < files; f++) {
            path_of(path, folder, names[f]);
            if (!file_to_disk(path)) ok = fail(err, n, "%s cannot be written. Is the disk full?", path);
        }
        if (ok && assets_progress) assets_progress(entries + i + 1, 2 * entries);
    }
    if (ok && t.size) ok = add(&t, "end %08X\n", (unsigned)crc32_of(t.text, t.size - 1));       /* the sum is over everything before this line, without the line end before it */
    path_of(path, folder, contents_name);
    if (ok) ok = player_write(path, t.text, t.size) || fail(err, n, "%s cannot be written. Is the disk full?", path);
    else if (!*err) fail(err, n, "There is not enough memory.");
    free(t.text);
    return ok;
}

static bool good_name(const char *s) {                /* letters, digits, - _ . and /, never .. or a / at the start */
    if (*s == '/' || strstr(s, "..")) return false;
    for (; *s; s++) if (!((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z') || (*s >= '0' && *s <= '9') || strchr("-_./", *s))) return false;
    return true;
}
static void remove_parents(const char *folder, const char *file) {
    char name[ASSET_NAME + 8], path[PATH];
    snprintf(name, sizeof name, "%s", file);
    for (char *slash; (slash = strrchr(name, '/')); ) { *slash = 0; path_of(path, folder, name); folder_remove(path); }
}
/* takes away what this program wrote there, and nothing else: whatever else lies in the folder stays, and then the folder does, too */
static void remove_folder(const char *folder) {
    char path[PATH], names[2][ASSET_NAME];
    size_t size;
    path_of(path, folder, contents_name);
    char *text = player_read(path, CONTENTS_LIMIT, &size);
    for (int pass = 0; pass < 2; pass++) {            /* the files, then the folders they were in */
        for (int i = 0; i < table_entries(); i++) {
            int files = entry_names(i, names);
            for (int f = 0; f < files; f++) {
                if (pass) { remove_parents(folder, names[f]); continue; }
                path_of(path, folder, names[f]); file_remove(path); folder_remove(path);          /* an empty folder of that name is no file, but in the way */
                strcat(path, ".new"); file_remove(path);
            }
        }
        for (char *at = text; at && *at; at = strchr(at, '\n') ? strchr(at, '\n') + 1 : NULL) {   /* files of another version: the names its list has */
            char a[ASSET_NAME], b2[ASSET_NAME];
            if (*at == '#' || sscanf(at, "%119s %119s", a, b2) != 2) continue;
            const char *name = !strcmp(a, "=") ? b2 : a;
            if (!good_name(name) || !strchr(name, '/')) continue;
            if (pass) { remove_parents(folder, name); continue; }
            path_of(path, folder, name); file_remove(path);
        }
    }
    free(text);
    path_of(path, folder, contents_name); file_remove(path);
    strcat(path, ".new"); file_remove(path);
    folder_remove(folder);
}

void assets_tidy(const char *folder) {
    char left[1300];
    for (int i = 0; i < 10; i++) {
        if (i) snprintf(left, sizeof left, "%.1200s.old%d", folder, i); else snprintf(left, sizeof left, "%.1200s.new", folder);
        if (folder_is_there(left)) remove_folder(left);
    }
}

bool assets_install(const uint8_t *rom, const char *folder, char *err, size_t n) {
    char fresh[1300], old[1300];
    *err = 0;
    assets_tidy(folder);
    snprintf(fresh, sizeof fresh, "%.1200s.new", folder);
    if (!write_files(rom, fresh, err, n)) { remove_folder(fresh); return false; }
    uint8_t *back = malloc(ASSETS_ROM);
    bool ours = false, whole = false;
    if (!back) { remove_folder(fresh); return fail(err, n, "There is not enough memory."); }
    bool ok = read_folder(fresh, back, &ours, &whole, err, n);
    /* what was written must read back as written, file by file, and give the same 4 MiB */
    bool same = ok && !changed_count && ours && !memcmp(back, rom, ASSETS_ROM);
    free(back);
    forget_changed();
    if (!ok) { remove_folder(fresh); return false; }
    if (!same) { remove_folder(fresh); return fail(err, n, "What was written into %s is not what was read back. Is the disk all right?", fresh); }
    *old = 0;
    if (folder_is_there(folder)) {                    /* a damaged one: out of the way first, so that at no moment two halves are mixed */
        for (int i = 1; i < 10; i++) { snprintf(old, sizeof old, "%.1200s.old%d", folder, i); if (!folder_is_there(old)) break; }
        if (!folder_rename(folder, old)) { remove_folder(fresh); return fail(err, n, "The folder %s cannot be replaced. Is one of its files open in another program?", folder); }
    }
    if (!folder_rename(fresh, folder)) {
        if (*old) folder_rename(old, folder);
        remove_folder(fresh);
        return fail(err, n, "The folder %s cannot be made.", folder);
    }
    if (*old) remove_folder(old);
    as_we_write = true; older = false;
    return true;
}
