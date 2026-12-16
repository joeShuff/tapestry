<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="branding/logo/tapestry-lockup-reversed.svg">
    <img src="branding/logo/tapestry-lockup-colour.svg" alt="Tapestry" width="420">
  </picture>
</p>

<p align="center"><b>Tap a story.</b><br>An open source, self-hosted NFC story player for kids.</p>

An open source, fully local alternative to Yoto and Tonies. Tap an NFC card or figure on a small player and it plays a story. You own the audio, the card mappings and all the data, and nothing goes through a cloud service. That also means you can add stories in any language, including Dutch.

## How it works

1. The **server** stores your audio and the mapping from each NFC card ID to a file. Its web portal is where you upload audio and assign cards.
2. The **player** (an ESP32-S3 with an NFC reader and a speaker) reads a card and asks the server what it plays. It downloads the file if it's new or changed, caches it, and plays it. Cached cards keep working offline.
3. A card the server doesn't know is logged, and it appears in the portal's **Waiting** tab, ready to assign to audio.

## Layout

    server/    FastAPI + SQLite server and web portal (see server/README.md)
    esp/       ESP32-S3 player firmware and hardware guide (see esp/HARDWARE.md)
    app/       Android and iOS app that finds players on your Wi-Fi and opens their web page (see app/README.md)

## Quick start

**Server** (any machine on your network):

    cd server
    pip install -r requirements.txt
    python server.py        # portal at http://<host>:8080

**Player** (ESP32-S3): flash the firmware from `esp/`, or the `tapestry-esp32s3` build attached to each release. Parts, pin map, wiring diagram and power plan are in `esp/HARDWARE.md`; the sketch is `esp/tapestry_tests.ino`.

## Builds and releases

All work branches from and merges into `develop`, which publishes **edge** builds. Merging `develop` into `main` publishes a **latest** release. Versions are dates (`2026.12.10`, then `2026.12.10_1`, ...). See `docs/RELEASES.md`.

## Tests

From the repository root:

    pip install -r requirements-dev.txt
    pytest

Server tests cover the API the player calls. No hardware or running server needed.

## Status

Early prototype. The wiring, player and server have not yet been run together on real hardware.

## Brand

The name comes from "tap a story": tap a card or a figure and hear a story. The logo is an open storybook with one thread woven through it. Logo files, app icons, colours (`#2C2A6B` Night Indigo, `#F5B83D` Saffron, `#F7F0E3` Oat) and fonts are in [`branding/`](branding/README.md).
