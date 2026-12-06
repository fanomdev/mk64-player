#!/usr/bin/env bash
# Build the MK64 player (Linux, system SDL3).
set -euo pipefail
root="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
out="$root/bin"
src="$root/src"

# SDL3 comes from the distro packages: libsdl3-dev (Debian/Ubuntu),
# SDL3-devel (Fedora), sdl3 (Arch/Void). pkg-config picks up the right ones.
if ! pkg-config --exists sdl3; then
    echo "sdl3 not found - install the SDL3 development package first." >&2
    exit 1
fi
cflags="$(pkg-config --cflags sdl3)"
libs="$(pkg-config --libs sdl3)"

mkdir -p "$out/core" "$out/rom"

# No -mwindows here: a Linux binary printed to a terminal is expected, and
# self-tests need stdout.
g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers \
    $cflags -I"$src" \
    "$src/main.cpp" \
    $libs -o "$out/mk64_player"

if [ -f "$root/core/mupen64plus_next_libretro.so" ]; then
    install -m 755 "$root/core/mupen64plus_next_libretro.so" "$out/core/"
else
    echo "warning: core/mupen64plus_next_libretro.so missing - player will not run without it" >&2
fi
if [ -f "$root/assets/icon.bmp" ]; then
    install -m 644 "$root/assets/icon.bmp" "$out/icon.bmp"
fi
if [ -f "$root/rom/mk64.z64" ]; then
    cp -f "$root/rom/mk64.z64" "$out/rom/mk64.z64"
fi

echo "built $out/mk64_player"