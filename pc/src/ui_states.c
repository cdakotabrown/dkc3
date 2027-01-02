/* The files of the saved states: states/<slot>.state (slot_path). The machine itself is savestate.c.
 *
 *   0   GAME_STATE_MAGIC          12 bytes
 *   12  version of this layout     u32, little-endian like all of it
 *   16  CRC-32 of all that follows u32
 *   20  bytes of the machine       u32
 *   24  when, seconds since 1970   u64
 *   32  picture, 128 x 112         red, green, blue
 *   ..  the machine                state_save
 *
 * The picture and the time are in the file, so nothing gets lost or mixed up when files are copied. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "rewind.h"
#include "savestate.h"
#include "ui_api.h"

static const char magic[] = GAME_STATE_MAGIC;
enum { MAGIC_SIZE = 12, VERSION = 1, PICTURE = 32, PICTURE_SIZE = THUMB_W * THUMB_H * 3, MACHINE = PICTURE + PICTURE_SIZE, MOST = 4 << 20 };

const char *slot_name(int n) {
    static char text[24];
    if (n == SLOT_QUICK) return "Quick save";
    if (n == SLOT_BEFORE) return "Before loading";
    if (n == SLOT_STOPPED) return "When you quit";
    if (n >= SLOT_AUTO) return n == SLOT_AUTO ? "Latest level" : n == SLOT_AUTO + 1 ? "Level before" : "Two levels ago";
    snprintf(text, sizeof text, "Slot %d", n);
    return text;
}
static char *slot_path(int n) {
    char name[64];
    if (n == SLOT_QUICK) strcpy(name, "states/quick.state");
    else if (n == SLOT_BEFORE) strcpy(name, "states/before-loading.state");
    else if (n == SLOT_STOPPED) strcpy(name, "states/when-you-quit.state");
    else if (n >= SLOT_AUTO) snprintf(name, sizeof name, "states/level-%d.state", n - SLOT_AUTO + 1);
    else snprintf(name, sizeof name, "states/slot-%d.state", n);
    return player_path(name);
}
void slot_remove(int n) { file_remove(slot_path(n)); }

static void put(uint8_t *p, uint64_t v, int size) { while (size--) { *p++ = (uint8_t)v; v >>= 8; } }
static uint64_t get(const uint8_t *p, int size) { uint64_t v = 0; while (size--) v = v << 8 | p[size]; return v; }

static const char *problem(const uint8_t *file, size_t n) {
    if (n < MAGIC_SIZE || memcmp(file, magic, MAGIC_SIZE)) return "The file is not a saved state.";
    if (n < MACHINE) return "The file is cut short.";
    if (get(file + 12, 4) != VERSION) return "The state was made by another version of this program.";
    if (get(file + 20, 4) != n - MACHINE) return "The file does not have its full length.";
    if (get(file + 16, 4) != crc32_of(file + 20, n - 20)) return "The file is damaged: its checksum is wrong.";
    return state_problem(file + MACHINE, n - MACHINE);
}

static void thumb(uint8_t *out) {                     /* the picture on the screen, each point the middle of 2 x 2 */
    int w, pitch;
    const uint32_t *p = window_picture(&w, &pitch);
    for (int y = 0; y < THUMB_H; y++)
        for (int x = 0; x < THUMB_W; x++, out += 3) {
            const uint32_t *q = p + y * 2 * pitch + x * w / THUMB_W;
            for (int c = 0; c < 3; c++) {
                int s = 16 - 8 * c;
                out[c] = ((q[0] >> s & 255) + (q[1] >> s & 255) + (q[pitch] >> s & 255) + (q[pitch + 1] >> s & 255)) / 4;
            }
        }
}
static const char *save_as(const char *path, bool wait, uint32_t resume_pc) {
    uint8_t *machine = NULL;
    size_t size = state_save(&machine, resume_pc);
    uint8_t *file = size ? malloc(MACHINE + size) : NULL;
    if (!file) { free(machine); return "There is not enough memory."; }
    memcpy(file, magic, MAGIC_SIZE);
    put(file + 12, VERSION, 4);
    put(file + 20, size, 4);
    put(file + 24, (uint64_t)time(NULL), 8);
    thumb(file + PICTURE);
    memcpy(file + MACHINE, machine, size);
    put(file + 16, crc32_of(file + 20, MACHINE - 20 + size), 4);
    folder_create(player_path("states"));
    bool ok = (wait ? player_write : player_write_soon)(path, file, MACHINE + size);
    free(machine); free(file);
    menu_slots_changed();
    return ok ? NULL : "The file cannot be written.";
}
static const char *save(int n, uint32_t resume_pc) { return save_as(slot_path(n), true, resume_pc); }
bool state_save_slot(int n, uint32_t resume_pc) {
    const char *wrong = save(n, resume_pc);
    if (wrong) say("Not saved. %s", wrong); else say("Saved: %s", slot_name(n));
    return !wrong;
}

/* A level's start is not worth making the game wait for the disk: after a power cut the newest may be damaged, the others are not touched.
 * The new one is written first and the others move on after that, so a full disk costs none of them. */
bool state_autosave(int n, bool move_on, uint32_t resume_pc) {
    char fresh[1200], from[1200];
    if (n != SLOT_AUTO) return !save(n, resume_pc);
    snprintf(fresh, sizeof fresh, "%s", player_path("states/level-new.state"));
    if (save_as(fresh, false, resume_pc)) return false;
    for (int i = SLOTS - 1; i > SLOT_AUTO && move_on; i--) {
        snprintf(from, sizeof from, "%s", slot_path(i - 1));
        if (file_exists(from)) file_rename(from, slot_path(i));
    }
    if (!file_rename(fresh, slot_path(n))) return false;
    play_autosaved();
    return true;
}

bool state_nothing_to_lose;                           /* only for the next load */
void state_load_slot(int n, uint32_t resume_pc) {
    static uint8_t *file;                             /* loading does not return: freed the next time */
    size_t size;
    if (!file_exists(slot_path(n))) { say("%s: nothing is saved there", slot_name(n)); return; }
    free(file);
    file = (uint8_t *)player_read(slot_path(n), MOST, &size);
    const char *wrong = file ? problem(file, size) : "The file cannot be read.";
    if (wrong) { say("Not loaded. %s", wrong); return; }
    bool keep = n != SLOT_BEFORE && !state_nothing_to_lose;
    state_nothing_to_lose = false;
    if (keep) { /* the wrong key must not cost anybody their game */
        wrong = save(SLOT_BEFORE, resume_pc);
        if (wrong) fprintf(stderr, "the state before loading is not kept: %s\n", wrong);
    }
    rewind_open(0);                                   /* another history begins; a refused file leaves the old one alone */
    say("Loaded: %s", slot_name(n));
    /* for tests of recordings in which the game saves: the battery memory of the state's moment, so that the run goes on as it did */
    if (getenv(GAME_ENV("STATE_BATTERY"))) state_load(file + MACHINE, size - MACHINE);
    state_load_keep_battery(file + MACHINE, size - MACHINE);
    say("Not loaded. The state is damaged.");
}

void slot_look(int n, SlotInfo *to) {
    size_t size;
    memset(to, 0, sizeof *to);
    to->there = file_exists(slot_path(n));
    if (!to->there) return;
    uint8_t *file = (uint8_t *)player_read(slot_path(n), MOST, &size);
    to->trouble = file ? problem(file, size) : "The file cannot be read.";
    if (!to->trouble) {
        to->when = (int64_t)get(file + 24, 8);
        memcpy(to->picture, file + PICTURE, PICTURE_SIZE);
    }
    free(file);
}
