# MK64 Player - Testing Report

## Linux (x86_64, system SDL3 3.5.0, nightly Linux core + software rasterizer)

Verified on Ubuntu 24.04, i5-8365U (4 cores / 8 threads), Intel UHD 620, with
`bin/mk64_player` built by `build_linux.sh` against system SDL3.

| Check | Result |
| --- | --- |
| Core loads | `bin/core/mupen64plus_next_libretro.so` resolves every symbol and logs `mupen64plus: Init new dynarec` |
| `--self-test 900` | PASS - `video=831 audio=640825 peak=28790 size=640x240 nonblack=525250 read=1` |
| Frame timing | 900 emulated frames in 15-19 s wall (45-54 fps), uncapped, headless |
| Savestate | PASS - `saved=1 loaded=1 size=16793412 video=1011` |
| Settings round-trip | PASS (`vol=37 limit=30 fps=1 key=14`) |
| Touch identity check | PASS (`slot0->START`) |
| UI screenshots | 4/4 captured on `opengl`, `opengles2` and `software` renderers |
| Scripted `--auto` | Reached real Luigi Raceway gameplay (3 laps, positions, AI karts) |
| Real loop FPS | 30-50 fps in-game, varies by scene; core-bound, see below |
| Exit | Clean `exit=0`, no ASan findings |

### What the measurements showed

- The renderer is not the bottleneck. `opengl`, `opengles2` and `software` all
  landed in the same 25-50 fps band in-game.
- The emulator is. Uncapped, headless, the core produces ~48-66 fps on this CPU
  with the software (Angrylion) rasteriser. That is also what the paced game loop
  delivers, so the frontend is waiting on the core, not the other way round.
- Rasteriser threads: `all threads`, `4` and `2` measured 47-54, 42-45 and 48-58
  fps respectively across repeated runs. The differences are inside the noise,
  so the core's own default (`all threads`) was kept. An earlier single-run
  measurement suggested 4 threads was much faster, but repeated runs did not
  reproduce it.
- On this class of laptop, expect 30-50 fps. That is the cost of pixel-exact
  software rendering, not a port bug. Core options are exposed with
  `--core-option k=v` for tuning.

### Bug found and fixed while porting

The app called `SDL_free()` on the pointer returned by `SDL_GetBasePath()`. SDL3
caches that string and frees it again in `SDL_Quit()`, so every exit was a
double free - the Linux and Windows builds aborted at shutdown, and only the
Android build (where SDL's base path comes from a different backend) was
unaffected. The base path is now copied and left alone. `SDL_GetPrefPath()` still
returns a caller-owned string, so that one is still freed.

## Windows (SDL3 / MinGW / native core + software rasterizer) - PASS

| Test | Result |
| --- | --- |
| `--self-test 900` | PASS - `video=831 audio=640825 peak=28790 size=640x240 nonblack=525975 read=1` |
| Frame timing | 600 emulated frames = 10.0 s wall clock (real-time, not fast-forwarded) |
| Savestate | `saved=1 loaded=1 size=16793412 video=1011` PASS |
| Settings round-trip | PASS (`vol=37 limit=30 fps=1 key=14`) |
| UI screenshots | 4/4 screens captured; layout overflow bugs fixed during the run |
| Scripted auto-run | Reached real Luigi Raceway gameplay (3 laps, positions, AI karts) |
| Analog steering | Injected stick drove real turns; collision + reverse worked |
| Real keyboard | SendKeys keypresses drove launcher navigation, PLAY, menus |
| Audio | Stream opened at 44100 Hz; queue-drift guard added (25 ms target, +/-2% pitch) |

## Android (x86_64 emulator, android-34 google_apis, SwiftShader GLES)

Issues found and fixed during this session:

1. `ClassNotFoundException: org.mk64.player.SDLActivity` - manifest activity name
   changed to the template's real class `org.libsdl.app.SDLActivity`.
2. `nativeRunMain(): Couldn't find function SDL_main in library` - added
   `#include <SDL3/SDL_main.h>` to the entry file; the entry is now exported as
   `SDL_main` as SDL3's Android JNI layer expects.
3. Touch pause button only set `paused` without opening the pause menu - soft-lock
   on touch devices. Now sets `screen = SCR_PAUSE`.

Verified on the emulator:

| Check | Result |
| --- | --- |
| App launch | SDL `onCreate -> surfaceChanged -> SDL_main -> renderer -> orientation=landscape(2340x1080) -> Displayed` - process alive |
| Frames | Presented via EGL/GLES; Choreographer reported skipped frames (slow software GL) |
| Touch -> game | Tap on PLAY launched the real game (N64 splash-screen frame-tracking in log) |
| FPS | Low on the emulator: EGL frame durations ~100-3500 ms, vsync misses, Choreographer skips - emulator-only software renderer; real-device numbers expected higher |
| Audio | SDL audio stream opens (device present in log); full playback validated on Windows only so far |

## Known limitations (honest)

- Android verified on an x86_64 emulator only; no physical device attached/tested.
- Two physical gamepads not yet validated (second-pad code present).
- Emulator FPS is low (software GLES + software rasterizer); real phones may differ.
- No netplay, cheats, texture packs, widescreen (core defaults).
- ROM must be legally obtained by the user.
