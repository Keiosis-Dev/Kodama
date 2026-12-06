#!/usr/bin/env bash
# Use a privately supplied Android debug keystore, or mark a one-off test build.
# Never echo signing material or publish the keystore as an artifact.
set -euo pipefail
umask 077
key="$HOME/.android/debug.keystore"
mkdir -p "$(dirname "$key")"
if [[ -n "${KODAMA_DEBUG_KEYSTORE_B64:-}" ]]; then
  tmp=$(mktemp "$(dirname "$key")/.kodama-key.XXXXXX")
  trap 'rm -f "$tmp"' EXIT
  printf '%s' "$KODAMA_DEBUG_KEYSTORE_B64" | base64 --decode > "$tmp"
  keytool -list -keystore "$tmp" -storepass android -alias androiddebugkey >/dev/null
  mv -f "$tmp" "$key"
  mode=persistent-test-key
else
  # A fresh runner's default key will not be suitable for later in-place updates.
  mode=ephemeral-ci-debug-key
fi
printf 'KODAMA_SIGNING_MODE=%s\n' "$mode" >> "${GITHUB_ENV:?GITHUB_ENV is required}"
echo "Signing mode: $mode"
