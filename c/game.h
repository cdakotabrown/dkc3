/* The original's memory as the readable C sees it. Rules: docs/PORT.md.
 * The C keeps no state of its own: everything lives in the console's memory (snes, pc/src/snes.h), so that the original's routines and the C
 * can take turns, and saved states, rewind and the comparison with the original keep working. */
#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#include <stdbool.h>
#include "cpu.h"
#include "snes.h"

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;
typedef int8_t s8; typedef int16_t s16; typedef int32_t s32;

/* WRAM by its offset ($0000-$1FFFF); 16-bit values may lie at odd addresses */
typedef struct { u16 v; } __attribute__((packed, may_alias)) u16_any;
#define W8(a)  (snes.wram[(a) & 0x1FFFF])
#define W16(a) (((u16_any *)&snes.wram[(a) & 0x1FFFF])->v)
#define SRAM16(a) (((u16_any *)&snes.sram[(a) & 0x7FF])->v)

/* ROM (or anything else) by its CPU address */
static inline u8  rom8(u32 a)  { return snes.rom[a & 0x3FFFFF]; }
static inline u16 rom16(u32 a) { return (u16)(rom8(a) | rom8(a + 1) << 8); }
static inline u32 rom24(u32 a) { return rom16(a) | (u32)rom8(a + 2) << 16; }
static inline u8  mem8(u32 a)  { return bus_read(a & 0xFFFFFF); }                /* a pointer that may go anywhere */
static inline u16 mem16(u32 a) { u8 lo = mem8(a); return (u16)(lo | mem8(a + 1) << 8); }

/* hardware registers: the order of the writes is compared */
static inline void reg8(u16 r, u8 v)   { bus_write(r, v); }
static inline void reg16(u16 r, u16 v) { bus_write(r, v & 0xFF); bus_write(r + 1, v >> 8); }
static inline u8   regr8(u16 r)        { return bus_read(r); }

/* ---- a routine of the original in C ---------------------------------------------------------------------
 *
 *   NATIVE(0x808C32, set_brightness, RTS, 0) { set_brightness(cpu.a); }
 *
 * at the start of a line, below the C function: address, name, how it returns (RTS, RTL or OBJ), and which registers carry a RESULT. The body moves the
 * registers into arguments and results back. tools/stage.py finds these lines by itself, and the program calls the body in place of the
 * original wherever the game enters that address. S, D, DB and the M/X widths are always compared, A/X/Y and flags only if named: name
 * everything a caller uses. */
enum { OBJ = 0 /* jml [$04F5]: the end of an object's routine */, LEAVE = 1 /* never returns: ends in the kernel's jump that files what the next frame runs; the C says which with leave_to() */, RTS = 2, RTL = 3,
       GO = 4 /* never returns: a frame routine or the end of a frame; the C says where the game goes on (c/kernel_frames.c) */, IRQ = 5 /* the NMI's own routines */ };
void leave_to(u32 addr);        /* 0x808003 ($808003: A = the mode's routine, X = its bank: results A | X) or 0x80803C (A = the frame routine: result A) or 0x808006 (the frame is over, the mode stays: no result), 0x808387 (the same without the DMA for the sprites) or 0x8082EC (the game begins again with the logos), as the last thing the body does */
enum { A = 1, X = 2, Y = 4, C = 8, Z = 16, N = 32, V = 64, AL = 128 /* the low byte of A only */ };
#define NATIVE(addr, name, ret, results) void native_##name(void)

/* call a routine that is still the original's (RTS: jsr, RTL: jsl, OBJ: a jump to one that ends with jml [$04F5]). Registers go in and out through cpu. It must return, and must not wait for a frame. */
void original(u32 addr, int ret);
/* the same, entered with bytes of the caller's already on the stack (bytes[0] pushed first): code that goes on in the middle of a routine and pulls them itself */
void original_pushed(u32 addr, int ret, const u8 *bytes, int n);
/* the same as original(), with the return address on the stack that the original's own call leaves: `to` is where the original goes on (bank included) */
void original_from(u32 addr, int ret, u32 to);

/* What the game always keeps to, with the reason in a comment beside it: "the sprite pointer is inside the buffer". In the check, invented values
 * that break it do not count; a real call that breaks it is reported as a failure. Never use it to hide a difference. */
void native_assume(const char *what, const char *file, int line);
#define ASSUME(cond) do { if (!(cond)) native_assume(#cond, __FILE__, __LINE__); } while (0)

/* flags for results */
static inline void set_nz(u16 v) { cpu.n = v >> 15; cpu.z = v == 0; }

/* ---- memory everybody uses (names: cfg/ram.d/, docs/kernel.md) ---------------------------------------- */
#include "ram.h"
#endif
