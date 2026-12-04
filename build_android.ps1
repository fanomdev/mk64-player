# Build the MK64 Player APK (arm64-v8a for phones, x86_64 for emulators).
$ErrorActionPreference = 'Stop'
$root    = 'E:\mk64-port\player'
$project = "$root\android\project"
$sdk     = 'E:\Android\Sdk'

$env:JAVA_HOME       = 'C:\Program Files\Eclipse Adoptium\jdk-17.0.21.9-hotspot'
$env:ANDROID_HOME    = $sdk
$env:ANDROID_SDK_ROOT = $sdk

# Keep the bundled core and ROM in sync with the top-level copies.
Copy-Item -Force "$root\android_core\gles3\mupen64plus_next_gles3_libretro_android.so" `
    "$project\app\src\main\jniLibs\arm64-v8a\libmupen64plus_next_libretro.so"
if (Test-Path "$root\android_core\armeabi-v7a\mupen64plus_next_gles3_libretro_android.so") {
    New-Item -ItemType Directory -Force "$project\app\src\main\jniLibs\armeabi-v7a" | Out-Null
    Copy-Item -Force "$root\android_core\armeabi-v7a\mupen64plus_next_gles3_libretro_android.so" `
        "$project\app\src\main\jniLibs\armeabi-v7a\libmupen64plus_next_libretro.so"
}
if (Test-Path "$root\android_core\x86_64\mupen64plus_next_gles3_libretro_android.so") {
    Copy-Item -Force "$root\android_core\x86_64\mupen64plus_next_gles3_libretro_android.so" `
        "$project\app\src\main\jniLibs\x86_64\libmupen64plus_next_libretro.so"
}
if (-not (Test-Path "$project\app\src\main\assets\rom\mk64.z64")) {
    Copy-Item -Force 'E:\mk64-port\mk64.us.z64' "$project\app\src\main\assets\rom\mk64.z64"
}
if (Test-Path "$root\assets\icon.bmp") {
    Copy-Item -Force "$root\assets\icon.bmp" "$project\app\src\main\assets\icon.bmp"
}

Push-Location $project
try {
    & .\gradlew.bat --no-daemon --console=plain assembleRelease
    if ($LASTEXITCODE -ne 0) { throw "gradle failed with exit code $LASTEXITCODE" }
} finally {
    Pop-Location
}

$apk = Get-ChildItem "$project\app\build\outputs\apk\release" -Filter '*.apk' |
       Sort-Object LastWriteTime | Select-Object -Last 1
New-Item -ItemType Directory -Force "$root\bin" | Out-Null
Copy-Item -Force $apk.FullName "$root\bin\mk64_player.apk"
Write-Host "built $root\bin\mk64_player.apk ($([math]::Round($apk.Length/1MB,1)) MB)"
