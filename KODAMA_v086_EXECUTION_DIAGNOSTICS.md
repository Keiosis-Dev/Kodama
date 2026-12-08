# Kodama v0.86 — SIMD arithmetic and execution diagnostics

Cumulative update based on supplied v0.69 repository and v0.81–v0.85 updates. The seven performance modules are unchanged. v0.70–v0.73 are still missing.

## Changes
- AArch64 Advanced SIMD integer vector ADD/SUB: seven arrangements each, including 64-bit lanes in 128-bit vectors. Lane arithmetic wraps independently, narrow results clear the upper half, source/destination aliases are safe and NZCV/FPSR are unchanged. Reserved 1D vector encoding rejected.
- MRS/MSR NZCV: read/write the four guest condition flags; ignore unrelated bits and respect XZR. No host register access.
- Interpreter stop metadata differentiates halted/stalled guests, misaligned/denied instruction fetch, BRK, rejected SVC and other rejected execution. Reports include the fetched opcode when available. Faulting PC is preserved. No automatic instruction skipping or guest exception delivery; generic execution failures still do not distinguish all invalid operands from data access failures.
- Rejected diagnostic service calls preserve the exclusive monitor; supported kernel entries still invalidate it. No new guest services.
- Both built-in NRO and file boot reports use the structured stop information. Corrected a stale SIMD byte-load assertion in test_flags.cpp that already failed on v0.85; replaced it with a positive value and upper-byte check.

## Verification
- Assembled/disassembled representative AArch64 instruction encodings using Clang/LLVM.
- GCC and Clang C++17 with warnings as errors and UBSan: 42,000 vector cases each, plus flags, reserved encoding, execution-stop and synthetic NRO breakpoint tests passed.
- GCC/UBSan: 12 regression suites passed (core, flags with corrected stale assertion, SIMD, FP, boot, file boot, TLS, synchronization, threads, paired memory, wide multiply, loader preflight). TLS previously unfinished in v0.85 now passes.
- The full host suite and Android build were not run. No measured performance or retail compatibility claims.

## Apply
```sh
cd /workspaces/Kodama
unzip -o Kodama_v086_Integration_Update.zip -d /tmp/kodama086
python3 /tmp/kodama086/apply_update.py --check && python3 /tmp/kodama086/apply_update.py
```
No automatic commit or push. To export the missing upstream source, run `bash tools/export_nx2_source.sh` and send `Kodama-NX2-upstream-source.zip`.
