#include "input.h"
#include <string.h>

void input_handle_event(InputState *input, const sapp_event *e)
{
    switch (e->type) {
        case SAPP_EVENTTYPE_KEY_DOWN:
            if ((int)e->key_code < SAPP_MAX_KEYCODES)
                input->keys[(int)e->key_code] = true;
            break;

        case SAPP_EVENTTYPE_KEY_UP:
            if ((int)e->key_code < SAPP_MAX_KEYCODES)
                input->keys[(int)e->key_code] = false;
            break;

        case SAPP_EVENTTYPE_MOUSE_MOVE:
            input->mouse_x = e->mouse_x;
            input->mouse_y = e->mouse_y;
            break;

        case SAPP_EVENTTYPE_MOUSE_DOWN:
            if ((int)e->mouse_button < SAPP_MAX_MOUSEBUTTONS)
                input->mouse_buttons[(int)e->mouse_button] = true;
            break;

        case SAPP_EVENTTYPE_MOUSE_UP:
            if ((int)e->mouse_button < SAPP_MAX_MOUSEBUTTONS)
                input->mouse_buttons[(int)e->mouse_button] = false;
            break;

        case SAPP_EVENTTYPE_MOUSE_SCROLL:
            input->scroll_y += e->scroll_y;
            break;

        default:
            break;
    }
}

void input_end_frame(InputState *input)
{
    memcpy(input->keys_prev, input->keys, sizeof(input->keys));
    memcpy(input->mouse_buttons_prev, input->mouse_buttons, sizeof(input->mouse_buttons));
    input->scroll_y = 0.0f;
}
