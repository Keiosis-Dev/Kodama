# Kodama v0.77 — Vulkan driver-selection policy

Standalone C++17 policy. No driver binaries, loader, Vulkan calls, APK, or real title profiles are included. This is not proof that a Switch 2 game boots. No changes are applied to v0.73. The S26 Ultra is the intended test device, not a hard-coded GPU or driver ID.

## Policy

- Default to the trusted, probed system implementation. A custom implementation is eligible only if explicitly enabled by the host and an exact validated profile prefers it. A matching avoid rule takes precedence over any preference. No performance inference is made from vendor ID alone.
- Validate GPU identity, API version and the renderer's feature requirements. Reject ambiguous driver identities. Prefer the system driver on equal rank; tie-break by stable build identity, not driver version or claimed performance.
- On classified loader/initialization failures, or attributed device loss/rendering errors, quarantine that exact implementation for this workload and permit another selection only after the caller confirms full teardown. No in-place Vulkan driver switching. No repeat attempts within one session. OOM and unrelated failures stop the retry policy without blaming the driver.
- Quarantine is in memory by default; the host can provide previously confirmed quarantines. A new title revision, renderer build or driver build does not inherit stale decisions. No persistent crash detection or data storage is implemented.

## Integration contract (pending current source)

1. Inventory only trusted installed implementations; do not download or load untrusted executable libraries. Android custom loading requires a separate platform-specific loader and capability checks. A system driver update must change its build identity. Identify implementations using a stable fingerprint of actual driver build, package and loader environment; do not use display names alone. The vendor/device pair identifies the selected physical GPU; probe the actual candidate against the chosen physical device in an isolated, safely torn-down context before selection. If the host cannot probe a custom driver safely, exclude it. GPU IDs in the tests are synthetic.
2. Map required API version and enabled extensions/features/limits to a complete renderer-defined capability mask; the integer alone is insufficient to establish Vulkan compatibility. Keep separate checks for formats, queues, memory behavior, and renderer correctness as appropriate. Never infer that a specific Turnip build works on the S26 Ultra without actual tests. Use a trusted profile source keyed to exact game ID/revision, renderer build, driver build and device. No real profiles are supplied.
3. Call select on the renderer owner thread during boot; it marks an attempt active immediately. Start only the selected candidate. If a failure occurs, close the failed guest session using the existing teardown path. Before reporting teardown_complete=true, ensure all relevant workers, device/instance handles, allocator resources and loader references are gone; some loader changes require a full process restart, which this module cannot perform. After a runtime failure, notify the user and restart the game from its last valid save; do not imply seamless continuation or auto-replay unsafe save writes. Never share pipeline cache data across incompatible drivers; use the earlier cache module with actual device/driver identity. Do not silently overwrite user settings.
4. Classify errors conservatively. Device loss/rendering errors may arise from emulator bugs; only use those failure classes when a driver-related retry is justified. Do not persist inferred failures without confirmation. Existing allocator handling remains authoritative for OOM. The module is not thread safe. If selection returns no candidate, expose a clear diagnostic and stop rather than bypassing a safety rule. Cap the candidate inventory to a small trusted list; this policy runs at boot/restart, not per draw.
5. Validate on Android using real GPU capabilities, driver identity and title workloads. Compare correctness, cold/warm shader cache behavior, frame-time percentiles, temperature and crash rates before creating preferences. Neither speed gains nor real custom driver support have been demonstrated here.

## Tests

`cmake -S . -B /tmp/kodama-driver-build && cmake --build /tmp/kodama-driver-build && ctest --test-dir /tmp/kodama-driver-build --output-on-failure`

See TEST_RESULTS.txt for actual host compiler and sanitizer runs. Tests use synthetic capabilities and identities only. Earlier modules are unchanged.
