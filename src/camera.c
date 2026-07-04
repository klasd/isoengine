#include "camera.h"

void camera_init(Camera *cam, int screen_w, int screen_h)
{
    cam->x        = 0.0f;
    cam->y        = 0.0f;
    cam->zoom     = 1.0f;
    cam->screen_w = screen_w;
    cam->screen_h = screen_h;
}

void camera_update(Camera *cam, const InputState *input, float dt)
{
    /* Pan speed is expressed in world-space pixels/sec at zoom=1.
       Dividing by zoom keeps the on-screen movement speed constant
       regardless of how far the user has zoomed in or out. */
    float speed = CAMERA_PAN_SPEED * dt / cam->zoom;

    if (input_key_down(input, SAPP_KEYCODE_W) ||
        input_key_down(input, SAPP_KEYCODE_UP))
        cam->y -= speed;

    if (input_key_down(input, SAPP_KEYCODE_S) ||
        input_key_down(input, SAPP_KEYCODE_DOWN))
        cam->y += speed;

    if (input_key_down(input, SAPP_KEYCODE_A) ||
        input_key_down(input, SAPP_KEYCODE_LEFT))
        cam->x -= speed;

    if (input_key_down(input, SAPP_KEYCODE_D) ||
        input_key_down(input, SAPP_KEYCODE_RIGHT))
        cam->x += speed;

    /* Zoom via scroll wheel */
    if (input->scroll_y != 0.0f) {
        cam->zoom += input->scroll_y * CAMERA_ZOOM_STEP;
        if (cam->zoom < CAMERA_ZOOM_MIN) cam->zoom = CAMERA_ZOOM_MIN;
        if (cam->zoom > CAMERA_ZOOM_MAX) cam->zoom = CAMERA_ZOOM_MAX;
    }
}

void camera_resize(Camera *cam, int screen_w, int screen_h)
{
    cam->screen_w = screen_w;
    cam->screen_h = screen_h;
}
