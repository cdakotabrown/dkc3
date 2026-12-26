/* The runtime's own decoder of the sound chip's packed samples (pc/3rd/lakesnes/dsp.c, read only), run over samples of the ROM, for tools/assets_check.py wav.
 *   assets_brr <rom>  with lines "<offset in hex> <bytes>" on its input: writes for each line the number of samples (4 bytes) and the samples (16 bits each).
 * The decoder is a static function, so its file is taken in whole. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dsp.c"

int main(int argc, char **argv)
{
    static uint8_t rom[0x400000];
    FILE *f = argc > 1 ? fopen(argv[1], "rb") : NULL;
    if (!f || fread(rom, 1, sizeof rom, f) != sizeof rom) { fprintf(stderr, "no ROM of 4 MiB\n"); return 1; }
    fclose(f);
    Apu *apu = calloc(1, sizeof *apu);
    Dsp *dsp = calloc(1, sizeof *dsp);
    dsp->apu = apu;
    unsigned at, n;
    while (scanf("%x %u", &at, &n) == 2) {
        uint32_t count = n / 9 * 16;
        fwrite(&count, 4, 1, stdout);
        DspChannel *c = &dsp->channel[0];
        memset(c, 0, sizeof *c);
        for (unsigned block = 0; block + 9 <= n; block += 9) {
            memcpy(apu->ram, rom + at + block, 9);       /* one block at a time, so that any length fits */
            c->decodeOffset = 0;
            dsp->brrHeader = apu->ram[0];
            for (c->blockOffset = 1; c->blockOffset <= 7; c->blockOffset += 2) {
                int from = c->bufferOffset;
                dsp->brrByte = apu->ram[c->blockOffset];     /* the chip reads the first of the two bytes some clocks earlier */
                dsp_decodeBrr(dsp, 0);
                fwrite(c->decodeBuffer + from, 2, 4, stdout);
            }
        }
    }
    return 0;
}
