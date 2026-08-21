# isoengine

A cross-platform isometric game engine written in C99, built on the [sokol](https://github.com/floooh/sokol) header-only library.

## Building

### Prerequisites

- CMake >= 3.20
- A C99-capable compiler (GCC, Clang, or MSVC)

**Linux (Debian/Ubuntu):**
```bash
sudo apt install cmake build-essential libgl1-mesa-dev libx11-dev libxi-dev libxcursor-dev
```

### Steps

1. Initialize the vendored sokol submodule:
   ```bash
   git submodule update --init --recursive
   ```

2. Configure and build:
   ```bash
   cmake -S . -B build
   cmake --build build
   ```

The binary will be at `build/isoengine`.

### Optional

For an optimized release build:
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
```
