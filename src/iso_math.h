#pragma once
/*
 * iso_math.h — header-only isometric projection utilities
 *
 * Coordinate conventions
 * ──────────────────────
 *   Tile grid  : (tx, ty) integer tile coordinates, origin top of diamond map.
 *                x increases right-down, y increases left-down (standard 2:1 iso).
 *
 *   Screen     : origin top-left, x right, y down (standard 2D screen space).
 *
 *   Camera     : (cam_x, cam_y) is the world-space iso position that maps to
 *                the screen centre.  Increasing cam_x pans right, cam_y pans
 *                down.  Zoom scales tile sizes uniformly.
 *
 * Tile quad geometry
 * ──────────────────
 *   Each tile is rendered as a (TILE_W × TILE_H) rectangle.
 *   The actual visible diamond is drawn inside that rectangle;
 *   pixels outside the diamond are transparent (alpha = 0).
 *
 *         col
 *          ●──────────────────────● (tx+TILE_W, ty)
 *          │      diamond         │
 *          │    top vertex        │
 *          │         /\           │
 *          │        /  \          │
 *          │       / ★  \         │    ★ = tile centre
 *          │      \      /        │
 *          │       \    /         │
 *          │        \  /          │
 *          │         \/           │
 *          │   bottom vertex      │
 *          ●──────────────────────● (tx+TILE_W, ty+TILE_H)
 *         (tx, ty+TILE_H)
 *
 * Projection formulas
 * ───────────────────
 *   Given tile (tx, ty), zoom z, camera (cx, cy), screen (sw, sh):
 *
 *     iso_x = (tx - ty) * (TILE_W/2 * z)   world-space centre column
 *     iso_y = (tx + ty) * (TILE_H/2 * z)   world-space centre row
 *
 *     screen_x = iso_x - cx + sw/2 - (TILE_W/2 * z)   quad left edge
 *     screen_y = iso_y - cy + sh/2                     quad top  edge
 *
 * Draw order (painter's algorithm)
 * ─────────────────────────────────
 *   Iterate diagonal sums s = tx + ty from 0 to (map_w-1)+(map_h-1).
 *   Within each diagonal, iterate tx from 0 to map_w-1 (ty = s-tx).
 *   This produces correct back-to-front order with no explicit sort.
 */

#include <math.h>

/* ── Constants ────────────────────────────────────────────────────────────── */
#define ISO_TILE_W  64      /* tile bounding-box width  in pixels (zoom = 1) */
#define ISO_TILE_H  32      /* tile bounding-box height in pixels (zoom = 1) */

/* ── Projection ───────────────────────────────────────────────────────────── */

/*
 * iso_cart_to_screen
 * Converts tile grid coordinates to the top-left screen position of the
 * tile's bounding quad.
 *
 *   tx, ty      — integer tile coordinates
 *   cam_x/y     — camera world position
 *   zoom        — camera zoom factor
 *   screen_w/h  — viewport dimensions in pixels
 *   out_sx/sy   — output screen pixel position (quad top-left)
 */
static inline void iso_cart_to_screen(
    int tx, int ty,
    float cam_x, float cam_y, float zoom,
    int screen_w, int screen_h,
    float *out_sx, float *out_sy)
{
    float tw = (float)ISO_TILE_W * zoom;
    float th = (float)ISO_TILE_H * zoom;
    *out_sx = (float)(tx - ty) * (tw * 0.5f) - cam_x + (float)screen_w * 0.5f - tw * 0.5f;
    *out_sy = (float)(tx + ty) * (th * 0.5f) - cam_y + (float)screen_h * 0.5f;
}

/*
 * iso_screen_to_cart
 * Converts a screen pixel coordinate to fractional tile coordinates.
 * Useful for mouse picking and range culling.
 *
 *   sx, sy      — screen pixel position
 *   cam_x/y     — camera world position
 *   zoom        — camera zoom factor
 *   screen_w/h  — viewport dimensions
 *   out_tx/ty   — output fractional tile coords (floor to get tile index)
 */
static inline void iso_screen_to_cart(
    float sx, float sy,
    float cam_x, float cam_y, float zoom,
    int screen_w, int screen_h,
    float *out_tx, float *out_ty)
{
    float tw = (float)ISO_TILE_W * zoom;
    float th = (float)ISO_TILE_H * zoom;
    /* shift to centred-world space */
    float wx = sx - (float)screen_w * 0.5f + cam_x + tw * 0.5f;
    float wy = sy - (float)screen_h * 0.5f + cam_y;
    /* invert the iso projection:
         wx = (tx - ty) * tw/2   =>  tx - ty = wx * 2/tw  =: a
         wy = (tx + ty) * th/2   =>  tx + ty = wy * 2/th  =: b
         tx = (a + b) / 2,  ty = (b - a) / 2               */
    float a = wx * 2.0f / tw;
    float b = wy * 2.0f / th;
    *out_tx = (a + b) * 0.5f;
    *out_ty = (b - a) * 0.5f;
}
