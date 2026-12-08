# Kodama v0.87 — SIMD comparisons and lane rearrangement

Cumulative update from v0.81–v0.86, based on the supplied v0.69 repository. All seven performance modules remain unchanged. v0.70–v0.73 are not reconstructed.

## Changes
- Integer vector register comparisons: CMEQ, CMTST, CMGT, CMGE, CMHI, CMHS. Signed comparisons use a sign-bit bias without signed overflow; matching lanes contain all ones, other lanes zero.
- EXT: extract from concatenated active bytes of two source vectors. ZIP1/2, UZP1/2, TRN1/2: lane interleave, deinterleave, and transpose.
- These 13 instruction forms preserve NZCV/FPSR, handle overlapping source/destination registers, clear unused upper bytes for narrow vectors, and reject reserved arrangements before writing registers. This does not implement scalar, compare-with-zero, or other SIMD variants.

## Verification
- Representative encodings assembled/disassembled using Clang/LLVM. GCC and Clang C++17 with warnings as errors and UBSan: 50,508 comparison, rearrangement, and reserved-encoding checks per compiler, including randomized data, signed boundaries, aliases and all valid EXT offsets.
- GCC/UBSan: 12 regression suites passed (core, SIMD, FP, execution stop, flags, synchronization, threads, TLS, boot, file boot, compiled sample, paired memory).
- Full host suite and Android build not run. No system-call or synchronization changes in this version. No hardware performance measurements.

## Apply
```sh
cd /workspaces/Kodama
unzip -o Kodama_v087_Integration_Update.zip -d /tmp/kodama087
python3 /tmp/kodama087/apply_update.py --check && python3 /tmp/kodama087/apply_update.py
```
No automatic commit or push. To export the missing upstream engine, run `bash tools/export_nx2_source.sh` and send `Kodama-NX2-upstream-source.zip`. This update is for the local diagnostic interpreter only; actual NX2 gameplay integration and retail game compatibility remain unverified.
