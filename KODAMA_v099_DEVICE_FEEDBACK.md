# Kodama v0.99 — First device feedback

The first phone test showed a rendered 3D game, reported audio/video delays, a hard memory admission rejection, and Eden branding on app return. The recording is not an instrumented benchmark and does not establish the cause of delay.

## Memory
The previous estimator returned zero below a 6 GiB target. Because it also reserved 2 GiB and limited its estimate to 75% of available memory, the effective required free memory was at least 8 GiB. The 6 GiB preference is now advisory; actual Android low-memory indications or valid available memory at/below Android's own threshold block launch. Invalid or missing telemetry alone does not block. This is not a reservation or allocator cap. The engine's own memory checks remain intact.

## Appearance
The Android splash uses the Kodama launcher icon and black background. The default post-splash style uses the existing gold palette; both main layout variants use theme surface color. On resume the theme helper avoids resetting the theme if the selected Kodama palette is already installed. License and upstream attribution remain unchanged.

## Next device test
Install the new build over the existing app if signed with a compatible certificate; back up saves/settings before any uninstall. Use system driver, default/native speed (100%), handheld mode, native 1x or a lower resolution as a temporary per-game diagnostic if needed. Compare the same scene with the optional sustained performance setting in standard and sustained modes, one change at a time. Enable the existing stats overlay (FPS, frametime, app RAM and system RAM) only for short diagnostic runs; note audio output engine and whether Bluetooth audio is connected. Compare cold vs warm shader cache without deleting it. Share a short recording with the stats visible and the app's log (review for private paths before sharing). Test minimizing/resuming separately. Do not change timing or audio buffering blindly: low emulation speed can cause both audio and video issues, while audio backend buffering can cause audio-specific lag. No actual A/V timing fix or Android performance gain is claimed.

## Validation
Host memory-policy and existing performance-staging tests passed (9 unittest cases). Appearance and performance staging and the new lifecycle branding script were replayed on the supplied pinned upstream export. APK compilation, Android lifecycle behavior, memory admission on hardware and A/V latency remain unverified. Manual FPS preferences and existing precise frame timing remain unchanged. No new continuous monitoring.
