# Kodama v0.59 — upstream APK compatibility gate

Adds mandatory 16 KiB ELF load-segment and Android zipalign checks to the NX2 build workflow. Optional persistent debug signing now carries over to the upstream attempt; when the key secret is configured, the APK signer fingerprint must match it before publishing. If upstream uses another signing configuration, the build fails closed for manual review. Without a configured key, signing is ephemeral. Six migration and APK-validator fixture tests passed (2 + 4). No upstream source, APK, actual device compatibility or gameplay was verified: the local GitHub checkout still fails DNS. The original Android app remains a legacy diagnostic, not a gameplay candidate. Next action: upload this project to a private GitHub repository, open Actions and run Kodama NX2 experimental build. Review build evidence on failure. Never publish game files, firmware or private keys.

# Kodama v0.58 — upstream build attempt

This release adds a manual **Kodama NX2 experimental build** workflow. It stages the pinned upstream source, attempts its own Gradle wrapper with a selected assemble task, and uploads an APK only after package identity, signature and ARM64 structural checks. The legacy diagnostic workflow is now manual and clearly labeled. The upstream source could not be downloaded locally (DNS failure); the exact upstream SDK/NDK, build variant and native dependencies remain unverified. The new workflow is a best-effort build attempt, not a proven CI build; upstream's own Android CI remains the fallback reference. A debug signing key may change between runs; do not uninstall or overwrite existing saves to bypass signature mismatches. Preserve upstream notices and provide corresponding source when distributing binaries. Five local fixture tests passed; no APK was produced, and no gameplay was verified. The existing custom features are retained in the legacy source, not yet merged into the NX2 fork.

# Kodama v0.57 — Switch 2 gameplay migration

The new route is a separate Eden NX2 source fork, not a claim that the old diagnostic interpreter runs games. The source is fetched from https://github.com/eden-nx2/eden-nx2 at v1.0.0 (published commit prefix 54f8579).

1. Put this project's contents in a private GitHub repository (never include game files, firmware, keys or credentials).
2. In Actions, manually run **Stage Kodama NX2 engine port**. This runs fixture tests, attempts the pinned upstream checkout and produces a reviewable binary-capable Git patch and log. It does not compile an APK.
3. Review the patch against a separate checkout of the exact reported upstream revision, preserve licensing and notices, and use its Android build workflow after verifying its requirements. Validate the new app identity and signing before installation. If upstream layout checks fail, inspect the logs rather than force a patch.
4. Port gold themes and remaining Kodama features only after checking that baseline engine functionality is retained. Do not overwrite old app data; migration between different Android package IDs is not automatic.
5. First hands-on target: a Switch 2 game reaches controllable gameplay on the Galaxy S26 Ultra. Verify save/load and controller input independently. No game compatibility or performance is guaranteed.

Local staging alternative: `python3 engine-port/prepare_nx2.py /absolute/path/to/separate-checkout`. This needs network access and git. Two synthetic fixture tests pass locally; live checkout was blocked by DNS.

---

# First Kodama diagnostic APK (v0.56)

The project is ready for a **build attempt**, not a confirmed playable emulator.

1. Create a private GitHub repository named Kodama. Do not add game dumps, keys,
   firmware, signing files or account credentials. Extract the source ZIP and
   commit the contents of its project folder (including `.github` and `.gitignore`)
   at the repository root. The root should contain `settings.gradle` and `app/`.
2. Open Actions → Kodama Android build. Select Run workflow if the initial push
   did not already start it. Host validation and Android assembly are separate jobs.
3. If Android assembly succeeds, download its `Kodama-Android-debug-*` artifact.
   Extract the ZIP and install `Kodama-debug.apk` on the S26 Ultra. It is a debug
   diagnostic application, not a production or commercial-game-ready release.
4. If assembly fails, download `Kodama-Android-build-log` instead. Keep the log
   for the next fix. No actual APK is claimed until assembly and validation succeed.
5. Before installing later builds over existing ones, arrange persistent private
   test signing via the `KODAMA_DEBUG_KEYSTORE_B64` repository secret (see README
   v0.50). Without it, a fresh CI runner may use a different key. Never uninstall
   merely to bypass a signature mismatch; back up progress first.

First-device checklist: open the library, select a game folder, restart and confirm
it persists, pair Xbox/Switch controller, run CPU/GPU and save diagnostics, and copy
results. Microphone and USB-C display tests are optional. No game dumps or account
secrets need to be shared. Keep device testing separate from real game compatibility.
