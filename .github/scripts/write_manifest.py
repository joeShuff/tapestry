"""Write an unsigned OTA manifest for a firmware image.

Used by CI when esp/tools/sign_firmware.py does not exist yet. Same fields,
minus "sig".

Usage: write_manifest.py <bin> <version> <channel> <url> <out>
"""
import hashlib
import json
import sys

path, version, channel, url, out = sys.argv[1:6]
data = open(path, "rb").read()
with open(out, "w") as f:
    json.dump(
        {
            "version": version,
            "channel": channel,
            "url": url,
            "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
        },
        f,
        indent=2,
    )
    f.write("\n")
