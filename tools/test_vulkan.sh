#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror vulkan_diagnostic.cpp -o "$tmp/diagnostic" -lvulkan
"$tmp/diagnostic" "$tmp/diagnostic.cache" | tee "$tmp/cold.log"
"$tmp/diagnostic" "$tmp/diagnostic.cache" | tee "$tmp/warm.log"
grep -q 'pipeline cache: cold; saved' "$tmp/cold.log"
grep -q 'pipeline cache: loaded; saved' "$tmp/warm.log"
printf 'corrupt' > "$tmp/diagnostic.cache"
"$tmp/diagnostic" "$tmp/diagnostic.cache" | tee "$tmp/recovery.log"
grep -q 'pipeline cache: cold; saved' "$tmp/recovery.log"
