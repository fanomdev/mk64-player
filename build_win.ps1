# Build the MK64 player (Windows, MinGW-w64).
$ErrorActionPreference = 'Stop'
$root = 'E:\mk64-port\player'
$sdk  = 'E:\mk64-port\native\sdk\sdl3-mingw\SDL3-3.4.22\x86_64-w64-mingw32'
$out  = "$root\bin"
$src  = "$root\src"

New-Item -ItemType Directory -Force $out | Out-Null
New-Item -ItemType Directory -Force "$out\core" | Out-Null
New-Item -ItemType Directory -Force "$out\rom" | Out-Null

g++ -std=c++20 -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers `
    -I"$sdk\include" -I"$src" `
    "$src\main.cpp" `
    -L"$sdk\lib" -lSDL3 -static-libgcc -static-libstdc++ `
    -o "$out\mk64_player.exe"

if ($LASTEXITCODE -ne 0) { throw "compile failed" }

Copy-Item -Force "$sdk\bin\SDL3.dll" "$out\SDL3.dll"
Copy-Item -Force "$root\core\mupen64plus_next_libretro.dll" "$out\core\mupen64plus_next_libretro.dll"
if (Test-Path "$root\rom\mk64.z64") {
    Copy-Item -Force "$root\rom\mk64.z64" "$out\rom\mk64.z64"
}
Write-Host "built $out\mk64_player.exe"
