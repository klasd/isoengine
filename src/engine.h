#pragma once
/*
 * engine.h — top-level engine struct
 *
 * The Engine struct owns every subsystem.  It is allocated as a single
 * file-scope static in main.c, so no dynamic allocation is needed at the
 * application level.
 *
 * Lifecycle
 * ─────────
 *   engine_init()     — called from the sokol_app init callback
 *   engine_frame()    — called from the sokol_app frame callback
 *   engine_event()    — called from the sokol_app event callback
 *   engine_shutdown() — called from the sokol_app cleanup callback
 *
 * Map cycling
 * ───────────
 *   Press N to advance to the next DOOM map, P to go back.
 *   E1M1 through E1M9 are supported (DOOM1.WAD shareware episode 1).
 */

#include <stdint.h>
#include "tile_map.h"
#include "tile_set.h"
#include "renderer.h"
#include "camera.h"
#include "input.h"
#include "wad.h"
#include "doom_map.h"
#include "sokol_app.h"

typedef struct {
    TileMap    *tile_map;     /* heap-allocated SoA tile grid              */
    TileSet    *tile_set;     /* heap-allocated atlas + GPU image          */
    Renderer    renderer;     /* value type — owns sgl pipeline            */
    Camera      camera;       /* value type                                */
    InputState  input;        /* value type — flat arrays                  */
    uint64_t    last_time;    /* stm_now() timestamp                       */

    /* DOOM map state */
    Wad        *wad;          /* open WAD handle (lives for engine lifetime) */
    DoomMap    *doom_map;     /* currently loaded DOOM map                   */
    int         current_map;  /* index into DOOM_MAPS[] (0 = E1M1)          */
} Engine;

void engine_init    (Engine *e);
void engine_frame   (Engine *e);
void engine_event   (Engine *e, const sapp_event *ev);
void engine_shutdown(Engine *e);
