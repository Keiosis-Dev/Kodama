#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
command -v spirv-val >/dev/null || { echo 'SPIRV-Tools spirv-val required' >&2; exit 1; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror export_shader.cpp -o "$tmp/export"
"$tmp/export" "$tmp"
for shader in "$tmp"/*.spv; do spirv-val --target-env vulkan1.0 "$shader"; echo "PASS $(basename "$shader")"; done
