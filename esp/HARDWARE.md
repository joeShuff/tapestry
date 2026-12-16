# Tapestry player: ESP32-S3 hardware

The player is an ESP32-S3 dev board, two PN532 NFC readers on I2C (one beside the card slot, one under the figure dock), a MAX98357A I2S amplifier with a speaker, and a microSD card for the audio cache. This page lists the parts, how to wire them, and how to power them. The pins match the configuration block at the top of `tapestry_tests.ino`.

> Status: the card-slot PN532, the amp and the speaker are wired and tested this way. The figure reader on the second I2C bus is new and not yet tested on hardware. The microSD pins are the ones the sketch uses now; earlier notes recorded a different set (see [microSD](#microsd-pins-to-confirm)), so check your board against the table before relying on it. The power figures are estimates from the parts' specs and haven't been measured.

## Parts list

| Qty | Part | Notes |
|---|---|---|
| 1 | **ESP32-S3-DevKitC-1 N16R8** or a compatible clone | 16 MB flash, 8 MB octal PSRAM. Clones usually keep the same pins, but check the silkscreen. |
| 2 | **PN532 NFC module V3** (Elechouse design, red board, 2-way DIP switch) | One for the card slot, one for the figure dock. The figure reader is optional: the firmware runs with whichever readers it finds. Adafruit's PN532 breakout also works (set its SEL jumpers to I2C). |
| 1 | **Adafruit MAX98357A I2S Class-D mono amp** (product 3006) or a clone with the same pinout | |
| 1 | Speaker, **4 Ω, 3 W**, 40-50 mm | An 8 Ω speaker also works at about half the power. |
| 1 | **microSD module, SPI** | Either a 3.3 V-only module or the common one with an onboard regulator. See the notes for how to power each kind. |
| 1 | microSD card, 4-32 GB, formatted FAT32 | The Arduino `SD` library needs FAT16 or FAT32, so cards over 32 GB need reformatting. |
| 1 | **5 V 2 A USB-C power supply** | See the power plan. A computer's USB port is fine for flashing but may brown out at volume. |
| 1 | 470 µF, 10 V or higher, electrolytic capacitor | Across the amp's Vin and GND. Recommended, see [crackling](#crackling-and-brownouts). |
| ~20 | Jumper wires, or solid-core wire to solder | Solder for anything that will be handled by children. |
| any | NTAG213/215/216 cards, stickers or figure tags (13.56 MHz) | Any ISO 14443A tag works; the player only reads the UID. |

## Pin map

| Module pin | ESP32-S3 pin | Firmware constant |
|---|---|---|
| Card PN532 VCC | 3V3 | |
| Card PN532 SDA | GPIO8 | `PN532_SDA` (bus `Wire`) |
| Card PN532 SCL | GPIO9 | `PN532_SCL` |
| Card PN532 GND | GND | |
| Figure PN532 VCC | 3V3 | |
| Figure PN532 SDA | GPIO14 | `PN532_FIGURE_SDA` (bus `Wire1`) |
| Figure PN532 SCL | GPIO47 | `PN532_FIGURE_SCL` |
| Figure PN532 GND | GND | |
| PN532 IRQ, RSTO (both) | not connected | the sketch polls (see `nfc_readers.h`) |
| MAX98357A Vin | 5V | |
| MAX98357A GND | GND | |
| MAX98357A BCLK | GPIO15 | `I2S_BCLK` |
| MAX98357A LRC | GPIO16 | `I2S_LRC` |
| MAX98357A DIN | GPIO17 | `I2S_DOUT` |
| MAX98357A GAIN | not connected | 9 dB gain |
| MAX98357A SD | not connected (see note) | |
| microSD CS | GPIO4 | `SD_CS` |
| microSD SCK | GPIO6 | `SD_SCK` |
| microSD MOSI | GPIO5 | `SD_MOSI` |
| microSD MISO | GPIO7 | `SD_MISO` |
| microSD VCC | 3V3 or 5V, by module | |
| microSD GND | GND | |
| Speaker | MAX98357A OUT+ and OUT− | never to GND |

All the GPIOs used are on the DevKitC-1's left header (J1), along with 3V3 and 5V, except GPIO47 for the figure reader, which is on the right header (J3, pin 17). GND is at the bottom of either header.

Pins to avoid if you add buttons or LEDs later: GPIO35-37 (used by the octal PSRAM on N16R8 boards), GPIO19-20 (native USB), GPIO43-44 (serial console), and the strapping pins GPIO0, 3, 45 and 46.

## Wiring diagram

![Wiring diagram](docs/wiring.svg)

### Notes

- **Why two I2C buses.** Every PN532 has the same fixed I2C address (0x24), so two can't share a bus. The ESP32-S3 has two I2C controllers: the card reader uses the first (`Wire`, GPIO 8/9) and the figure reader the second (`Wire1`, GPIO 14/47). Both modules are set up and wired the same way.
- **PN532 in I2C mode.** On the Elechouse V3 board set the DIP switch to **1 ON, 2 OFF**. Check the silkscreen table, since clones occasionally differ.
- **PN532 on 3V3, not 5V.** The module works on either, but its I2C pull-ups go to its supply, and the ESP32-S3's pins are not 5 V tolerant. It draws up to about 150 mA with the RF field on. With two readers, the DevKit's 3.3 V regulator is close to its limit at peaks; the carrier board gives the readers their own 3.3 V regulator.
- **Amp SD pin.** Left unconnected, the Adafruit board's 1 MΩ pull-up gives the **average of left and right**, which is right for a mono speaker. Tying SD to 3.3 V, as earlier notes describe, selects the **left channel only**. That's fine for mono files, but a stereo file loses its right channel. Tie SD to GND only if you want to mute the amp.
- **Speaker across OUT+ and OUT−.** The MAX98357A is a bridge-tied output: neither terminal is ground.
- **microSD power.** A 3.3 V-only module (no regulator, often marked 3V3) goes on **3V3**. The common blue module with an AMS1117 regulator and a 74LVC125 level shifter needs **5V**; it won't work reliably on 3V3. Either way, its signal pins are safe for the ESP32-S3.
- **Keep wires short**, under 15 cm, especially the I2S and SPI lines. Run each signal next to a ground wire if you can.

### microSD pins to confirm

The sketch now uses CS 4, SCK 6, MOSI 5, MISO 7, with a comment to change them if your wiring differs. Earlier notes recorded CS 10, SCK 12, MOSI 11, MISO 13 (the ESP32-S3's default FSPI pins). Both sets are valid on this board. Whichever is wired, the constants in the sketch must match it. If `SD card initialisation failed!` appears at boot, check this first.

## Power plan

### Budget

| Load | Typical | Peak | Notes |
|---|---|---|---|
| ESP32-S3 with Wi-Fi | 100-150 mA | about 350 mA | `WiFi.setSleep(false)` keeps the radio on, so it sits near the top of the typical range. Peaks are Wi-Fi transmit bursts during downloads. |
| 2 × PN532 | roughly 50-100 mA together (estimate) | about 150 mA | Polled one at a time, and each reader's RF field is switched off straight after its poll, so only one field is ever on, and only for a few ms per poll. The typical figure is mostly the two modules' idle draw. |
| microSD | 20-50 mA | about 100 mA | Writes during download. |
| MAX98357A + 4 Ω speaker | 20-100 mA | about 750 mA | The peak is full 3 W output. With `AUDIO_VOLUME = 0.20` it will rarely go past about 100 mA. |
| **Total at 5 V** | **about 0.25-0.4 A** | **about 1.3 A** | The second reader barely changes the peak, because the two fields are never on together. |

### Mains (USB)

Power the board from a **5 V, 2 A or larger USB-C supply** into either USB-C port. The amp takes its 5 V from the board's 5V pin, and the PN532 and the microSD (if it's a 3.3 V module) take theirs from the board's 3.3 V regulator. One cable powers everything, and all grounds are common through the board.

A computer's USB port gives 500-900 mA. That's enough to flash the board and test the reader, but loud playback during a Wi-Fi download can pull the 5 V rail down.

Don't power the amp from a second supply unless its ground is joined to the board's GND.

### Crackling and brownouts

The tone test crackled. Supply noise is a likely cause and the cheapest to rule out. Try these one at a time:

1. Fit the **470 µF capacitor** across the amp's Vin and GND, as close to the amp as possible.
2. Power from a 5 V 2 A wall supply instead of a computer port, with a short cable.
3. Shorten the BCLK, LRC and DIN wires and give each a ground return nearby.
4. Turn `AUDIO_VOLUME` down. If the crackle goes away at low volume, it points to power. If it stays, it points to the I2S signal or the audio data.

A brownout shows up as the board resetting with `rst:0xf (BROWNOUT_RST)` on the serial console.

### Battery (later, for a portable player)

Not part of the current build, but the budget sizes it:

- A single-cell 3.7 V lithium battery of **2000 mAh** stores about 7.4 Wh. At an average of about 1.5 W (0.3 A at 5 V) and about 85 % boost efficiency, that's **roughly 4 hours** of playback.
- Use a charger and 5 V boost board that supports **load sharing** (it powers the player while charging) and can deliver at least **1.5 A**.
- The readers are the biggest load while idle. For a battery build, raise `NFC_POLL_GAP_MS` from 100 to 300-500 ms (a placed tag then takes up to about a second to start), and add the PN532's PowerDown command between polls; that needs testing on real hardware first. The carrier's NFC power switch (Q2, GPIO 21) cuts both readers in deep sleep.
- The ESP32-S3 is better suited to battery than a Pi: it can deep-sleep between uses and doesn't corrupt its own storage on a hard power-off. The SD card still can, if power is cut mid-download. The sketch already writes to a temporary file and moves it into place after the SHA-256 check, which limits the damage to the file being downloaded.

## Case and antenna placement

- The PN532 reads through about 3-5 mm of plastic or wood. Mount each reader with its copper antenna loop flat against the inside wall right next to its tag: the card reader upright against the card slot's sleeve, the figure reader flat under the dock.
- Keep the two readers' antennas **at least 50 mm apart and not facing each other** (the wedge case puts them about 50 mm apart, at right angles). Closer than that, the idle loop detunes the active one, and a reader can pick up the other spot's tag. Polling in turn stops the two fields clashing, but not that.
- Keep the speaker magnet, the ESP32 and any metal at least 2-3 cm from the antenna loop. Metal detunes it and shortens the range.
- Keep the ESP32's PCB antenna (the end without a shield can) clear of metal and the speaker too, or Wi-Fi signal drops.
