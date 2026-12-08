# Kodama v1.10 — safe normal speed and AV measurements

The device report shows Echoes of Wisdom running but slow audio, with a 400% speed target and the limiter off in the earlier screenshot. This release does not infer that these settings caused the issue.

- Adds Restore normal speed (100%) in the existing Android quick settings, saving into the active per-game or global profile. Does not change graphics, FPS target, or turbo/slow presets. Manual changes remain available. Global configuration already defaults to a 100% enabled limiter in upstream; existing manual settings are never automatically reset.
- Corrects quick switch enablement and routes the limiter toggle through the setting model to respect custom config selection. The speed slider no longer permits zero; a legacy zero stored for any speed mode resolves to 100 at the shared native getter rather than propagating zero into timing divisions. No change to nonzero values or timing arithmetic.
- With the standard emulator performance overlay enabled, log existing FPS, speed, frame work time and max system gap at most once per five seconds. No new timer/thread. The log analyzer summarizes these sampled statistics alongside existing audio underruns. The metrics do not directly measure audio/video offset, and native gameplay paths may not use this overlay.
- Corrects APK build artifact label and BUILD_INFO.json version to v1.10.

Host: GCC and Clang with UBSan verified every uint16 percentage, 65,536 inputs per compiler. Android Kotlin/resources and runtime persistence, measured sustained FPS and audio synchronization require a device build/test. No new audio buffer policy, game-specific dynamic graphics policy, or automatic FPS algorithm in this revision. The previous audio fixes are preserved. Retest Zelda at 100% speed with performance overlay on and share debug logs; compare against Mario. Do not clear saves or firmware.
