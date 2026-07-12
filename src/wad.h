#pragma once
/*
 * wad.h — DOOM WAD file container parser
 *
 * Supports Version 1 WAD format (IWAD/PWAD) as used by DOOM (1993).
 *
 * Format summary
 * ──────────────
 *   Header   : 12 bytes — magic[4], numlumps (int32), dir_offset (int32)
 *   Directory: numlumps × 16 bytes — filepos (int32), size (int32), name[8]
 *
 * All integers are little-endian signed 32-bit.
 * Lump names are ASCII, up to 8 chars, NUL-padded (may not be NUL-terminated
 * if exactly 8 chars) — always compare with strncmp(name, target, 8).
 */

#include <stdint.h>
#include <stdio.h>

/* ── Lump directory entry ──────────────────────────────────────────────────── */
typedef struct {
    uint32_t filepos;   /* byte offset of lump data from start of file */
    uint32_t size;      /* size of lump data in bytes                  */
    char     name[8];   /* lump name — NOT necessarily NUL-terminated  */
} WadLump;

/* ── WAD handle ───────────────────────────────────────────────────────────── */
typedef struct {
    FILE    *fp;        /* open file handle — kept open for read_lump  */
    int      numlumps;
    WadLump *lumps;     /* heap-allocated array of numlumps entries    */
} Wad;

/*
 * wad_open — open a WAD file and load its lump directory into memory.
 * Returns NULL and prints to stderr on failure.
 * The file handle is kept open; call wad_close() when done.
 */
Wad *wad_open(const char *path);

/* wad_close — close file handle and free all memory. */
void wad_close(Wad *w);

/*
 * wad_find_lump — search the directory for a lump by name (case-sensitive).
 * Comparison uses strncmp(name, target, 8) to handle non-NUL-terminated names.
 * Returns the lump index (0-based) or -1 if not found.
 */
int wad_find_lump(const Wad *w, const char *name);

/*
 * wad_find_lump_after — same as wad_find_lump but starts searching from
 * index `after_idx + 1`. Useful for finding map-relative lumps
 * (e.g. find "LINEDEFS" after the "E1M1" marker lump).
 * Returns -1 if not found.
 */
int wad_find_lump_after(const Wad *w, const char *name, int after_idx);

/*
 * wad_read_lump — read a lump's data into a malloc'd buffer.
 * The caller is responsible for free()ing the returned pointer.
 * If out_size is non-NULL it is set to the lump's size in bytes.
 * Returns NULL on I/O error or if the lump has size 0.
 */
void *wad_read_lump(const Wad *w, int idx, int *out_size);
