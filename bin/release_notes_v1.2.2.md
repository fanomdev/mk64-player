MK64 Player 1.2.2 - touch buttons fixed, smoother pacing.

## Touch buttons sent the wrong key

Every touch button shared an input slot with whichever button was pressed
first, so pressing **L** (or R, Z, B, START) on an otherwise idle screen was
reported to the game as **A**. That is why L looked "stuck on A" and why START
did nothing.

Each finger now remembers the button it landed on, so every button sends its
own key:

- A = accelerate
- B = brake / reverse
- R = hop / drift
- Z = use item
- L = look behind
- START = start / pause race (N64 Start)

## Steadier frame pacing on phones

On a 60 Hz Android display the app now presents with vsync and lets the
compositor do the pacing, instead of running its own 60 fps sleep loop on top
of the display refresh. The two clocks drifted against each other, which shows
up as a small stutter. 90/120 Hz panels keep the software pacer so the emulator
does not have to render twice as many frames.

    mk64_player.apk   34,356,008 bytes
    SHA-256: AD1D6F4199C912B74C0ACA96DF3B2273F03A4098319F30332A905C121CB6EAB8

## Downloads

- **Windows:** `mk64_player.exe` + `SDL3.dll` in the same folder, plus your own
  `mk64.us.z64` in `rom\`.
- **Android:** `mk64_player.apk` (arm64-v8a, armeabi-v7a, x86_64). The ROM is
  bundled inside the APK.

Developed by fanom.
