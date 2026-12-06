#!/usr/bin/env bash
# Build and validate an installable ARM64 diagnostic APK. Never publish an unverified build.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build-logs
# Never expose an older build after a failed preflight.
if [[ $# == 0 ]]; then rm -f dist/Kodama-debug.apk dist/SHA256SUMS.txt dist/SIGNING.txt; fi
exec > >(tee build-logs/android-build.log) 2>&1
sdk="${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}"
if [[ -z "$sdk" || ! -d "$sdk" ]]; then
  echo 'BLOCKED: Set ANDROID_HOME to an installed Android SDK.' >&2
  exit 2
fi
export ANDROID_HOME="$sdk"
export ANDROID_SDK_ROOT="$sdk"
missing=0
for item in platforms/android-35/android.jar build-tools/35.0.0/aapt2 build-tools/35.0.0/apksigner build-tools/35.0.0/zipalign ndk/27.0.12077973/source.properties cmake/3.22.1/bin/cmake; do
  if [[ ! -e "$sdk/$item" ]]; then echo "Missing SDK component: $item" >&2; missing=1; fi
done
for cmd in java gradle python3 sha256sum; do
  if ! command -v "$cmd" >/dev/null 2>&1; then echo "Missing command: $cmd" >&2; missing=1; fi
done
if [[ "$missing" == 1 ]]; then exit 2; fi
java -version
gradle --version
if [[ "${1:-}" == --check-tools ]]; then echo 'Required tool paths found (compilation not tested).'; exit 0; fi
if [[ $# != 0 ]]; then echo 'Usage: tools/build_android_apk.sh [--check-tools]' >&2; exit 2; fi
# Remove only generated outputs so a failed build cannot accidentally publish an old APK.
rm -f dist/Kodama-debug.apk dist/SHA256SUMS.txt app/build/outputs/apk/debug/app-debug.apk
gradle --no-daemon --stacktrace :app:assembleDebug
"$sdk/build-tools/35.0.0/aapt2" dump badging app/build/outputs/apk/debug/app-debug.apk > build-logs/apk-badging.txt
python3 tools/check_badging.py build-logs/apk-badging.txt app/build.gradle
apk=app/build/outputs/apk/debug/app-debug.apk
test -s "$apk"
"$sdk/build-tools/35.0.0/apksigner" verify --verbose --print-certs "$apk" | tee build-logs/signature.txt
"$sdk/build-tools/35.0.0/zipalign" -c -P 16 -v 4 "$apk"
python3 tools/check_apk.py "$apk"
# Prepare the complete artifact set privately before making it visible to CI.
# A failed final check must not leave a publishable APK in dist.
stage=$(mktemp -d .kodama-dist.XXXXXX)
trap 'rm -rf "$stage"' EXIT
cp "$apk" "$stage/Kodama-debug.apk"
{ echo "Signing mode: ${KODAMA_SIGNING_MODE:-local-debug-key}"; grep -F "certificate SHA-256 digest:" build-logs/signature.txt; } > "$stage/SIGNING.txt"
(cd "$stage" && sha256sum Kodama-debug.apk > SHA256SUMS.txt && sha256sum -c SHA256SUMS.txt)
mkdir -p dist
mv "$stage/SIGNING.txt" "$stage/SHA256SUMS.txt" dist/
mv "$stage/Kodama-debug.apk" dist/
echo 'APK validated: dist/Kodama-debug.apk (device installation and gameplay not tested).'
