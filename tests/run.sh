#!/usr/bin/env bash
# Compile et lance les tests qui n'ont besoin ni de la ROM ni de la console.
set -euo pipefail
cd "$(dirname "$0")"
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT
for source in *_test.cpp; do
  "${CXX:-g++}" -std=c++20 -Wall -Wextra -I../recomp "$source" -o "$out/test"
  "$out/test"
done
