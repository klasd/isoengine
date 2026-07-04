/*
 * sokol_impl.c
 *
 * Single translation unit that compiles all Sokol library implementations.
 *
 * On macOS this file is compiled as Objective-C (CMakeLists.txt sets the
 * LANGUAGE OBJC property on this file) because the Metal and AppKit backends
 * in sokol_app.h and sokol_gfx.h require Objective-C.
 *
 * The graphics backend macro (SOKOL_METAL / SOKOL_D3D11 / SOKOL_GLCORE) is
 * injected by CMake via target_compile_definitions — do not define it here.
 */

#define SOKOL_APP_IMPL
#include "sokol_app.h"

/* sokol_gfx.h must be compiled before sokol_gl.h */
#define SOKOL_GFX_IMPL
#include "sokol_gfx.h"

#define SOKOL_GL_IMPL
#include "sokol_gl.h"

#define SOKOL_GLUE_IMPL
#include "sokol_glue.h"

#define SOKOL_LOG_IMPL
#include "sokol_log.h"

#define SOKOL_TIME_IMPL
#include "sokol_time.h"
