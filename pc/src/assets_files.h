/* Single files and folders, checksums (assets_files.c). Names are UTF-8 on every system. */
#ifndef ASSETS_FILES_H
#define ASSETS_FILES_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

char *player_read(const char *path, size_t limit, size_t *size);       /* malloc'ed, a 0 behind it; NULL = cannot be read */
bool player_write(const char *path, const void *data, size_t size);    /* the old file stays until the new one is complete */
bool player_write_soon(const char *path, const void *data, size_t size);       /* the same without waiting for the disk, so that the game does not falter */
bool file_put(const char *path, const void *data, size_t size);        /* just that: no other name first, no waiting for the disk */
void folder_to_disk(const char *path);                /* before many file_to_disk: makes them fast, where the system can do that */
bool file_to_disk(const char *path);                  /* wait until it is on the disk */
bool file_exists(const char *path);
bool file_is_there(const char *path, int64_t *size);  /* the same, with its size */
bool file_rename(const char *from, const char *to);   /* replaces */
void file_remove(const char *path);
FILE *file_open(const char *path, const char *mode);
void folder_create(const char *path);
void folder_remove(const char *path);                 /* only if it is empty */
bool folder_is_there(const char *path);
bool folder_rename(const char *from, const char *to);                  /* `to` must not exist */
#ifdef _WIN32
const wchar_t *file_wide(const char *path, int which);                 /* one of two static buffers */
#endif

uint32_t crc32_of(const void *data, size_t n);
void sha1_text(const void *data, size_t n, char text[41]);
uint64_t sha1_begin(const void *data, size_t n);      /* its first 8 bytes */
#endif
