#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
includes=()
for dir in performance/kodama-v*/; do includes+=(-I "$dir"); done
for src in performance/kodama-v*/tests/*.cpp; do
  "${CXX:-g++}" -std=c++17 -pthread -Wall -Wextra -Werror -UNDEBUG -fsanitize=undefined -fno-sanitize-recover=all "${includes[@]}" "$src" -o "$tmp/test"
  "$tmp/test"
  echo "PASS $src"
done
