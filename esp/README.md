# Tapestry ESP32-S3 player

Arduino firmware for an ESP32-S3 DevKitC-1 (N16R8) with a PN532 NFC reader, a MAX98357A amp and a microSD card.

## First-time setup

1. Copy `secrets.example.h` to `secrets.h` in this folder and put your Wi-Fi name and password in it. Git ignores `secrets.h`.
2. Set `SERVER_BASE_URL` at the top of the sketch.
3. Libraries: ArduinoJson, Adafruit PN532 (with Adafruit BusIO) and ESP8266Audio. Board: ESP32S3 Dev Module, ESP32 Arduino core 3.x.

## Wiring

| Part | Pins |
|---|---|
| PN532 (I2C mode) | SDA GPIO8, SCL GPIO9, VCC 3.3 V |
| MAX98357A | BCLK GPIO15, LRC GPIO16, DIN GPIO17, VIN 5 V, SD/EN to 3.3 V |
| microSD | CS GPIO4, SCK GPIO6, MOSI GPIO5, MISO GPIO7 (still to be confirmed; the other wiring seen was CS10/SCK12/MOSI11/MISO13) |

### Buttons

Six momentary push buttons. Each one goes between its GPIO and GND. The firmware turns on the internal pull-ups, so no resistors are needed. On the DevKitC-1, GPIO 1, 2 and 38-42 should be close together on one header, but check your board's pinout before soldering.

| Button | GPIO | What it does |
|---|---|---|
| Power | 2 | Hold 3 s: pauses, remembers the card's position and volume, and puts the board into deep sleep. Press to wake. |
| Play/pause | 42 | Pause and resume. If the track has finished and the card is still on, plays it again. |
| Skip back | 41 | Back 30 s |
| Skip forward | 40 | Forward 30 s (past the end stops the track) |
| Volume down | 39 | Down 5 %; hold to keep going |
| Volume up | 38 | Up 5 %, never above `MAX_VOLUME`; hold to keep going |

The pins avoid the NFC, amp and both SD wirings. They also avoid the S3's strapping pins (0, 3, 45, 46), USB (19, 20), the serial pins (43, 44), the flash and octal PSRAM (26-37) and the RGB LED (48). The power button has to stay on GPIO 0-21, because only those pins can wake the chip from deep sleep. GPIO 1, 14, 18, 21 and 47 are still free if you'd rather move a button. The pin numbers are constants at the top of the sketch.

Settings near the top of the sketch: `START_VOLUME`, `MAX_VOLUME`, `VOLUME_STEP`, `SKIP_SECONDS`, `REWIND_SECONDS` and `POWER_HOLD_MS`.

## How it plays

- Placing a card looks it up, downloads it to the SD card if it isn't cached, and plays it.
- Removing the card pauses. Putting the same card back resumes 2 s before where it stopped. A different card starts its own audio.
- Audio runs on its own FreeRTOS task, so the NFC reader and the buttons keep working during playback.
- Skips and resumes work by byte offset, using the bitrate from the first MP3 frame header. That is exact for constant-bitrate files and approximate for VBR.

## Known limits

- Deep sleep stops the ESP32, but the PN532 and the amp stay powered from the board's rails. A battery build will need a switch or power circuit to cut them completely.
- The power button is the only thing that wakes the board; placing a card does not.
