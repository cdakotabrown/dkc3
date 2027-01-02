/* The ini file (GAME_FILE.ini): lines "name = value". Written so that a hand-edited file survives: comments, order and unknown names stay.
 * After umihara-kawase/pc/settings.c (same author). */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "settings.h"
#include "ui_api.h"

struct Settings settings;
char settings_problem[256];

static const char *const off_on[] = { "off", "on" }, *const off_on_label[] = { "Off", "On" };
static const char *const scaling[] = { "sharp", "integer", "smooth", "scanlines", "crt" }, *const scaling_label[] = { "Sharp", "Whole steps", "Smooth", "Scanlines", "CRT" };
static const char *const aspect[] = { "4:3", "square" }, *const aspect_label[] = { "4:3, as on a TV", "Square" };
static const char *const wide[] = { "4:3", "window", "zoom" }, *const wide_label[] = { "4:3, as on the console", "Fill the window", "Fill the window, zoomed out" };
static const char *const follows[] = { "level", "room" }, *const follows_label[] = { "The kind of level", "The room" };
static const char *const room_end[] = { "middle", "slide", "slide_both" }, *const room_end_label[] = { "Black beyond the room", "The view stops at the room's sides", "The view stops at the room" };
static const char *const pacing[] = { "original", "display" }, *const pacing_label[] = { "The console's clock", "Match the display" };
static const char *const full_rate[] = { "desktop", "game" }, *const full_rate_label[] = { "As the desktop", "Fit for the game" };
static const char *const latency[] = { "low", "normal", "safe" }, *const latency_label[] = { "Low", "Normal", "Safe" };

#define SWITCH off_on, off_on_label, ""
const SettingInfo setting_info[] = {
    { "window_width", &settings.window_width, 0, 0, 16384, 1, NULL, NULL, "", "Window width", "Width of the window; 0 = choose by the screen." },
    { "window_height", &settings.window_height, 0, 0, 16384, 1, NULL, NULL, "", "Window height", "Height of the window; 0 = choose by the screen." },
    { "window_x", &settings.window_x, PLACE_NONE, PLACE_NONE, -PLACE_NONE, 1, NULL, NULL, "", "Window place", "The window's left edge on the desktop; -100000 = in the middle of the first screen." },
    { "window_y", &settings.window_y, PLACE_NONE, PLACE_NONE, -PLACE_NONE, 1, NULL, NULL, "", "Window place", "The window's upper edge on the desktop." },
    { "maximized", &settings.maximized, 0, 0, 1, 1, SWITCH, "Maximized", "The window fills the screen but keeps its frame." },
    { "fullscreen", &settings.fullscreen, 0, 0, 1, 1, SWITCH, "Fullscreen", "Fill the whole screen. F11 or Alt+Enter switch at any time." },
    { "scaling", &settings.scaling, SCALE_SHARP, 0, 4, 1, scaling, scaling_label, "", "Scaling",
      "Sharp: crisp pixels at any size. Whole steps: only exact multiples, with a border. Smooth: soft edges. Scanlines and CRT imitate a TV; the window must be twice the console's size." },
    { "pixel_aspect", &settings.square_pixels, 0, 0, 1, 1, aspect, aspect_label, "", "Pixel shape",
      "A TV showed the picture a little wider than its pixels. Square shows them as they were drawn." },
#if GAME_WIDE
    { "wide_view", &settings.wide_view, 0, 0, GAME_ZOOM ? 2 : 1, 1, wide, wide_label, "", "Wide view",
      "Fill the window: what the window has more than the console's picture shows more of the level, at the left and right in a wide window, above and below in a tall one. "
#if GAME_ZOOM
      "Up and down only in the levels that go up and down. Zoomed out: in levels more is shown in both directions and everything is smaller, as far as the level can be shown "
      "(up to 640 x 368 pixels); in levels that cannot grow upward nothing changes. The game itself does not change, so enemies out there stand still until you come nearer." },
#else
      "Up and down only in the levels that go up and down. The game itself does not change, so enemies out there stand still until you come nearer." },
#endif
#endif
    { "all_sprites", &settings.all_sprites, 0, 0, 1, 1, SWITCH, "No sprite limit",
      "The console drew at most 32 sprites on a line, so figures flickered when many met. On: all of them are drawn. The game itself notices nothing." },
    { "vsync", &settings.vsync, 0, 0, 1, 1, SWITCH, "Avoid tearing (vsync)",
      "On, if you see a torn line in fast movement; it costs a little delay. The game's speed does not depend on it." },
    { "frame_pacing", &settings.frame_pacing, 1, 0, 1, 1, pacing, pacing_label, "", "Frame pacing",
      "Match the display: one frame of the game for each picture of a 60 Hz display (each second of 120 Hz, each fourth of 240 Hz), so motion is even; the game then runs at the display's pace, "
      "a fraction of a percent off the console's. On other displays, and with the other choice: exactly the console's 60.0988 pictures a second." },
    { "fullscreen_rate", &settings.fullscreen_rate, 0, 0, 1, 1, full_rate, full_rate_label, "", "Display rate in fullscreen",
      "Fit for the game: a display of 144 or 165 Hz is switched to 120 or 60 Hz while the game is in fullscreen, if it can do that, so that it can set the pace. "
      "The screen goes dark for a moment when it switches." },
    { "volume", &settings.volume, 100, 0, 100, 5, NULL, NULL, "%", "Volume", "How loud the game is." },
#if GAME_VOLUMES
    { "music_volume", &settings.music_volume, 100, 0, 100, 5, NULL, NULL, "%", "Music", "The tunes alone. The console could not do this; 100 % is as it was." },
    { "effects_volume", &settings.effects_volume, 100, 0, 100, 5, NULL, NULL, "%", "Effects", "Everything that is not the tune: jumps, enemies, barrels, water." },
#endif
    { "sound_buffer", &settings.latency, LATENCY_NORMAL, 0, 2, 1, latency, latency_label, "", "Sound delay",
      "Choose Safe if the sound crackles, Low if it seems late." },
    { "timing_log", &settings.timing_log, 0, 0, 1, 1, SWITCH, "Timing log",
      "Writes " GAME_FILE "-log.txt into your folder: which pictures came late or were left out, and where the time went. For reporting pictures that stutter; the game does not change." },
    { "steady_pictures", &settings.steady_pictures, 1, 0, 1, 1, SWITCH, "Steady pictures",
      "Without vsync: hands each picture to the display at an even pace, a few thousandths of a second after it is drawn. Off: as soon as it is drawn. The game does not change." },
#if GAME_WIDE && GAME_ZOOM
    { "zoom_follows", &settings.zoom_follows, 1, 0, 1, 1, follows, follows_label, "", "Zoomed out: the scale follows",
      "Only in this file. room: the scale also goes by the room the camera is in and changes slowly when the room does, so a small room is not shown with black around it. level: by the kind of level only; it never changes in a level." },
#endif
#if GAME_WIDE
    { "room_end", &settings.room_end, 1, 0, 2, 1, room_end, room_end_label, "", "Wide view at a room's end",
      "Only in this file. slide: at a room's left or right end the view stops there, and the backdrops are drawn as a wider console would have them. slide_both: the same at a room's upper and lower end, too, where the backdrops then go with the view. middle: the console's picture stays in the middle of the view and what lies beyond the room is black." },
#endif
    { "less_delay", &settings.less_delay, 1, 0, 1, 1, SWITCH, "Less button delay",
      "Shows what a button does one picture (1/60 s) sooner than the console could. The game itself does not change." },
    { "autosave", &settings.autosave, 1, 0, 1, 1, SWITCH, "Save by itself",
      "A state at the start of each level (the last three) and when you quit in the middle of a game. They are under Load state." },
    { "stopped", &settings.stopped, 0, 0, 1, 1, SWITCH, "Offer to go on", "The program was closed in the middle of a game." },
    { "rewind", &settings.rewind, 1, 0, 1, 1, SWITCH, "Rewind", "Keep a history, so that holding the rewind key goes back in time." },
    { "fast_speed", &settings.fast_speed, 4, 2, 10, 1, NULL, NULL, " times", "Fast forward speed", "How fast the game runs while the key is held." },
#if GAME_RUMBLE
    { "rumble", &settings.rumble, 0, 0, 1, 1, SWITCH, "Rumble", GAME_RUMBLE_TEXT " The original had no such thing." },
#endif
    { "pause_unfocused", &settings.pause_unfocused, 1, 0, 1, 1, SWITCH, "Pause in the background", "Stop the game while another window is in front." },
    { "stick", &settings.stick, 1, 0, 1, 1, SWITCH, "Left stick moves too", "Use the left stick like the direction pad." },
    { "dead_zone", &settings.dead_zone, 35, 5, 90, 5, NULL, NULL, "%", "Stick dead zone", "How far the stick must be pushed before it counts." },
    { "swap_controllers", &settings.swap_pads, 0, 0, 1, 1, SWITCH, "Swap the controllers",
      "Off: the controller connected first is player 1's. On: it is player 2's, and player 1 has the keyboard or the second one." },
};
const int setting_count = sizeof setting_info / sizeof *setting_info;

const SettingInfo *setting_find(const int *value) {
    for (int i = 0; i < setting_count; i++) if (setting_info[i].value == value) return &setting_info[i];
    return NULL;
}

const ActionInfo action_info[ACT_COUNT] = {
    [ACT_UP] = { "up", "Up" }, [ACT_DOWN] = { "down", "Down" }, [ACT_LEFT] = { "left", "Left" }, [ACT_RIGHT] = { "right", "Right" },
    [ACT_B] = { "b", "Button B" }, [ACT_Y] = { "y", "Button Y" }, [ACT_A] = { "a", "Button A" }, [ACT_X] = { "x", "Button X" },
    [ACT_L] = { "l", "Button L" }, [ACT_R] = { "r", "Button R" }, [ACT_START] = { "start", "Start" }, [ACT_SELECT] = { "select", "Select" },
    [ACT_REWIND] = { "rewind", "Rewind (hold)" }, [ACT_QUICK_SAVE] = { "quick_save", "Quick save" }, [ACT_QUICK_LOAD] = { "quick_load", "Quick load" },
    [ACT_FREEZE] = { "freeze", "Freeze" }, [ACT_ADVANCE] = { "advance", "Next picture, when frozen" }, [ACT_SCREENSHOT] = { "screenshot", "Screenshot" },
    [ACT_FAST] = { "fast", "Fast forward (hold)" }, [ACT_RETRY] = { "retry", "Retry the level" },
    [ACT_FULLSCREEN] = { "fullscreen", "Fullscreen" }, [ACT_RESET] = { "reset", "Reset" }, [ACT_HELP] = { "help", "Help" }, [ACT_MENU] = { "menu", "Menu" },
};

/* ---- names of keys and pad inputs ---- */
static const struct { const char *sdl, *file; } key_alias[] = {      /* characters with a meaning in the file */
    { ",", "Comma" }, { ";", "Semicolon" }, { "#", "Hash" }, { "=", "Equals" },
};
const char *key_name(int scancode) {
    const char *name = scancode ? SDL_GetScancodeName(scancode) : "";
    for (int i = 0; i < 4; i++) if (!strcmp(name, key_alias[i].sdl)) return key_alias[i].file;
    return name;
}
static int key_from_name(const char *name) {
    for (int i = 0; i < 4; i++) if (!SDL_strcasecmp(name, key_alias[i].file)) name = key_alias[i].sdl;
    return SDL_GetScancodeFromName(name);
}
const char *pad_input_name(int input) {
    static char text[32];
    if (input >= PAD_AXIS(0, 0)) {
        int axis = (input - 100) / 2, high = (input - 100) & 1;
        const char *name = SDL_GameControllerGetStringForAxis(axis);
        bool trigger = axis >= SDL_CONTROLLER_AXIS_TRIGGERLEFT;
        snprintf(text, sizeof text, "%s%s", trigger ? "" : high ? "+" : "-", name ? name : "?");
        return text;
    }
    const char *name = input ? SDL_GameControllerGetStringForButton(input - 1) : "";
    return name ? name : "";
}
static int pad_input_from_name(const char *name) {
    int sign = *name == '+' || *name == '-';
    SDL_GameControllerAxis axis = SDL_GameControllerGetAxisFromString(name + sign);
    if (axis != SDL_CONTROLLER_AXIS_INVALID) return PAD_AXIS(axis, *name != '-');
    SDL_GameControllerButton button = SDL_GameControllerGetButtonFromString(name);
    return button == SDL_CONTROLLER_BUTTON_INVALID ? 0 : PAD_BUTTON(button);
}

/* ---- defaults ---- */
void bindings_defaults(int player) {
    static const int keys[ACT_COUNT][KEYS] = {
        [ACT_UP] = { SDL_SCANCODE_UP }, [ACT_DOWN] = { SDL_SCANCODE_DOWN }, [ACT_LEFT] = { SDL_SCANCODE_LEFT }, [ACT_RIGHT] = { SDL_SCANCODE_RIGHT },
        [ACT_B] = { SDL_SCANCODE_Z }, [ACT_Y] = { SDL_SCANCODE_A }, [ACT_A] = { SDL_SCANCODE_X }, [ACT_X] = { SDL_SCANCODE_S },
        [ACT_L] = { SDL_SCANCODE_Q }, [ACT_R] = { SDL_SCANCODE_W }, [ACT_START] = { SDL_SCANCODE_RETURN },
        [ACT_SELECT] = { SDL_SCANCODE_RSHIFT, SDL_SCANCODE_BACKSPACE },
        [ACT_REWIND] = { SDL_SCANCODE_R }, [ACT_QUICK_SAVE] = { SDL_SCANCODE_F5 }, [ACT_QUICK_LOAD] = { SDL_SCANCODE_F7 },
        [ACT_FREEZE] = { SDL_SCANCODE_P, SDL_SCANCODE_PAUSE }, [ACT_ADVANCE] = { SDL_SCANCODE_N }, [ACT_SCREENSHOT] = { SDL_SCANCODE_F12 },
        [ACT_FAST] = { SDL_SCANCODE_TAB }, [ACT_RETRY] = { SDL_SCANCODE_F2 },
        [ACT_FULLSCREEN] = { SDL_SCANCODE_F11 }, [ACT_RESET] = { SDL_SCANCODE_F9 }, [ACT_HELP] = { SDL_SCANCODE_F1 }, [ACT_MENU] = { SDL_SCANCODE_ESCAPE },
    };
    static const int buttons[ACT_COUNT] = {           /* by position: SDL's A is the lower button, which is B on the console */
        [ACT_UP] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_DPAD_UP), [ACT_DOWN] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_DPAD_DOWN),
        [ACT_LEFT] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_DPAD_LEFT), [ACT_RIGHT] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_DPAD_RIGHT),
        [ACT_B] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_A), [ACT_A] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_B),
        [ACT_Y] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_X), [ACT_X] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_Y),
        [ACT_L] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_LEFTSHOULDER), [ACT_R] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER),
        [ACT_START] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_START), [ACT_SELECT] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_BACK),
        [ACT_REWIND] = PAD_AXIS(SDL_CONTROLLER_AXIS_TRIGGERLEFT, 1), [ACT_MENU] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_GUIDE),
        [ACT_FAST] = PAD_AXIS(SDL_CONTROLLER_AXIS_TRIGGERRIGHT, 1), [ACT_RETRY] = PAD_BUTTON(SDL_CONTROLLER_BUTTON_RIGHTSTICK),
    };
    memset(settings.key[player], 0, sizeof settings.key[player]);
    memset(settings.pad[player], 0, sizeof settings.pad[player]);
    if (player == 0) memcpy(settings.key[0], keys, sizeof keys);
    for (int a = 0; a < (player ? ACT_GAME_COUNT : ACT_COUNT); a++) settings.pad[player][a][0] = buttons[a];
    for (int a = 0; a < ACT_COUNT; a++) if (!action_exists(a)) { memset(settings.key[player][a], 0, sizeof settings.key[player][a]); settings.pad[player][a][0] = 0; }
}
void settings_defaults(void) {
    for (int i = 0; i < setting_count; i++) *setting_info[i].value = setting_info[i].normal;
    for (int p = 0; p < PLAYERS; p++) bindings_defaults(p);
}

/* ---- the file ---- */
static int line_number;
static const int *named[PLAYERS * 2 * ACT_COUNT + 1];      /* the lists the file has a line for */
static int names;
static void problem(const char *what, const char *detail) {
    char text[256];
    snprintf(text, sizeof text, GAME_FILE ".ini, line %d: %s \"%.60s\"", line_number, what, detail);
    fprintf(stderr, "%s\n", text);
    if (!*settings_problem) snprintf(settings_problem, sizeof settings_problem, "%s", text);
}
static char *trim(char *s) {
    while (*s == ' ' || *s == '\t') s++;
    char *end = s + strlen(s);
    while (end > s && strchr(" \t\r", end[-1])) *--end = 0;
    return s;
}
/* the binding list a name stands for: key_jump, pad_jump, p2_key_jump... NULL = it is none */
static int *binding(const char *name, bool *is_pad) {
    int player = 0;
    if (!strncmp(name, "p2_", 3)) { player = 1; name += 3; }
    if (strncmp(name, "key_", 4) && strncmp(name, "pad_", 4)) return NULL;
    *is_pad = *name == 'p';
    for (int a = 0; a < (player ? ACT_GAME_COUNT : ACT_COUNT); a++)
        if (action_exists(a) && !strcmp(name + 4, action_info[a].key)) return *is_pad ? settings.pad[player][a] : settings.key[player][a];
    return NULL;
}
static void read_list(int *list, bool is_pad, char *text) {
    int found[KEYS] = { 0 }, n = 0, max = is_pad ? PAD_INPUTS : KEYS;
    bool wrong = false;
    for (char *next, *word = text; word; word = next) {
        next = strchr(word, ',');
        if (next) *next++ = 0;
        word = trim(word);
        if (!*word || !strcmp(word, "none")) continue;
        int code = is_pad ? pad_input_from_name(word) : key_from_name(word);
        if (!code) { problem(is_pad ? "unknown button" : "unknown key", word); wrong = true; }
        else if (n < max) found[n++] = code;
    }
    if (n || !wrong) memcpy(list, found, max * sizeof *list);        /* nothing usable: what was there stays */
}
static void read_setting(const SettingInfo *s, const char *text) {
    char *end;
    long n = strtol(text, &end, 10);
    if (s->value == &settings.wide_view && !SDL_strcasecmp(text, "16:9")) { *s->value = 1; return; }      /* its name before the view followed the window */
    if (s->names) {
        for (int i = s->low; i <= s->high; i++) if (!SDL_strcasecmp(text, s->names[i])) { *s->value = i; return; }
        if (s->names == off_on && end != text && !*end && (n == 0 || n == 1)) { *s->value = n; return; }
    } else if (end != text && !*end && n >= s->low && n <= s->high) { *s->value = n; return; }
    char what[64];
    snprintf(what, sizeof what, "%s cannot be", s->key);
    problem(what, text);
}
/* "name = value   # comment" into its parts; false = blank, comment, section or not a setting */
static bool split(char *line, char **name, char **value, char **comment) {
    static char none[] = "";
    *comment = none;
    for (char *c = line; *c; c++)
        if ((*c == '#' || *c == ';') && (c == line || c[-1] == ' ' || c[-1] == '\t')) { *c = 0; *comment = c + 1; break; }
    char *equals = strchr(line, '=');
    if (!equals) return false;
    *equals = 0;
    *name = trim(line); *value = trim(equals + 1);
    return **name;
}
static const char *next_line(const char *at, char *line, size_t n) {
    size_t length = strcspn(at, "\n");
    snprintf(line, n, "%.*s", (int)(length < n ? length : n - 1), at);
    return at[length] ? at + length + 1 : NULL;
}

/* A file from before an action existed: what the player has given to something else does not get the new action's normal key as well */
static void make_room(int *list, bool is_pad, int player) {
    int n = 0, max = is_pad ? PAD_INPUTS : KEYS;
    for (int i = 0; i < names; i++) if (named[i] == list) return;
    for (int k = 0; k < max; k++) {
        bool taken = false;
        for (int p = 0; p < PLAYERS; p++)
            for (int a = 0; a < ACT_COUNT; a++) {
                const int *other = is_pad ? settings.pad[p][a] : settings.key[p][a];
                bool in_file = false;
                for (int i = 0; i < names; i++) in_file |= named[i] == other;
                for (int i = 0; in_file && (!is_pad || p == player) && i < max; i++) taken |= other[i] == list[k];
            }
        if (!taken) list[n++] = list[k];
    }
    while (n < max) list[n++] = 0;
}

bool settings_load(const char *path) {
    size_t size;
    names = 0;
    *settings_problem = 0;
    char *text = player_read(path, 1 << 20, &size);
    if (!text) {
        if (!file_exists(path)) return true;
        snprintf(settings_problem, sizeof settings_problem, GAME_FILE ".ini cannot be read, so the settings are the normal ones.");
        return false;
    }
    if (memchr(text, 0, size)) {                      /* not a text file: put it aside rather than write over it */
        char aside[1200];
        snprintf(aside, sizeof aside, "%s.damaged", path);
        file_rename(path, aside);
        snprintf(settings_problem, sizeof settings_problem, GAME_FILE ".ini was damaged. It is now " GAME_FILE ".ini.damaged, and the settings are back to normal.");
        fprintf(stderr, "%s\n", settings_problem);
        free(text);
        return false;
    }
    line_number = 0;
    for (const char *at = strncmp(text, "\xEF\xBB\xBF", 3) ? text : text + 3; at; ) {
        char line[512], *name, *value, *comment;
        bool is_pad;
        int *list;
        at = next_line(at, line, sizeof line);
        line_number++;
        if (!split(line, &name, &value, &comment)) {
            char *rest = trim(line);
            if (*rest && *rest != '[') problem("this is not \"name = value\":", rest);
            continue;
        }
        const SettingInfo *s = NULL;
        for (int i = 0; i < setting_count; i++) if (!strcmp(name, setting_info[i].key)) s = &setting_info[i];
        if (s) read_setting(s, value);
        else if ((list = binding(name, &is_pad))) {
            read_list(list, is_pad, value);
            if (names < (int)(sizeof named / sizeof *named)) named[names++] = list;
        }
        else fprintf(stderr, GAME_FILE ".ini, line %d: unknown name \"%s\", left as it is\n", line_number, name);
    }
    free(text);
    for (int p = 0; p < PLAYERS; p++) for (int a = 0; a < ACT_COUNT; a++) { make_room(settings.key[p][a], false, p); make_room(settings.pad[p][a], true, p); }
    return !*settings_problem;
}

static void write_value(char *to, size_t n, const SettingInfo *s, const int *list, bool is_pad) {
    if (s) {
        if (s->names) snprintf(to, n, "%s", s->names[*s->value]);
        else snprintf(to, n, "%d", *s->value);
        return;
    }
    *to = 0;
    for (int i = 0; i < (is_pad ? PAD_INPUTS : KEYS); i++) {
        const char *name = !list[i] ? "" : is_pad ? pad_input_name(list[i]) : key_name(list[i]);
        size_t used = strlen(to);
        if (*name) snprintf(to + used, n - used, "%s%s", used ? ", " : "", name);
    }
    if (!*to) snprintf(to, n, "none");
}
typedef struct { char *text; size_t size, room; } Buffer;
static void put(Buffer *b, const char *s) {
    size_t n = strlen(s);
    if (b->size + n + 1 > b->room) b->text = SDL_realloc(b->text, b->room = (b->size + n + 1) * 2);
    memcpy(b->text + b->size, s, n + 1);
    b->size += n;
}
static void put_line(Buffer *b, const char *name, const char *value, const char *comment) {
    char line[1024];
    int n = snprintf(line, sizeof line, "%s = %s", name, value);
    if (*comment) snprintf(line + n, sizeof line - n, "%*s#%s", n < 28 ? 28 - n : 1, "", comment);
    put(b, line); put(b, "\n");
}

bool settings_save(const char *path) {
    enum { NAMES = 512 };
    static char written[NAMES][32];
    int count = 0;
    Buffer out = { 0 };
    char name[40], value[256], comment[256];
    size_t size;
    char *old = player_read(path, 1 << 20, &size);
    if (old && memchr(old, 0, size)) { free(old); old = NULL; }
    size_t length = old ? strlen(old) : 0;
    if (length && old[length - 1] == '\n') old[length - 1] = 0;
    if (!length) put(&out, "# " GAME_NAME ": settings. The menu writes this file (Esc); you may also edit it while the game is closed.\n"
                           "# A deleted line goes back to its normal value.\n");
    for (const char *at = length ? old : NULL; at; ) {
        char line[512], copy[512], *key, *was, *note;
        bool is_pad = false;
        size_t full = strcspn(at, "\n");
        const char *start = at;
        at = next_line(at, line, sizeof line);
        strcpy(copy, line);
        const SettingInfo *s = NULL;
        int *list = NULL;
        if (full < sizeof line && split(copy, &key, &was, &note)) {
            for (int i = 0; i < setting_count; i++) if (!strcmp(key, setting_info[i].key)) s = &setting_info[i];
            if (!s) list = binding(key, &is_pad);
        }
        if (s || list) {
            char *end = note + strlen(note);
            if (end > note && end[-1] == '\r') end[-1] = 0;
            write_value(value, sizeof value, s, list, is_pad);
            put_line(&out, key, value, note);
            if (count < NAMES) snprintf(written[count++], sizeof *written, "%s", key);
        } else {                                      /* as it was, however long */
            char *whole = SDL_malloc(full + 2);
            memcpy(whole, start, full); whole[full] = '\n'; whole[full + 1] = 0;
            put(&out, whole);
            SDL_free(whole);
        }
    }
    bool heading = false;
    for (int i = 0; i < setting_count + PLAYERS * 2 * ACT_COUNT; i++) {
        const SettingInfo *s = i < setting_count ? &setting_info[i] : NULL;
        int *list = NULL, b = i - setting_count, player = b / (2 * ACT_COUNT), action = b % ACT_COUNT;
        bool is_pad = b / ACT_COUNT & 1, known = false;
        *comment = 0;
        if (s) {
            snprintf(name, sizeof name, "%s", s->key);
            if (s->names) for (int v = s->low; v <= s->high; v++) { strcat(comment, v == s->low ? " " : ", "); strcat(comment, s->names[v]); }
            else snprintf(comment, sizeof comment, " %d to %d", s->low, s->high);
        } else {
            if ((player && action >= ACT_GAME_COUNT) || !action_exists(action)) continue;
            snprintf(name, sizeof name, "%s%s%s", player ? "p2_" : "", is_pad ? "pad_" : "key_", action_info[action].key);
            snprintf(comment, sizeof comment, " %s", action_info[action].title);
            list = binding(name, &is_pad);
        }
        for (int k = 0; k < count; k++) known |= !strcmp(written[k], name);
        if (known) continue;
        if (!s && !heading && !length) put(&out, "\n# Keys and controller buttons, separated by commas; none = nothing. p2_ is player 2.\n"
                                                 "# Buttons go by position: a is the lower one, b the right, x the left, y the upper.\n");
        heading |= !s;
        write_value(value, sizeof value, s, list, is_pad);
        put_line(&out, name, value, length ? "" : comment);
    }
    free(old);
    bool ok = player_write(path, out.text, out.size);
    SDL_free(out.text);
    return ok;
}
