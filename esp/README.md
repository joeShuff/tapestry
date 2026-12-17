# Tapestry ESP32-S3 player

Arduino firmware for an ESP32-S3 DevKitC-1 (N16R8) with two PN532 NFC readers (card slot and figure dock), a MAX98357A amp and a microSD card.

## First-time setup

1. Libraries: ArduinoJson (v7), ESP Async WebServer and Async TCP (both by ESP32Async), Adafruit PN532 (with Adafruit BusIO) and ESP8266Audio. They are listed in `libraries.txt`. Board: ESP32S3 Dev Module, ESP32 Arduino core 3.x, 16 MB flash.
2. Flash the firmware. With no Wi-Fi saved, the player starts its own open Wi-Fi network called `Tapestry-XXXX`. Join it from a phone or laptop: the set-up page should pop up by itself; if it doesn't, open http://192.168.4.1/.
3. Under Settings, pick your home Wi-Fi and enter its password. The player restarts and joins it.
4. Open http://tapestry-xxxx.local/ (the last four characters of the player's MAC address, shown on the set-up page), or use the Tapestry app, which finds players for you.

Once Wi-Fi is saved, the player never opens the set-up network by itself: if it can't join (say the router is still starting after a power cut), it keeps retrying every 30 s. To change networks, hold Play/Pause for 5 s; the set-up network then stays open for 10 minutes.

`secrets.h` is now optional. If you create one from `secrets.example.h`, its Wi-Fi details are used until you save different ones in the portal.

## The web portal

The player serves its own portal, so no separate server is needed:

- **Waiting**: cards the player read but doesn't know. Assign audio to one in two taps.
- **Cards**: every card and what it plays. "Add card" offers the card last tapped on the player, so nobody types IDs.
- **Audio**: upload MP3s (with a progress bar; large audiobooks are fine), rename, replace, delete, preview in the browser or play on the player's speaker.
- **Settings**: the player's name, Wi-Fi, where cards and audio come from, and device details.
- A now-playing bar with play/pause and volume.

Everything lives on the SD card under `/tapestry/`: `library.json` (files and card mappings), `audio/<id>.mp3`, and `cache/` for server audio. Settings (Wi-Fi, name, audio source) are kept in the ESP32's flash (NVS), so they survive an SD card swap.

The page itself is `web/index.html`, `web/style.css` and `web/app.js`, bundled and gzipped into `portal_assets.h` (about 12 KB with the logo and web manifest) so it ships inside the firmware and OTA updates carry it. It uses the Bedtime palette (Night Indigo, Saffron, Oat). The logo is the storybook symbol from `branding/logo/`, used for both the page header and the browser tab; to swap it, replace `web/logo.svg`. After editing anything in `web/`, run `python3 web/build.py` (or `--check` to see if the header is stale).

### Using a Tapestry server instead

For several players sharing one library, run the server in `server/` and choose "From a Tapestry server" under Settings with its address (e.g. `http://192.168.0.15:8120`). The player then looks cards up on the server and caches their audio on its SD card, checked by SHA-256, as before. Its own library stays on the SD card, untouched, for when you switch back.

### Finding players (mDNS)

Each player announces itself as `tapestry-xxxx.local` and as the service `_tapestry._tcp` on port 80, with TXT records `id` (MAC, lowercase hex), `name` (friendly name), `fw` (firmware version) and `path=/`. It also announces `_http._tcp`. `GET /api/info` returns `{"id","name","fw","host","ip","mode"}` so an app can confirm a typed-in address is a Tapestry player.

### API

The portal's JSON API is under `/api/v1/` and uses the same shapes as the server's: `files` (GET, POST multipart upload with `file` and `title`), `files/{id}` (PATCH title, DELETE), `files/{id}/content` (PUT multipart), `files/{id}/download`, `mappings` (GET), `mappings/{uid}` (PUT `{file_id,label}`, DELETE), `failed` (GET) and `failed/{uid}` (DELETE). Player-only extras: `status`, `player` (POST `{action: play_pause|volume_up|volume_down|volume|stop|play_file}`), `settings` (GET, PUT), `wifi/scan` and `restart`.

There is no password on the portal: like the server, anyone on your home network can use it.

## Wiring

| Part | Pins |
|---|---|
| PN532, card slot (I2C mode) | SDA GPIO8, SCL GPIO9, VCC 3.3 V |
| PN532, figure dock (I2C mode, optional) | SDA GPIO14, SCL GPIO47, VCC 3.3 V |
| MAX98357A | BCLK GPIO15, LRC GPIO16, DIN GPIO17, VIN 5 V, SD/EN to 3.3 V |
| microSD | CS GPIO4, SCK GPIO6, MOSI GPIO5, MISO GPIO7 (still to be confirmed; the other wiring seen was CS10/SCK12/MOSI11/MISO13) |

### Buttons

Six momentary push buttons. Each one goes between its GPIO and GND. The firmware turns on the internal pull-ups, so no resistors are needed. On the DevKitC-1, GPIO 1, 2 and 38-42 should be close together on one header, but check your board's pinout before soldering.

| Button | GPIO | What it does |
|---|---|---|
| Power | 2 | Hold 3 s: pauses, remembers the card's position and volume, and puts the board into deep sleep. Press to wake. |
| Play/pause | 42 | Pause and resume. If the track has finished and the card is still on, plays it again. Hold 5 s: opens the Wi-Fi set-up network for 10 minutes. |
| Skip back | 41 | Back 30 s |
| Skip forward | 40 | Forward 30 s (past the end stops the track) |
| Volume down | 39 | Down 5 %; hold to keep going |
| Volume up | 38 | Up 5 %, never above `MAX_VOLUME`; hold to keep going |

The pins avoid the NFC, amp and both SD wirings. They also avoid the S3's strapping pins (0, 3, 45, 46), USB (19, 20), the serial pins (43, 44), the flash and octal PSRAM (26-37) and the RGB LED (48). The power button has to stay on GPIO 0-21, because only those pins can wake the chip from deep sleep. GPIO 1, 18 and 21 are still free if you'd rather move a button (14 and 47 are now the figure reader's bus). The pin numbers are constants at the top of the sketch.

Settings near the top of the sketch: `START_VOLUME`, `MAX_VOLUME`, `VOLUME_STEP`, `SKIP_SECONDS`, `REWIND_SECONDS` and `POWER_HOLD_MS`.

## How it plays

- There are two readers: the card slot and the figure dock. A card and a figure work the same way; "card" below means either.
- Placing a card looks it up, downloads it to the SD card if it isn't cached, and plays it.
- Removing the card pauses. Putting the same card back resumes 2 s before where it stopped. A different card starts its own audio.
- **Both readers have a tag:** the one placed most recently plays. Lift it and the other one carries on where it stopped (set `FALLBACK_TO_OTHER_TAG` to `false` to pause instead). With tags on both at power-on, the card slot wins.
- The last four tags played remember where they stopped (`BOOKMARKS`), so swapping between a card and a figure resumes each one.
- The readers are polled one at a time, and each one's RF field is switched off after its poll, so the two never transmit at once. Tuning: `NFC_POLL_GAP_MS` (time between polls, readers alternate) and `NFC_REMOVE_MS` (how long a tag must be gone to count as lifted). Reader code is in `nfc_readers.h`.
- The player starts with whichever readers it finds, so the figure reader can be left unfitted.
- Audio runs on its own FreeRTOS task, so the NFC reader and the buttons keep working during playback.
- Skips and resumes work by byte offset, using the bitrate from the first MP3 frame header. That is exact for constant-bitrate files and approximate for VBR.

## Known limits

- Deep sleep stops the ESP32, but the PN532s and the amp stay powered from the board's rails. A battery build will need a switch or power circuit to cut them completely.
- The power button is the only thing that wakes the board; placing a card does not.
- Two readers closer than about 50 mm can read each other's tag or detune each other; see `HARDWARE.md`.

## Host test

`tests/nfc_arbitration_test.cpp` checks the two-reader rules on a computer, with fake readers. `bash esp/tests/run.sh` builds and runs it for both `FALLBACK_TO_OTHER_TAG` settings; CI runs the same script.
