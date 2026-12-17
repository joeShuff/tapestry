<p align="center">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="branding/logo/tapestry-lockup-reversed.svg">
    <img src="branding/logo/tapestry-lockup-colour.svg" alt="Tapestry" width="420">
  </picture>
</p>

<p align="center"><b>Tap a story.</b><br>An open source, self-hosted NFC story player for kids.</p>

An open source, fully local alternative to Yoto and Tonies. Slide a card into the player or stand a figure on top and it plays a story. You own the audio, the card mappings and all the data, and nothing goes through a cloud service. That also means you can add stories in any language, including Dutch.

## How it works

1. The **player** is an ESP32-S3 with two NFC readers (a card slot and a figure dock), an amp and speaker, six buttons and a microSD card. It keeps its own library of audio and card mappings on the SD card.
2. The player serves its own **web portal**. Open `http://tapestry-xxxx.local/` from a phone or laptop on the same Wi-Fi to upload MP3s, assign them to cards, and control playback. A card the player doesn't know shows up in the portal's **Waiting** tab, ready to assign.
3. The **server** is optional. For several players sharing one library, run it on any machine on your network and point each player at it under Settings. The player then looks cards up on the server and caches the audio on its SD card, so cached cards keep working offline.
4. Players update their own firmware over Wi-Fi from GitHub releases, with signed manifests and automatic rollback.

## Layout

    esp/        ESP32-S3 player firmware, its web portal and hardware docs (see esp/README.md)
    server/     Optional FastAPI + SQLite server for several players (see server/README.md)
    app/        Android and iOS app that finds players on your Wi-Fi and opens their page (see app/README.md)
    branding/   Logo, app icons, colours and fonts (see branding/README.md)
    docs/       Builds, versions and releases

## Quick start

**Player** (ESP32-S3 DevKitC-1, N16R8):

1. Flash `tapestry-esp32s3.factory.bin` from the latest release at offset 0x0, or build `esp/` yourself (libraries in `esp/libraries.txt`, setup in `esp/README.md`).
2. The player opens a Wi-Fi network called `Tapestry-XXXX`. Join it and the set-up page appears (or open http://192.168.4.1/). Pick your home Wi-Fi.
3. Open `http://tapestry-xxxx.local/`, upload audio and tap a card to assign it.

Parts, pin map, wiring diagram and power plan are in `esp/HARDWARE.md`; buttons and playback rules in `esp/README.md`; updates in `esp/OTA.md`.

**Server** (optional, any machine on your network):

    docker run -d -p 8080:8080 -v tapestry-data:/data ghcr.io/joeshuff/tapestry-server:latest

or from source:

    cd server
    pip install -r requirements.txt
    python server.py        # portal at http://<host>:8080

Then on each player choose "From a Tapestry server" under Settings and enter `http://<host>:8080`.

## Builds and releases

All work branches from and merges into `develop`, which publishes **edge** builds. Merging `develop` into `main` publishes a **latest** release. Each release has the firmware (`tapestry-esp32s3.bin` for OTA, `.factory.bin` for a first USB flash, `manifest.json`) and the server image on GHCR. Versions are dates (`2026.12.10`, then `2026.12.10_1`, ...). See `docs/RELEASES.md`.

## Tests

Server, from the repository root:

    pip install -r requirements-dev.txt
    pytest

Firmware host tests (g++ only, no hardware):

    bash esp/tests/run.sh

CI runs both on every pull request.

## Status

Early prototype. The card-slot reader, amp and speaker have been tested on hardware; the figure reader, the microSD pins and the power figures haven't yet (see `esp/HARDWARE.md`). A companion app for Android and iOS that finds players on the network is in progress.

## Brand

The name comes from "tap a story": tap a card or a figure and hear a story. The logo is an open storybook with one thread woven through it. Logo files, app icons, colours (`#2C2A6B` Night Indigo, `#F5B83D` Saffron, `#F7F0E3` Oat) and fonts are in [`branding/`](branding/README.md).
