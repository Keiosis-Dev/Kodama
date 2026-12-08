# Kodama v1.13 — queue and resource efficiency batch
- Clear the audio sample ring under its existing mutex without allocating and copying a temporary 65,536-sample vector (128 KiB for PCM16). Preserve queue reset semantics and lock ordering.
- Return immediately on zero-count ring transfers, including full/empty operations, avoiding unnecessary copies and null-pointer arithmetic.
- Skip repeating a failed Vulkan resource pool scan when the GPU completion tick has not advanced. Refresh still runs; the allocation policy and resource lifetime checks are unchanged. Assumes the existing single-owner resource pool contract and monotonic semaphore ticks.
- GCC and Clang, UBSan: 100,000 randomized ring operations, 50,000 concurrent FIFO transfers and 20,000 resource pool decisions per compiler. Real ring and resource pool code; GPU semaphore simulated. Patch checked against staged upstream source.
- No automatic settings changes, additional threads, forced frame skipping, FPS changes, or audio timing changes. Device compilation, sustained FPS and Zelda audio sync remain unverified. Retest before more timing changes.
