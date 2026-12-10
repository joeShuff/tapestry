# Tapestry player: hardware

The player is three boards and a speaker: a Raspberry Pi, a PN532 NFC reader on I2C, and a MAX98357A I2S amplifier. This page lists the exact parts, how to wire them, and how to power them. `SETUP.md` covers the software side.

> Status: this is the reference build that the code and `SETUP.md` assume (`reader = "pn532"` over I2C, `dtoverlay=hifiberry-dac`). It has not yet been assembled and measured end to end, so treat the power figures as estimates until someone does.

## Parts list

| Qty | Part | Notes |
|---|---|---|
| 1 | **Raspberry Pi Zero 2 W** (or **Zero 2 WH**, headers pre-soldered) | Small enough for a toy-sized case, has Wi-Fi, and is the most power-efficient Pi that runs mpv comfortably. Any 40-pin Pi (3B+, 4, 5) works with the same wiring. |
| 1 | microSD card, 16 GB or more, A1 rated | Raspberry Pi OS Lite (64-bit), plus the audio cache. |
| 1 | **PN532 NFC module V3** (Elechouse design, red board, 2-way DIP switch) | Widely cloned and cheap. Adafruit's PN532 breakout also works; set its SEL jumpers to I2C instead of the DIP switch. |
| 1 | **Adafruit MAX98357A I2S Class-D mono amp** (product 3006) | Clones with the same pinout (Vin, GND, SD, GAIN, DIN, BCLK, LRC) are fine. |
| 1 | Speaker, **4 Ω, 3 W**, 40-50 mm | 4 Ω gives about 3 W from 5 V; an 8 Ω speaker also works at about half the power. |
| 1 | **Official Raspberry Pi 5.1 V 2.5 A micro-USB power supply** | Sized for peak load with headroom; see the power plan. |
| 1 | 470 µF, 10 V or higher, electrolytic capacitor | Optional. Across the amp's Vin and GND, it smooths the 5 V rail on loud bass and reduces pops. |
| 9 | Female-to-female jumper wires (or solid core wire to solder) | Solder for anything that will be handled by children. |
| 1 | 2x20 male header | Only if the Pi has no header (Zero 2 W without the H). The amp and PN532 come with their own headers to solder. |
| any | NTAG213/215/216 cards, stickers or figure tags (13.56 MHz) | Any ISO 14443A tag works; the player only reads the UID. |

## Pin map

Header pin numbers are physical positions (pin 1 is the square pad, next to the SD card end on a Zero).

| Module pin | Pi pin | Pi function | Wire colour in diagram |
|---|---|---|---|
| PN532 VCC | 1 | 3V3 | orange |
| PN532 SDA | 3 | GPIO2, I2C1 SDA | blue |
| PN532 SCL | 5 | GPIO3, I2C1 SCL | yellow |
| PN532 GND | 9 | GND | black |
| MAX98357A Vin | 2 | 5V | red |
| MAX98357A GND | 6 | GND | black |
| MAX98357A BCLK | 12 | GPIO18, PCM CLK | purple |
| MAX98357A LRC | 35 | GPIO19, PCM FS | green |
| MAX98357A DIN | 40 | GPIO21, PCM DOUT | cyan |
| MAX98357A GAIN, SD | none | | leave unconnected |
| PN532 IRQ, RSTO | none | | leave unconnected |

```
PN532 VCC  ->    3V3 ( 1) ( 2) 5V      <- amp Vin
PN532 SDA  ->  GPIO2 ( 3) ( 4) 5V
PN532 SCL  ->  GPIO3 ( 5) ( 6) GND     <- amp GND
               GPIO4 ( 7) ( 8) GPIO14
PN532 GND  ->    GND ( 9) (10) GPIO15
              GPIO17 (11) (12) GPIO18  <- amp BCLK
                      ...
amp LRC    -> GPIO19 (35) (36) GPIO16
              GPIO26 (37) (38) GPIO20
                 GND (39) (40) GPIO21  <- amp DIN
```

Every other pin is free for later additions such as buttons or a status LED.

## Wiring diagram

![Wiring diagram](docs/wiring.svg)

Notes on the wiring:

- **PN532 in I2C mode.** On the Elechouse V3 board set the DIP switch to **1 ON, 2 OFF** (SEL0 high, SEL1 low). Check the silkscreen table on your board, since clones occasionally differ. Then `i2cdetect -y 1` shows the reader at `0x24`.
- **PN532 on 3V3, not 5V.** The module works on either, but its I2C pull-ups go to its supply. On 3V3 the SDA and SCL lines can't exceed the Pi's 3.3 V logic. The reader draws up to about 150 mA with the RF field on, which the Pi's 3V3 rail supplies comfortably.
- **Slow I2C.** `SETUP.md` sets `dtparam=i2c_arm_baudrate=10000`. The PN532 stretches the I2C clock, which the Pi handles badly at full speed; the slow bus avoids read errors.
- **Amp on 5V.** The MAX98357A takes 2.5-5.5 V; 5 V gives the most volume. With GAIN unconnected the gain is 9 dB. With SD unconnected the board outputs the average of left and right, which is right for a mono speaker.
- **Amp overlay.** The MAX98357A needs no configuration over I2C; it just needs an I2S stream, which `dtoverlay=hifiberry-dac` provides on GPIO18, 19 and 21. The ALSA card then shows as `sndrpihifiberry`.
- **Keep wires short** (under 15 cm), especially BCLK, LRC and DIN.

## Power plan

### Budget

| Load | Typical | Peak | Notes |
|---|---|---|---|
| Pi Zero 2 W | 120-250 mA | about 600 mA | Peak is all four cores busy; downloading and decoding a story sits well below that. |
| PN532 (polling continuously) | about 100 mA | about 150 mA | The player polls every 0.25 s, so the RF field is on almost all the time. |
| MAX98357A + 4 Ω speaker | 50-150 mA | about 750 mA | Peak is full 3 W output; at bedside volume the average is low. |
| **Total at 5 V** | **about 0.3-0.5 A** | **about 1.5 A** | |

### Mains (the reference build)

Use the official 5.1 V 2.5 A micro-USB supply into the Zero's **PWR IN** port (the outer of the two micro-USB ports). That leaves about 1 A of headroom over the estimated peak. The extra 0.1 V covers the drop in the cable and the Pi's input protection.

The amp takes its 5 V from header pin 2, so the whole player is powered from one cable. Don't power the amp from a separate supply unless its ground is joined to the Pi's ground.

Signs the supply is too weak: a lightning-bolt warning or `Undervoltage detected` in `dmesg`, crackle or the Pi resetting on loud passages. Check with `vcgencmd get_throttled` (anything other than `throttled=0x0` means undervoltage has happened since boot). Fit the 470 µF capacitor, use a shorter or thicker USB cable, or lower `volume` in `config.toml`.

### Battery (later, for a portable player)

Not part of the reference build, but the budget sizes it:

- A single-cell 3.7 V lithium battery of **3000 mAh** stores about 11 Wh. At an average of about 2 W (0.4 A at 5 V) and about 85 % boost efficiency, that gives **roughly 4-5 hours** of playback.
- Use a charger and 5 V boost board that supports **load sharing** (it powers the player while charging) and can deliver at least **1.5 A** at 5 V. Boards rated at only 1 A will brown out at high volume; if you use one, cap `volume` in `config.toml`.
- A USB power bank is the simplest stand-in for testing, but many switch off at low current draw and most cannot charge while powering a load.
- On battery, an SD card can be corrupted if the voltage collapses mid-write. Before shipping a battery build, add a low-battery signal from the charger board to a spare GPIO so the player can shut down cleanly.

## Case and antenna placement

- The PN532 reads through about 3-5 mm of plastic or wood. Mount it flat under the spot where cards go, antenna (the copper loop) facing up.
- Keep the speaker magnet, the Pi and any metal at least 2-3 cm from the antenna loop: metal detunes it and shortens the range.
- Leave a vent for the Pi; the Zero 2 W gets warm under load but needs no heatsink in normal use.
