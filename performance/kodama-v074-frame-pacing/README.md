# Kodama v0.74 — optional host frame pacing module

Standalone C++17 source, not a full emulator update or APK. The v0.73 source was unavailable, so no existing files were changed. This module is disabled by default and is not integrated with the emulator yet.

Purpose: use an interruptible monotonic-clock wait instead of a busy-spin in an existing **optional host presentation limiter**. No polling worker, no added telemetry, no frame dropping, no guest timing modifications. A missed deadline advances to the next cadence boundary. There is no claim of faster rendering or greater compatibility.

## Integration (requires reviewing v0.73)
1. Locate the current presentation limiter and determine whether swapchain, Android compositor, guest timing, or another component already controls pacing. Do not install a second limiter. Preserve existing synchronization/fences.
2. Include `frame_pacer.h` in the renderer and use one instance per presentation stream. Configure only for an explicit existing host FPS cap, with `external_sync=true` if another limiter owns pacing; zero disables. Keep the cap disabled unless the existing renderer uses one. Do not infer it from phone refresh rate.
3. Replace only the existing optional limiter's wait with `wait_before_present()` on its owning thread, outside GPU/queue locks and before presentation. If false, recheck renderer state and retry/exit as required by the existing lifecycle; this is not a frame-drop signal.
4. Call `suspend()` before stopping/joining the renderer or changing swapchains, then `resume()` only after the new state is ready. Ensure object lifetime extends past the presentation thread and all control callers. Do not add a new worker or change guest timing, input, audio, save handling, or graphics driver choice.
5. Validate on the Galaxy S26 Ultra: frame-time percentiles, CPU usage and power/temperature before/after, audio sync, suspend/resume, display mode changes and game speed. Test both Switch generations where supported. Roll back if any regression appears.

## Host tests
From this folder run:
```
c++ -std=c++17 -Wall -Wextra -Werror -pthread -I. tests/frame_pacer_test.cpp -o /tmp/kodama-pacer-test
/tmp/kodama-pacer-test
```
No Android SDK or external dependencies are needed for this test. Host tests cannot establish real device performance or validate upstream renderer integration.
