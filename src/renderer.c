#include "renderer.h"
#include "iso_math.h"
#include "sokol_glue.h"

void renderer_init(Renderer *r)
{
    /* Initialise sokol_gl — must be called after sg_setup() */
    sgl_setup(&(sgl_desc_t){
        .logger.func = 0,   /* inherit from sg_setup */
    });

    /*
     * Alpha-blend pipeline
     * ────────────────────
     * sgl_make_pipeline fills in the vertex layout and shader automatically;
     * we only override the blend state.  Standard "over" compositing:
     *   out.rgb = src.rgb * src.a + dst.rgb * (1 - src.a)
     * This lets the transparent diamond corners show the tiles behind them.
     */
    r->blend_pip = sgl_make_pipeline(&(sg_pipeline_desc){
        .colors[0].blend = {
            .enabled          = true,
            .src_factor_rgb   = SG_BLENDFACTOR_SRC_ALPHA,
            .dst_factor_rgb   = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
            .src_factor_alpha = SG_BLENDFACTOR_SRC_ALPHA,
            .dst_factor_alpha = SG_BLENDFACTOR_ONE_MINUS_SRC_ALPHA,
        },
    });

    /* Dark blue-grey background — distinct from any tile colour */
    r->pass_action = (sg_pass_action){
        .colors[0] = {
            .load_action = SG_LOADACTION_CLEAR,
            .clear_value = { 0.08f, 0.09f, 0.12f, 1.0f },
        },
    };
}

void renderer_shutdown(Renderer *r)
{
    sgl_destroy_pipeline(r->blend_pip);
    sgl_shutdown();
}

void renderer_draw_map(Renderer *r,
                       const TileMap *map,
                       const TileSet *ts,
                       const Camera  *cam)
{
    float sw = (float)cam->screen_w;
    float sh = (float)cam->screen_h;
    float tw = (float)ISO_TILE_W * cam->zoom;
    float th = (float)ISO_TILE_H * cam->zoom;

    /* ── Setup sokol_gl state for this frame ───────────────────────────── */

    sgl_defaults();
    sgl_load_pipeline(r->blend_pip);

    /* 2-D orthographic projection, Y-down screen space */
    sgl_matrix_mode_projection();
    sgl_load_identity();
    sgl_ortho(0.0f, sw, sh, 0.0f, -1.0f, 1.0f);

    sgl_matrix_mode_modelview();
    sgl_load_identity();

    /* Bind the tile atlas; set vertex colour to opaque white (no tint) */
    sgl_enable_texture();
    sgl_texture(ts->view, ts->sampler);
    sgl_c4b(255, 255, 255, 255);

    /* ── Compute conservative visible-tile range ────────────────────────
     *
     * Rather than iterating all (map_w × map_h) tiles and per-tile
     * screen-space culling, we derive the tile-space bounds that can
     * possibly overlap the viewport and clamp to the map extents.
     *
     * From iso_cart_to_screen:
     *   sx = (tx - ty) * tw/2 - cam_x + sw/2 - tw/2
     *   sy = (tx + ty) * th/2 - cam_y + sh/2
     *
     * A tile is visible when:
     *   sx + tw > 0  and  sx < sw    →  (tx-ty) ∈ (a_min, a_max]
     *   sy + th > 0  and  sy < sh    →  (tx+ty) ∈ (b_min, b_max]
     *
     * where a = tx-ty and b = tx+ty.
     */
    float inv_tw2 = 2.0f / tw;
    float inv_th2 = 2.0f / th;

    int a_min = (int)floorf((cam->x - sw * 0.5f - tw * 0.5f) * inv_tw2) - 1;
    int a_max = (int)ceilf ((cam->x + sw * 0.5f + tw * 0.5f) * inv_tw2) + 1;
    int b_min = (int)floorf((cam->y - sh * 0.5f - th        ) * inv_th2) - 1;
    int b_max = (int)ceilf ((cam->y + sh * 0.5f             ) * inv_th2) + 1;

    /* Clamp the sum range to what the map actually contains */
    int sum_min = b_min;
    int sum_max = b_max;
    if (sum_min < 0) sum_min = 0;
    if (sum_max > (map->width - 1) + (map->height - 1))
        sum_max = (map->width - 1) + (map->height - 1);

    /* ── Emit tile quads (painter's algorithm) ──────────────────────────
     *
     * Iterating diagonal sums s = tx+ty from low (back) to high (front)
     * guarantees correct back-to-front draw order without an explicit sort.
     * Within each diagonal we also clamp tx to the map and a bounds.
     */
    sgl_begin_quads();

    for (int sum = sum_min; sum <= sum_max; sum++) {
        /* tx range for this diagonal, clamped to map and a bounds */
        int tx0 = sum - (map->height - 1);   /* ty = map_h-1  → tx = sum-(h-1) */
        int tx1 = sum;                        /* ty = 0        → tx = sum       */

        /* further clamp by a bounds: tx - ty ∈ [a_min, a_max]
           ty = sum - tx  →  tx - (sum-tx) = 2tx - sum ∈ [a_min, a_max]
           tx ∈ [(sum+a_min)/2, (sum+a_max)/2]                             */
        int ta0 = (sum + a_min) / 2 - 1;
        int ta1 = (sum + a_max) / 2 + 1;
        if (tx0 < ta0) tx0 = ta0;
        if (tx1 > ta1) tx1 = ta1;

        /* clamp to map extents */
        if (tx0 < 0)              tx0 = 0;
        if (tx1 > map->width - 1) tx1 = map->width - 1;

        for (int tx = tx0; tx <= tx1; tx++) {
            int ty = sum - tx;
            if (ty < 0 || ty >= map->height) continue;

            /* Screen position of this tile's quad top-left corner */
            float sx, sy;
            iso_cart_to_screen(tx, ty,
                               cam->x, cam->y, cam->zoom,
                               cam->screen_w, cam->screen_h,
                               &sx, &sy);

            /* Fetch UVs for this tile graphic */
            uint16_t id = tile_map_get_id(map, tx, ty);
            float u0 = ts->u0[id], v0 = ts->v0[id];
            float u1 = ts->u1[id], v1 = ts->v1[id];

            /* Emit quad (top-left → top-right → bottom-right → bottom-left) */
            sgl_v2f_t2f(sx,      sy,      u0, v0);
            sgl_v2f_t2f(sx + tw, sy,      u1, v0);
            sgl_v2f_t2f(sx + tw, sy + th, u1, v1);
            sgl_v2f_t2f(sx,      sy + th, u0, v1);
        }
    }

    sgl_end();

    /* ── Submit to the GPU ──────────────────────────────────────────────── */
    sg_begin_pass(&(sg_pass){
        .action    = r->pass_action,
        .swapchain = sglue_swapchain(),
    });
    sgl_draw();
    sg_end_pass();
    sg_commit();
}
