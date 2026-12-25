/* What the parts of the asset loader share (assets.c, assets_png.c, assets_pack.c). Not for the rest of the program: that has assets.h. */
#ifndef ASSETS_FORMS_H
#define ASSETS_FORMS_H
#include <stddef.h>
#include <stdint.h>

typedef uint8_t u8;
typedef struct { u8 *p; size_t n, room; } Bytes;

/* all memory is given back when assets_load ends; assets_fail does not return */
void *assets_take(size_t n);                          /* zeroed */
#if defined __GNUC__
void assets_fail(const char *format, ...) __attribute__((noreturn, format(printf, 1, 2)));
#else
void assets_fail(const char *format, ...);
#endif
void bytes_add(Bytes *b, const void *p, size_t n);
void bytes_u8(Bytes *b, unsigned v);

/* assets_png.c: a PNG with a palette, 8 bits a dot, not interlaced, as ordinary programs write it */
typedef struct { int width, height, colours; u8 *dots; u8 palette[768]; } Picture;
Picture png_read(Bytes file);

Bytes dots_to_tiles(int width, int height, const u8 *dots, int n, int bits);

/* JSON */
enum { JSON_NUMBER, JSON_TEXT, JSON_LIST, JSON_OBJECT };
typedef struct Json { int kind, n; long long number; const char *text; struct Json **items; const char **keys; } Json;
Json *json_get(const Json *j, const char *name);
long long json_number(const Json *j);
const char *json_text(const Json *j);
const Json *json_list(const Json *j);

/* assets_pack.c: tools/pack.py in C */
Bytes pack_block(const Json *note, Bytes data);       /* a packed block from its .json and its data: the ROM's commands if they still give the data, else our own packer */
Bytes pack_text(const u8 *rom, int language, Bytes characters, unsigned long long tail);
#endif
