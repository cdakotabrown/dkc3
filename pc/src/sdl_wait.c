/* Waiting for a picture's time (pace() in sdl_main.c). Which time that is, the console's clock decides, not this file: it only gets there
 * without being late and without keeping a processor busy all the while.
 *
 * A sleep ends late, by how much depends on the system: Windows' Sleep counts in whole milliseconds and overshoots by one or two, more if the
 * computer is busy. So the program sleeps until a little before the time and stays awake for the rest; "a little" is one and a half times the
 * worst a sleep has overslept lately, between 0.5 and 4 ms. Windows 10 (1803) and later have a timer that is exact to a fraction of a
 * millisecond; it is used if it is there (SDL 2 does not use it). */
#include <SDL.h>
#include <stdlib.h>
#include <string.h>
#include "ui_log.h"
#ifdef _WIN32
#include <windows.h>
#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif
#else
#include <errno.h>
#include <time.h>
#endif

static double now(void) { return (double)SDL_GetPerformanceCounter(); }
static const char *how = "not yet";

/* Asleep for about so long; returns how long it meant to sleep (0: too short for this system, not slept). */
static double sleep_ms(double ms) {
#ifdef _WIN32
    static HANDLE timer;
    static int kind;                                  /* 1 the exact timer, 2 Sleep */
    if (!kind) {
        timer = getenv(TEST_("PLAIN_SLEEP")) ? NULL : CreateWaitableTimerExW(NULL, NULL, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
        kind = timer ? 1 : 2;
        how = timer ? "Windows' high-resolution timer" : "Sleep, whole milliseconds";
    }
    if (kind == 1) {
        LARGE_INTEGER due;
        due.QuadPart = -(LONGLONG)(ms * 10000);       /* units of 100 ns, from now */
        if (SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE) && WaitForSingleObject(timer, 1000) == WAIT_OBJECT_0) return ms;
        kind = 2;
        how = "Sleep, whole milliseconds (the high-resolution timer failed)";
    }
    if (ms < 1) return 0;
    SDL_Delay((Uint32)ms);
    return (Uint32)ms;
#else
    struct timespec t = { (time_t)(ms / 1000), (long)((ms - 1000 * (long)(ms / 1000)) * 1e6) };
    how = "nanosleep";
    while (nanosleep(&t, &t) && errno == EINTR) {}
    return ms;
#endif
}
const char *wait_how(void) { if (!strcmp(how, "not yet")) sleep_ms(0.1); return how; }

double work_ms(void) {
#ifdef _WIN32
    FILETIME made, ended, kernel, user;
    if (!GetProcessTimes(GetCurrentProcess(), &made, &ended, &kernel, &user)) return 0;
    return ((double)(((ULONGLONG)kernel.dwHighDateTime << 32) + kernel.dwLowDateTime) + (double)(((ULONGLONG)user.dwHighDateTime << 32) + user.dwLowDateTime)) / 10000;
#else
    return clock() * 1000.0 / CLOCKS_PER_SEC;
#endif
}

static double worst;                                  /* ms a sleep lasted longer than asked, forgotten slowly */
void wait_until(double due) {
    double to_ms = 1000.0 / (double)SDL_GetPerformanceFrequency();
    for (int i = 0; i < 3; i++) {
        double awake = worst * 1.5 + 0.3;
        awake = awake < 0.5 ? 0.5 : awake > 4 ? 4 : awake;
        double begin = now(), left = (due - begin) * to_ms;
        if (left < awake + 0.2) break;
        double asked = sleep_ms(left - awake);
        if (asked <= 0) break;
        double over = (now() - begin) * to_ms - asked;
        tlog_slept(asked, asked + over);
        worst = over > worst ? over : worst * 0.995;  /* half of it is forgotten after two seconds without another */
    }
    tlog_part(T_SLEEP);
    while (now() < due) {}
    tlog_part(T_SPIN);
}

/* When to hand over a picture that is drawn. Without vsync the display takes whatever picture is the newest at its own moments. The drawn picture is
 * ready after the frame's work, and that takes 1 ms in one frame and 5 in the next: handed over at once, the pictures follow each other after 13 to 20 ms
 * instead of 16.6, and whenever the display's moments lie between, it shows one picture twice and never shows the next. So the picture is kept until
 * the frame's beginning plus a fixed while, which is a little more than the work has lately taken (at most half a picture's time) and changes only
 * slowly. The game, its clock and the moment the buttons are read stay as they are; the picture is seen that little while later, evenly.
 * began: when this frame's buttons were read; returns the time to wait for, or `at` = show it now. */
double wait_to_show(double began, double at) {
    static double hold;                               /* ms */
    double to_ms = 1000.0 / (double)SDL_GetPerformanceFrequency(), work = (at - began) * to_ms, most = 500 / (21477270.0 / 357366);
    if (work < 0 || work > 2 * most) return at;       /* not an ordinary frame: the clock was set anew, or the program is behind */
    double wanted = work * 1.15 + 0.3;
    wanted = wanted > most ? most : wanted;
    if (wanted > hold) hold = wanted; else hold -= (hold - wanted) * 0.002;      /* down by half in six seconds */
    double due = began + hold / to_ms;
    return due > at ? due : at;
}

/* The program is some 30 MB of translated code, and a system reads a program from the disk piece by piece when each piece is first run: the first
 * time the game comes to the map, to a new kind of level, to a boss, the frame waits for the disk. (Probably the cause of single stalls early in
 * a session; not shown.) So a thread of low priority reads all of the program once, right after the start, and ends. It only reads. */
#ifdef _WIN32
static int SDLCALL warm(void *unused) {
    (void)unused;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    const char *at = (const char *)GetModuleHandleW(NULL);
    MEMORY_BASIC_INFORMATION m;
    volatile char sum = 0;
    for (const void *first = NULL; VirtualQuery(at, &m, sizeof m) == sizeof m; at = (const char *)m.BaseAddress + m.RegionSize) {
        if (!first) first = m.AllocationBase;
        if (m.AllocationBase != first) break;         /* the end of the program's own image */
        if (m.State != MEM_COMMIT || m.Protect & (PAGE_GUARD | PAGE_NOACCESS) || !(m.Protect & (PAGE_READONLY | PAGE_READWRITE | PAGE_WRITECOPY | PAGE_EXECUTE_READ | PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY))) continue;
        for (size_t i = 0; i < m.RegionSize; i += 4096) sum += ((const volatile char *)m.BaseAddress)[i];
    }
    return sum;
}
#else
extern char __executable_start, etext;                /* the linker's: where the program's code begins and ends */
static int SDLCALL warm(void *unused) {
    (void)unused;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    volatile char sum = 0;
    for (const volatile char *p = &__executable_start; p < (const volatile char *)&etext; p += 4096) sum += *p;
    return sum;
}
#endif
void wait_warm_up(void) {
    SDL_Thread *t = SDL_CreateThread(warm, "warm", NULL);
    if (t) SDL_DetachThread(t);
}
