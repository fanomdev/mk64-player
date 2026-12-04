## What's new in 1.1.0

### Phone-fit UI
- Menus and touch controls now follow your phone's aspect ratio — no more black side bars on tall screens.
- New **UI scale** setting (Auto / 100–175%) resizes every menu and the whole touch overlay.
- Redesigned touch overlay: bigger buttons with accent rings, proper analog stick + C-stick, pressed-state feedback. Layout is one shared struct, so what you see is exactly what you tap.

### Branding
- New app icon on both platforms (launcher icon, round icon, Windows exe icon, in-app logo).
- Vector logo and architecture / input-flow diagrams in the README.

### Windows
- `mk64_player.exe` no longer opens a console window when launched — it's a proper windowed app. Self-tests still print when run from a shell.

### Fixes
- SDL log output now captures correctly in redirected test runs (`--self-test`, `--settings-test`).
- Android: bundled in-app logo asset.

### Verification
- `--self-test 240` PASS (video + audio + non-black pixels)
- `--settings-test` PASS (save/reload round-trip)
- `--ui-test` 4/4 screens rendered

### Install
- **Windows:** download `mk64_player.exe` + `SDL3.dll` into the same folder, plus your own `mk64.us.z64` in `rom\`.
- **Android:** download `mk64_player.apk`, enable install from unknown sources, open it. ROM is bundled in the APK.

---

**Developed by fanom.** Third-party component licences: see `DEPENDENCIES.md`.
