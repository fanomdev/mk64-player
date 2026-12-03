# Dependencies

Everything here is third-party and keeps its own licence. No game code from
Mario Kart 64 is included; the ROM is loaded at runtime.

## Emulator core (Mupen64Plus-Next, Libretro)

The N64 emulator that actually runs the game.

- Project: https://github.com/libretro/mupen64plus-libretro-nx
- Licence: GPL-2.0-or-later (Mupen64Plus is GPL-2.0; the Libretro fork keeps GPL)
- Shipped binaries (nightly buildbot, downloaded 2026-12-03):
  - Windows x86_64: `core/mupen64plus_next_libretro.dll`
    `https://buildbot.libretro.com/nightly/windows/x86_64/mupen64plus_next_libretro.dll.zip`
  - Android arm64-v8a: `android_core/gles3/mupen64plus_next_gles3_libretro_android.so`
  - Android x86_64: `android_core/x86_64/mupen64plus_next_gles3_libretro_android.so`
    `https://buildbot.libretro.com/nightly/android/latest/<abi>/mupen64plus_next_gles3_libretro_android.so.zip`
- Options used: RDP plugin `angrylion` (software), Angrylion multithreading
  `all threads`. These are set before `retro_set_environment`, because the core
  installs its defaults during that call.

Because the Android core is built with GLES support, it still requests a GL
context, but Angrylion produces plain software frames, which is what the
frontend consumes.

A fallback core, `parallel_n64_libretro.dll` (Parallel N64), was downloaded to
`core2/` for comparison; it is not used by the player.

## SDL3

Window, renderer, audio, gamepad, touch, file dialogs.

- Project: https://github.com/libsdl-org/SDL
- Licence: zlib
- Version: 3.4.22
- Windows: prebuilt MinGW development package at
  `..\native\sdk\sdl3-mingw\SDL3-3.4.22\x86_64-w64-mingw32`
- Android: source at `android/SDL3-3.4.22`, compiled by Gradle/CMake

## Libretro API

- `src/libretro.h` from https://github.com/libretro/libretro-common (MIT-style,
  see the header)
- Frontend integration follows the core's own `core_libretro_ref.c` and
  `pad_libretro.c` for option keys and the RetroPad-to-N64 mapping.

## stb_easy_font.h

- https://github.com/nothings/stb (public domain / MIT)
- Used only to draw the frontend's text.

## Toolchain

- MinGW-w64 g++ 16.2.0 (Windows build)
- Android Gradle Plugin 8.9.1, Gradle 8.12, NDK 27.0.12077973, JDK 17

## ROM

Mario Kart 64 (USA), 12,582,912 bytes,
SHA-1 `579C48E211AE952530FFC8738709F078D5DD215E`.
Not part of this source tree's licence; you need your own copy.
