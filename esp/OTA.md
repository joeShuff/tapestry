# Over-the-air firmware updates

The player can update its own firmware over Wi-Fi. Audio on the SD card, the card mappings and settings are not touched by an update: firmware lives in the ESP32's internal flash, and the SD card is only ever read and written by the player itself.

## How it works

**Flash layout** (`partitions.csv`, 16 MB): two 3 MB app slots (`app0`, `app1`), `otadata` to say which one boots, NVS for settings, a 9.9 MB FAT partition kept for later, and a core dump slot. The firmware is about 1.5 MB, so each slot has room to double. The running firmware writes the new image into the other slot, so a failed or interrupted download never touches the firmware that's running.

The Arduino core copies `partitions.csv` from the sketch folder automatically. In the IDE pick **Partition Scheme: 16M Flash (3MB APP/9.9MB FATFS)**, which is the same table and makes the size check right. CI builds with `PartitionScheme=app3M_fat9M_16MB`. The first flash after changing the layout has to be over USB.

**Where updates come from.** One install path, three ways to start it:

| Source | How |
|---|---|
| GitHub releases | The player reads `manifest.json` for its channel once a day (first check a minute after boot). **latest** = `releases/latest/download/manifest.json` (builds of `main`), **edge** = `releases/download/edge/manifest.json` (builds of `develop`). |
| Install now | The web portal's `POST /api/ota/install` installs the update the last check found. |
| Upload | The web portal's `POST /api/ota/upload` takes a `.bin` from the browser, ideally with the release's `manifest.json`. |
| Tapestry server (later) | Set a custom manifest URL (`manifest_url`), e.g. a server that mirrors releases for players without internet access. |

**When it installs.** Automatic installs happen only when a newer version is known, auto-install is on (default), the player has had no card on it for 2 minutes, the running firmware isn't a local `dev` build, and that version hasn't already failed on this player. Cards are ignored while an image is being written. The player reboots into the new firmware when it's done.

**Checks before it boots a new image.**
1. The download size and SHA-256 must match the manifest.
2. The manifest's signature (ECDSA P-256) must verify against the public key in `ota_pubkey.h`. The signature covers the version, channel, size and hash, so an old signed manifest can't be replayed to downgrade a player, and an edge manifest can't be passed off as a latest one.
3. Only then is the new slot marked bootable.

Because the signature carries the trust, HTTPS is used for transport only and doesn't pin certificates. GitHub's download hosts change certificates over time, and a pinned CA would eventually break updates for players in the field.

**Rollback.** A new image boots as "pending verify". It is marked good once `loop()` has been running for 30 seconds. If it crashes or resets before then, the bootloader goes back to the previous firmware. If it hangs (for example in `setup()`), a timer rolls it back after 3 minutes. The player then remembers that version as bad and won't auto-install it again; the portal status shows it under `rolled_back`.

## Setting up signing (once)

Until a public key is in `ota_pubkey.h`, players accept images whose SHA-256 matches the manifest but that carry no signature, and portal uploads with no manifest at all, and log that they did. Once a key is built in, every image needs a valid signature; there is deliberately no setting to turn that off, because the portal has no login and anyone on the Wi-Fi could flip it. Flash your own unsigned builds over USB.

OTA requests from a page on another web site (an `Origin` header that isn't the player) are refused, so a web page open on a phone can't push firmware to the player.

1. Make a key pair on your own computer:
   ```
   openssl ecparam -name prime256v1 -genkey -noout -out tapestry-fw-signing.pem
   openssl ec -in tapestry-fw-signing.pem -pubout
   ```
2. Paste the `-----BEGIN PUBLIC KEY-----` block into `OTA_PUBLIC_KEY_PEM` in `ota_pubkey.h`, one quoted line per PEM line ending in `\n` (the file shows the format), and commit it.
3. Add the private key file's contents as the repository secret `FIRMWARE_SIGNING_KEY`. Keep a copy somewhere safe: without it, players in the field can't take new releases.

CI runs `tools/sign_firmware.py`, which writes `manifest.json` and signs it with the openssl command line tool. `tools/test_signing.sh` checks that the signer and the firmware agree on what is signed.

## Before players can pull from GitHub

The repository is private at the moment, so release downloads need a login and players can't fetch them. Pulling from GitHub works once the repository is public. Until then, use upload through the portal, or a custom manifest URL.

## Settings

Kept in NVS (namespace `ota`), changed with `POST /api/ota/settings`:

| Field | Values | Default |
|---|---|---|
| `channel` | `latest`, `edge`, `off` | `latest` |
| `auto` | `0` / `1` | `1` |
| `manifest_url` | any http(s) URL, empty for the channel's | empty |

`GET /api/ota` returns `{"current","channel","auto","signed_only","manifest","state","progress","available","latest","error","rolled_back"}`.

## Versions

`TAPESTRY_FW_VERSION` is set by CI, e.g. `2026.12.10` or `2026.12.10_1`. Versions compare by date, then by the number after `_` (none = 0). Anything else, such as a local `dev` build, sorts before every release, so a dev build will be offered the newest release but never installs it by itself.
