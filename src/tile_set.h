#pragma once
/*
 * tile_set.h — tile atlas UV table and procedural texture generation
 *
 * Each tile type is assigned a row of UV coordinates into a shared atlas
 * texture.  The atlas is generated entirely on the CPU at startup and
 * uploaded to the GPU once — no image files are required.
 *
 * Atlas layout
 * ────────────
 *   ATLAS_COLS tiles per row × ATLAS_TILE_W pixels wide  = 512 px wide
 *   ceil(count / ATLAS_COLS) rows  × ATLAS_TILE_H pixels = variable height
 *
 *   Extending the tileset beyond 8 types only requires:
 *     1. Adding entries to the s_tile_colors[] table in tile_set.c.
 *     2. Passing a larger `count` to tile_set_create().
 *   The atlas, UVs and GPU texture are all generated automatically.
 *
 * Tile type IDs
 * ─────────────
 *   IDs are plain uint16_t values stored in TileMap.tile_id[].
 *   The enum below names the built-in types for convenience; you are
 *   free to add more entries as long as count ≤ MAX_TILE_TYPES.
 */

#include <stdint.h>
#include "sokol_gfx.h"

#define MAX_TILE_TYPES  256   /* maximum number of distinct tile graphics   */
#define ATLAS_COLS        8   /* tiles per row in the atlas                 */
#define ATLAS_TILE_W     64   /* matches ISO_TILE_W from iso_math.h         */
#define ATLAS_TILE_H     32   /* matches ISO_TILE_H from iso_math.h         */

/* Built-in tile type IDs */
typedef enum {
    TILE_GRASS = 0,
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
 * Generate a procedural atlas with `count` tile types and upload it to the
 * GPU.  `count` must be in [1, MAX_TILE_TYPES].
 * Returns a heap-allocated TileSet; caller must call tile_set_destroy().
 */
TileSet *tile_set_create(int count);

/* Destroy GPU resources and free memory. */
void tile_set_destroy(TileSet *ts);
