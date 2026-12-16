#!/usr/bin/env bash
# Builds and runs the host tests for the ESP32 firmware (no hardware needed).
# Usage: esp/tests/run.sh   (from anywhere)
set -euo pipefail
cd "$(dirname "$0")/.."
out="$(mktemp -d)"
trap 'rm -rf "$out"' EXIT

for fallback in true false; do
  echo "== nfc_arbitration_test (FALLBACK_TO_OTHER_TAG=$fallback)"
  g++ -std=gnu++17 -Wall -Wextra -Werror -DFALLBACK="$fallback" -Itests/shim \
    tests/nfc_arbitration_test.cpp -o "$out/nfc_test_$fallback"
  "$out/nfc_test_$fallback" | tail -n 1
done

# OTA: version ordering, and the signer (tools/sign_firmware.py) and the
# firmware (ota_util.h) agreeing on the signed bytes. If they drift, every
# signed update is refused in the field.
echo "== OTA version and signing tests"
bash tools/test_signing.sh
