#include "engine.h"
#include "iso_math.h"
#include "sokol_time.h"
#include <string.h>
#include <math.h>

/* ── Map dimensions ─────────────────────────────────────────────────────── */
#define MAP_W   32
#define MAP_H   32

/* ── Initial window size (must match sapp_desc in main.c) ─────────────── */
#define INIT_SCREEN_W 1280
#define INIT_SCREEN_H  720

/* ──────────────────────────────────────────────────────────────────────────
 * build_test_map
 * ──────────────
 * Fills a freshly-created TileMap with a variety of tile types so every
 * graphic can be seen immediately.  Pattern uses integer arithmetic only.
 * ────────────────────────────────────────────────────────────────────────── */
static void build_test_map(TileMap *map)
{
    int w = map->width;
    int h = map->height;

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            uint16_t id    = TILE_GRASS;
            uint8_t  flags = 0;

            /* Outer border — water */
            if (x == 0 || y == 0 || x == w - 1 || y == h - 1) {
                id    = TILE_WATER;
                flags = TILE_FLAG_WATER;

            /* Diagonal cross paths — dirt */
            } else if (x == y || x + y == w - 1) {
                id = TILE_DIRT;

            /* Solid stone pillars at a regular grid offset */
            } else if (x % 7 == 3 && y % 5 == 2) {
                id    = TILE_STONE;
                flags = TILE_FLAG_SOLID;

            /* Sand patch near top-left quadrant */
            } else if ((x - 8) * (x - 8) + (y - 8) * (y - 8) < 12) {
                id = TILE_SAND;

            /* Snow patch near bottom-right quadrant */
            } else if ((x - 24) * (x - 24) + (y - 24) * (y - 24) < 12) {
                id = TILE_SNOW;

            /* Lava patch near top-right quadrant */
            } else if ((x - 24) * (x - 24) + (y - 8) * (y - 8) < 9) {
                id = TILE_LAVA;

            /* Wood patch near bottom-left quadrant */
            } else if ((x - 8) * (x - 8) + (y - 24) * (y - 24) < 9) {
                id = TILE_WOOD;
            }

            tile_map_set(map, x, y, id, flags);
        }
    }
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

    /* Camera — centre on the iso midpoint of the 32×32 map.
     *
     * The map's horizontal iso-centre is always at world-x = 0 (symmetric
     * diamond).  The vertical iso-centre of tile (15.5, 15.5) is:
     *   iso_y = (15.5 + 15.5) * (ISO_TILE_H / 2) = 31 * 16 = 496 px
     */
    camera_init(&e->camera, INIT_SCREEN_W, INIT_SCREEN_H);
    e->camera.x    =   0.0f;
    e->camera.y    = 496.0f;
    e->camera.zoom =   1.0f;

    /* Tile map */
    e->tile_map = tile_map_create(MAP_W, MAP_H);
    build_test_map(e->tile_map);

    /* Tile set (8 built-in types, procedural atlas) */
    e->tile_set = tile_set_create(TILE_COUNT_BUILTIN);

    /* Player — start near the centre of the map on a non-solid tile */
    player_init(&e->player, MAP_W / 2, MAP_H / 2);

    /* Renderer — must be called after sg_setup() and tile_set creation */
    renderer_init(&e->renderer);
}

/* ──────────────────────────────────────────────────────────────────────────
 * engine_frame
 * ────────────────────────────────────────────────────────────────────────── */
void engine_frame(Engine *e)
{
    /* Delta time — clamped to avoid a large spike on the first frame or
       after a window resize / OS context switch. */
    uint64_t now = stm_now();
    float dt = (float)stm_sec(stm_diff(now, e->last_time));
    e->last_time = now;
    if (dt > 0.1f) dt = 0.1f;

    /* Update camera from keyboard / scroll */
    camera_update(&e->camera, &e->input, dt);

    /* Advance the player's visual position toward its destination */
    player_update(&e->player, dt);

    /* Left-click: pick the tile under the cursor and move the player there */
    if (input_mouse_pressed(&e->input, SAPP_MOUSEBUTTON_LEFT)) {
        float ftx, fty;
        iso_screen_to_cart(e->input.mouse_x, e->input.mouse_y,
                           e->camera.x, e->camera.y, e->camera.zoom,
                           e->camera.screen_w, e->camera.screen_h,
                           &ftx, &fty);
        int tx = (int)roundf(ftx);
        int ty = (int)roundf(fty);

        /* Only move to in-bounds, non-solid tiles */
        if (tx >= 0 && tx < e->tile_map->width &&
            ty >= 0 && ty < e->tile_map->height &&
            !(tile_map_get_flags(e->tile_map, tx, ty) & TILE_FLAG_SOLID))
        {
            player_move_to(&e->player, tx, ty);
        }
    }

    /* Draw the tile map and player */
    renderer_draw_map(&e->renderer, e->tile_map, e->tile_set, &e->camera, &e->player);

    /* Advance input edge-detection state at end of frame */
    input_end_frame(&e->input);
}

/* ──────────────────────────────────────────────────────────────────────────
 * engine_event
 * ────────────────────────────────────────────────────────────────────────── */
void engine_event(Engine *e, const sapp_event *ev)
{
    if (ev->type == SAPP_EVENTTYPE_KEY_DOWN &&
        ev->key_code == SAPP_KEYCODE_ESCAPE)
    {
        sapp_quit();
        return;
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
}
