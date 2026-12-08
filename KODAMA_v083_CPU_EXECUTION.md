# Kodama v0.83 — local ARM64 integer execution

This cumulative update includes v0.81–v0.82 and the seven performance modules. The base is the user-supplied v0.69 repository (ea68c5e10f04cb83da101f1bd66211873f794d55). v0.70–v0.73 are unavailable and not reconstructed. The new instruction support is in Kodama's experimental local diagnostic interpreter, not the separate pinned Eden NX2 gameplay engine.

## Implemented
- SMADDL, SMSUBL, UMADDL and UMSUBL (including SMULL, SMNEGL, UMULL and UMNEGL aliases).
- SMULH and UMULH using unsigned limb arithmetic, with signed high-half correction. No signed overflow, special host instruction requirements or new worker threads.
- Exact opcode checks, zero-register behavior, destination overlap and flag preservation.
- New test_wide_multiply.cpp is picked up automatically by the existing test_host.sh glob.

## Verified here
GCC and Clang, with undefined-behavior sanitizer: 20,100 operand triples, 120,600 multiply comparisons per compiler against independent 128-bit reference arithmetic. Also tested aliases, invalid encodings, register overlap and a synthetic NRO instruction-fetch-to-exit sequence. Instruction words independently checked using the Clang AArch64 assembler. Existing test_core, test_integer, test_bitcarry and test_compiled_sample passed with GCC and UBSan. Not an Android APK build or retail game test.

## Install / get the missing engine
From the repository root, extract the update to a temporary directory and use its guarded installer. Run the check first; stop on conflicts. Existing untracked files and unrelated changes are preserved. The updater does not commit or push.

```sh
cd /workspaces/Kodama
unzip -o Kodama_v083_Integration_Update.zip -d /tmp/kodama083
python3 /tmp/kodama083/apply_update.py --check && python3 /tmp/kodama083/apply_update.py && bash tools/export_nx2_source.sh
```

Download and attach `Kodama-NX2-upstream-source.zip`. If the archive already exists, the export script intentionally refuses overwrite; use the previously exported archive if it is from the pinned revision. The local interpreter does not establish Switch 2 retail compatibility; integrating performance changes in the separate gameplay engine still requires its source.
