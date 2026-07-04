/*
 * main.c — sokol_app entry point
 *
 * This file is intentionally thin: it owns one static Engine instance and
 * forwards the four sokol_app callbacks to the engine.  All engine logic
 * lives in engine.c and its subsystems.
 *
 * sokol_app lifecycle
 * ───────────────────
 *   sokol_main()  — called before anything else; returns the app descriptor
 *   init_cb       — once, after the window and 3D context are created
 *   frame_cb      — once per frame (at the display refresh rate)
 *   event_cb      — for each input/window event
 *   cleanup_cb    — once, before the process exits
 */

#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_log.h"
#include "engine.h"

static Engine g_engine;

/* ── Callbacks ────────────────────────────────────────────────────────────── */

static void app_init(void)
{
    /* Initialise sokol_gfx first; the backend is selected at compile time
       by the SOKOL_METAL / SOKOL_D3D11 / SOKOL_GLCORE define (see CMake). */
    sg_setup(&(sg_desc){
        .environment = sglue_environment(),
        .logger.func = slog_func,
    });

    engine_init(&g_engine);
}

static void app_frame(void)
{
    engine_frame(&g_engine);
}

static void app_event(const sapp_event *e)
{
    engine_event(&g_engine, e);
}

static void app_cleanup(void)
{
    engine_shutdown(&g_engine);
    sg_shutdown();
}

/* ── Entry point ──────────────────────────────────────────────────────────── */

sapp_desc sokol_main(int argc, char *argv[])
{
    (void)argc;
    (void)argv;

    return (sapp_desc){
        .init_cb       = app_init,
        .frame_cb      = app_frame,
        .event_cb      = app_event,
        .cleanup_cb    = app_cleanup,
        .width         = 1280,
        .height        = 720,
        .window_title  = "isoengine",
        .icon.sokol_default = true,
        .logger.func   = slog_func,
    };
}
