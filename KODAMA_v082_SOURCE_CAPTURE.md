# Kodama v0.82 — pinned gameplay source acquisition

Cumulative v0.81 + v0.82 update. Applies to the supplied v0.69 archive or an already applied v0.81. Local conflicts are refused. Versions v0.70–v0.73 remain unavailable.

- Upstream staging checks the exact full commit instead of a short prefix.
- Gameplay performance staging CLI requires the known GameEngine.kt entry point, rather than silently running a generic UI patch.
- Manual GitHub Actions workflow **Export Kodama NX2 engine source** publishes a tracked source ZIP and SHA-256 checksum. Regular NX2 builds also publish the source before applying gameplay patches. This is pristine committed upstream source, without submodule contents or local working-tree files.
- Existing `bash tools/export_nx2_source.sh` command remains available; it refuses wrong revisions and existing outputs.

Upload this update to Codespaces and run:

```sh
cd /workspaces/Kodama
unzip -o Kodama_v082_Integration_Update.zip -d /tmp/kodama082
python3 /tmp/kodama082/apply_update.py --check
python3 /tmp/kodama082/apply_update.py
bash tools/export_nx2_source.sh
```

Stop if any conflict is reported. Download the resulting `Kodama-NX2-upstream-source.zip` and attach it. Alternatively commit/push the intended source changes (not ZIPs, keys or games), then run the new source-only workflow on GitHub Actions.

## Verification
Four exporter tests, two branding tests, nine performance staging tests, and all seven C++ host suites passed (GCC, UBSan for C++). No actual upstream source fetch, Android build or native gameplay test was performed: github.com could not resolve in this environment. This checkpoint improves the integration workflow, not game execution or measured FPS.
