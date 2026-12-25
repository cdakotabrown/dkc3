/* What the game asks of the picture chip, for docs/runtime.md ("What the game asks of the picture chip"). VIDEO_STATS=<file>: at the end of the run
 *   REG <register> <value>:<visible lines drawn with it> ...
 *   HDMA <register> <writes> <first dot>-<last dot> <different values>
 *   CPU <register> <writes that came while a line was being drawn, not blank> <first dot>-<last dot>
 *   BLANK <video frame> <line> <dot> <value>          each write to $2100 by the CPU inside a picture (the first 64)
 *   LINES <drawn> hires <n> maths <n> mosaic <n> window1-empty <n> over32 <n> over34 <n> locked <writes to VRAM/CGRAM/OAM during the picture>
 * tools/video_stats.py runs all levels and adds the files up. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "snes.h"
#include "video.h"

int video_stats_on;
static const char *path;
static unsigned long value[64][256], hdma_n[64], cpu_n[64], lines, hires, maths, mosaic, empty, over32, over34, locked;
static uint8_t hdma_v[64][256];
static int hdma_lo[64], hdma_hi[64], cpu_lo[64], cpu_hi[64], last32, last34;
static struct { unsigned long frame; int line, dot; uint8_t v; } blank[64];
static int blanks;

static void report(void)
{
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int r = 0; r < 64; r++) {
        int any = 0;
        for (int v = 0; v < 256; v++) if (value[r][v]) { if (!any++) fprintf(f, "REG 21%02X", r); fprintf(f, " %02X:%lu", v, value[r][v]); }
        if (any) fprintf(f, "\n");
    }
    for (int r = 0; r < 64; r++) if (hdma_n[r]) {
        int n = 0;
        for (int v = 0; v < 256; v++) n += hdma_v[r][v];
        fprintf(f, "HDMA 21%02X %lu %d-%d %d\n", r, hdma_n[r], hdma_lo[r], hdma_hi[r], n);
    }
    for (int r = 0; r < 64; r++) if (cpu_n[r]) fprintf(f, "CPU 21%02X %lu %d-%d\n", r, cpu_n[r], cpu_lo[r], cpu_hi[r]);
    for (int i = 0; i < blanks; i++) fprintf(f, "BLANK %lu %d %d %02X\n", blank[i].frame, blank[i].line, blank[i].dot, blank[i].v);
    fprintf(f, "LINES %lu hires %lu maths %lu mosaic %lu window1-empty %lu over32 %lu over34 %lu locked %lu\n", lines, hires, maths, mosaic, empty, over32, over34, locked);
    fclose(f);
}

__attribute__((constructor)) static void start(void)
{
    if ((path = getenv("VIDEO_STATS"))) { video_stats_on = video_on = 1; atexit(report); }
}

void video_stats_line(int line)
{
    (void)line;
    const uint8_t *r = snes.ppureg;
    value[0][r[0]]++;
    if (r[0] & 0x80) return;
    lines++;
    for (int i = 1; i < 0x34; i++) if (i != 0x02 && (i < 0x0D || i == 0x1A || i >= 0x23) && i != 0x32 && i != 0x04 && (i < 0x26 || i > 0x29)) value[i][r[i]]++;
    int mode = r[5] & 7;
    hires += mode == 5 || mode == 6 || (r[0x33] & 8);
    maths += (r[0x31] & 0x3F) && (r[0x30] & 0x30) != 0x30;
    mosaic += (r[6] & 15) && (r[6] & 0xF0);
    empty += ((r[0x23] | r[0x24] | r[0x25]) & 0x22) && r[0x26] > r[0x27];
}

void video_stats_write(int line, int dot, uint8_t reg, uint8_t v, int by_hdma)
{
    if (line < 0 || line > 224 || reg > 0x3F) return;
    if (by_hdma) {
        if (!hdma_n[reg]++) hdma_lo[reg] = hdma_hi[reg] = dot;
        if (dot < hdma_lo[reg]) hdma_lo[reg] = dot;
        if (dot > hdma_hi[reg]) hdma_hi[reg] = dot;
        hdma_v[reg][v] = 1;
        return;
    }
    if (line == 0 || ((snes.ppureg[0] & 0x80) && !(reg == 0 && !(v & 0x80)))) return;
    if (reg == 0 && blanks < 64) { blank[blanks].frame = snes.frame; blank[blanks].line = line; blank[blanks].dot = dot; blank[blanks++].v = v; }
    if (!cpu_n[reg]++) cpu_lo[reg] = cpu_hi[reg] = dot;
    if (dot < cpu_lo[reg]) cpu_lo[reg] = dot;
    if (dot > cpu_hi[reg]) cpu_hi[reg] = dot;
    if (reg == 0x04 || reg == 0x18 || reg == 0x19 || (reg == 0x22 && dot >= 22 && dot < 274)) locked++;
}

void video_stats_sprites(int found, int over, int tiles_cut)
{
    (void)found;
    /* a line counts once, however often it is drawn; the same line of the next frame is another one */
    static unsigned long frame32 = ~0ul, frame34 = ~0ul;
    if (over && (last32 != snes.line || frame32 != snes.frame)) { over32++; last32 = snes.line; frame32 = snes.frame; }
    if (tiles_cut && (last34 != snes.line || frame34 != snes.frame)) { over34++; last34 = snes.line; frame34 = snes.frame; }
}
