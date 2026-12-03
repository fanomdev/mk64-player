# Boot the emulator, install the APK, drive it by touch, and pull screenshots.
# Usage: powershell -ExecutionPolicy Bypass -File android_test.ps1
$ErrorActionPreference = 'Stop'
$root = 'E:\mk64-port\player'
$adb  = 'E:\Android\Sdk\platform-tools\adb.exe'
$apk  = "$root\bin\mk64_player.apk"
$out  = "$root\bin\android_shots"
Remove-Item -Recurse -Force $out -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $out | Out-Null

function Shot($name) {
    & $adb shell screencap -p /sdcard/_shot.png | Out-Null
    & $adb pull /sdcard/_shot.png "$out\$name.png" | Out-Null
    Write-Host "shot $name"
}
function Tap($x, $y) { & $adb shell input tap $x $y | Out-Null }
function Hold($x, $y, $ms, $name) {
    $job = Start-Job -ScriptBlock {
        param($adb, $x, $y, $ms)
        & $adb shell input swipe $x $y $x $y $ms
    } -ArgumentList $adb, $x, $y, $ms
    Start-Sleep -Milliseconds 700
    Shot $name
    Wait-Job $job | Out-Null
    Remove-Job $job
}

& $adb wait-for-device
$boot = ''
for ($i = 0; $i -lt 240; $i++) {
    $boot = (& $adb shell getprop sys.boot_completed 2>$null).Trim()
    if ($boot -eq '1') { break }
    Start-Sleep -Seconds 2
}
Write-Host "boot: $boot"
& $adb shell settings put system accelerometer_rotation 0 | Out-Null
& $adb shell settings put system user_rotation 1 | Out-Null
Start-Sleep -Seconds 2
& $adb shell wm size
& $adb install -r $apk

& $adb shell am force-stop org.mk64.player
& $adb logcat -c
& $adb shell am start -n org.mk64.player/org.mk64.player.SDLActivity
Start-Sleep -Seconds 10
Shot 01_launcher

# Settings -> Show FPS on -> Back
Tap 637 502
Start-Sleep -Seconds 2
Shot 02_settings
Tap 885 622
Start-Sleep -Seconds 2
Shot 03_fps_on
Tap 885 920
Start-Sleep -Seconds 2

# PLAY
Tap 637 391
Start-Sleep -Seconds 25
Shot 04_boot

# N64 title screen -> menu. START is the top-right overlay button.
Tap 2025 450
Start-Sleep -Seconds 4
Shot 05_menu

# A through the menus (one player / character / cup / track).
Tap 1845 780; Start-Sleep -Seconds 3; Shot 06_menu2
Tap 1845 780; Start-Sleep -Seconds 3; Shot 07_menu3
Tap 1845 780; Start-Sleep -Seconds 3; Shot 08_menu4
Tap 1845 780; Start-Sleep -Seconds 4; Shot 09_menu5
Tap 1845 780; Start-Sleep -Seconds 6; Shot 10_race

# Hold accelerate (A) and watch the race move.
Hold 1845 780 3500 11_accel

# Steer left with the thumbstick.
$job = Start-Job -ScriptBlock {
    param($adb)
    & $adb shell input swipe 495 750 315 750 1500
} -ArgumentList $adb
Start-Sleep -Milliseconds 800
Shot 12_steer
Wait-Job $job | Out-Null; Remove-Job $job

# Every overlay control, captured while held (the button turns red).
Hold 1672 900 1200 13_btnB
Hold 2010 600 1200 14_btnZ
Hold 1710 630 1200 15_btnR
Hold 1545 705 1200 16_btnL
Hold 1545 930 1200 17_cstick
Hold 2025 450 1200 18_btnStart
Hold 2070  66 1200 19_pause
Start-Sleep -Seconds 1
Shot 20_after_pause

& $adb logcat -d -s SDL:V mupen64plus:V > "$out\logcat.txt"
Get-ChildItem $out | Select-Object Name, Length
