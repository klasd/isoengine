#pragma once
/*
 * renderer.h — sokol_gl-based isometric tile renderer
 *
 * Rendering model
 * ───────────────
 *   sokol_gl provides an OpenGL-1.x-style immediate-mode API that is
 *   internally backed by sokol_gfx, so it works on Metal, D3D11, and
 *   OpenGL without any custom shaders.
 *
 *   Each frame renderer_draw_map() does the following in order:
 *
 *     1. Set a 2-D orthographic projection matching the current viewport.
 *     2. Bind the tile atlas image + sampler.
 *     3. Iterate visible tiles in diagonal-sum order (painter's algorithm —
 *        back-to-front depth, no sort buffer required).
 *     4. For each visible tile emit 4 vertices (one textured quad).
 *     5. Begin the sokol render pass, submit all queued draw calls, end pass.
 *
 *   The blend pipeline uses standard alpha blending so the transparent
 *   corners of diamond tile quads show the tiles behind them.
 *
 * DOD notes
 * ─────────
 *   The renderer is a plain struct (value type).  All tile data lives in
 *   the TileMap SoA arrays; the renderer only reads them — no copies.
 */

#include "sokol_gfx.h"
#include "sokol_gl.h"
#include "tile_map.h"
#include "tile_set.h"
#include "camera.h"
#include "player.h"

typedef struct {
    sgl_pipeline   blend_pip;
    sg_pass_action pass_action;
} Renderer;

/* Initialise sokol_gl and create the alpha-blend pipeline.
   Must be called after sg_setup(). */
void renderer_init(Renderer *r);

/* Destroy the pipeline handle. */
void renderer_shutdown(Renderer *r);

/*
 * Draw the entire tile map for the current frame, with the player cube
 * inserted at the correct depth in the painter's-algorithm order.
 * Internally: queues all tile quads → begins the swapchain pass →
 * submits → ends pass → sg_commit().
 */
void renderer_draw_map(Renderer *r,
                       const TileMap *map,
                       const TileSet *ts,
                       const Camera  *cam,
                       const Player  *player);
