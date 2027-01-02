/* The timing log: <LOG_FILE>.txt (<game>-log.txt) in the player's folder, for a player who sees pictures missing or coming late. Setting `timing_log` (menu: Game),
 * off at first; the log of the start before is kept as ...-before.txt. Nothing here knows the game: ui_log.h.
 *
 *   - at the start: what the program was told about display, renderer, sound device and settings. No names of persons, devices or folders.
 *   - a line for each picture that was left out, came late or cost much work, with where its time went (the parts of ui_log.h), and for each gap in the sound
 *   - every 300 pictures (5 seconds) a summary: how many pictures of each kind, mean and longest time of each part, how evenly they followed each other
 *
 * It only reads the clock, about a dozen times a picture, and writes into memory; the file is written right before the program waits for the next
 * picture's time, where there is time to spare, and what that costs is a part of its own. While the setting is off, every call is one test of tlog_on.
 * What it cannot see: what the system does with a picture after SDL_RenderPresent. docs/frontend.md, "Timing log". */
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ui_api.h"
#include "settings.h"
#include "profile.h"
#include "cpu.h"
#include "video_wide.h"
#include "ui_log.h"

enum { EVERY = 300, LINES_EACH = 40, FILE_MOST = 4 << 20 };
static const double frame_rate = 21477270.0 / 357366;     /* as in sdl_main.c */
static const double LATE_MS = 1.0, WORK_MS = 10.0;         /* worth a line: the wait ended this much after the picture's time; this much work in one picture */
static const char *const part_name[T_PARTS] = { "game", "after", "rewind", "save", "copy", "sound", "draw", "show", "sleep", "spin", "keys", "log" };

bool tlog_on;
static FILE *file;
static char pending[1 << 16];                           /* lines that wait for a moment to be written */
static size_t pending_n, written;
static unsigned long lines_lost;
static double began, to_ms;                             /* the clock when the log began; ticks to milliseconds */

static double ticks(void) { return (double)SDL_GetPerformanceCounter(); }
static void put(const char *format, ...) {
    va_list a;
    va_start(a, format);
    int n = vsnprintf(pending + pending_n, sizeof pending - pending_n, format, a);
    va_end(a);
    if (n < 0 || (size_t)n >= sizeof pending - pending_n) { pending[pending_n] = 0; lines_lost++; return; }
    pending_n += (size_t)n;
}

/* ---- this picture, and the pictures since the last summary ---- */
static struct {
    double part[T_PARTS];
    double late;                                        /* ms after its time that the wait ended; below 0: no wait was needed to be measured */
    bool logic, shown, left_out, anew, forgotten;
} now;
static struct {
    unsigned long pictures, shown, left_out, late, anew, long_work, no_logic, gaps, lines, more;
    double sum[T_PARTS], most[T_PARTS], work_sum, work_most;
    double between_sum, between_least, between_most;    /* from one picture handed over to the next */
    unsigned long between_n;
    double sleep_over, late_most;
    unsigned long over[3];                              /* pictures whose work was more than an eighth, a quarter, half of a picture's time */
    unsigned long seen[5];                              /* by an imagined display: never, once, twice, three times, longer */
    double time;                                        /* ticks, all parts of all these pictures */
    int sound_waiting, sound_target;
} all;
static double mark, shown_at, shown_before;             /* shown_before: 0 = not known */
static int sound_rate, sound_block, sound_target;
/* What cannot be seen from here is what the display makes of the pictures. This much can be worked out: a display that shows so many pictures a second
 * and takes the newest one each time (a window on a desktop that is put together for each of the display's pictures) shows a picture once if they come evenly and
 * at its own rate. If two come within one of its pictures, the first is never seen. Its rate is what SDL says, or the test variable DISPLAY_HZ. */
static double display_hz;
static double display_slot;                             /* of the picture before; below 0 = not known */
static void display_takes(void) {
    if (display_hz <= 0) return;
    double slot = floor((shown_at - began) * to_ms / 1000 * display_hz);
    if (display_slot >= 0) { double d = slot - display_slot; all.seen[d > 4 ? 4 : d < 0 ? 0 : (int)d]++; }
    display_slot = slot;
}
static char situation_told[1200];

void tlog_part_(int part) { double t = ticks(); now.part[part] += t - mark; mark = t; }
void tlog_logic(void) { if (!tlog_on) return; tlog_part_(T_GAME); now.logic = true; }
void tlog_vblank(void) { if (tlog_on) tlog_part_(now.logic ? T_AFTER : T_GAME); }
void tlog_shown(bool left_out) {
    if (!tlog_on) return;
    tlog_part_(T_SHOW);
    if (left_out) now.left_out = true; else { now.shown = true; shown_at = mark; }
}
void tlog_slept(double asked_ms, double took_ms) { if (tlog_on && took_ms - asked_ms > all.sleep_over) all.sleep_over = took_ms - asked_ms; }
void tlog_waited(double late_ms, bool much_too_late) { if (tlog_on) { now.late = late_ms; now.anew = much_too_late; } }
void tlog_forget(void) {
    if (!tlog_on) return;
    memset(&now, 0, sizeof now);
    now.forgotten = true;
    shown_before = 0;
    display_slot = -1;
    mark = ticks();
}
void tlog_sound_device(int rate, int block, int target) { sound_rate = rate; sound_block = block; sound_target = target; }
void tlog_sound_level(int waiting, int target) { all.sound_waiting = waiting; all.sound_target = target; }

const char *(*tlog_place)(void);
static const char *where(void) { return tlog_place ? tlog_place() : ""; }
static void put_parts(const double *part) {
    for (int p = 0; p < T_PARTS; p++) put(" %s %.2f", part_name[p], part[p] * to_ms);
}
void tlog_sound_gap(double since_ms, double work_ms, int waiting, int target) {
    if (!tlog_on) return;
    all.gaps++;
    if (all.lines++ < LINES_EACH)
        put("%9.3f s  gap in the sound: %.0f ms since the last piece, of which the program worked %.0f ms; %d of %d waiting from now on\n", (ticks() - began) * to_ms / 1000, since_ms, work_ms, waiting, target);
    else all.more++;
}

/* ---- what the program was told about the computer; nothing that names a person, a device or a folder ---- */
static const char *const scalings[] = { "sharp", "whole steps", "smooth", "scanlines", "CRT" }, *const delays[] = { "low", "normal", "safe" };
static void situation(char *to, size_t size) {          /* what can change while the program runs */
    SDL_DisplayMode mode = { 0 }, desk = { 0 };
    SDL_RendererInfo r = { 0 };
    int display = window ? SDL_GetWindowDisplayIndex(window) : -1, w = 0, h = 0, ow = 0, oh = 0;
    if (display >= 0) { SDL_GetCurrentDisplayMode(display, &mode); SDL_GetDesktopDisplayMode(display, &desk); }
    display_hz = getenv(TEST_("DISPLAY_HZ")) ? atof(getenv(TEST_("DISPLAY_HZ"))) : mode.refresh_rate;
    if (window) SDL_GetWindowSize(window, &w, &h);
    if (renderer) { SDL_GetRendererInfo(renderer, &r); SDL_GetRendererOutputSize(renderer, &ow, &oh); }
    Uint32 flags = window ? SDL_GetWindowFlags(window) : 0;
    int n = snprintf(to, size, "  display %d of %d: %d x %d at %d Hz (desktop %d x %d at %d Hz)", display + 1, SDL_GetNumVideoDisplays(), mode.w, mode.h, mode.refresh_rate, desk.w, desk.h, desk.refresh_rate);
    for (int i = 0; i < SDL_GetNumVideoDisplays() && i < 6 && n < (int)size; i++) {
        SDL_DisplayMode other;
        if (i != display && !SDL_GetCurrentDisplayMode(i, &other)) n += snprintf(to + n, size - (size_t)n, "; display %d: %d x %d at %d Hz", i + 1, other.w, other.h, other.refresh_rate);
    }
    if (n < (int)size)
        n += snprintf(to + n, size - (size_t)n, "\n  window %d x %d, drawn %d x %d, %s; video %s, renderer %s (%s, vsync %s); setting vsync %s, scaling %s, pixels %s\n", w, h, ow, oh,
                      flags & SDL_WINDOW_FULLSCREEN_DESKTOP ? "fullscreen" : flags & SDL_WINDOW_MAXIMIZED ? "maximized" : "a window", SDL_GetCurrentVideoDriver(),
                      r.name ? r.name : "none", r.flags & SDL_RENDERER_ACCELERATED ? "graphics card" : "software", r.flags & SDL_RENDERER_PRESENTVSYNC ? "on" : "off",
                      settings.vsync ? "on" : "off", scalings[settings.scaling], settings.square_pixels ? "square" : "4:3");
    if (n < (int)size) n += snprintf(to + n, size - (size_t)n, "  display rate in fullscreen: %s\n", settings.fullscreen_rate ? "fit for the game" : "as the desktop");
    if (n < (int)size)
        n += snprintf(to + n, size - (size_t)n, "  sound %s, %d Hz, blocks of %d, %d waiting wanted, delay %s; volume %d, music %d, effects %d\n", SDL_GetCurrentAudioDriver() ? SDL_GetCurrentAudioDriver() : "none",
                      sound_rate, sound_block, sound_target, delays[settings.latency], settings.volume, settings.music_volume, settings.effects_volume);
    if (n < (int)size)
        n += snprintf(to + n, size - (size_t)n, "  frame pacing: %s; vsync asked of the renderer: %s; steady pictures %s. %s\n", settings.frame_pacing ? "match the display" : "the console's clock",
                      settings.vsync || pace_wants_vsync() ? "yes" : "no", settings.steady_pictures ? "on" : "off", pace_status());
    if (n < (int)size)
        snprintf(to + n, size - (size_t)n, "  wide view %s (%d more at each side), less button delay %s, rewind %s, no sprite limit %s, save by itself %s, rumble %s, fast forward %d times, pause in the background %s\n",
                 settings.wide_view ? "16:9" : "4:3", wide_extra, settings.less_delay && !profile_parity ? "on" : "off", settings.rewind ? "on" : "off", settings.all_sprites ? "on" : "off",
                 settings.autosave ? "on" : "off", settings.rumble ? "on" : "off", settings.fast_speed, settings.pause_unfocused ? "on" : "off");
}
static void tell_situation(void) {
    char is[sizeof situation_told];
    situation(is, sizeof is);
    if (!strcmp(is, situation_told)) return;
    put("%9.3f s  %s:\n%s", (ticks() - began) * to_ms / 1000, *situation_told ? "this has changed" : "display, window, sound, settings", is);
    strcpy(situation_told, is);
}
static void facts(void) {
    SDL_version made, is;
    char when[40] = "";
    time_t t = time(NULL);
    struct tm *local = localtime(&t);
    int percent = -1, seconds;
    SDL_PowerState power = SDL_GetPowerInfo(&seconds, &percent);
    SDL_VERSION(&made);
    SDL_GetVersion(&is);
    if (local) strftime(when, sizeof when, "%Y-%m-%d %H:%M", local);
    put(LOG_PROGRAM ", timing log, begun %s. Times are milliseconds unless they say otherwise; a picture has %.3f (%.4f a second).\n", when, 1000 / frame_rate, frame_rate);
    put("program: built %s %s for %s, SDL %d.%d.%d (written for %d.%d.%d), timing %s%s%s\n", __DATE__, __TIME__, SDL_GetPlatform(), is.major, is.minor, is.patch, made.major, made.minor, made.patch,
        sw[SW_CYCLE_TIMING] ? "of the console" : "enhanced (for developers)", native_mode ? ", readable C" : "", profile_parity ? ", parity" : "");
    put("computer: %d processors, %d MiB of memory, %s\n", SDL_GetCPUCount(), SDL_GetSystemRAM(),
        power == SDL_POWERSTATE_ON_BATTERY ? "on battery" : power == SDL_POWERSTATE_NO_BATTERY ? "no battery" : power == SDL_POWERSTATE_UNKNOWN ? "power unknown" : "plugged in");
    double sum = 0, most = 0;                           /* how exact is a sleep here? */
    for (int i = 0; i < 8; i++) {
        double t0 = ticks();
        SDL_Delay(1);
        double took = (ticks() - t0) * to_ms;
        sum += took;
        if (took > most) most = took;
    }
    put("clock: %.0f ticks a second; SDL_Delay(1) lasted %.2f on average, %.2f at most (8 tries); the program waits with: %s\n", (double)SDL_GetPerformanceFrequency(), sum / 8, most, wait_how());
    put("parts of a picture's time: game = uploads, logic, sound chip and the lines drawn meanwhile; after = from the end of the logic to the end of the picture (with less button delay: the\n"
        "  copy and its picture); rewind = its history; save = saving by itself, battery memory; copy = taking the picture; sound = to the device; draw = texture and enlarging;\n"
        "  show = handing it to the display (with vsync: waiting for it); sleep, spin = waiting for the picture's time; keys = events and controllers; log = this file.\n"
        "a line is written for a picture that was left out, whose wait ended more than %.1f after its time, that followed the one before after more than %.1f, or that cost more than %.0f of work.\n",
        LATE_MS, 1450 / frame_rate, WORK_MS);
}

/* ---- the file ---- */
void tlog_write(void) {
    if (!tlog_on || !pending_n) return;
    if (file) { fwrite(pending, 1, pending_n, file); fflush(file); }
    written += pending_n;
    pending_n = 0;
    tlog_part_(T_LOG);
    if (written > FILE_MOST) {                            /* hours of bad pictures: enough is known */
        if (file) { fputs("The log is long enough; it ends here.\n", file); fclose(file); }
        file = NULL;
        tlog_on = false;
    }
}
static void summary(void) {
    double seconds = all.time * to_ms / 1000, n = all.pictures ? (double)all.pictures : 1;
    put("%9.3f s  %lu pictures in %.3f s (%.4f a second): shown %lu, left out %lu, late %lu, clock begun anew %lu, more than %.0f of work %lu, without an end of the logic %lu "
        "(the game lags or loads, as on the console); sound gaps %lu, %d of %d waiting\n", (mark - began) * to_ms / 1000, all.pictures, seconds, seconds > 0 ? all.pictures / seconds : 0,
        all.shown, all.left_out, all.late, all.anew, WORK_MS, all.long_work, all.no_logic, all.gaps, all.sound_waiting, all.sound_target);
    put("             mean/longest:");
    for (int p = 0; p < T_PARTS; p++) put(" %s %.2f/%.2f", part_name[p], all.sum[p] * to_ms / n, all.most[p] * to_ms);
    put("; work %.2f/%.2f, more than %.1f in %lu pictures, than %.1f in %lu, than %.1f in %lu\n", all.work_sum * to_ms / n, all.work_most * to_ms,
        125 / frame_rate, all.over[0], 250 / frame_rate, all.over[1], 500 / frame_rate, all.over[2]);
    put("             from one picture shown to the next: mean %.3f, shortest %.2f, longest %.2f (%lu); a sleep lasted up to %.2f longer than asked; the wait ended up to %.2f after the picture's time\n",
        all.between_n ? all.between_sum * to_ms / all.between_n : 0, all.between_least * to_ms, all.between_most * to_ms, all.between_n, all.sleep_over, all.late_most);
    if (display_hz > 0 && all.seen[0] + all.seen[1] + all.seen[2] + all.seen[3] + all.seen[4])
        put("             worked out, not seen: a display with %.2f pictures a second that takes the newest one each time would have shown %lu of these never, %lu once, %lu twice, %lu three times, %lu longer\n",
            display_hz, all.seen[0], all.seen[1], all.seen[2], all.seen[3], all.seen[4]);
    if (all.more) put("             %lu more lines like the ones above were not written\n", all.more);
    if (lines_lost) put("             %lu lines were lost: too many at once\n", lines_lost);
    lines_lost = 0;
    memset(&all, 0, sizeof all);
    tell_situation();
}
void tlog_picture(unsigned long picture, unsigned long frame, bool vsync) {
    if (!tlog_on) return;
    if (now.forgotten) { memset(&now, 0, sizeof now); mark = ticks(); return; }
    tlog_part_(T_KEYS);
    double work = 0, between = now.shown && shown_before ? shown_at - shown_before : 0;
    for (int p = 0; p < T_PARTS; p++) {
        if (p != T_SLEEP && p != T_SPIN && !(p == T_SHOW && vsync)) work += now.part[p];
        all.sum[p] += now.part[p];
        all.time += now.part[p];
        if (now.part[p] > all.most[p]) all.most[p] = now.part[p];
    }
    all.pictures++;
    all.work_sum += work;
    if (work > all.work_most) all.work_most = work;
    for (int i = 0; i < 3; i++) all.over[i] += work * to_ms > (125 << i) / frame_rate;      /* a computer 8, 4, 2 times as slow would be late with these */
    if (between > 0) {
        all.between_sum += between; all.between_n++;
        if (between > all.between_most) all.between_most = between;
        if (all.between_least == 0 || between < all.between_least) all.between_least = between;
    }
    if (now.late > all.late_most) all.late_most = now.late;
    bool late = !vsync && now.late > LATE_MS, far = between * to_ms > 1450 / frame_rate, much = work * to_ms > WORK_MS;
    all.shown += now.shown; all.left_out += now.left_out; all.anew += now.anew; all.long_work += much; all.no_logic += !now.logic;
    all.late += late || far;
    if (now.left_out || late || far || much || now.anew) {
        if (all.lines++ < LINES_EACH) {
            put("%9.3f s  picture %lu  frame %lu ", (mark - began) * to_ms / 1000, picture, frame);
            if (now.left_out) put(" left out: the display was not ready for it;");
            if (now.anew) put(" much too late: the clock begins anew;");
            if (late) put(" late: the wait ended %.2f after its time;", now.late);
            if (far) put(" %.2f after the picture before;", between * to_ms);
            if (much) put(" %.2f of work;", work * to_ms);
            put_parts(now.part);
            put("%s; %s\n", now.logic ? "" : "; no end of the logic", where());
        } else all.more++;
    }
    if (now.shown) { shown_before = shown_at; if (!vsync) display_takes(); }
    memset(&now, 0, sizeof now);
    if (all.pictures >= EVERY) summary();
}

void tlog_set(bool on) {
    if (on == tlog_on) return;
    if (!on) {
        if (all.pictures) summary();
        put("%9.3f s  the log ends\n", (ticks() - began) * to_ms / 1000);
        if (file) { fwrite(pending, 1, pending_n, file); fclose(file); }
        file = NULL;
        pending_n = 0;
        tlog_on = false;
        return;
    }
    char path[1200], before[1200];
    snprintf(path, sizeof path, "%s", player_path(LOG_FILE ".txt"));
    snprintf(before, sizeof before, "%s", player_path(LOG_FILE "-before.txt"));
    if (file_exists(path)) file_rename(path, before);
    file = file_open(path, "wb");
    if (!file) { say("The timing log cannot be written: " LOG_FILE ".txt is not writable"); return; }
    to_ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
    began = mark = ticks();
    pending_n = written = 0;
    lines_lost = 0;
    memset(&now, 0, sizeof now);
    memset(&all, 0, sizeof all);
    now.forgotten = true;
    shown_before = 0;
    display_slot = -1;
    *situation_told = 0;
    tlog_on = true;
    facts();
    tell_situation();
    mark = ticks();
    fwrite(pending, 1, pending_n, file);                /* at once: a program that is killed leaves at least this */
    fflush(file);
    written = pending_n;
    pending_n = 0;
}
