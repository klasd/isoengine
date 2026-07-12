#include "engine.h"
#include "wad_to_tilemap.h"
#include "iso_math.h"
#include "sokol_time.h"
#include <string.h>
#include <stdio.h>

/* ── WAD path and scale ─────────────────────────────────────────────────── */
#define WAD_PATH        "assets/DOOM1.WAD"
#define UNITS_PER_TILE  64

/* ── Initial window size (must match sapp_desc in main.c) ──────────────── */
#define INIT_SCREEN_W 1280
#define INIT_SCREEN_H  720

/* ── DOOM Episode 1 map names (DOOM1.WAD shareware) ────────────────────── */
static const char *const DOOM_MAPS[] = {
    "E1M1", "E1M2", "E1M3", "E1M4", "E1M5",
    "E1M6", "E1M7", "E1M8", "E1M9",
};
#define NUM_DOOM_MAPS  ((int)(sizeof(DOOM_MAPS) / sizeof(DOOM_MAPS[0])))

/* ──────────────────────────────────────────────────────────────────────────
 * load_doom_map
 * ─────────────
 * Free any existing map/tileset, load the requested DOOM map, rasterize
 * it to a TileMap+TileSet, and reposition the camera on the Player 1 start.
 * ────────────────────────────────────────────────────────────────────────── */
static void load_doom_map(Engine *e, int map_idx)
{
    /* ── Release previous resources ── */
    if (e->tile_map) { tile_map_destroy(e->tile_map); e->tile_map = NULL; }
    if (e->tile_set) { tile_set_destroy(e->tile_set); e->tile_set = NULL; }
    if (e->doom_map) { doom_map_free(e->doom_map);    e->doom_map = NULL; }

    e->current_map = map_idx;

    /* ── Parse DOOM map lumps ── */
    e->doom_map = doom_map_load(e->wad, DOOM_MAPS[map_idx]);
    if (!e->doom_map) {
        fprintf(stderr, "load_doom_map: failed to load %s\n", DOOM_MAPS[map_idx]);
        return;
    }

    /* ── Rasterize → TileMap + TileSet ── */
    e->tile_map = doom_rasterize(e->doom_map, e->wad, UNITS_PER_TILE, &e->tile_set);
    if (!e->tile_map) {
        fprintf(stderr, "load_doom_map: rasterization failed for %s\n", DOOM_MAPS[map_idx]);
        return;
    }

    /*
     * ── Centre the camera on the Player 1 start position ──
     *
     * THING type 1 = Player 1 start.
     * Convert from DOOM world coordinates to tile coordinates, then to
     * isometric world space for the camera.
     *
     * DOOM bbox (min_x, max_y) must be recomputed here — we replicate the
     * simple vertex scan rather than exporting it from wad_to_tilemap.
     */
    int min_x = e->doom_map->vertices[0].x;
    int max_y = e->doom_map->vertices[0].y;
    for (int i = 1; i < e->doom_map->num_vertices; i++) {
        int vx = e->doom_map->vertices[i].x;
        int vy = e->doom_map->vertices[i].y;
        if (vx < min_x) min_x = vx;
        if (vy > max_y) max_y = vy;
    }

    /* Default: centre of the tile grid */
    float cam_tile_cx = e->tile_map->width  * 0.5f;
    float cam_tile_cy = e->tile_map->height * 0.5f;

    /* Find Player 1 start thing (type 1) */
    for (int i = 0; i < e->doom_map->num_things; i++) {
        if (e->doom_map->things[i].type == 1) {
            float tile_x = (float)(e->doom_map->things[i].x - min_x) / UNITS_PER_TILE;
            float tile_y = (float)(max_y - e->doom_map->things[i].y) / UNITS_PER_TILE;
            cam_tile_cx = tile_x;
            cam_tile_cy = tile_y;
            break;
        }
    }

    /* Convert tile position to iso world space (matches iso_cart_to_screen) */
    e->camera.x = (cam_tile_cx - cam_tile_cy) * (ISO_TILE_W * 0.5f);
    e->camera.y = (cam_tile_cx + cam_tile_cy) * (ISO_TILE_H * 0.5f);

    fprintf(stderr, "load_doom_map: '%s' loaded — tile map %d×%d, camera at iso(%.0f,%.0f)\n",
        DOOM_MAPS[map_idx],
        e->tile_map->width, e->tile_map->height,
        e->camera.x, e->camera.y);
}

/* ──────────────────────────────────────────────────────────────────────────
 * engine_init
 * ────────────────────────────────────────────────────────────────────────── */
void engine_init(Engine *e)
{
    /* Timing */
    stm_setup();
    e->last_time = stm_now();

    /* Input — zero-initialise (all keys up) */
    memset(&e->input, 0, sizeof(InputState));

    /* Camera — will be repositioned by load_doom_map, set sane defaults */
    camera_init(&e->camera, INIT_SCREEN_W, INIT_SCREEN_H);
    e->camera.zoom = 1.0f;

    /* Open WAD */
    e->wad = wad_open(WAD_PATH);
    if (!e->wad) {
        fprintf(stderr, "engine_init: could not open WAD at '%s'\n", WAD_PATH);
        /* Fallthrough — renderer will still init; map will be NULL */
    }

    /* Load first map */
    if (e->wad) {
        load_doom_map(e, 0);
    }

    /* Renderer — must be called after sg_setup() */
    renderer_init(&e->renderer);
}

/* ──────────────────────────────────────────────────────────────────────────
 * engine_frame
 * ────────────────────────────────────────────────────────────────────────── */
void engine_frame(Engine *e)
{
    /* Delta time — clamped to avoid a large spike on the first frame */
    uint64_t now = stm_now();
    float dt = (float)stm_sec(stm_diff(now, e->last_time));
    e->last_time = now;
    if (dt > 0.1f) dt = 0.1f;

    /* Update camera from keyboard / scroll */
    camera_update(&e->camera, &e->input, dt);

    /* Draw the tile map (only if a map is loaded) */
    if (e->tile_map && e->tile_set)
        renderer_draw_map(&e->renderer, e->tile_map, e->tile_set, &e->camera);

    /* Advance input edge-detection state at end of frame */
    input_end_frame(&e->input);
}

/* ──────────────────────────────────────────────────────────────────────────
 * engine_event
 * ────────────────────────────────────────────────────────────────────────── */
void engine_event(Engine *e, const sapp_event *ev)
{
    if (ev->type == SAPP_EVENTTYPE_KEY_DOWN) {
        switch (ev->key_code) {
        case SAPP_KEYCODE_ESCAPE:
            sapp_quit();
            return;

        case SAPP_KEYCODE_N:
            /* Next map */
            if (e->wad)
                load_doom_map(e, (e->current_map + 1) % NUM_DOOM_MAPS);
            return;

        case SAPP_KEYCODE_P:
            /* Previous map */
            if (e->wad)
                load_doom_map(e, (e->current_map + NUM_DOOM_MAPS - 1) % NUM_DOOM_MAPS);
            return;

        default:
            break;
        }
    }

    input_handle_event(&e->input, ev);

    if (ev->type == SAPP_EVENTTYPE_RESIZED) {
        camera_resize(&e->camera, ev->window_width, ev->window_height);
    }
}

/* ──────────────────────────────────────────────────────────────────────────
 * engine_shutdown
 * ────────────────────────────────────────────────────────────────────────── */
void engine_shutdown(Engine *e)
{
    renderer_shutdown(&e->renderer);
    tile_set_destroy(e->tile_set);
    tile_map_destroy(e->tile_map);
    doom_map_free(e->doom_map);
    wad_close(e->wad);
}
