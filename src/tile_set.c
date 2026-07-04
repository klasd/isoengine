#include "tile_set.h"
#include <stdlib.h>
#include <math.h>
#include <assert.h>

/* ── Built-in colour palette ────────────────────────────────────────────────
   Add new entries here (up to MAX_TILE_TYPES) to extend the tileset.
   Colours are in RGB order, 0-255 per channel.                              */
typedef struct { uint8_t r, g, b; } Rgb;

static const Rgb s_tile_colors[] = {
    {  74, 124,  63 },   /* 0  TILE_GRASS */
    { 139,  94,  60 },   /* 1  TILE_DIRT  */
    {  42, 109, 181 },   /* 2  TILE_WATER */
    { 122, 122, 122 },   /* 3  TILE_STONE */
    { 212, 185, 106 },   /* 4  TILE_SAND  */
    { 220, 232, 240 },   /* 5  TILE_SNOW  */
    { 192,  57,  27 },   /* 6  TILE_LAVA  */
    {  92,  61,  30 },   /* 7  TILE_WOOD  */
    /* ── extend here ── */
};
#define NUM_BUILTIN_COLORS ((int)(sizeof(s_tile_colors) / sizeof(s_tile_colors[0])))

/* Gray used for any tile ID that exceeds the colour table. */
static const Rgb FALLBACK_COLOR = { 160, 160, 160 };

/* ── Helpers ─────────────────────────────────────────────────────────────── */

static uint8_t clamp_u8(float v)
{
    if (v <= 0.0f)   return 0;
    if (v >= 255.0f) return 255;
    return (uint8_t)v;
}

/*
 * draw_iso_diamond
 * ────────────────
 * Renders a single 64×32 isometric diamond tile into a CPU pixel buffer.
 *
 * The diamond occupies the full bounding box of the tile cell.  Pixels
 * outside the diamond are left at their initial value (calloc → alpha=0,
 * transparent), so the atlas can be used with alpha blending to render
 * correctly overlapping tile quads.
 *
 * Visual style
 * ────────────
 *   • Top vertex area: slightly brighter (simulates overhead lighting).
 *   • Bottom vertex area: slightly darker.
 *   • 1-pixel border: 50% darker — makes tiles visually distinct.
 *
 * Parameters
 * ──────────
 *   pixels   — RGBA8 atlas pixel buffer (calloc'd, all transparent)
 *   atlas_w  — total atlas width in pixels (for stride calculation)
 *   col, row — tile position in the atlas grid (not pixel position)
 *   c        — base RGB colour for this tile type
 */
static void draw_iso_diamond(
    uint8_t *pixels, int atlas_w,
    int col, int row, Rgb c)
{
    int x0 = col * ATLAS_TILE_W;
    int y0 = row * ATLAS_TILE_H;

    /* Centre of the bounding box in pixel coordinates */
    int cx = x0 + ATLAS_TILE_W / 2;   /* = x0 + 32 */
    int cy = y0 + ATLAS_TILE_H / 2;   /* = y0 + 16 */

    for (int py = y0; py < y0 + ATLAS_TILE_H; py++) {
        for (int px = x0; px < x0 + ATLAS_TILE_W; px++) {
            /*
             * Normalised Manhattan distance from the diamond centre.
             *   dx ∈ [-1, 1]  (horizontal half-width of bounding box)
             *   dy ∈ [-1, 1]  (vertical   half-height of bounding box)
             *   dist = |dx| + |dy|  — 1.0 on the diamond edge, <1 inside
             */
            float dx   = (float)(px - cx) / (ATLAS_TILE_W * 0.5f);
            float dy   = (float)(py - cy) / (ATLAS_TILE_H * 0.5f);
            float dist = fabsf(dx) + fabsf(dy);

            int base = (py * atlas_w + px) * 4;

            if (dist < 0.93f) {
                /*
                 * Interior: gradient shading.
                 * dy = -1 → top vertex (bright), dy = +1 → bottom vertex (dark).
                 * shade range ≈ [0.70, 1.20].
                 */
                float shade = (dy < 0.0f)
                    ? 1.0f + (-dy) * 0.20f   /* top half:    1.0 … 1.20 */
                    : 1.0f -   dy  * 0.30f;  /* bottom half: 1.0 … 0.70 */

                pixels[base + 0] = clamp_u8((float)c.r * shade);
                pixels[base + 1] = clamp_u8((float)c.g * shade);
                pixels[base + 2] = clamp_u8((float)c.b * shade);
                pixels[base + 3] = 255;
            } else if (dist <= 1.0f) {
                /* Border: 50% darker, fully opaque */
                pixels[base + 0] = c.r / 2;
                pixels[base + 1] = c.g / 2;
                pixels[base + 2] = c.b / 2;
                pixels[base + 3] = 255;
            }
            /* else: outside the diamond — leave alpha = 0 (transparent) */
        }
    }
}

/* ── Public API ──────────────────────────────────────────────────────────── */

TileSet *tile_set_create(int count)
{
    assert(count > 0 && count <= MAX_TILE_TYPES);

    TileSet *ts = (TileSet *)calloc(1, sizeof(TileSet));
    ts->count = count;

    /* Atlas dimensions */
    int rows    = (count + ATLAS_COLS - 1) / ATLAS_COLS;
    int atlas_w = ATLAS_COLS * ATLAS_TILE_W;   /* 512 px — fits any GPU */
    int atlas_h = rows       * ATLAS_TILE_H;

    /* Allocate RGBA8 pixel buffer.  calloc zeroes it → all pixels start
       transparent (alpha = 0) so areas outside diamonds are invisible. */
    uint8_t *pixels = (uint8_t *)calloc((size_t)(atlas_w * atlas_h * 4), 1);

    for (int i = 0; i < count; i++) {
        int col = i % ATLAS_COLS;
        int row = i / ATLAS_COLS;

        Rgb color = (i < NUM_BUILTIN_COLORS) ? s_tile_colors[i] : FALLBACK_COLOR;
        draw_iso_diamond(pixels, atlas_w, col, row, color);

        /* Store normalised UV coordinates for this tile */
        ts->u0[i] = (float)(col       * ATLAS_TILE_W) / (float)atlas_w;
        ts->v0[i] = (float)(row       * ATLAS_TILE_H) / (float)atlas_h;
        ts->u1[i] = (float)((col + 1) * ATLAS_TILE_W) / (float)atlas_w;
        ts->v1[i] = (float)((row + 1) * ATLAS_TILE_H) / (float)atlas_h;
    }

    /* Upload atlas to GPU */
    ts->image = sg_make_image(&(sg_image_desc){
        .width        = atlas_w,
        .height       = atlas_h,
        .pixel_format = SG_PIXELFORMAT_RGBA8,
        .data.mip_levels[0] = {
            .ptr  = pixels,
            .size = (size_t)(atlas_w * atlas_h * 4),
        },
        .label = "tile-atlas",
    });

    /* Create a texture view for use with sgl_texture() */
    ts->view = sg_make_view(&(sg_view_desc){
        .texture.image = ts->image,
        .label = "tile-atlas-view",
    });

    /* Nearest-neighbour sampler — preserves crisp pixel art edges */
    ts->sampler = sg_make_sampler(&(sg_sampler_desc){
        .min_filter = SG_FILTER_NEAREST,
        .mag_filter = SG_FILTER_NEAREST,
        .wrap_u     = SG_WRAP_CLAMP_TO_EDGE,
        .wrap_v     = SG_WRAP_CLAMP_TO_EDGE,
        .label      = "tile-sampler",
    });

    free(pixels);
    return ts;
}

void tile_set_destroy(TileSet *ts)
{
    if (!ts) return;
    sg_destroy_image(ts->image);
    sg_destroy_view(ts->view);
    sg_destroy_sampler(ts->sampler);
    free(ts);
}
