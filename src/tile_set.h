#pragma once
/*
 * tile_set.h — tile atlas UV table and texture generation
 *
 * Each tile type is assigned UV coordinates into a shared atlas texture.
 * The atlas can be built two ways:
 *
 *   1. tile_set_create()           — procedural colored iso diamonds
 *   2. tile_set_create_from_doom() — real DOOM flat textures from a WAD
 *
 * Atlas layout
 * ────────────
 *   ATLAS_COLS tiles per row × ATLAS_TILE_W pixels wide  = 512 px wide
 *   ceil(count / ATLAS_COLS) rows  × ATLAS_TILE_H pixels = variable height
 *
 * Tile type IDs
 * ─────────────
 *   IDs are plain uint16_t values stored in TileMap.tile_id[].
 *   ID 0 is always the transparent void tile (fully alpha=0).
 *   For DOOM maps, IDs 1..n correspond to distinct floor flat textures.
 */

#include <stdint.h>
#include "sokol_gfx.h"
#include "wad.h"

#define MAX_TILE_TYPES  256   /* maximum number of distinct tile graphics   */
#define ATLAS_COLS        8   /* tiles per row in the atlas                 */
#define ATLAS_TILE_W     64   /* matches ISO_TILE_W from iso_math.h         */
#define ATLAS_TILE_H     32   /* matches ISO_TILE_H from iso_math.h         */

/* Built-in tile type IDs (used by tile_set_create only) */
typedef enum {
    TILE_VOID  = 0,   /* transparent — outside map / no tile              */
    TILE_GRASS = 0,   /* alias: same slot used by procedural tileset       */
    TILE_DIRT  = 1,
    TILE_WATER = 2,
    TILE_STONE = 3,
    TILE_SAND  = 4,
    TILE_SNOW  = 5,
    TILE_LAVA  = 6,
    TILE_WOOD  = 7,
    TILE_COUNT_BUILTIN = 8,
} TileType;

typedef struct {
    /* UV coords per tile type [0 .. count-1] */
    float u0[MAX_TILE_TYPES];
    float v0[MAX_TILE_TYPES];
    float u1[MAX_TILE_TYPES];
    float v1[MAX_TILE_TYPES];

    int        count;
    sg_image   image;
    sg_view    view;     /* texture view used with sgl_texture() */
    sg_sampler sampler;
} TileSet;

/*
 * tile_set_create — procedural atlas with `count` colored iso diamonds.
 * `count` must be in [1, MAX_TILE_TYPES].
 */
TileSet *tile_set_create(int count);

/*
 * tile_set_create_from_doom — build an atlas from real DOOM floor flat textures.
 *
 *   wad         — open WAD handle (DOOM1.WAD or similar)
 *   flat_names  — array of 8-char flat names (e.g. "FLOOR0_1"), NOT NUL-padded
 *   num_flats   — number of entries in flat_names (max MAX_TILE_TYPES - 1)
 *
 * Tile ID assignment:
 *   ID 0        — transparent void tile  (for tiles outside the playable map)
 *   ID 1..n     — flat_names[0..n-1] in order
 *
 * Reads PLAYPAL (palette 0) from the WAD to convert 8-bit indexed flat data
 * to RGBA8.  Each 64×64 flat is squished to 64×32 and masked with the
 * isometric diamond shape.
 *
 * Returns a heap-allocated TileSet; caller must call tile_set_destroy().
 */
TileSet *tile_set_create_from_doom(const Wad   *wad,
                                   const char   flat_names[][8],
                                   int          num_flats);

/* Destroy GPU resources and free memory. */
void tile_set_destroy(TileSet *ts);
