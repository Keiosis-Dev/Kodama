# Kodama v1.05 — bounded guest audio clock

Target: pinned Eden NX2 v1.0.0 commit `54f8579b5fec8a6040b4eae9430fbce941b2a015`.

`SinkStream::GetExpectedPlayedSampleCount()` formerly combined an unsigned minimum with a signed duration-derived sample count, potentially wrapping on backward clock movement. It also multiplied the entire elapsed nanosecond count before division. The new helper bounds negative elapsed time to zero, interpolates within the callback's sample range with overflow-safe arithmetic, and saturates the final addition. The existing 1,200-frame (25 ms at 48 kHz) guest scheduling allowance is preserved; it is not a measured hardware latency. Normal nonnegative timing within the original arithmetic range is unchanged. No new threads, polling, frame skipping, changes to FPS controls, or playback speed changes. This is an estimate of guest sample progress, not a direct measurement of the speaker or display clock. A backwards clock may still cause a decrease relative to a previous estimate; the patch does not impose global monotonicity or modify clock resets.

Host tests: GCC and Clang with UBSan each passed 110,011 checks against an independent wide-integer reference, including pause/equal timestamps, backward timestamps, overflow boundaries and normal interpolation. Patch application, repeated application and wrong revision rejection checked using a local Git fixture with the exact exported source file. The previous SDL refill helper was retested. Full Android compilation and Zelda/Mario device tests remain pending. No claim of a measured A/V sync improvement.

Install cumulatively using `apply_update.py` and `stage_update.py`. Review staged changes before commit and push. This update does not contain an APK or resolve the unconfirmed Gradle error.
