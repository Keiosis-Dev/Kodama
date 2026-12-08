# Kodama v1.15 — Audio and shader efficiency

- SDL capture reads complete PCM frames only and uses a per-stream reusable scratch vector. Short/error reads do not emit fabricated frames. The existing playback refill path is unchanged.
- Small channel-expansion output blocks (up to 1,440 samples, 2,880 bytes) use a local stack buffer with zeroed extra channels; larger blocks retain a heap fallback. The existing gain and queue behavior is preserved.
- Compute translation ordering precomputes the existing sorted-pointer inclusion predicate once per candidate instead of repeating it inside the stable sort comparator. Exact old ordering is retained. This only affects the relevant shader-cache translation selection path, not all shader compilation.
- GCC and Clang C++20 ASan/UBSan helper tests: 18,612 capture cases, 3,001 scratch cases and 10,000 randomized ordering comparisons per compiler. Relevant source patches were staged from the supplied upstream export. Full Android compilation and device benchmarks remain pending; no verified Zelda audio fix or FPS gain. Automatic graphics recommendations unchanged.
- No changes to manual FPS, game speed, quality, or precision pacing. Build artifact metadata updated to 1.15.
