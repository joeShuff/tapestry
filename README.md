<h1>
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/lockup-reversed.svg">
    <img src="docs/brand/lockup-colour.svg" alt="Tapestry" height="72">
  </picture>
</h1>

**Tap a story.**

An open source, fully local alternative to Yoto and Tonies. Tap an NFC card or figure on a small player and it plays a story. You own the audio, the card mappings and all the data, and nothing goes through a cloud service. That also means you can add stories in any language, including Dutch.

## How it works

1. The **server** stores your audio and the mapping from each NFC card ID to a file. Its web portal is where you upload audio and assign cards.
2. The **player** (a Raspberry Pi with an NFC reader and a speaker) reads a card and asks the server what it plays. It downloads the file if it's new or changed, caches it, and plays it. Cached cards keep working offline.
3. A card the server doesn't know is logged, and it appears in the portal's **Waiting** tab, ready to assign to audio.

## Layout

    server/    FastAPI + SQLite server and web portal (see server/README.md)
    player/    Raspberry Pi player daemon and setup guide (see player/SETUP.md)

## Quick start

**Server** (any machine on your network):

    cd server
    pip install -r requirements.txt
    python server.py        # portal at http://<host>:8080

**Player** (Raspberry Pi): follow `player/SETUP.md`. You can test everything with typed card IDs before the NFC hardware arrives.

## Builds and releases

All work branches from and merges into `develop`, which publishes **edge** builds. Merging `develop` into `main` publishes a **latest** release. Versions are dates (`2026.12.10`, then `2026.12.10_1`, ...). See `docs/RELEASES.md`.

## Status

Early prototype. The wiring, player and server have not yet been run together on real hardware.

## Brand

Tapestry uses the "Bedtime" palette: Night Indigo `#2C2A6B`, Saffron `#F5B83D`, Oat `#F7F0E3`, Lilac `#B9B1F2` and Ink `#1C1B33`, with Fraunces for headings and Nunito for body text (both SIL OFL). The logo files are in `docs/brand/`; the mark is still being finalised, so swap those files to change it here.
