MK64 Player 1.3.0 - builds and runs on Linux.

A Linux port of the same front end, plus a crash fix that hit every platform
except Android.

1. **Linux support.** `build_linux.sh` builds `bin/mk64_player` against system
   SDL3 through pkg-config. The core now resolves its shared object per
   platform - a `.dll` on Windows, a `.so` on Linux, a JNI library name on
   Android - so the same source builds all three.

2. **Crash on exit, fixed.** The launcher passed `SDL_GetBasePath()`'s string to
   `SDL_free()`. SDL caches that string and frees it again when you call
   `SDL_Quit()`, so shutting the program down was a double free. It showed up as
   a glibc abort (`corrupted size vs. prev_size`, `double free detected in
   tcache 2`) or a plain segfault in exit handlers. The string is now copied and
   left for SDL to own. `SDL_GetPrefPath()` still returns a caller-owned string,
   so that one is still freed.

3. **Core options from the command line.** `--core-option key=value` overrides a
   core setting for one run, and the launch dump now lists every option the
   core is actually using. Useful when chasing a frame rate on unknown
   hardware, since the rasteriser and its thread count are the knobs that move
   the number.

4. **`[fps]` now reports frames the core produced**, not just the paced render
   loop, in `--record` mode. The loop count is capped by the pacer and always
   reads 60 even while the emulator is falling behind, which makes it useless
   for diagnosis. `--autostart --record out --record-every 0` now prints
   `[fps] loop=60 video=44` style lines once a second.

Linux is not verified on a Raspberry Pi or other exotic box, and no physical
Android device was attached during this release.

    mk64_player (Linux x86_64)   built by build_linux.sh against SDL3 3.5.0
    mk64_player.exe             Windows, unchanged

## Downloads

- **Windows:** `mk64_player.exe` + `SDL3.dll` in the same folder, plus your own
  `mk64.us.z64` in `rom\`.
- **Linux:** `mk64_player` from `build_linux.sh`, with
  `core/mupen64plus_next_libretro.so` beside it and `rom/mk64.z64`. Needs
  `libsdl3-dev` (Debian/Ubuntu), `SDL3-devel` (Fedora) or `sdl3` (Arch) to
  build.
- **Android:** `mk64_player.apk`. The ROM is bundled inside the APK.

Developed by fanom. Linux port by Uzair Mughal.