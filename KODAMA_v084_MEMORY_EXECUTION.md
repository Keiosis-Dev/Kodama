# Kodama v0.84 — local guest memory execution

Cumulative update from v0.81–v0.83, based on the supplied v0.69 source. It retains all seven performance modules. Missing v0.70–v0.73 are not reconstructed.

## Changes
- Integer LDPSW offset, pre-index and post-index forms sign-extend both 32-bit values into 64-bit registers.
- Integer LDNP/STNP support for 32-bit and 64-bit register pairs; non-temporal cache hints are ignored in the serial interpreter. No base writeback occurs for these forms.
- Reserved forms and constrained-unpredictable overlaps are rejected consistently with existing interpreter policy. Full-range validation precedes either memory transfer, with no partial register or memory update on access failure. Stores invalidate overlapping exclusive reservations.
- Guest memory permission lookup now uses binary search over sorted nonoverlapping regions, followed by checks across all touched ranges. No memory limits or permission rules changed. This changes lookup complexity, not measured Android performance.

## Verified
GCC and Clang C++17 with warnings as errors and undefined-behavior sanitization: new pair-memory tests passed including 50,000 randomized permission comparisons per compiler against an independent byte map. Instruction encodings checked using Clang's AArch64 assembler. GCC/UBSan regression tests passed: memory, addressing, stack, heap, query, exclusives, SIMD, core, wide multiply and compiled sample. The existing host test glob includes the new test.

## Apply
```sh
cd /workspaces/Kodama
unzip -o Kodama_v084_Integration_Update.zip -d /tmp/kodama084
python3 /tmp/kodama084/apply_update.py --check && python3 /tmp/kodama084/apply_update.py && bash tools/export_nx2_source.sh
```

The guarded installer preserves unrelated local changes and stops before writing if any targeted file conflicts. No commit or push is performed. If the upstream archive already exists, the export refuses overwrite. Send `Kodama-NX2-upstream-source.zip` from the pinned revision to enable gameplay integration.

These changes affect the local diagnostic interpreter, not the separate Eden NX2 engine. No Android build, retail game execution, or hardware performance improvement was verified.
