# Kodama v1.06 — coherent display timing

Target: Eden NX2 v1.0.0 commit `54f8579b5fec8a6040b4eae9430fbce941b2a015`.

The VI Conductor previously passed its shared swap interval and speed scale directly to the compositor while the timing callback could read them concurrently. Publish a complete pair after each successful display composition using one 64-bit atomic; take one snapshot per timing calculation. A failed composition keeps the last pair. The existing timing formulas, video-frame-rate override, manual FPS configuration and pacing remain unchanged. The worker now also checks its stop token after waking; its thread member is destroyed before the snapshot. The legacy NVDEC activity flag read by the timing callback is now atomic, rather than a non-atomic bitfield. No new workers, waits, polling, frame skipping or extra graphics work.

Tests: GCC and Clang with UBSan each passed 50,000 bit-exact round trips and 1,000,000 concurrent reads of the snapshot helper. Patch application, reapplication and wrong revision rejection tested against exact exported files. The previous audio-clock helper was retested. These tests do not compile the complete Conductor or Android engine; other shared state and actual display/audio clock drift have not been audited in full. The change removes a specific source-level race, not a demonstrated cause of Zelda's device-level A/V mismatch. No measured performance claim.

Cumulative update: apply and stage from the Kodama repository, review staged changes, then commit and push. Android compilation and physical Zelda/Mario regression tests remain pending; obtain the failed Gradle log if compilation fails again.
