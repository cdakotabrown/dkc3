/* Readable C in place of the original's routines (c/, docs/PORT.md), and the comparison of the two while the game runs (native.c). */
#ifndef NATIVE_H
#define NATIVE_H
#include <stdint.h>
#define OBJ_RETURN 0x04F5                  /* WRAM: where an object's routine goes on when it ends (jml [$04F5]) */
typedef struct { uint32_t addr; const char *name, *file; void (*fn)(void); uint8_t ret; uint16_t results; uint8_t m8, x8; } Native;
extern const Native native_table[];         /* generated: build/pc/gen/native_table.c, sorted by address */
extern const int native_count;
enum { NATIVE_OFF, NATIVE_ON, NATIVE_CHECK };
void native_init(void);                     /* NATIVE=0|1|check, NATIVE_ONLY=file or name, NATIVE_SAMPLES, NATIVE_FUZZ, NATIVE_SEED (environment) */
void native_report(void);
void native_force(void);                    /* NATIVE_FORCE=n: at a frame's end; invented calls of routines met less than n times */
/* the bus tells the check what the original read and what either side wrote to the hardware */
void native_pad_read(int beside_a_product);          /* bus.c: $4218 is read in a compared call */
extern int bus_watch;                       /* 1 = note reads of WRAM, 2 = note writes to registers, 4 = no write reaches the sound CPU, 8 = its answers are repeated */
void bus_note_read(uint32_t addr);
void bus_note_ram_write(uint32_t addr);
void bus_note_write(uint32_t addr, uint8_t v);
int bus_port_read(uint8_t *v, int have);    /* have: note an answer of the sound CPU; else 1 = here is the one to repeat */
#endif
