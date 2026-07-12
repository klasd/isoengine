cmake_minimum_required(VERSION 3.20)
project(isoengine C)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)

# ──────────────────────────────────────────────────────────────────────────────
# Sources
# ──────────────────────────────────────────────────────────────────────────────
set(SOURCES
    src/main.c
    src/sokol_impl.c
    src/engine.c
    src/tile_map.c
    src/tile_set.c
    src/renderer.c
    src/camera.c
    src/input.c
    src/wad.c
    src/doom_map.c
    src/wad_to_tilemap.c
)

add_executable(isoengine ${SOURCES})

target_include_directories(isoengine PRIVATE
    libs/sokol          # sokol_app.h, sokol_gfx.h, sokol_glue.h, sokol_log.h, sokol_time.h
    libs/sokol/util     # sokol_gl.h
    src                 # project headers
)

# ──────────────────────────────────────────────────────────────────────────────
# Platform-specific backend and link requirements
# ──────────────────────────────────────────────────────────────────────────────
if(APPLE)
    # sokol_impl.c must be compiled as Objective-C on macOS so that the
    # Metal and AppKit backends in sokol_app.h/sokol_gfx.h compile correctly.
    set_source_files_properties(src/sokol_impl.c PROPERTIES LANGUAGE OBJC)

    target_compile_definitions(isoengine PRIVATE SOKOL_METAL)

    target_link_libraries(isoengine PRIVATE
        "-framework Cocoa"
        "-framework Metal"
        "-framework MetalKit"
        "-framework QuartzCore"
    )
elseif(WIN32)
    target_compile_definitions(isoengine PRIVATE SOKOL_D3D11)

    target_link_libraries(isoengine PRIVATE d3d11 dxgi)
else()
    # Linux (X11 + OpenGL 3.3 core)
    target_compile_definitions(isoengine PRIVATE SOKOL_GLCORE)

    find_package(OpenGL REQUIRED)
    target_link_libraries(isoengine PRIVATE
        ${OPENGL_LIBRARIES}
        m dl pthread
        X11 Xi Xcursor
    )
endif()

# ──────────────────────────────────────────────────────────────────────────────
# Warnings
# ──────────────────────────────────────────────────────────────────────────────
if(MSVC)
    target_compile_options(isoengine PRIVATE /W3)
else()
    target_compile_options(isoengine PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()
