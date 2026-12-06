# MK64 Player

<p align="center">
  <img src="docs/brand/logo.svg" alt="MK64 Player logo" width="180">
</p>

**Developed by fanom.**

A native Mario Kart 64 player for Windows, Linux and Android. Linux port by
Uzair Mughal ([@uzairdeveloper223](https://github.com/uzairdeveloper223)).

It runs the real game - real tracks, characters, items, physics, menus and audio - on your own PC or on Android. Built as a small native front end around an emulator core with a software renderer, so it needs no GPU setup and runs on anything the emulator supports.

## Architecture

<p align="center">
  <img src="docs/diagrams/architecture.svg" alt="Architecture diagram" width="860">
</p>

One native frontend talks to a prebuilt N64 emulation core. The core runs the real MIPS game code (physics, AI, items and tracks stay in the original assembly) and renders through a pixel-accurate software rasterizer, so the picture matches real N64 output without needing a GPU. The same binary drives both the Windows exe and the Android APK.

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
- **Linux** - `bin\mk64_player`, the same front end. Run it from the folder you built
  in; it saves its settings under `~/.local/share/mk64port/player`.
- **Android** - `bin\mk64_player.apk`, install and play on the same phone.

All three come from the same source. One front end, three platforms.

## Features

- Full game flow: title screen, player lobby, character and cup picks, race, pause, quit.
- Modes the original game knows: Grand Prix, Time Trial, Versus, Battle.
- All 16 tracks, all cups, all racers the game ships with, items, laps, checkpoints, respawns - driven by the real game core.
- Controls: keyboard, gamepad (up to two), touch overlay (automatic on Android).
- Phone-fit UI: menus and touch controls follow the window aspect ratio (no letterbox bars on tall phones) and scale with the **UI scale** setting (Auto / 100-175%).
- Settings: volume, frame limit, touch toggle, UI scale, texture filter - saved locally.
- Save state: quick save / load from the pause menu.
- Self-tests: `--self-test`, `--state-test`, `--settings-test`, `--ui-test`, `--auto`,
  `--core-option k=v`.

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

The core is a big software rasteriser, so the frame rate depends mostly on your
CPU. On the machine this was measured on (i5-8365U, 4 cores / 8 threads) it runs
at 30-50 frames per second. Faster hardware gets closer to 60. No GPU is needed
and none is used.

- `build_win.ps1` - produces `bin\mk64_player.exe` on Windows
- `build_linux.sh` - produces `bin/mk64_player` on Linux
- `build_android.ps1` - produces `bin\mk64_player.apk` on Android

Linux needs the SDL3 development package (`libsdl3-dev` on Debian/Ubuntu,
`SDL3-devel` on Fedora, `sdl3` on Arch) plus g++ and pkg-config.

Core options can be overridden per run, which is the main lever if the frame
rate is not what you want:

```
./bin/mk64_player --core-option mupen64plus-angrylion-multithread=4
```

Worth trying: `mupen64plus-angrylion-multithread` (rasteriser threads) and
`mupen64plus-rdp-plugin` (`angrylion`, `gln64`, `parallel`). To get numbers on
your own machine, jump straight into a race and log them:

```
./bin/mk64_player --autostart --record out --record-frames 600 --record-every 0
```

Once a second it prints `[fps] loop=60 video=44`. `loop` is just the render
loop and is capped at 60; `video` is how many frames the core actually
produced, which is the number that matters.

## Testing

See `TESTING.md`.

## License

See `DEPENDENCIES.md` for third-party components.
