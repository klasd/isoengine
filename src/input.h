#pragma once
/*
 * input.h — flat-array keyboard / mouse state (DOD: no heap, no objects)
 *
 * Usage
 * ─────
 *   1. Call input_handle_event() from the sokol_app event callback.
 *   2. Query state during the frame with input_key_down / input_key_pressed.
 *   3. Call input_end_frame() at the end of each frame to advance edge state.
 */

#include <stdbool.h>
#include "sokol_app.h"

typedef struct {
    /* Keyboard */
    bool keys[SAPP_MAX_KEYCODES];       /* true while key is held */
    bool keys_prev[SAPP_MAX_KEYCODES];  /* held state one frame ago */

    /* Mouse */
    float mouse_x;
    float mouse_y;
    float scroll_y;     /* accumulated scroll delta for the current frame */
} InputState;

/* Feed a sokol_app event into the input state. */
void input_handle_event(InputState *input, const sapp_event *e);

/* Must be called once at the END of each frame.
   Advances keys_prev and resets per-frame accumulators. */
void input_end_frame(InputState *input);

/* True while the key is held down. */
static inline bool input_key_down(const InputState *input, sapp_keycode key)
{
    return ((int)key < SAPP_MAX_KEYCODES) && input->keys[(int)key];
}

/* True only on the frame the key was first pressed (rising edge). */
static inline bool input_key_pressed(const InputState *input, sapp_keycode key)
{
    return ((int)key < SAPP_MAX_KEYCODES) && input->keys[(int)key] && !input->keys_prev[(int)key];
}
