#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror vulkan_diagnostic.cpp -o "$tmp/diagnostic" -lvulkan
"$tmp/diagnostic"
