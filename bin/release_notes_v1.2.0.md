MK64 Player 1.2.0 - install fix and matching icons.

## Android install fix

The 1.1 APK could be rejected by the phone's installer ("package appears to be
invalid"). This build changes how the APK is signed and packaged:

- Release-signed with a real app key using all three signature schemes
  (v1 JAR, v2, v3), instead of the debug key and v2 only.
- Native libraries built for 16 KB memory pages, so it also installs on newer
  Android devices that use 16 KB page sizes.
- Added a 32-bit ARM build (`armeabi-v7a`) next to `arm64-v8a` and `x86_64`,
  so older 32-bit phones can install it too.

If the download is the problem, check the file size and SHA-256 below before
installing.

    mk64_player.apk   34,356,007 bytes
    SHA-256: 2CE542FF64837AB0412164FFDC66BA8079F88DF19FE2F52F9F2A3BF07A061B81

## Icons now come from the repo logo

Every icon is rendered from the same vector logo that is on the repo page, so
the phone launcher icon, the Windows exe icon and the in-app logo are all the
same artwork:

- Android launcher icons (all densities, square + round)
- Windows `mk64_player.exe` icon and taskbar icon
- In-app logo on the launcher screen

The old 1.0 APK shipped with the stock SDL logo, which is why the phone icon
looked unrelated to the project. That is gone.

## Downloads

- **Windows:** `mk64_player.exe` + `SDL3.dll` in the same folder, plus your own
  `mk64.us.z64` in `rom\`.
- **Android:** `mk64_player.apk` (arm64-v8a, armeabi-v7a, x86_64). The ROM is
  bundled inside the APK.

Developed by fanom.
