MK64 Player 1.2.3 - mobile stutter fixed.

## What was causing the stutter

The Android build was taking a full-screen screenshot every 90 frames - on
every screen, including the loading screen. Each capture did a GPU readback
and wrote a BMP to storage on the main thread, so the app hitched roughly
once every 1.5 seconds while doing nothing but sitting on a menu.

That automatic capture is gone. Screenshots are now only taken when you
explicitly ask for them (the built-in self-test / recording option); normal
play never reads back the framebuffer or writes files mid-frame.

The vsync frame pacing from 1.2.2 is kept.

Developed by fanom.
