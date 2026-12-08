# Kodama v0.98 — experimental APK build preparation

The v0.97 integration had a blocking import mismatch: `build_nx2.py` imported `COMMIT_PREFIX`, which the exact-pin migration had replaced with `COMMIT`. It now checks the full revision. APK validation requires `lib/arm64-v8a/libeden-android.so` (the library loaded by upstream NativeLibrary.kt), in addition to prior ELF, ZIP, package and alignment checks. Only `assembleMainlineDebug` is exposed for this first validation build. Build metadata identifies v0.98 and the repository commit. No native performance behavior changed.

The workflow explicitly requests Android platform 36, build-tools 36.0.0, NDK 28.2.13676358 and CMake 3.31.5 (the latter two from the pinned app Gradle configuration). The timeout is raised to 340 minutes, matching upstream CI's limit; this is a timeout, not an estimate. Toolchain, configuration, Kotlin, Java and build logs are retained on failure. Availability of these SDK packages and successful Gradle tasks still need CI verification. The exported archive contains tracked engine files, not a complete Android toolchain or dependency checkout.

Signing: upstream debug uses the app-local `debug.keystore`, not `$HOME/.android/debug.keystore`. The workflow prepares a private test key there after the source evidence is captured, using `KODAMA_DEBUG_KEYSTORE_B64` if configured; otherwise a new disposable key is generated per run. The APK signer certificate is checked against the expected digest in both cases. Never publish or upload the private key. An ephemeral test key may prevent future in-place upgrades; don't uninstall an existing emulator just to bypass a signing mismatch. Back up saves first and keep a persistent private test key for future builds. Preserve upstream licensing and corresponding source when distributing binaries.

## Install and build in Codespaces

Upload `Kodama_v098_Upstream_Integration.zip` to your existing repository root. Run:

```bash
cd /workspaces/Kodama
unzip -o Kodama_v098_Upstream_Integration.zip -d /tmp/kodama098
python3 /tmp/kodama098/apply_update.py && python3 /tmp/kodama098/stage_update.py
```

Review `git diff --cached --stat` and `git status --short`. If unrelated files are staged, unstage them before committing. Do not commit game files, keys, firmware or ZIP archives. Once satisfied:

```bash
git commit -m "Kodama v0.98 prepare experimental APK build"
git push
```

In GitHub Actions choose **Kodama NX2 experimental build**, select the branch you pushed, and choose **Run workflow**. Leave the variant at `assembleMainlineDebug`. If the workflow succeeds, download `Kodama-v098-NX2-experimental-*`, extract the APK and retain BUILD_INFO.json. If it fails, share `Kodama-NX2-build-evidence` and the failed step's log. Do not repeatedly force failing updates. The apply script refuses conflicting tracked content.

## Local verification

- 2 migration, 6 APK-validator, 4 exporter, 3 appearance and 9 performance staging fixture tests passed.
- Signing test exercised real disposable keys, persistent key reuse, malformed input rejection, certificate digest and distinct ephemeral keys.
- On the supplied exported engine, stage branding, appearance and performance settings, then replay all six active native patches successfully. A disposable Git fixture was used; the original revision identity remains checked in CI, not recreated from the ZIP.
- Precision patch repeat/rollback/conflict checks passed; 8 active native suites passed with GCC/UBSan and 7 standalone module suites passed with GCC/UBSan.
- Workflow YAML parsed and signing shell syntax checked. No Android SDK/NDK, Gradle build or device testing performed in this environment. No APK produced here. The debug APK is a functional test target, not a performance benchmark or a claim of retail Switch 2 compatibility. All v0.97 limitations remain.
