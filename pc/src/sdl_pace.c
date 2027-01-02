/* Frame pacing "Match the display" (setting frame_pacing = display; docs/frontend.md, docs/DECISIONS.md): one frame of the game for each picture of the
 * display, or for each 2, 3 or 4 of a display of about 120, 180 or 240 Hz. Then no picture is left out or shown twice. The game runs at the display's pace
 * instead of the console's (a display of 60.00 Hz: 0.16 % slower), and the sound is made at that pace (sdl_main.c, sound_take). The game's logic and
 * memory are the same frame by frame; only when a frame happens is different. Never with --parity.
 *
 * Nothing here trusts what the system says about the display, because SDL only tells whole numbers (59.94 Hz is "59" or "60") and some systems do not wait
 * for the display although they are asked to:
 *   measuring   vsync is switched on and the console's clock still sets the pace. From 120 pictures handed over: how long is one picture of the display?
 *   display     it fits: the display's rate, divided by 1 to 4, is within 1 % of the console's 60.0988. Then the program no longer waits for its clock; handing
 *               over the picture waits for the display. Each wait is looked at: if the display lets pictures through at once, the clock keeps the pace for that
 *               frame, and when that or missed pictures become frequent, the console's clock takes over again
 *   original    it does not fit (144 or 165 Hz, 75 Hz, 50 Hz), or the rate is not known, or vsync does not wait: the console's clock, as with the setting off
 * 1 %: every mode called 60, 120 or 240 Hz is well inside (59.94 Hz is 0.26 % off), and nothing else in use is anywhere near (72 Hz: 20 %, 165/3: 8 %).
 * Up to there the game's speed changes by 0.6 seconds a minute and the sound's pitch by a sixth of a semitone at most. */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui_api.h"
#include "settings.h"
#include "profile.h"
#include "ui_log.h"

enum { MEASURING, DISPLAY, ORIGINAL };
enum { SAMPLES = 120 };
static const double console_rate = 21477270.0 / 357366, LIMIT = 0.01;
static int state = MEASURING, times = 1, tries;
static bool allowed;
static double each;                                   /* one picture of the display, in ticks of the clock */
static double speed = 1, speed_now = 1;               /* the game's against the console's */
static double before;                                 /* when the picture before was handed over; 0 = not known */
static double sample[SAMPLES], waited;
static int samples, early, missed, seen, rest;        /* rest: pictures to let pass before measuring again */
static int display_now = -2, rate_now, looks;
static char status[240] = "The console's clock sets the pace.";

static double second(void) { return (double)SDL_GetPerformanceFrequency(); }
static bool wanted(void) { return allowed && settings.frame_pacing && !profile_parity; }
bool pace_wants_vsync(void) { return wanted() && state != ORIGINAL; }
bool pace_by_display(void) { return wanted() && state == DISPLAY; }
const char *pace_status(void) {
    if (profile_parity || !settings.frame_pacing) return "The console's clock sets the pace: 60.0988 pictures a second.";
    return status;
}
double pace_speed(void) {                             /* for the sound: no steps, a second from one pace to the other */
    speed_now += ((pace_by_display() ? speed : 1) - speed_now) * 0.05;
    return speed_now;
}
static double told_rate(void) {                       /* what the system says, a whole number; 0 = nothing */
    SDL_DisplayMode mode;
    if (getenv(TEST_("DISPLAY_HZ"))) return floor(atof(getenv(TEST_("DISPLAY_HZ"))));
    return display_now >= 0 && !SDL_GetCurrentDisplayMode(display_now, &mode) ? mode.refresh_rate : 0;
}
static void measure_again(void) { state = MEASURING; samples = early = missed = seen = 0; before = waited = 0; }
static void original(int wait, const char *format, ...) {
    va_list a;
    char why[160];
    va_start(a, format);
    vsnprintf(why, sizeof why, format, a);
    va_end(a);
    snprintf(status, sizeof status, "The console's clock sets the pace: %s.", why);
    state = ORIGINAL;
    rest = wait;
    before = 0;
}
void pace_idle(void) { before = 0; }                  /* the program stands still on purpose (in the background): the next hand-over is no measurement */
void pace_reset(void) { tries = 0; rest = 0; measure_again(); snprintf(status, sizeof status, "Looking at the display's pace..."); }

/* Now and then: is the window still on the same display in the same mode? */
void pace_look(bool may) {
    allowed = may;
    if (looks++ % 64 || !window) return;
    int display = SDL_GetWindowDisplayIndex(window);
    SDL_DisplayMode mode = { 0 };
    if (display >= 0) SDL_GetCurrentDisplayMode(display, &mode);
    if (display != display_now || mode.refresh_rate != rate_now) { display_now = display; rate_now = mode.refresh_rate; pace_reset(); }
    else if (state == ORIGINAL && rest > 0 && (rest -= 64) <= 0 && tries < 4) measure_again();       /* it may have been a passing trouble */
}

static void measured(void) {
    double told = told_rate(), guess = second() / told, sum = 0, n = 0, mean_wait = waited / SAMPLES;
    int odd = 0;
    samples = 0;
    waited = 0;
    /* With the console's clock setting the pace, handing over to a display that makes the program wait takes a good part of one of its pictures on
     * average. If it takes next to nothing, nobody waits for the display, whatever was asked for */
    if (mean_wait < 0.15 * guess) { tries++; original(1800, "vsync does not wait for the display here"); return; }
    for (int i = 0; i < SAMPLES; i++) {
        double pictures = floor(sample[i] / guess + 0.5);
        if (pictures < 1) { odd++; continue; }
        sum += sample[i]; n += pictures;
    }
    if (odd > SAMPLES / 10 || n < 1) { tries++; original(1800, "vsync does not wait for the display here"); return; }
    double one = sum / n, rate = second() / one;
    for (int i = 0; i < SAMPLES; i++) {
        double pictures = floor(sample[i] / one + 0.5);
        if (pictures < 1 || fabs(sample[i] - pictures * one) > 0.2 * one) odd++;
    }
    if (odd > SAMPLES / 10) { tries++; original(1800, "the display's pictures do not come evenly (measured about %.1f a second)", rate); return; }
    int k = (int)floor(rate / console_rate + 0.5);
    if (k < 1 || k > 4 || fabs(rate / k - console_rate) > LIMIT * console_rate) {
        original(0, "the display shows %.2f pictures a second, which is no 1, 2, 3 or 4 times the game's 60.1", rate);
        return;
    }
    state = DISPLAY; times = k; each = one; speed = rate / k / console_rate;
    early = missed = seen = 0;
    snprintf(status, sizeof status, "The display sets the pace: %.3f pictures a second, %s. The game runs %.2f %% %s than on the console.", rate,
             k == 1 ? "one for each frame" : k == 2 ? "two for each frame" : k == 3 ? "three for each frame" : "four for each frame", fabs(speed - 1) * 100, speed < 1 ? "slower" : "faster");
}

/* Before a picture is handed over: the time to wait for first. With 2 or 4 pictures of the display for each frame, the hand-over must begin in the last of them */
double pace_gate(double at) {
    if (state != DISPLAY || times < 2 || !before) return at;
    double due = before + (times - 0.9) * each;
    return due > at ? due : at;
}
/* A picture has been handed over with vsync on, at `at`. Returns `at`, or a later time until which the caller must still wait: the display did not hold it back */
double pace_shown(double at, double took) {
    if (!wanted() || state == ORIGINAL) { before = 0; return at; }
    double since = before ? at - before : 0;
    if (!before || since > 0.25 * second()) { before = at; return at; }      /* the first one, or after a pause */
    if (state == MEASURING) {
        before = at;
        if (told_rate() <= 0) { original(0, "the system does not tell the display's rate"); return at; }
        sample[samples++] = since;
        waited += took;
        if (samples == SAMPLES) measured();
        return at;
    }
    double whole = times * each, due = at;
    if (since < 0.6 * whole) { early++; due = before + whole; }             /* let through at once: the clock keeps this frame's time */
    else if (since > 1.5 * whole) missed++;
    else each += (since / times - each) * 0.01;                             /* the rate, ever more exactly */
    before = due;
    if (++seen >= SAMPLES) {
        double rate = second() / each;
        speed = rate / times / console_rate;
        if (early > SAMPLES / 20) { tries++; original(600, "the display stopped holding the pictures back (%d of %d came through at once)", early, seen); }
        else if (missed > SAMPLES / 4) { tries++; original(600, "%d of %d pictures missed the display's turn", missed, seen); }
        else if (fabs(speed - 1) > LIMIT * 1.2) measure_again();
        else tries = 0;                                                     /* two good seconds: earlier trouble is forgotten */
        early = missed = seen = 0;
    }
    return due;
}

/* Setting fullscreen_rate = game: a display of 144 or 165 Hz often has a mode of 120 or 60 Hz, too, and with that one the display can set the pace. Which of the
 * display's modes to use in fullscreen: the desktop's size, and the highest rate that is about 1, 2, 3 or 4 times the game's and not above the desktop's.
 * "About": the system tells whole numbers, 59 for 59.94, so 2 % here; whether it really fits is measured afterwards (above). False: stay with the desktop's mode,
 * because it fits already or the display has nothing better. <GAME>_DISPLAY_MODES="165 144 120 60", for tests: the rates of a pretended display, the first is the desktop's. */
static bool fits_about(int rate) {
    int k = (int)floor(rate / console_rate + 0.5);
    return rate > 0 && k >= 1 && k <= 4 && fabs(rate / k - console_rate) <= 0.02 * console_rate;
}
bool pace_fullscreen_mode(int display, SDL_DisplayMode *use) {
    SDL_DisplayMode desk, mode;
    const char *pretended = getenv(TEST_("DISPLAY_MODES"));
    int best = 0;
    if (pretended) {
        char *at;
        int first = (int)strtol(pretended, &at, 10);
        if (fits_about(first)) return false;
        for (int rate; (rate = (int)strtol(at, &at, 10)) > 0; ) if (fits_about(rate) && rate <= first && rate > best) best = rate;
        memset(use, 0, sizeof *use);
        use->refresh_rate = best;
        return best > 0;
    }
    if (display < 0 || SDL_GetDesktopDisplayMode(display, &desk) || fits_about(desk.refresh_rate)) return false;
    for (int i = 0; i < SDL_GetNumDisplayModes(display); i++) {
        if (SDL_GetDisplayMode(display, i, &mode) || mode.w != desk.w || mode.h != desk.h || !fits_about(mode.refresh_rate) || mode.refresh_rate > desk.refresh_rate) continue;
        if (mode.refresh_rate > best || (mode.refresh_rate == best && mode.format == desk.format)) { best = mode.refresh_rate; *use = mode; }
    }
    return best > 0;
}
