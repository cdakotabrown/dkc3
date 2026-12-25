/* game_run: finds the recompiled code for g_pc, or interprets. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cpu.h"
#include "snes.h"

uint32_t g_pc;
static uint16_t *chunk_at;                  /* ROM offset -> chunk + 1; 0 = nothing decoded near there */
static uint8_t missed[0x400000 / 8];
int missed_count;

static void index_chunks(void)
{
    chunk_at = calloc(0x400000, sizeof *chunk_at);
    if (!chunk_at || chunk_count > 65534) { fprintf(stderr, "game_run: %d chunks\n", chunk_count); exit(2); }
    for (int c = 0; c < chunk_count; c++) {
        uint32_t end = c + 1 < chunk_count ? chunk_start[c + 1] : 0x400000;
        for (uint32_t a = chunk_start[c]; a < end; a++) chunk_at[a] = c + 1;
    }
}

/* code the disassembler has not seen: kept for `make disasm` (the headless program prints the list with MISSED=1) */
void interp_note(uint32_t pc)
{
    uint32_t k = rom_key(pc);
    if (k == ~0u || missed[k >> 3] >> (k & 7) & 1) return;
    missed[k >> 3] |= 1 << (k & 7);
    missed_count++;
    if (getenv("MISSED")) printf("MISSED %06X m%d x%d\n", pc, cpu.m ? 8 : 16, cpu.xf ? 8 : 16);
}

void game_step(void)                         /* a stretch of code at g_pc, at least one instruction */
{
    if (!chunk_at) index_chunks();
    uint32_t k = rom_key(g_pc);
    int c = k == ~0u ? 0 : chunk_at[k];
    if (c) chunk_files[(c - 1) / chunks_per_file][(c - 1) % chunks_per_file]();
    else { interp_note(g_pc); interp_one(); }
}

void game_run(uint32_t start)
{
    if (!chunk_at) index_chunks();
    static int interpret_all = -1;          /* INTERPRET=1: the interpreter alone, to compare it with the recompiled code */
    if (interpret_all < 0) interpret_all = getenv("INTERPRET") != NULL;
    g_pc = start;
    if (interpret_all) for (;;) interp_one();
    for (;;) game_step();
}
