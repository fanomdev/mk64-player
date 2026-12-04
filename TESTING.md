# MK64 Player - Testing Report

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
