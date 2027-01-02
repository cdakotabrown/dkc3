/* The timing log, for a player who sees pictures missing or coming late: <game>-log.txt in the player's folder (pc/src/sdl_log.c, docs/frontend.md).
 * Setting `timing_log` (menu: Game), off at first. While it is off, each of these is one test of `tlog_on`. Nothing here changes what the game does
 * or when: it only reads the clock. The waiting itself is sdl_wait.c. */
#ifndef UI_LOG_H
#define UI_LOG_H
#include <SDL.h>
#include <stdbool.h>

/* The three files know nothing of the game but these (a sister project changes them and nothing else) */
#define LOG_PROGRAM "Donkey Kong Country 2"
#include "game_port.h"
#define LOG_FILE    GAME_FILE "-log"                          /* .txt, and -before.txt */
#define TEST_(name) GAME_ENV(name)                        /* environment variables for tests */
extern const char *(*tlog_place)(void);                 /* where the game is, a few words for a line of the log; set by the window program, may stay NULL */

/* Where a picture's time goes. One stopwatch runs all the time; tlog_part(p) gives what has passed since the last call to part p. */
enum {
    T_GAME,                 /* the blank's uploads, the frame's logic, the sound chip, and the lines of the picture that are sent meanwhile */
    T_AFTER,                /* from the end of the logic to the end of the picture: the other lines; with "less button delay" the copy and its picture */
    T_REWIND,               /* the history for rewinding */
    T_SAVE,                 /* saving by itself, battery memory, rumble */
    T_COPY,                 /* taking the finished picture, the wide view's too */
    T_SOUND,                /* the sound to the device's rate and into its queue */
    T_DRAW,                 /* texture, enlarging, the look of a TV */
    T_SHOW,                 /* SDL_RenderPresent; with vsync that is the wait for the display */
    T_SLEEP, T_SPIN,        /* waiting for the picture's time: asleep, and the last bit awake */
    T_KEYS,                 /* events, keys, controllers */
    T_LOG,                  /* writing this file */
    T_PARTS
};
extern bool tlog_on;
void tlog_set(bool on);                                 /* begins or ends the file */
void tlog_part_(int part);
#define tlog_part(part) do { if (tlog_on) tlog_part_(part); } while (0)
void tlog_logic(void);                                  /* a frame's logic is over (not in the copy of "less button delay") */
void tlog_vblank(void);                                 /* a picture is complete */
void tlog_shown(bool left_out);                         /* it has been handed to the display, or left out because the display is too slow */
void tlog_write(void);                                  /* a moment with time to spare: what was noted goes into the file */
void tlog_slept(double asked_ms, double took_ms);
void tlog_waited(double late_ms, bool much_too_late);   /* the picture's time has come; much_too_late: the clock was begun anew */
void tlog_picture(unsigned long picture, unsigned long frame, bool vsync);      /* the last call for each picture: is it worth a line? */
void tlog_forget(void);                                 /* menu, standing still, rewinding, a state loaded, fast forward: this picture's times mean nothing */
void tlog_sound_device(int rate, int block, int target);
void tlog_sound_gap(double since_ms, double work_ms, int waiting, int target);
void tlog_sound_level(int waiting, int target);

/* sdl_pace.c: the setting "Frame pacing" */
void pace_look(bool may);                               /* once for each picture; may: this is no test that runs without a clock */
void pace_reset(void);                                  /* the setting, the window or the display has changed: measure again */
void pace_idle(void);                                   /* the program is about to stand still on purpose: do not take that for the display's doing */
bool pace_wants_vsync(void);                            /* whatever the setting "vsync" says */
bool pace_by_display(void);                             /* the display sets the pace now, not the console's clock */
double pace_gate(double at);                            /* before handing a picture over: the time to wait for, or `at` */
double pace_shown(double at, double took);              /* after handing it over with vsync, which took so long: `at`, or the time to wait for still */
double pace_speed(void);                                /* the game's pace against the console's, for the sound; changes smoothly */
bool pace_fullscreen_mode(int display, SDL_DisplayMode *use);      /* setting fullscreen_rate: the mode to switch that display to; false = none, stay as it is */
const char *pace_status(void);                          /* a sentence for the menu and the log */

/* sdl_wait.c */
void wait_until(double due);                            /* due: in ticks of SDL_GetPerformanceCounter */
double wait_to_show(double began, double at);           /* when to hand over a picture that is drawn at `at`, in a frame whose buttons were read at `began` */
void wait_warm_up(void);                                /* once, at the start: reads the program into memory in a thread, so that no frame waits for the disk */
double work_ms(void);                                   /* processor time this program has used, all its threads; clock() is that on Linux and is not on Windows */
const char *wait_how(void);                             /* for the log: how this system is asked to sleep */
#endif
