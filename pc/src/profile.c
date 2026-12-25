/* The timing model and its switches: see profile.h. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "profile.h"

const Switch switches[SW_COUNT] = {
    [SW_CYCLE_TIMING] = {"CYCLE_TIMING", 1, 0, "CPU cycles drive the frame: NMIs in the middle of the logic, lag, real load times"},
};
int sw[SW_COUNT];

void profile_init(int *argc, char **argv, int enhanced)
{
    const char *p = getenv("DKC3_PROFILE");
    int out = 1;
    for (int i = 1; i < *argc; i++) {
        if (!strcmp(argv[i], "--parity") || !strcmp(argv[i], "--enhanced")) p = argv[i] + 2;
        else argv[out++] = argv[i];
    }
    *argc = out;
    argv[out] = NULL;
    if (p && !strcmp(p, "enhanced")) enhanced = 1;
    else if (p && !strcmp(p, "parity")) enhanced = 0;
    else if (p && *p) fprintf(stderr, "unknown profile '%s'\n", p);
    for (int i = 0; i < SW_COUNT; i++) {
        const char *v = getenv(switches[i].name);
        sw[i] = v && *v ? v[0] != '0' : enhanced ? switches[i].enhanced : switches[i].parity;
    }
}
