#!/usr/bin/env python3
"""Write manifest.json for a firmware image, signed when a key is available.

    python esp/tools/sign_firmware.py --bin dist/tapestry-esp32s3.bin \
        --version 2026.12.10_1 --channel latest \
        --url https://github.com/.../tapestry-esp32s3.bin --out dist/manifest.json

The private key (EC P-256, PEM) comes from the FIRMWARE_SIGNING_KEY
environment variable, or --key FILE. With no key the manifest has no "sig"
and players that have a public key built in will refuse it, so forks and
pull request builds still work.

The signature is ECDSA P-256 with SHA-256 (DER, base64) over:

    tapestry-fw\n<version>\n<channel>\n<size>\n<sha256 hex>

which must match otaSignedMessage() in esp/ota_util.h. Signing uses the
openssl command line tool, so nothing needs installing in CI.
"""

import argparse
import base64
import hashlib
import json
import os
import subprocess
import sys
import tempfile


def signed_message(version, channel, size, sha256_hex):
    return f"tapestry-fw\n{version}\n{channel}\n{size}\n{sha256_hex}".encode()


def sign(message, key_pem):
    with tempfile.TemporaryDirectory() as tmp:
        key_path = os.path.join(tmp, "key.pem")
        with open(os.open(key_path, os.O_WRONLY | os.O_CREAT, 0o600), "w") as f:
            f.write(key_pem)
        result = subprocess.run(
            ["openssl", "dgst", "-sha256", "-sign", key_path],
            input=message, capture_output=True, check=True,
        )
    return base64.b64encode(result.stdout).decode()


def main(argv=None):
    p = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    p.add_argument("--bin", required=True)
    p.add_argument("--version", required=True)
    p.add_argument("--channel", required=True)
    p.add_argument("--url", default="")
    p.add_argument("--out", required=True)
    p.add_argument("--key", help="PEM file (default: $FIRMWARE_SIGNING_KEY)")
    args = p.parse_args(argv)

    with open(args.bin, "rb") as f:
        data = f.read()
    sha = hashlib.sha256(data).hexdigest()

    manifest = {
        "version": args.version,
        "channel": args.channel,
        "url": args.url,
        "size": len(data),
        "sha256": sha,
    }

    key_pem = ""
    if args.key:
        with open(args.key) as f:
            key_pem = f.read()
    else:
        key_pem = os.environ.get("FIRMWARE_SIGNING_KEY", "")

    if key_pem.strip():
        manifest["sig"] = sign(signed_message(args.version, args.channel, len(data), sha), key_pem)
        print("Signed manifest for", args.version, file=sys.stderr)
    else:
        print("No FIRMWARE_SIGNING_KEY: writing an unsigned manifest", file=sys.stderr)

    with open(args.out, "w") as f:
        json.dump(manifest, f, indent=2)
        f.write("\n")


if __name__ == "__main__":
    main()
