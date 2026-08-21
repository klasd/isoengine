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
                       const Camera  *cam,
                       const Player  *player)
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
     *
     * The player cube is inserted at its current visual diagonal so it is
     * occluded correctly by tiles with a higher sum (painted on top of it).
     *
     * Depth key:  floor(px) + floor(py) + 1
     * ────────────────────────────────────────
     * Using floorf(px + py) would place the player on the *back* diagonal of
     * its current tile, causing the immediately-adjacent "front" tiles
     * (sum = floor(px)+floor(py)+1) to be painted over the player even while
     * standing still.  Adding 1 to the tile-floor sum places the player one
     * band forward so it always renders on top of the tile it occupies and
     * any tiles at the same forward depth.
     */
    int player_sum = (int)floorf(player->x) + (int)floorf(player->y) + 1;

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

        /* ── Draw player cube at its correct depth ──────────────────────
         *
         * Inserted after tiles on the player's current diagonal so tiles
         * with a higher sum (closer to the viewer) paint over the cube.
         *
         * Screen position uses the fractional visual coordinates (p->x, p->y)
         * via iso_cart_to_screen_f so the cube glides smoothly between tiles.
         *
         * Geometry — isometric cube of height cube_h sitting on the tile:
         *
         *   Top face (rhombus):  diamond shape raised cube_h above the tile
         *   Left face:           parallelogram, left side of the cube
         *   Right face:          parallelogram, right side of the cube
         */
        if (sum == player_sum) {
            float px, py;
            iso_cart_to_screen_f(player->x, player->y,
                                 cam->x, cam->y, cam->zoom,
                                 cam->screen_w, cam->screen_h,
                                 &px, &py);

            float cx     = px + tw * 0.5f;
            float cube_h = th;   /* one tile-height tall */

            /* Top face vertices (diamond raised by cube_h) */
            float tf_top_x = cx,      tf_top_y = py - cube_h;
            float tf_rgt_x = px + tw, tf_rgt_y = py + th * 0.5f - cube_h;
            float tf_bot_x = cx,      tf_bot_y = py + th - cube_h;
            float tf_lft_x = px,      tf_lft_y = py + th * 0.5f - cube_h;

            /* Tile diamond base vertices used by the side faces */
            float td_bot_x = cx,      td_bot_y = py + th;
            float td_lft_x = px,      td_lft_y = py + th * 0.5f;
            float td_rgt_x = px + tw, td_rgt_y = py + th * 0.5f;

            /* Switch to solid-colour rendering for the player */
            sgl_end();
            sgl_disable_texture();
            sgl_begin_quads();

            /* Top face — bright blue */
            sgl_c4b(80, 140, 255, 255);
            sgl_v2f_t2f(tf_top_x, tf_top_y, 0.0f, 0.0f);
            sgl_v2f_t2f(tf_rgt_x, tf_rgt_y, 0.0f, 0.0f);
            sgl_v2f_t2f(tf_bot_x, tf_bot_y, 0.0f, 0.0f);
            sgl_v2f_t2f(tf_lft_x, tf_lft_y, 0.0f, 0.0f);

            /* Left face — dark blue */
            sgl_c4b(40, 80, 180, 255);
            sgl_v2f_t2f(tf_lft_x, tf_lft_y, 0.0f, 0.0f);
            sgl_v2f_t2f(tf_bot_x, tf_bot_y, 0.0f, 0.0f);
            sgl_v2f_t2f(td_bot_x, td_bot_y, 0.0f, 0.0f);
            sgl_v2f_t2f(td_lft_x, td_lft_y, 0.0f, 0.0f);

            /* Right face — medium blue */
            sgl_c4b(60, 110, 220, 255);
            sgl_v2f_t2f(tf_bot_x, tf_bot_y, 0.0f, 0.0f);
            sgl_v2f_t2f(tf_rgt_x, tf_rgt_y, 0.0f, 0.0f);
            sgl_v2f_t2f(td_rgt_x, td_rgt_y, 0.0f, 0.0f);
            sgl_v2f_t2f(td_bot_x, td_bot_y, 0.0f, 0.0f);

            /* Resume textured tile rendering */
            sgl_end();
            sgl_enable_texture();
            sgl_texture(ts->view, ts->sampler);
            sgl_c4b(255, 255, 255, 255);
            sgl_begin_quads();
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
