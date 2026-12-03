# MK64 Player

<p align="center">
  <img src="docs/brand/logo.svg" alt="MK64 Player logo" width="180">
</p>

**Developed by fanom.**

A native Mario Kart 64 player for Windows and Android.

It runs the real game - real tracks, characters, items, physics, menus and audio - on your own PC or on Android. Built as a small native front end around an emulator core with a software renderer, so it needs no GPU setup and runs on anything the emulator supports.

## Architecture

<p align="center">
  <img src="docs/diagrams/architecture.svg" alt="Architecture diagram" width="860">
</p>

One native frontend speaks the libretro API to a prebuilt `mupen64plus-next` core. The core runs the real MIPS game code (physics, AI, items and tracks stay in the original assembly) and renders through the pixel-accurate Angrylion software renderer, so the picture matches real N64 output without needing a GPU. The same binary drives both the Windows exe and the Android APK.

Input follows one path on every device - touch, keyboard and gamepad all feed a single per-frame input struct:

<p align="center">
  <img src="docs/diagrams/input-flow.svg" alt="Input flow diagram" width="860">
</p>

The touch overlay is drawn from the same layout struct that hit-tests the taps, and the **UI scale** setting resizes menus and touch controls so the UI fits any phone screen.

## Screenshots

### Launcher

![Launcher](docs/screenshots/launcher.png)

### Settings

![Settings](docs/screenshots/settings.png)

### Controls

![Controls](docs/screenshots/controls.png)

### Gameplay

![Gameplay](docs/screenshots/gameplay.png)

## What you get

- **Windows** - `bin\mk64_player.exe`, a native SDL front end. Press PLAY and race.
- **Android** - `bin\mk64_player.apk`, install and play on the same phone.

Both come from the same source. One front end, two platforms.

## Features

- Full game flow: title screen, player lobby, character and cup picks, race, pause, quit.
- Modes the original game knows: Grand Prix, Time Trial, Versus, Battle.
- All 16 tracks, all cups, all racers the game ships with, items, laps, checkpoints, respawns - driven by the real game core.
- Controls: keyboard, gamepad (up to two), touch overlay (automatic on Android).
- Phone-fit UI: menus and touch controls follow the window aspect ratio (no letterbox bars on tall phones) and scale with the **UI scale** setting (Auto / 100-175%).
- Settings: volume, frame limit, touch toggle, UI scale, texture filter - saved locally.
- Save state: quick save / load from the pause menu.
- Self-tests: `--self-test`, `--state-test`, `--settings-test`, `--ui-test`, `--auto`.

## Controls

| Action | Keyboard | Gamepad | Touch |
| --- | --- | --- | --- |
| Steer | Arrows / WASD | Left stick | Left thumbstick |
| Accelerate | Space | A | A button |
| Brake / reverse | Left Shift | B | B button |
| Use item | E | X | Z button |
| Hop / drift | Q | Y | R button |
| Pause | Enter / Start | Start | Pause button |
| Look behind | U | Left shoulder | Left shoulder |
| Camera | I / K / J / L | Right stick | C stick |

## Build

- `build_win.ps1` - produces `bin\mk64_player.exe` on Windows
- `build_android.ps1` - produces `bin\mk64_player.apk` on Android

## Testing

See `TESTING.md`.

## License

See `DEPENDENCIES.md` for third-party components.
