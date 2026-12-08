# Kodama v0.78 — Thermal policy

Standalone C++17 policy for Android host thermal management. Does not control device clocks, voltage, OS throttling or guest execution. No APK or emulator integration. Target device: Galaxy S26 Ultra; no measured device thresholds or benchmarks supplied.

## Decisions

| Android thermal status | Policy |
|---|---|
| NONE | Allow optional precompilation and prefetch |
| LIGHT | Defer optional precompilation |
| MODERATE | Defer optional prefetch as well; optional render scale ceiling 90% |
| SEVERE | Same optional work restrictions; optional render scale ceiling 75% |
| CRITICAL / EMERGENCY / SHUTDOWN | Latch a request for safe session pause |
| Unavailable / invalid | Hold protective level; defer optional work; no recovery or resume |

Render scale is relative to the user's configured baseline, disabled by default, and must be supported and explicitly enabled. These percentages are initial uncalibrated settings. Escalation is immediate; recovery requires 30 seconds of consecutive lower-status observations, one level per interval. Sample gaps above 15 seconds, invalid observations, or lifecycle invalidation reset the cooldown. A thermal pause remains latched until fresh telemetry indicates light or normal policy level and the user explicitly resumes. No automatic resume. A stale observation cannot authorize a resume. Protection does not guarantee a safe device temperature; Android remains authoritative.

## Host integration (pending source)

- Reference: https://developer.android.com/reference/android/os/PowerManager and https://developer.android.com/games/optimize/adpf/thermal . Status values are Android API 29+ constants, not temperatures. Alternatively use the Android NDK thermal status API on supported devices: https://developer.android.com/ndk/reference/group/thermal .
- Use existing lifecycle and owner-thread control tick. Read actual `PowerManager.getCurrentThermalStatus()` at startup, on status changes, and every 10 seconds during operation/cooling (including thermally paused sessions). This is a proposed cadence for status, not headroom. Do not introduce a dedicated worker. Marshal status changes onto the owner thread immediately and preserve ordering; do not coalesce away critical events. Use monotonic sample timestamps. Unregister listeners on teardown; invalidate when the app suspends, the source disconnects, or a scheduled sample fails. Never replay cached data as fresh. Unsupported API levels or failures map to `std::nullopt`. Do not add sensor permissions or use battery temperature as a substitute. Android thermal headroom prediction is not implemented.
- Call `observe(now_ms, status)` on the owner thread. Snapshot `advice()` is valid as of the latest observation only; ensure freshness via regular status sampling/invalidation. `resume_permitted` is a UI hint, not authorization; after explicit user consent, sample fresh status and call `acknowledge_resume(now_ms)`. Honor the latch across background/foreground transitions, do not recreate the policy to bypass protection. Retain pause reason and coordinate with user/background pauses; a successful thermal acknowledgment alone must not resume a session paused for another reason.
- Only gate speculative precompile/prefetch work. Never cancel mandatory shader compilation, required resource transfers, writes, or synchronization. Gate future optional tasks at their scheduler, not in each draw call. Combine restrictions conservatively with v0.76 memory policy; do not release pinned/in-flight resources. Keep guest clocks, audio timing, input polling, and game FPS targets unchanged.
- Apply any opted-in render-scale cap at a renderer-supported safe boundary; preserve the user baseline, avoid unsupported titles or swapchain/texture hazards, and avoid rebuilding render targets on each poll. A resolution cap is advice, not an implemented Vulkan change.
- On critical status, request an existing safe pause path and warn the user; do not initiate new expensive work or force a synchronous save, kill the OS, or override system thermal management. If no safe pause path is available, notify the user and use the existing orderly shutdown path when feasible. OS emergency actions take precedence.
- Validate on device with sustained gameplay: compare thermal status, frame-time percentiles, render correctness, pause and recovery, and battery use under matched workloads. Do not assume higher performance, lower temperature, or a specific sustained FPS before measurements. No game compatibility or emulation capability is established by this module.

## Tests

`cmake -S . -B /tmp/kodama-thermal-build && cmake --build /tmp/kodama-thermal-build && ctest --test-dir /tmp/kodama-thermal-build --output-on-failure`

See TEST_RESULTS.txt. Host tests cover synthetic status transitions, missing data, recovery timing, sample gaps, lifecycle invalidation, explicit resume, monotonic timestamps and scale opt-in. No Android SDK or physical hardware tests performed.
