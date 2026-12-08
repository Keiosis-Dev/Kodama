#!/usr/bin/env bash
# Export the tracked, pinned upstream code only; no local game data or secrets.
set -euo pipefail
cd "$(dirname "$0")/.."
root="$PWD"
out="$root/Kodama-NX2-upstream-source.zip"
if [[ -e "$out" || -L "$out" ]]; then echo "Archive already exists: $out (rename or remove it first)" >&2; exit 1; fi
if [[ $# -eq 2 && "$1" == --checkout ]]; then
    python3 engine-port/capture_nx2_source.py "$2" "$out"
elif [[ $# -eq 0 ]]; then
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    git clone --depth 1 --branch v1.0.0 https://github.com/eden-nx2/eden-nx2.git "$tmp/nx2"
    python3 engine-port/capture_nx2_source.py "$tmp/nx2" "$out"
else
    echo 'Usage: bash tools/export_nx2_source.sh [--checkout PATH]' >&2; exit 2
fi
