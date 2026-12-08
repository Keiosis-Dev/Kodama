#!/usr/bin/env bash
# Stage a private test key outside the source patch/evidence, then install it
# at the exact path used by upstream mainlineDebug. Never echo key material.
set -euo pipefail
umask 077
app="${1:?upstream Android app directory required}"
[[ -f "$app/build.gradle.kts" && -f "$app/debug.keystore" && ! -L "$app/debug.keystore" ]]
grep -Fq 'storeFile = file("$projectDir/debug.keystore")' "$app/build.gradle.kts"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
key="$tmp/test.keystore"
if [[ -n "${KODAMA_DEBUG_KEYSTORE_B64:-}" ]]; then
  printf '%s' "$KODAMA_DEBUG_KEYSTORE_B64" | base64 --decode > "$key"
  mode=persistent-test-key
else
  keytool -genkeypair -keystore "$key" -storepass android -keypass android -alias androiddebugkey -dname 'CN=Kodama Experimental Test' -keyalg RSA -keysize 2048 -validity 10000 >/dev/null 2>&1
  mode=ephemeral-ci-debug-key
fi
# A public certificate is safe to hash; pipefail rejects invalid keys.
fp=$(keytool -exportcert -keystore "$key" -storepass android -alias androiddebugkey | sha256sum | cut -d' ' -f1)
[[ "$fp" =~ ^[0-9a-f]{64}$ ]]
# Require a private key entry rather than a certificate-only store.
LC_ALL=C keytool -list -v -keystore "$key" -storepass android -alias androiddebugkey | grep 'PrivateKeyEntry' >/dev/null
install -m 600 "$key" "$app/debug.keystore"
printf 'KODAMA_SIGNING_MODE=%s\nKODAMA_EXPECTED_CERT_SHA256=%s\n' "$mode" "$fp" >> "${GITHUB_ENV:?GITHUB_ENV required}"
echo "NX2 signing mode: $mode"
