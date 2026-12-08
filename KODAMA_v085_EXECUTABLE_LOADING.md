# Kodama v0.85 — executable loading and memory-map insertion

Cumulative update from v0.81–v0.84, based on the supplied v0.69 source. All seven standalone performance modules remain unchanged. Missing v0.70–v0.73 are not reconstructed.

## Changes
- ELF64: preflight all load segment bounds, entry point, permissions, overlap and alignment before allocating a replacement guest image. Sort segment descriptors once; reject overlaps between adjacent sorted segments. Accept valid out-of-order segments.
- NRO and NSO: validate segment layout and BSS bounds before allocating a replacement image. Compressed NSO blocks and MOD0 relocation still require validation during load. Existing restricted formats and flags remain unchanged.
- Core memory-map insertion uses binary search and neighbor overlap checks rather than a full scan and repeated sort. Vector insertion may still move elements. Guest permission semantics and memory limits are unchanged.
- Failed loads leave the caller's existing Core intact. Existing diagnostic-only format restrictions remain; no new retail formats are supported.

## Verification
GCC and Clang C++17, warnings as errors, UBSan: new loader test passed with 8,192 reverse-ordered ELF segments, malformed header/overlap/alignment cases, existing core preservation, and 20,000 randomized insertion attempts (out-of-window attempts skipped). GCC/UBSan: 14 regression suites passed (ELF, NRO, NSO, relocation, boot, file boot, compiled sample, homebrew entry, memory, heap, query, paired memory, wide multiply, threads). TLS regression was not completed within the execution window. No Android build or performance measurement performed.

## Apply
```sh
cd /workspaces/Kodama
unzip -o Kodama_v085_Integration_Update.zip -d /tmp/kodama085
python3 /tmp/kodama085/apply_update.py --check && python3 /tmp/kodama085/apply_update.py && bash tools/export_nx2_source.sh
```
The guarded installer checks conflicts before writing; no commit or push is performed. If the upstream archive already exists, the export refuses overwrite. Send `Kodama-NX2-upstream-source.zip` to enable native gameplay integration.

These changes affect the local diagnostic interpreter only, not Eden NX2. No retail game compatibility or physical device performance is verified.
