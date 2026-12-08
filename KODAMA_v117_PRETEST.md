# Kodama v1.17 — Final pre-test batch

- Guard FPS, speed and frame-time display against short or invalid native statistics arrays. Preserve valid zero samples in the diagnostic logs. Do not change timing, frame rate, game speed or audio behavior.
- Make process RSS parsing tolerate whitespace, malformed data, file-read failures and arithmetic overflow. The earlier performance integration already queried the real OS page size; retain that behavior, including 16 KiB pages. Skip unavailable readings instead of displaying misleading numbers.
- Skip the shader-building JNI query when its overlay item is disabled.
- Report underrun callback percentages alongside missing PCM percentages in `tools/analyze_av_log.py`. Neither percentage measures A/V offset; pauses and startup can affect the statistics.
- Align v1.17 labels in the APK artifact, CI summary and BUILD_INFO.json, and record the public signing-certificate SHA-256 digest for comparing test builds. Do not change signing policy or package ID.

## Device test
1. Back up saves and settings before installing. If Android reports an incompatible signature, do not uninstall until backups are verified. If using persistent CI signing, keep the same key; never upload private key material to the repository or chat.
2. Set recommended timing (Auto FPS, 100% speed); keep adaptive GPU boost off initially. Enable FPS, frame time and RAM overlay. Test without recording for the baseline.
3. Run Echoes of Wisdom and the previously working Mario game for approximately two minutes each, in separate sessions. Note FPS, emulation-speed percentage, max system gap, audio behavior and any visual regressions. Use the same scene/settings if comparing versions.
4. If audio remains slow, share the emulator log using the existing log-sharing menu after each test. Do not include keys, firmware, saves, game files or personal information. The optional `python3 tools/analyze_av_log.py log.txt` command summarizes the relevant measurements. It is not necessary to run it on the phone.
5. Keep manual 30–60 FPS and existing precision pacing intact. A native 30 FPS game need not reach 60 FPS.

## Verification scope
Replayed the relevant cumulative fragment patch hunks from the exported upstream archive, including the earlier overlay staging edits. Kotlin pure parser test: 30,012 cases. Overlay structural checks, log analyzer unit tests and APK validation unit tests passed. Full Android compilation, whole-engine integration and game performance are not verified by these tests. This batch improves diagnostic reliability, not measured FPS or audio speed.
