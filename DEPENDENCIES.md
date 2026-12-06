# Dependencies

Everything here is third-party and keeps its own licence. No game code from
Mario Kart 64 is included; the ROM is loaded at runtime.

## N64 emulation core

The prebuilt core that actually runs the game. They are loaded at runtime and
are not part of this project's own source.

- Licence: GPL-2.0-or-later. Upstream sources are published under that licence;
  the shipped binaries are unmodified upstream builds.
- Shipped binaries: unmodified upstream builds downloaded from the core's public
  nightly buildbot - one Windows x86_64 DLL (2026-12-03), one Linux x86_64 `.so`
  (2026-12-04) and two Android `.so` files (arm64-v8a, x86_64). The Linux build
  links `libGL`, `libX11` and `libstdc++` at runtime; those come from the distro.
- Options used: software RDP rasterizer, multithreading `all threads`. These are
  set before the core is initialised, because it installs its defaults during
  that call. Any of them can be overridden from the command line with
  `--core-option key=value`.

Because the Android core is built with GLES support, it still requests a GL
context, but the software rasterizer produces plain frames, which is what the
frontend consumes.

## SDL3

Window, renderer, audio, gamepad, touch, file dialogs.

- Project: https://github.com/libsdl-org/SDL
- Licence: zlib
- Version: 3.4.22 (Windows and Android), 3.5.0 on the tested Linux machine
- Windows: prebuilt MinGW development package at
  `..\native\sdk\sdl3-mingw\SDL3-3.4.22\x86_64-w64-mingw32`
- Linux: system package, found through pkg-config
- Android: source at `android/SDL3-3.4.22`, compiled by Gradle/CMake

## Core API header

- `src/` contains the standard core interface header (MIT-style, see the header
  for its notice).
- Frontend integration follows the core's own reference files for option keys
  and the pad-to-N64 mapping.

## stb_easy_font.h

- https://github.com/nothings/stb (public domain / MIT)
- Used only to draw the frontend's text.

## Toolchain

- MinGW-w64 g++ 16.2.0 (Windows build)
- g++ 13.3.0 with system pkg-config (Linux build)
- Android Gradle Plugin 8.9.1, Gradle 8.12, NDK 27.0.12077973, JDK 17

## ROM

Mario Kart 64 (USA), 12,582,912 bytes,
SHA-1 `579C48E211AE952530FFC8738709F078D5DD215E`.
Not part of this source tree's licence; you need your own copy.
