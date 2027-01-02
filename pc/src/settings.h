/* The player's settings and the ini file (GAME_FILE.ini). One table (setting_info) describes every plain setting: the file and the menu both use it.
 * After umihara-kawase/pc/settings.h (same author). */
#ifndef SETTINGS_H
#define SETTINGS_H
#include <stdbool.h>
#include "game_port.h"
#include <stddef.h>

enum Action {
    ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_B, ACT_Y, ACT_A, ACT_X, ACT_L, ACT_R, ACT_START, ACT_SELECT, ACT_GAME_COUNT,
    ACT_REWIND = ACT_GAME_COUNT, ACT_QUICK_SAVE, ACT_QUICK_LOAD, ACT_FREEZE, ACT_ADVANCE, ACT_SCREENSHOT, ACT_FAST, ACT_RETRY, ACT_FULLSCREEN, ACT_RESET, ACT_HELP, ACT_MENU, ACT_COUNT,      /* from ACT_REWIND on only player 1's bindings count */
};
enum { PLAYERS = 2, KEYS = 3, PAD_INPUTS = 2 };

enum { SCALE_SHARP, SCALE_INTEGER, SCALE_SMOOTH, SCALE_SCANLINES, SCALE_CRT };
enum { PLACE_NONE = -100000 };
enum { LATENCY_LOW, LATENCY_NORMAL, LATENCY_SAFE };

struct Settings {
    int window_width, window_height;                  /* 0 = choose by the size of the screen */
    int window_x, window_y, maximized;                /* PLACE_NONE = in the middle of the first screen */
    int fast_speed, rumble, music_volume, effects_volume, all_sprites;
    int autosave, stopped;                            /* stopped: the program was closed in the middle of a game: offer to go on */
    int fullscreen, vsync, scaling, square_pixels, wide_view;
    int volume, latency;
    int less_delay, rewind, pause_unfocused, stick, dead_zone, swap_pads;
    int timing_log;                                   /* ui_log.h */
    int fullscreen_rate;                              /* 0 the desktop's, 1 a mode of the display that fits the game, if it has one */
    int frame_pacing;                                 /* sdl_pace.c: 0 the console's clock, 1 the display where it fits */
    int steady_pictures;                              /* sdl_wait.c, wait_to_show; only in the file, for trying the other way */
    int zoom_follows;                                 /* "zoomed out": 0 the scale goes by the kind of level, 1 also by the room the camera is in, slowly; only in the file */
    int room_end;                                     /* the wide view where a room ends: 0 the console's picture stays in the middle, black beyond; 1 the view stops at the room; only in the file */
    int key[PLAYERS][ACT_COUNT][KEYS];                /* SDL scancodes, 0 = none */
    int pad[PLAYERS][ACT_COUNT][PAD_INPUTS];          /* see PAD_BUTTON, 0 = none */
};
extern struct Settings settings;

/* a pad's button or half an axis as one number */
#define PAD_BUTTON(button)      (1 + (button))
#define PAD_AXIS(axis, high)    (100 + 2 * (axis) + (high))

typedef struct {
    const char *key;                                  /* in the file */
    int *value;
    int normal, low, high, step;
    const char *const *names;                         /* for the file, one per value from 0; NULL = a number */
    const char *const *labels;                        /* for the menu */
    const char *unit, *title, *help;                  /* menu: after a number, name, one or two sentences */
} SettingInfo;
extern const SettingInfo setting_info[];
extern const int setting_count;
const SettingInfo *setting_find(const int *value);

typedef struct { const char *key, *title; } ActionInfo;       /* key_<key> and pad_<key> in the file, p2_... for player 2 */
extern const ActionInfo action_info[ACT_COUNT];
#define action_exists(a) ((a) != ACT_RETRY || GAME_RETRY)       /* else: no key, no line in the file or the menu */

void settings_defaults(void);
void bindings_defaults(int player);
bool settings_load(const char *path);                 /* false: there was something wrong, see settings_problem; the rest counts */
bool settings_save(const char *path);                 /* keeps comments and lines it does not know */
extern char settings_problem[256];

const char *key_name(int scancode);
const char *pad_input_name(int input);                /* as in the file: a, b, dpup, -lefty, righttrigger... */
#endif
