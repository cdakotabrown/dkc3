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

Bytes png_write(int width, int height, const u8 *dots, const u8 *palette, int colours);

/* assets_write.c: the files as the first start makes them of the ROM, after the program's own list (assets_table.h, tools/asset_files.py) */
enum { FORM_PLAIN, FORM_HEX, FORM_WORDS, FORM_TILES, FORM_TILES2, FORM_COLOURS, FORM_SAMPLE, FORM_TEXT, FORM_PACKED, FORM_PICTURES, FORMS };
enum { PACK_NONE, PACK_BLOCKS, PACK_TILEMAP };
enum { ASSET_NAME = 120 };
typedef struct { uint32_t at, size; } AssetPlace;
typedef struct { const char *name; uint8_t form, pack, inner; int place, places, colour, colours, run, runs, language; } AssetEntry;
typedef struct { char name[ASSET_NAME]; Bytes body; } Made;
extern const char *const form_names[FORMS];
int table_entries(void);
const AssetEntry *table_entry(int i);
const AssetPlace *table_place(int i);
int entry_names(int i, char names[2][ASSET_NAME]);     /* the one or two files of an entry; the first is the one contents.txt names */
int entry_write(int i, const u8 *rom, Made made[2]);  /* -> how many files; inside forms_try only */
Bytes sample_write(const u8 *data, size_t n);         /* assets_read.c */

/* assets_read.c: the forms' way out. forms_try runs job(arg) and gives 0 if a form refused (forms_error() says which file and why); what was taken with
 * assets_take lives until forms_free() */
int forms_try(void (*job)(void *), void *arg);
const char *forms_error(void);
const char *forms_error_file(void);                   /* "" if the fault is in no single file */
void forms_free(void);
/* how assets.c learns which files were read: called with each file's name and bytes */
extern void (*forms_saw)(const char *name, const u8 *p, size_t n);
/* contents.txt of a folder -> rom[0..ASSETS_ROM). 0: forms_error(). lines: 0, or what gets each line `= <file> <bytes> <sum>` of the list; version: 1 or 2 */
int forms_build(const char *folder, u8 *rom, void (*line)(const char *file, unsigned long bytes, unsigned long sum), int *version, int *entries_as_ours);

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
