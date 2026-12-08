# Kodama v1.12 — diagnostic and build clarity batch
- Retain zero-speed samples in the existing five-second overlay log and offline analyzer. Zero may represent startup, pause, or a stall. Report counts and sample share below 95% nominal speed; these are not elapsed-time measurements or proof of audio lag.
- Clarify automatic graphics and manual FPS descriptions; no settings defaults, GPU clocks, audio buffer sizes or speed calculations changed. Preserve manual choices and existing precise timing.
- Add a failure-only CI artifact with candidate error categories and line numbers, not raw log contents, and align APK metadata/artifact/job summary version labels. Full logs remain available separately.
- Host verification: offline analyzer, failure classifier and existing build/graphics tests; check native source patch against the staged v1.11 files. Android build and gameplay verification pending. No claim of faster audio or automatic FPS tuning.
