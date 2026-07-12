#pragma once
/*
 * wad_to_tilemap.h — convert a parsed DOOM map to an isometric TileMap
 *
 * DOOM maps are vector/polygon-based (sectors defined by linedefs/vertices).
 * This module rasterizes that geometry onto a tile grid.
 *
 * Coordinate system notes
 * ───────────────────────
 *   DOOM: X right, Y up  (standard maths)
 *   Tile: X right, Y down (screen space)
 *   Conversion for tile (tx, ty):
 *     doom_wx = map_min_x + tx * units_per_tile + units_per_tile/2
 *     doom_wy = map_max_y - ty * units_per_tile - units_per_tile/2
 *
 * Rasterization algorithm (per-tile ray casting)
 * ───────────────────────────────────────────────
 *   For each tile centre (doom_wx, doom_wy):
 *     1. Cast ray in +X direction.
 *     2. Count intersections with one-sided linedefs (back side == -1).
 *        Odd count → point is inside the playable map.
 *     3. Find the nearest intersecting one-sided linedef to determine sector.
 *     4. Map the sector's floor flat name to a tile ID from the TileSet.
 *   Tiles outside the map get ID 0 (transparent void).
 *
 * The function also builds the TileSet (flat textures) because both outputs
 * must agree on the flat_name → tile_id mapping.
 */

#include "tile_map.h"
#include "tile_set.h"
#include "doom_map.h"
#include "wad.h"

/*
 * doom_rasterize — rasterize a DOOM map to a TileMap and build its TileSet.
 *
 *   map            — parsed DoomMap (vertices, linedefs, sidedefs, sectors)
 *   wad            — open WAD handle (for loading flat textures + PLAYPAL)
 *   units_per_tile — how many DOOM units map to one tile (64 recommended)
 *   out_tileset    — receives the newly-created TileSet (caller frees)
 *
 * Returns a heap-allocated TileMap; caller must call tile_map_destroy().
 * Returns NULL on failure (bad map data, out of memory, etc.).
 */
TileMap *doom_rasterize(const DoomMap *map,
                        const Wad     *wad,
                        int            units_per_tile,
                        TileSet      **out_tileset);
