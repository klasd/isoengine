#include "wad_to_tilemap.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>

/* ── Flat name table ─────────────────────────────────────────────────────── */

/*
 * MAX_FLATS: maximum distinct floor flats per map.
 * Even the most complex DOOM maps use far fewer than 64.
 */
#define MAX_FLATS 128

typedef struct {
    char     name[8];    /* flat name (NOT NUL-terminated — 8 raw bytes) */
    uint16_t tile_id;    /* atlas slot — 1-based (0 = void)              */
} FlatEntry;

/* Find a flat entry by name, or return -1 */
static int flat_find(const FlatEntry *table, int count, const char name[8])
{
    for (int i = 0; i < count; i++) {
        if (memcmp(table[i].name, name, 8) == 0)
            return i;
    }
    return -1;
}

/* ── Bounding box ─────────────────────────────────────────────────────────── */

typedef struct { int min_x, max_x, min_y, max_y; } BBox;

static BBox compute_bbox(const DoomMap *m)
{
    BBox b;
    b.min_x = b.max_x = m->vertices[0].x;
    b.min_y = b.max_y = m->vertices[0].y;
    for (int i = 1; i < m->num_vertices; i++) {
        int x = m->vertices[i].x;
        int y = m->vertices[i].y;
        if (x < b.min_x) b.min_x = x;
        if (x > b.max_x) b.max_x = x;
        if (y < b.min_y) b.min_y = y;
        if (y > b.max_y) b.max_y = y;
    }
    return b;
}

/* ── Ray-segment intersection ─────────────────────────────────────────────── */

/*
 * ray_crosses_segment
 * ───────────────────
 * Test whether the horizontal ray from (rx, ry) in the +X direction
 * crosses the line segment from (ax, ay) to (bx, by).
 *
 * Uses the standard even-odd rule formulation:
 *   - The segment must straddle the ray's Y level: one endpoint strictly
 *     below, one on-or-above.  (The strict/non-strict split avoids double-
 *     counting shared vertices between adjacent segments.)
 *   - The X position of the crossing must be >= rx.
 *
 * Returns 1 if crossed, 0 otherwise.
 */
static int ray_crosses_segment(
    int rx, int ry,
    int ax, int ay,
    int bx, int by)
{
    /* Segment must straddle ry */
    if (!((ay <= ry && by > ry) || (by <= ry && ay > ry)))
        return 0;

    /*
     * X coordinate of intersection:
     *   x_cross = ax + (ry - ay) * (bx - ax) / (by - ay)
     * We compare x_cross >= rx using integer cross-multiplication to
     * avoid floating point (though the values are small enough to be safe).
     */
    int dy = by - ay;
    if (dy == 0) return 0;   /* horizontal — already excluded by straddle check */

    /* x_cross = ax + (ry-ay)*(bx-ax)/dy */
    /* Check: ax + (ry-ay)*(bx-ax)/dy >= rx
              (ry-ay)*(bx-ax) >= (rx-ax)*dy   (careful with sign of dy) */
    long num = (long)(ry - ay) * (bx - ax);
    long den = (long)dy;
    /* x_cross >= rx  ↔  num/den >= (rx-ax) */
    long rhs = (long)(rx - ax) * den;

    /* Adjust for sign of denominator */
    if (den > 0)
        return num >= rhs ? 1 : 0;
    else
        return num <= rhs ? 1 : 0;
}

/* ── Sector lookup for a point ────────────────────────────────────────────── */

/*
 * find_sector_at
 * ──────────────
 * Given a point (px, py) in DOOM world coordinates, determine which sector
 * it belongs to using ray casting.
 *
 * Algorithm:
 *   1. Cast ray in +X from (px, py).
 *   2. Collect all one-sided linedefs (back side == -1) whose segment
 *      crosses the ray.
 *   3. Count: odd → inside the map.
 *   4. Find the nearest crossing one-sided linedef.  Its front sidedef's
 *      sector is the answer for single-sector regions.
 *
 * For two-sided regions (multiple sectors separated by two-sided linedefs),
 * we walk through ALL linedefs (both one- and two-sided) sorted by crossing
 * X distance to track sector transitions.
 *
 * Returns sector index, or -1 if outside the map.
 *
 * Note: This is O(num_linedefs) per tile, which is fine for typical DOOM
 * maps (< 1000 linedefs) and map sizes (< 200×200 tiles).
 */
static int find_sector_at(const DoomMap *m, int px, int py)
{
    /* ── Step 1: inside/outside test using one-sided linedefs ── */
    int crossings = 0;
    for (int i = 0; i < m->num_linedefs; i++) {
        /* One-sided: back side index is -1 (0xFFFF as int16) */
        if (m->linedefs[i].side[1] != -1) continue;

        int v1 = m->linedefs[i].v1;
        int v2 = m->linedefs[i].v2;
        if (v1 < 0 || v1 >= m->num_vertices) continue;
        if (v2 < 0 || v2 >= m->num_vertices) continue;

        crossings += ray_crosses_segment(
            px, py,
            m->vertices[v1].x, m->vertices[v1].y,
            m->vertices[v2].x, m->vertices[v2].y);
    }

    if ((crossings & 1) == 0) return -1;   /* even → outside */

    /*
     * ── Step 2: find the nearest one-sided linedef crossing to the right.
     *
     * The sector on the right of a +X ray is the one whose front sidedef
     * faces left (towards smaller X) at the crossing point.
     *
     * For a one-sided linedef, "front" is defined by the winding:
     *   - If ax > bx, the front is on the right side of the segment
     *     (facing left = facing the -X direction at that segment).
     * We pick the closest crossing and return its front sector.
     *
     * In practice, for most interior DOOM tiles this finds the correct
     * sector immediately.  We also fall back to any two-sided linedef
     * crossings to handle sectors that are entirely bounded by two-sided
     * lines (e.g. a step sector ringed only by height-change lines).
     */
    long best_dx = 0x7fffffff;
    int  best_sector = -1;

    for (int i = 0; i < m->num_linedefs; i++) {
        int v1 = m->linedefs[i].v1;
        int v2 = m->linedefs[i].v2;
        if (v1 < 0 || v1 >= m->num_vertices) continue;
        if (v2 < 0 || v2 >= m->num_vertices) continue;

        int ax = m->vertices[v1].x, ay = m->vertices[v1].y;
        int bx = m->vertices[v2].x, by = m->vertices[v2].y;

        if (!ray_crosses_segment(px, py, ax, ay, bx, by)) continue;

        /* Compute crossing X */
        int dy = by - ay;
        if (dy == 0) continue;
        /* x_cross = ax + (py - ay) * (bx - ax) / dy */
        long x_cross = (long)ax + (long)(py - ay) * (bx - ax) / dy;
        long dx = x_cross - px;
        if (dx < 0) continue;   /* behind the ray */

        /* Prefer closer crossings, and only consider front side */
        if (dx < best_dx) {
            /* Determine which sidedef is the "front" facing our ray.
               The ray travels in +X; we want the sidedef that faces -X.
               For a segment from v1→v2, the right-hand side (front) faces
               the direction 90° clockwise from (v2-v1). */
            int sdy = by - ay;
            /* Normal pointing right-hand (clockwise 90° from segment dir):
               normal = (sdy, -sdx)
               If normal.x < 0 → front faces left → this is the face
               our +X ray hits first from the left.  But we also accept
               normal.x == 0 (vertical segment). */
            int front_idx;
            if (sdy < 0) {
                /* normal.x = sdy < 0 → front faces -X direction */
                front_idx = m->linedefs[i].side[0];
            } else {
                front_idx = m->linedefs[i].side[1];  /* back side */
            }

            if (front_idx < 0 || front_idx >= m->num_sidedefs) {
                /* Fall back to front side[0] */
                front_idx = m->linedefs[i].side[0];
            }
            if (front_idx < 0 || front_idx >= m->num_sidedefs) continue;

            int sec = m->sidedefs[front_idx].sector;
            if (sec >= 0 && sec < m->num_sectors) {
                best_dx     = dx;
                best_sector = sec;
            }
        }
    }

    return best_sector;
}

/* ── Public API ──────────────────────────────────────────────────────────── */

TileMap *doom_rasterize(const DoomMap *map,
                        const Wad     *wad,
                        int            units_per_tile,
                        TileSet      **out_tileset)
{
    if (!map || !wad || units_per_tile <= 0) return NULL;

    /* ── Bounding box ── */
    BBox bb = compute_bbox(map);

    int map_w = (bb.max_x - bb.min_x + units_per_tile - 1) / units_per_tile;
    int map_h = (bb.max_y - bb.min_y + units_per_tile - 1) / units_per_tile;
    if (map_w <= 0) map_w = 1;
    if (map_h <= 0) map_h = 1;

    fprintf(stderr,
        "doom_rasterize: DOOM bbox (%d,%d)–(%d,%d), tile grid %d×%d\n",
        bb.min_x, bb.min_y, bb.max_x, bb.max_y, map_w, map_h);

    /* ── Collect unique floor flat names from all sectors ── */
    FlatEntry flat_table[MAX_FLATS];
    int num_flats = 0;

    for (int i = 0; i < map->num_sectors; i++) {
        const char *name = map->sectors[i].floor_tex;
        /* Skip sky / no-flat markers */
        if (name[0] == '-' || name[0] == '\0') continue;

        if (flat_find(flat_table, num_flats, name) < 0) {
            if (num_flats >= MAX_FLATS) {
                fprintf(stderr, "doom_rasterize: too many distinct flats (>%d)\n", MAX_FLATS);
                break;
            }
            memcpy(flat_table[num_flats].name, name, 8);
            flat_table[num_flats].tile_id = (uint16_t)(num_flats + 1); /* 1-based */
            num_flats++;
        }
    }

    fprintf(stderr, "doom_rasterize: %d unique floor flats\n", num_flats);

    /* ── Build tileset from the collected flats ── */
    /* Pack flat_names into a contiguous array for tile_set_create_from_doom */
    char flat_names[MAX_FLATS][8];
    for (int i = 0; i < num_flats; i++)
        memcpy(flat_names[i], flat_table[i].name, 8);

    *out_tileset = tile_set_create_from_doom(wad, flat_names, num_flats);

    /* ── Allocate tile map ── */
    TileMap *tilemap = tile_map_create(map_w, map_h);

    int half = units_per_tile / 2;

    /* ── Rasterize ── */
    for (int ty = 0; ty < map_h; ty++) {
        for (int tx = 0; tx < map_w; tx++) {
            /*
             * Centre of tile (tx, ty) in DOOM world coordinates.
             * DOOM Y is up; tile Y is down — we flip here.
             */
            int doom_wx = bb.min_x + tx * units_per_tile + half;
            int doom_wy = bb.max_y - ty * units_per_tile - half;

            int sector_idx = find_sector_at(map, doom_wx, doom_wy);
            if (sector_idx < 0) {
                /* Outside the map — void tile (ID 0, transparent) */
                tile_map_set(tilemap, tx, ty, 0, TILE_FLAG_SOLID);
                continue;
            }

            /* Determine tile ID from this sector's floor flat */
            const char *flat_name = map->sectors[sector_idx].floor_tex;
            int fi = flat_find(flat_table, num_flats, flat_name);
            uint16_t tile_id = (fi >= 0) ? flat_table[fi].tile_id : 0;

            tile_map_set(tilemap, tx, ty, tile_id, 0);
        }
    }

    return tilemap;
}
