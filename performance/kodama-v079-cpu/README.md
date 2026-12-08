# Kodama v0.79 — CPU work dispatch

Standalone C++17 queue and advisory optional-worker budget. Target: Kodama Android host, prioritizing the Galaxy S26 Ultra. This is not a replacement for the emulator's CPU/JIT scheduler, not an Android thread-affinity implementation, and not an integrated APK.

## Behavior

- Fixed maximum queued jobs, with reserved slots for required work and preallocated task-handle storage. Running jobs are not included in this bound. The two ring buffers allocate `capacity + (capacity - reserve)` slots at construction; the combined number of queued jobs never exceeds capacity.
- Required and optional lanes are FIFO within each lane. Default dispatch fairness allows one optional job after up to eight required dequeues if optional work is pending. It does not guarantee completion order or latency; do not use this for real-time audio or guest synchronization.
- A condition variable parks idle workers; no new worker, timer or polling loop is created by the module. Each successful submission notifies one worker; shutdown notifies all. Producers get immediate backpressure rather than waiting for queue space. Task handles are moved only on accepted submissions.
- Pressure gating rejects future optional admissions, but already-admitted jobs are still dispatched. Closing rejects new submissions and drains all accepted jobs before workers exit. The owner must stop producers, close, join consumers, then destroy the queue. No forced interruption or destruction of a running job.
- Optional worker ceiling is advisory: `min(available_cpus - reserved_cpus, configured_cap)` with saturation at zero; returns zero under pressure. Inputs must come from the host scheduler and actual device constraints. A zero ceiling prevents new optional work; do not stop workers needed to drain admitted jobs. No hard-coded S26 CPU topology or pinned cores.

## Integration (pending v0.73 source)

1. Add this header or CMake INTERFACE target to the existing native host scheduler, only after auditing task dependencies. Pilot with independent optional shader prewarming/prefetch jobs and independent required host jobs where a common queue is safe. Keep guest CPU/JIT, rendering submission, audio, input and synchronization-critical pools intact. Use separate executors if optional jobs can cause head-of-line blocking or long-running delays.
2. Suggested uncalibrated pilot configuration: capacity 64, required reserve 16, required burst 8, optional worker cap 2. Measure before changing defaults. A task handle should be lightweight and have non-reentrant, nonblocking move/destruction (these operations occur under the queue mutex). Execute actual jobs outside the lock and handle exceptions at the existing worker boundary.
3. On `full` or `closed`, required jobs remain caller-owned. Use the original scheduler's bounded backpressure/continuation path without discarding required work or blocking a thread needed to complete it. Do not busy-spin in production; the stress test yields only to exercise contention. Optional rejections may be deferred or dropped only when truly speculative and independent of required work.
4. Combine v0.76 memory and v0.78 thermal restrictions conservatively to gate optional admissions. If a queued speculative job must be suppressed under pressure, recheck its eligibility at dispatch before expensive work; maintain task completion bookkeeping and never suppress required work. The queue itself deliberately does not cancel already admitted tasks. Do not reset thermal or memory protections from this module.
5. Use existing lifecycle shutdown ordering and stop producers first. Drain only when safe; the integration may make speculative work no-op before draining. Do not close/reopen a live queue to pause a game. Never hold external locks that workers require while joining. No guest timing, frequency, OS priority, affinity or render quality changes.
6. On-device validation: compare CPU utilization, runnable/blocked thread time, wakeups, frame-time percentiles, queue depth, shader stalls and temperature under matched workloads. Verify no starvation, deadlock, lost jobs or dependency ordering changes. The host tests do not establish a performance gain or Switch 2 compatibility.

## Build and test

```
cmake -S . -B /tmp/kodama-cpu-build
cmake --build /tmp/kodama-cpu-build
ctest --test-dir /tmp/kodama-cpu-build --output-on-failure
```

See TEST_RESULTS.txt. Tests cover invalid capacity, required reserve, queue saturation and retained ownership, lane ordering/fairness, optional gate, wraparound, close/drain, waking idle workers, worker-ceiling boundaries and 12,000 concurrent jobs each delivered exactly once. AddressSanitizer and UndefinedBehaviorSanitizer passed; ThreadSanitizer, Android cross-compilation and physical-device testing were not performed.
