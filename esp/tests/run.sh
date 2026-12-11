#!/usr/bin/env bash
# Host tests for the firmware, run by CI before the firmware build.
# Run from anywhere: bash esp/tests/run.sh
set -euo pipefail
esp=$(cd "$(dirname "$0")/.." && pwd)
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT

for fallback in true false; do
  g++ -std=gnu++17 -DFALLBACK=$fallback -I"$esp/tests/shim" "$esp/tests/nfc_arbitration_test.cpp" -o "$tmp/nfc"
  echo -n "FALLBACK_TO_OTHER_TAG=$fallback: "; "$tmp/nfc"
done
