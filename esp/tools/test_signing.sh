#!/usr/bin/env bash
# Signs a dummy image with a throwaway key and checks the signature with
# openssl over the message the firmware builds (via test_ota_util.cpp).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
g++ -std=gnu++17 -Wall -Wextra -Werror -I "$here/.." "$here/test_ota_util.cpp" -o "$tmp/t"
"$tmp/t"
openssl ecparam -name prime256v1 -genkey -noout -out "$tmp/key.pem" 2>/dev/null
openssl ec -in "$tmp/key.pem" -pubout -out "$tmp/pub.pem" 2>/dev/null
head -c 100000 /dev/urandom > "$tmp/fw.bin"
FIRMWARE_SIGNING_KEY="$(cat "$tmp/key.pem")" python3 "$here/sign_firmware.py" \
  --bin "$tmp/fw.bin" --version 2026.12.10_1 --channel edge --url https://x/fw.bin --out "$tmp/m.json"
read -r ver ch size sha sig < <(python3 -c 'import json,sys;m=json.load(open(sys.argv[1]));print(m["version"],m["channel"],m["size"],m["sha256"],m["sig"])' "$tmp/m.json")
"$tmp/t" "$ver" "$ch" "$size" "$sha" > "$tmp/msg"
echo "$sig" | base64 -d > "$tmp/sig.der"
openssl dgst -sha256 -verify "$tmp/pub.pem" -signature "$tmp/sig.der" "$tmp/msg"
# A different channel must not verify (no replaying edge manifests as latest).
"$tmp/t" "$ver" latest "$size" "$sha" > "$tmp/msg2"
if openssl dgst -sha256 -verify "$tmp/pub.pem" -signature "$tmp/sig.der" "$tmp/msg2" >/dev/null 2>&1; then
  echo "FAIL: signature verified for the wrong channel"; exit 1
fi
FIRMWARE_SIGNING_KEY="" python3 "$here/sign_firmware.py" --bin "$tmp/fw.bin" --version v --channel c --out "$tmp/u.json"
python3 -c 'import json,sys;assert "sig" not in json.load(open(sys.argv[1]))' "$tmp/u.json"
echo "signing tests passed"
