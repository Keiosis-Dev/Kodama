# Kodama v0.88 — Guest event synchronization

Cumulative update based on the supplied v0.69 repository; includes v0.81–v0.87 changes and all seven unchanged performance modules. v0.70–v0.73 are not reconstructed.

## Changes
- Implements diagnostic SVC CreateEvent (0x45), SignalEvent (0x11), ClearEvent (0x12), ResetSignal (0x17). Separate writable/readable handles, manual-reset semantics, 16 event slots and monotonic handle allocation shared with threads.
- Existing WaitSynchronization now accepts mixed thread and readable-event handles, validates every handle before completing, and resumes all matching waiters on signal. Saved type-tagged wait IDs prevent handle/slot reuse from waking the wrong waiter. Closing the read handle does not invalidate a registered wait while the writer exists.
- CloseHandle releases event endpoints. If both endpoints close, a pending wait cannot be signaled and may be canceled. No new host worker threads or polling. Finite blocking waits, full kernel object lifetime semantics, privilege enforcement, scheduler priorities and actual service event delivery remain unsupported.
- ABI reference: https://switchbrew.org/wiki/SVC (event and wait syscall descriptions). This is a restricted cooperative diagnostic model, not a full Horizon kernel implementation.

## Verification
- GCC and Clang C++17, warnings-as-errors and UBSan: event tests passed, including 1,000 allocation/reuse cycles, capacity exhaustion, stale handles, multiple waiters, mixed wait lists, cancellation, manual-reset behavior and instruction fetch/resume.
- GCC/UBSan: 12 regression suites passed (sync, threads, TLS, IPC, exclusives, core, boot, file boot, compiled sample, heap, guest save and guest network).
- Full host suite, Android compilation and device testing not run. Actual NX2 gameplay source still missing.

## Apply
```sh
cd /workspaces/Kodama
unzip -o Kodama_v088_Integration_Update.zip -d /tmp/kodama088
python3 /tmp/kodama088/apply_update.py --check && python3 /tmp/kodama088/apply_update.py
```
No automatic commit or push. To export the missing upstream engine, run `bash tools/export_nx2_source.sh` and send `Kodama-NX2-upstream-source.zip`.
