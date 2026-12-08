# Kodama v0.76 — GPU memory budget policy (standalone)

Original C++17 header-only controller for optional renderer cache allocations, plus an LRU eviction planner. It is not a Vulkan allocator or an emulator engine. There is no background thread, periodic polling or forced garbage collection. Run only at existing renderer checkpoints, on the owning thread. This module neither reserves 6 GB nor limits mandatory guest memory.

## Starting policy (unbenchmarked)

- Normal: optional cache target is min(512 MiB, 25% of the reported heap budget), or 128 MiB without a usable budget estimate.
- Elevated: at 80% heap usage or an elevated OS pressure signal, halve the cache target and stop optional growth.
- Critical: at 92% heap usage or critical OS pressure, request release of optional cache backing and stop optional growth.
- Recovery: four consecutive fresh observations below 70% usage with normal OS pressure (or four normal OS observations without a budget). Pressure is a latch; do not count repeated copies of a sample. Thresholds are configurable heuristics, not measured device characteristics.
- Reclaim requests use the larger of heap overage and cache overage, not their sum. Actual safe reclaim is limited to the backing the caller reports as safe. The planner may select a whole allocation that exceeds the byte goal; it never destroys anything itself.

## Integration contract (pending v0.73 source)

1. Instantiate a controller per physical memory heap, not per Vulkan memory type. Supply fresh, estimated heap budget and usage from VK_EXT_memory_budget if supported and enabled. Never treat total installed RAM as a dedicated GPU heap or the reported budget as a guaranteed allocation ceiling. When unavailable, pass budget_valid=false. Do not duplicate a shared physical heap across controllers. These caps are per heap, not an aggregate process quota.
2. Map real Android memory-pressure notifications into the pressure enum. Use renderer-owned state or safe message handoff; clear the signal only according to the host lifecycle policy. Call update at meaningful allocation/lifecycle events using new observations, not every rendered frame. Never drop guest-required resources merely to meet a target.
3. Track cache backing actually allocated and reclaimable, not the sum of logical texture sizes. Do not count aliases or pooled suballocations as independently released heap bytes. Preserve dirty guest content, resources referenced by descriptors or recorded commands, and pinned backing. For a shared block, count release only when the entire block can safely be returned. Avoid duplicated eviction IDs. Pass a conservative safe-reclaim estimate and use the plan only when eviction is appropriate.
4. Use admit_optional with the decision and same snapshot used to produce it. Include pending allocations and update accounting before considering the next allocation; never reuse a stale decision across a budget change. The gate is advisory and never replaces allocator failure handling. Retain existing fallback and device-loss handling. Mandatory guest allocations are outside this gate.
5. At a safe cache-trim checkpoint, call choose_evictions with a snapshot of unique candidates and actual completed GPU submission sequence. Keep entries pinned until every queue and CPU-side reference is done; a single queue counter alone is insufficient for multi-queue dependencies. Do not wait for GPU idle merely to satisfy the target. Revalidate before invoking the renderer's existing destruction path, and account actual freed backing. Recency and submission counters must share their respective monotonic domains; reset safely before wraparound. If insufficient memory is reclaimable, defer and continue existing allocation error handling. Plan generation sorts candidates and allocates temporary vectors; do not run per draw or during critical OOM handling. Constructor rejects invalid policy configuration by throwing; integrate with an exception-enabled target or adapt validation to the upstream error style.
6. Measure on S26 Ultra: actual heap usage, process memory, evicted bytes, reupload count, frame-time percentiles, allocator failures, image correctness and sustained thermal behavior. Adjust thresholds based on results. Aggressive trimming can increase stutter and reuploads; don't claim a speedup until tested. Validate Switch 2 guest workloads once a functioning engine is available.

## Tests

`cmake -S . -B /tmp/kodama-memory-build && cmake --build /tmp/kodama-memory-build && ctest --test-dir /tmp/kodama-memory-build --output-on-failure`

Host tests cover pressure thresholds, hysteresis, missing budget, admission limits, overage accounting, pinned and in-flight exclusions, deterministic LRU, overflow and invalid configuration. No Vulkan device, Android APK, or current emulator source was used. No game was launched. Earlier modules are unchanged.
