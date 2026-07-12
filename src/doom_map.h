#pragma once
/*
 * doom_map.h — DOOM (1993) map lump structures and parser
 *
 * A DOOM map consists of a marker lump (e.g. "E1M1") followed immediately
 * by these lumps in fixed order:
 *   [+1] THINGS     — entity placement
 *   [+2] LINEDEFS   — wall/portal lines
 *   [+3] SIDEDEFS   — texture + sector assignment per linedef side
 *   [+4] VERTEXES   — 2-D vertex coordinates
 *   [+5] SEGS       — (not parsed — BSP data, unused here)
 *   [+6] SSECTORS   — (not parsed)
 *   [+7] NODES      — (not parsed)
 *   [+8] SECTORS    — floor/ceiling heights + textures + light
 *   [+9] REJECT     — (not parsed)
 *
 * All integers are little-endian signed 16-bit unless noted otherwise.
 * Struct sizes are fixed by the Doom format spec; do NOT add padding.
 *
 * Coordinate system
 * ─────────────────
 *   DOOM: X increases right, Y increases UP (standard maths orientation).
 *   The tile grid in this engine: X right, Y DOWN.
 *   Conversion:  tile_y = (map_max_y - doom_y) / units_per_tile
 */

#include <stdint.h>
#include "wad.h"

/* ── Raw on-disk structures (packed to match WAD binary layout) ─────────── */

/* VERTEXES — 4 bytes each */
typedef struct {
    int16_t x;
    int16_t y;
} DVertex;

/* LINEDEFS — 14 bytes each */
typedef struct {
    int16_t v1;        /* start vertex index                              */
    int16_t v2;        /* end   vertex index                              */
    int16_t flags;     /* ML_BLOCKING = 0x0001, ML_TWOSIDED = 0x0004, …  */
    int16_t special;   /* linedef action type                             */
    int16_t tag;       /* sector tag for action                           */
    int16_t side[2];   /* side[0] = front sidedef, side[1] = back sidedef
                          0xFFFF (-1 as int16) means no sidedef (one-sided) */
} DLinedef;

/* SIDEDEFS — 30 bytes each */
typedef struct {
    int16_t x_off;      /* texture x offset                              */
    int16_t y_off;      /* texture y offset                              */
    char    upper[8];   /* upper wall texture name (NUL-padded)          */
    char    lower[8];   /* lower wall texture name                       */
    char    mid[8];     /* middle wall texture name                      */
    int16_t sector;     /* index into SECTORS                            */
} DSidedef;

/* SECTORS — 26 bytes each */
typedef struct {
    int16_t floor_h;        /* floor height                              */
    int16_t ceil_h;         /* ceiling height                            */
    char    floor_tex[8];   /* floor flat name (NUL-padded)              */
    char    ceil_tex[8];    /* ceiling flat name                         */
    int16_t light;          /* light level 0–255                         */
    int16_t type;           /* sector special type                       */
    int16_t tag;            /* sector tag                                */
} DSector;

/* THINGS — 10 bytes each */
typedef struct {
    int16_t x;      /* map x position                                    */
    int16_t y;      /* map y position (DOOM Y-up)                        */
    int16_t angle;  /* facing angle (0 = east, 90 = north, …)            */
    int16_t type;   /* thing type (1 = Player 1 start, …)                */
    int16_t flags;  /* difficulty / multiplayer flags                    */
} DThing;

/* ── Parsed map ─────────────────────────────────────────────────────────── */

typedef struct {
    int       num_vertices;
    int       num_linedefs;
    int       num_sidedefs;
    int       num_sectors;
    int       num_things;

    DVertex  *vertices;
    DLinedef *linedefs;
    DSidedef *sidedefs;
    DSector  *sectors;
    DThing   *things;
} DoomMap;

/*
 * doom_map_load — parse all map lumps for the named map (e.g. "E1M1").
 * Returns a heap-allocated DoomMap on success, NULL on failure.
 * The WAD handle must remain open for the lifetime of the DoomMap
 * (no lump data is retained — all arrays are freshly malloc'd copies).
 */
DoomMap *doom_map_load(const Wad *wad, const char *map_name);

/* doom_map_free — free all arrays and the DoomMap itself. */
void doom_map_free(DoomMap *m);
