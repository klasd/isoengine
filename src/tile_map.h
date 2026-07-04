#pragma once
/*
 * tile_map.h — Struct-of-Arrays (SoA) tile map
 *
 * DOD rationale
 * ─────────────
 *   Storing tile properties in separate flat arrays rather than an
 *   array-of-structs keeps related data contiguous in memory.
 *   The renderer iterates tile_id[] linearly during draw preparation;
 *   game logic iterates flags[] for collision/pathfinding — each pass
 *   touches only the cache lines it actually needs.
 *
 * Layout
 * ──────
 *   index = y * width + x   (row-major)
 *
 *   tile_id[index]  — which tile graphic (index into TileSet)
 *   flags[index]    — bitfield properties (TILE_FLAG_*)
 */

#include <stdint.h>

/* ── Tile flags ────────────────────────────────────────────────────────────── */
#define TILE_FLAG_SOLID    (1u << 0)   /* blocks movement         */
#define TILE_FLAG_WATER    (1u << 1)   /* liquid surface          */
#define TILE_FLAG_ANIMATED (1u << 2)   /* reserved for future use */

/* ── Data ──────────────────────────────────────────────────────────────────── */
typedef struct {
    int       width;
    int       height;
    uint16_t *tile_id;   /* [width * height] — graphic index */
    uint8_t  *flags;     /* [width * height] — property bits */
} TileMap;

/* Allocate a zeroed tile map (all tiles = id 0, flags 0). */
TileMap *tile_map_create(int width, int height);

/* Free all memory owned by the map. */
void tile_map_destroy(TileMap *map);

/* ── Inline accessors ──────────────────────────────────────────────────────── */

static inline int tile_map_index(const TileMap *map, int x, int y)
{
    return y * map->width + x;
}

static inline uint16_t tile_map_get_id(const TileMap *map, int x, int y)
{
    return map->tile_id[tile_map_index(map, x, y)];
}

static inline uint8_t tile_map_get_flags(const TileMap *map, int x, int y)
{
    return map->flags[tile_map_index(map, x, y)];
}

static inline void tile_map_set(TileMap *map, int x, int y,
                                 uint16_t id, uint8_t flags)
{
    int i = tile_map_index(map, x, y);
    map->tile_id[i] = id;
    map->flags[i]   = flags;
}
