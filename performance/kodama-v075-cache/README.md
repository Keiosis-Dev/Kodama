# Kodama v0.75 — Vulkan pipeline cache persistence (standalone)

This original C++17 module stores a driver-produced Vulkan pipeline-cache blob in an app-private file. It validates version-one header identity (vendor, device, UUID), checks payload integrity with CRC32, limits payloads to 32 MiB per file, and replaces files atomically. CRC is for accidental corruption, not authentication. It deliberately adds no background worker or polling. It does not compile guest shaders or implement a Vulkan renderer.

Integration (not performed):
1. Choose a trusted app-private cache directory; partition paths by game, renderer/shader translator revision, driver version and relevant settings. Create directory ahead of time. Coordinate writers per path; do not reuse a path for different identities. The per-file cap is not a global quota.
2. Populate `Device` from the selected physical device's `VkPhysicalDeviceProperties`. Call `load(path, device)` during renderer initialization on a non-frame-critical thread. Use only returned bytes for `VkPipelineCacheCreateInfo::pInitialData` / `initialDataSize` (null pointer for empty bytes). Never pass the on-disk wrapper to Vulkan.
3. Create a pipeline cache and connect it to the renderer's pipeline creation calls. On failure with initial data, follow existing error handling; retry empty only when safe, not indefinitely or after device loss. Keep guest shader translation caches separate.
4. At a safe lifecycle checkpoint, synchronize access to the VkPipelineCache according to Vulkan requirements, obtain the complete `vkGetPipelineCacheData` result, handle `VK_INCOMPLETE` with a bounded retry or skip the save, and reject sizes over the cap before allocating. Call `save` outside frame-critical work using an existing lifecycle/task mechanism. Never save incomplete driver output. On failure retain the last good file where possible and continue uncached.
5. Add aggregate eviction policy and benchmark cold/warm startup and frame-time percentiles on actual Android hardware. Atomic replacement does not guarantee rename durability across sudden power loss (directory not fsynced); stale or missing cache is safe to rebuild. Do not use untrusted cache downloads or shared-storage paths.

The 32 MiB cap is a conservative starting assumption, not an S26 Ultra measurement. Oversized data is skipped, not truncated. This code targets POSIX Android/Linux, not Windows. Host tests use synthetic Vulkan headers, not real GPU data. The v0.73 repository was not available; no APK, native Android build, integration, or FPS improvement is claimed.

Reference: https://docs.vulkan.org/refpages/latest/refpages/source/VkPipelineCacheHeaderVersionOne.html

Run: `cmake -S . -B /tmp/kodama-cache-build && cmake --build /tmp/kodama-cache-build && ctest --test-dir /tmp/kodama-cache-build --output-on-failure`
