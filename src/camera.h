#pragma once
/*
 * camera.h — 2D isometric camera (pan + zoom)
 *
 * The camera stores a world-space position (x, y) that maps to the screen
 * centre, and a zoom scale factor.  The renderer uses these values together
 * with the viewport size to convert tile coordinates to screen pixels.
 */

#include "input.h"

#define CAMERA_PAN_SPEED  300.0f   /* pixels per second at zoom = 1 */
#define CAMERA_ZOOM_STEP    0.1f   /* zoom units per scroll tick     */
#define CAMERA_ZOOM_MIN     0.25f
#define CAMERA_ZOOM_MAX     4.0f

typedef struct {
    float x, y;        /* world-space iso position at screen centre */
    float zoom;        /* scale factor applied to tile sizes         */
    int   screen_w;    /* current viewport width  in pixels          */
    int   screen_h;    /* current viewport height in pixels          */
} Camera;

/* Initialise camera centred on the given screen dimensions. */
void camera_init(Camera *cam, int screen_w, int screen_h);

/* Pan and zoom using keyboard / scroll input; dt is delta time in seconds. */
void camera_update(Camera *cam, const InputState *input, float dt);

/* Update the stored viewport size (call on window resize). */
void camera_resize(Camera *cam, int screen_w, int screen_h);
