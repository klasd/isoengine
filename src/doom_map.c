#include "doom_map.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

/* ── Little-endian 16-bit helper ────────────────────────────────────────── */

static int16_t read_i16le(const uint8_t *p)
{
    uint16_t u = (uint16_t)p[0] | ((uint16_t)p[1] << 8);
    /* reinterpret as signed */
    int16_t s;
    memcpy(&s, &u, sizeof(s));
    return s;
}

/* ── Lump parsing helpers ───────────────────────────────────────────────── */

/*
 * load_vertices — parse a VERTEXES lump.
 * Each entry is 4 bytes: x(int16), y(int16).
 */
static DVertex *load_vertices(const uint8_t *data, int size, int *out_count)
{
    int count = size / 4;
    DVertex *verts = (DVertex *)malloc(count * sizeof(DVertex));
    for (int i = 0; i < count; i++) {
        verts[i].x = read_i16le(data + i * 4 + 0);
        verts[i].y = read_i16le(data + i * 4 + 2);
    }
    *out_count = count;
    return verts;
}

/*
 * load_linedefs — parse a LINEDEFS lump.
 * Each entry is 14 bytes: v1, v2, flags, special, tag, side[0], side[1].
 */
static DLinedef *load_linedefs(const uint8_t *data, int size, int *out_count)
{
    int count = size / 14;
    DLinedef *lines = (DLinedef *)malloc(count * sizeof(DLinedef));
    for (int i = 0; i < count; i++) {
        const uint8_t *e = data + i * 14;
        lines[i].v1      = read_i16le(e +  0);
        lines[i].v2      = read_i16le(e +  2);
        lines[i].flags   = read_i16le(e +  4);
        lines[i].special = read_i16le(e +  6);
        lines[i].tag     = read_i16le(e +  8);
        lines[i].side[0] = read_i16le(e + 10);
        lines[i].side[1] = read_i16le(e + 12);
    }
    *out_count = count;
    return lines;
}

/*
 * load_sidedefs — parse a SIDEDEFS lump.
 * Each entry is 30 bytes: x_off(2), y_off(2), upper[8], lower[8], mid[8], sector(2).
 */
static DSidedef *load_sidedefs(const uint8_t *data, int size, int *out_count)
{
    int count = size / 30;
    DSidedef *sides = (DSidedef *)malloc(count * sizeof(DSidedef));
    for (int i = 0; i < count; i++) {
        const uint8_t *e = data + i * 30;
        sides[i].x_off  = read_i16le(e +  0);
        sides[i].y_off  = read_i16le(e +  2);
        memcpy(sides[i].upper,  e +  4, 8);
        memcpy(sides[i].lower,  e + 12, 8);
        memcpy(sides[i].mid,    e + 20, 8);
        sides[i].sector = read_i16le(e + 28);
    }
    *out_count = count;
    return sides;
}

/*
 * load_sectors — parse a SECTORS lump.
 * Each entry is 26 bytes: floor_h(2), ceil_h(2), floor_tex[8], ceil_tex[8],
 *                          light(2), type(2), tag(2).
 */
static DSector *load_sectors(const uint8_t *data, int size, int *out_count)
{
    int count = size / 26;
    DSector *sectors = (DSector *)malloc(count * sizeof(DSector));
    for (int i = 0; i < count; i++) {
        const uint8_t *e = data + i * 26;
        sectors[i].floor_h  = read_i16le(e +  0);
        sectors[i].ceil_h   = read_i16le(e +  2);
        memcpy(sectors[i].floor_tex, e +  4, 8);
        memcpy(sectors[i].ceil_tex,  e + 12, 8);
        sectors[i].light    = read_i16le(e + 20);
        sectors[i].type     = read_i16le(e + 22);
        sectors[i].tag      = read_i16le(e + 24);
    }
    *out_count = count;
    return sectors;
}

/*
 * load_things — parse a THINGS lump.
 * Each entry is 10 bytes: x(2), y(2), angle(2), type(2), flags(2).
 */
static DThing *load_things(const uint8_t *data, int size, int *out_count)
{
    int count = size / 10;
    DThing *things = (DThing *)malloc(count * sizeof(DThing));
    for (int i = 0; i < count; i++) {
        const uint8_t *e = data + i * 10;
        things[i].x     = read_i16le(e + 0);
        things[i].y     = read_i16le(e + 2);
        things[i].angle = read_i16le(e + 4);
        things[i].type  = read_i16le(e + 6);
        things[i].flags = read_i16le(e + 8);
    }
    *out_count = count;
    return things;
}

/* ── Public API ─────────────────────────────────────────────────────────── */

DoomMap *doom_map_load(const Wad *wad, const char *map_name)
{
    /* Find the map marker lump (e.g. "E1M1") */
    int marker = wad_find_lump(wad, map_name);
    if (marker < 0) {
        fprintf(stderr, "doom_map_load: map '%s' not found in WAD\n", map_name);
        return NULL;
    }

    /*
     * The 9 data lumps follow the marker in fixed order.
     * We find them by name relative to the marker to be robust against
     * WADs that include extra lumps.
     */
    int things_idx   = wad_find_lump_after(wad, "THINGS",   marker);
    int linedefs_idx = wad_find_lump_after(wad, "LINEDEFS", marker);
    int sidedefs_idx = wad_find_lump_after(wad, "SIDEDEFS", marker);
    int vertexes_idx = wad_find_lump_after(wad, "VERTEXES", marker);
    int sectors_idx  = wad_find_lump_after(wad, "SECTORS",  marker);

    if (things_idx < 0 || linedefs_idx < 0 || sidedefs_idx < 0 ||
        vertexes_idx < 0 || sectors_idx < 0)
    {
        fprintf(stderr, "doom_map_load: missing required lumps for map '%s'\n", map_name);
        return NULL;
    }

    /* Load raw lump data */
    int things_sz, linedefs_sz, sidedefs_sz, vertexes_sz, sectors_sz;
    uint8_t *things_data   = (uint8_t *)wad_read_lump(wad, things_idx,   &things_sz);
    uint8_t *linedefs_data = (uint8_t *)wad_read_lump(wad, linedefs_idx, &linedefs_sz);
    uint8_t *sidedefs_data = (uint8_t *)wad_read_lump(wad, sidedefs_idx, &sidedefs_sz);
    uint8_t *vertexes_data = (uint8_t *)wad_read_lump(wad, vertexes_idx, &vertexes_sz);
    uint8_t *sectors_data  = (uint8_t *)wad_read_lump(wad, sectors_idx,  &sectors_sz);

    if (!things_data || !linedefs_data || !sidedefs_data ||
        !vertexes_data || !sectors_data)
    {
        fprintf(stderr, "doom_map_load: failed to read lump data for '%s'\n", map_name);
        free(things_data); free(linedefs_data); free(sidedefs_data);
        free(vertexes_data); free(sectors_data);
        return NULL;
    }

    DoomMap *m = (DoomMap *)calloc(1, sizeof(DoomMap));

    m->vertices = load_vertices(vertexes_data, vertexes_sz, &m->num_vertices);
    m->linedefs = load_linedefs(linedefs_data, linedefs_sz, &m->num_linedefs);
    m->sidedefs = load_sidedefs(sidedefs_data, sidedefs_sz, &m->num_sidedefs);
    m->sectors  = load_sectors (sectors_data,  sectors_sz,  &m->num_sectors);
    m->things   = load_things  (things_data,   things_sz,   &m->num_things);

    free(things_data);
    free(linedefs_data);
    free(sidedefs_data);
    free(vertexes_data);
    free(sectors_data);

    fprintf(stderr,
        "doom_map_load: '%s' — %d verts, %d lines, %d sides, %d sectors, %d things\n",
        map_name,
        m->num_vertices, m->num_linedefs, m->num_sidedefs,
        m->num_sectors, m->num_things);

    return m;
}

void doom_map_free(DoomMap *m)
{
    if (!m) return;
    free(m->vertices);
    free(m->linedefs);
    free(m->sidedefs);
    free(m->sectors);
    free(m->things);
    free(m);
}
