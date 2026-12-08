# Kodama v0.96 — Android optional GPU boost

Engine pin: `54f8579b5fec8a6040b4eae9430fbce941b2a015`.

The Android Vulkan turbo loop previously called `adrenotools_set_turbo(true)` repeatedly whenever the last submission was recent. Replace it with a stop-aware worker that requests boost only at state transitions, releases it after one second of inactivity or on clean teardown, and only queries thermal status while active (every two seconds). The existing max-clock preference remains opt-in according to the upstream settings; no new worker, no FPS or resolution changes, no changes to desktop timing.

Android thermal API 30 symbols are dynamically resolved, preserving loading on older Android versions. If the manager is unavailable, no optional boost is requested. Severe or unknown thermal status disables boost; after suppression, ten seconds of consecutive none/light samples are required before restoring it (gaps over four seconds or inactivity reset the cooling window). Moderate status does not restore a suppressed boost. These are conservative initial policy settings, not device-calibrated limits. Android's own thermal protections remain in control. The API does not report whether the driver accepted a turbo request. Abrupt process death and device driver behavior are not covered by clean teardown tests.

Host tests: GCC and Clang, C++20, UBSan, 52 policy/worker checks each. Replayed on the staged upstream fixture, verified repeat application and wrong-revision rejection. Prior cache, frame pacing, FPS, texture, driver and worker checks passed with GCC. Full Android build, NDK runtime linkage, actual thermal sampling, driver effects and frame-time measurements remain pending.

Reference: https://developer.android.com/ndk/reference/group/thermal
