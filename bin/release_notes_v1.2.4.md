MK64 Player 1.2.4 - smoother on high-refresh phones.

Two mobile-only stutter causes are fixed:

1. The app was taking a full-screen screenshot every 90 frames on every screen,
   including the loading screen. The GPU readback and BMP write ran on the
   main thread and hitched about once every 1.5 seconds. That automatic
   capture is gone.

2. Vsync was only enabled on 55-75 Hz displays, and while it was on the
   software frame pacer was skipped. On 90/120 Hz phones that left the loop
   running at the panel's refresh rate instead of the game's 60 Hz, which
   makes the emulator do double work and judder. Vsync is now always used to
   align presents, while the pacer alone decides when the emulator runs - so
   a 120 Hz phone shows sixty game frames a second, each held for two refreshes.

Menus and the loading screen now use the same precise pacer instead of a
coarse 16 ms sleep.

    mk64_player.apk   34,356,006 bytes
    SHA-256: D496BD7CA20D6FA20A489CF17884CDD71F0F0C3B06D01EDF6948E8DBEC74F802

## Downloads

- **Windows:** `mk64_player.exe` + `SDL3.dll` in the same folder, plus your own
  `mk64.us.z64` in `rom\`.
- **Android:** `mk64_player.apk` (arm64-v8a, armeabi-v7a, x86_64). The ROM is
  bundled inside the APK.

Developed by fanom.
