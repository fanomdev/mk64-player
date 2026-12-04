MK64 Player 1.2.1 - smoother on phones.

## Android rendering fix

The Android build now asks for the GLES2 hardware renderer explicitly instead
of letting SDL pick a driver on its own. On phones where the automatic pick
lands on a slower path, the whole screen (menus and gameplay) is drawn on the
CPU, which is what makes the game feel like it is dragging. It now always uses
the phone's GPU.

The chosen renderer is also printed to logcat as `renderer=...`, so if a phone
still feels slow it is easy to see what it picked.

## Notes

- Same three Android ABIs as before: arm64-v8a, armeabi-v7a, x86_64.
- Windows build rebuilt from the same source; no behaviour change there.
- Nothing else changed: same ROM, same saves, same settings file.

    mk64_player.apk   34,356,019 bytes
    SHA-256: 302EB507A4A4E9AB9F185641094792C4CE47B2161CF62973225438BA4F734B24

## Downloads

- **Windows:** `mk64_player.exe` + `SDL3.dll` in the same folder, plus your own
  `mk64.us.z64` in `rom\`.
- **Android:** `mk64_player.apk` (arm64-v8a, armeabi-v7a, x86_64). The ROM is
  bundled inside the APK.

Developed by fanom.
