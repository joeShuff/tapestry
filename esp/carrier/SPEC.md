# Tapestry carrier board: spec (rev A)

A two-layer PCB that the existing modules plug into. It replaces the breadboard and jumper wires, adds proper power input and decoupling (aimed at the audio crackle), and gives the buttons, speaker and NFC reader fixed connectors. It is not a fully integrated board: the ESP32-S3 dev board and the MAX98357A amp stay as plug-in modules, so either can be swapped.

> Status: ready for schematic and layout. Remaining questions are listed under [Decisions and open questions](#decisions-and-open-questions). Dimensions of third-party modules must be measured on the actual boards before layout, because clones differ.

## Goals

1. One USB-C cable powers everything, with the amp fed straight from the input and properly decoupled.
2. No loose wires except the speaker and (optionally) the NFC reader lead and panel buttons.
3. NFC cards read reliably through the top of a case.
4. Cheap to order from JLCPCB in small quantities, with SMD parts assembled by JLCPCB and through-hole parts soldered by hand.
5. Room left for a battery and charger later without a new board.

## What goes on the board

| Ref | Part | How it attaches | Notes |
|---|---|---|---|
| U1 | ESP32-S3-DevKitC-1 N16R8 clone (the one in use is sold as "AYWHP ESP32 DevC-1-N16R8 S3", dual USB-C) | 2 × 1×22 female headers, 2.54 mm | See [DevKit footprint](#u1-esp32-s3-devkitc-1). |
| U2 | MAX98357A breakout (Adafruit 3006 or clone) | 1×7 female header, 2.54 mm | Speaker wires to the amp's own terminal. |
| J4 | PN532 NFC module V3, card slot reader | 4-pin JST-PH lead | Reader mounts beside the card slot. See [NFC placement](#nfc-placement). |
| J6 | PN532 NFC module V3, figure reader | 4-pin JST-PH lead, on its own I2C bus | Reader mounts under the figure spot. The firmware supports it, and runs without it if it's left unfitted. |
| J5 | microSD | Push-push microSD socket soldered to the carrier | Replaces the breakout; 3.3 V only. |
| J1 | USB-C receptacle | SMD, power only | 5 V in. |
| SW1-SW6 | Buttons | On-board tactile switches | A later board moves them into the case. |
| J2 | Speaker | 2-pin JST-PH, wired to the amp terminal | Lets the speaker unplug, see [Speaker](#speaker). |
| J3 | Power path header | 1×7, 2.54 mm, with solder jumper JP1 | For a future battery/charger module: power path, I2C for its fuel gauge, charge status. See [Battery](#battery-future-not-in-rev-a). |

## Pin map (matches the firmware)

The carrier hard-wires the pins the firmware uses (the figure reader's GPIO 14/47 are `PN532_FIGURE_SDA`/`PN532_FIGURE_SCL` in the sketch). The microSD uses CS 4, SCK 6, MOSI 5, MISO 7. Those are the pins the sketch uses, and they're confirmed as the ones wired and working on the breadboard. They're four adjacent pins on the DevKit's J1 header, which makes routing short.

| Function | GPIO | DevKit header pin | Carrier net |
|---|---|---|---|
| microSD CS | 4 | J1-4 | SD_CS |
| microSD MOSI | 5 | J1-5 | SD_MOSI |
| microSD SCK | 6 | J1-6 | SD_SCK |
| microSD MISO | 7 | J1-7 | SD_MISO |
| I2S BCLK | 15 | J1-8 | I2S_BCLK |
| I2S LRC | 16 | J1-9 | I2S_LRC |
| I2S DIN | 17 | J1-10 | I2S_DIN |
| Amp mute (new, optional) | 18 | J1-11 | AMP_MUTE |
| NFC 1 (card) SDA | 8 | J1-12 | I2C_SDA |
| NFC 1 (card) SCL | 9 | J1-15 | I2C_SCL |
| NFC 2 (figure) SDA | 14 | J1-20 | I2C2_SDA |
| NFC 2 (figure) SCL | 47 | J3-17 | I2C2_SCL |
| 3V3 out | | J1-1, J1-2 | +3V3 |
| 5V in | | J1-21 | +5V_DEV |
| GND | | J1-22, J3-1, J3-21, J3-22 | GND |
| Button power | 2 | J3-5 | BTN_PWR |
| Button play/pause | 42 | J3-6 | BTN_PLAY |
| Button back | 41 | J3-7 | BTN_BACK |
| Button forward | 40 | J3-8 | BTN_FWD |
| Button vol − | 39 | J3-9 | BTN_VOLDN |
| Button vol + | 38 | J3-10 | BTN_VOLUP |
| SD card detect (optional) | 1 | J3-4 | SD_DET |
| NFC power switch (future) | 21 | J3-18 | NFC_PWR_EN |

**Two NFC readers.** The final player has a card slot and a spot for a figure, each with its own PN532. Every PN532 has the same fixed I2C address (0x24), so the two can't share a bus. The ESP32-S3 has two I2C controllers, so the second reader gets its own bus on GPIO 14 and 47 (`Wire1` in Arduino, passed to a second `Adafruit_PN532`). Both readers use I2C mode, so they're wired the same way. The firmware (`esp/nfc_readers.h`) polls them one at a time and switches each reader's RF field off by command straight after its poll, so the two fields are never on together. When both have a tag, the one placed most recently plays; lifting it hands back to the other.

Header pin numbers are from Espressif's DevKitC-1 v1.1 user guide. Check a clone's silkscreen against this before ordering.

That uses every free general-purpose pin. GPIO 1 (SD card detect) and 21 (NFC power) are optional, so they're the ones to take back if something else needs a pin.

## Power

### Input

- **J1, USB-C receptacle, power only.** 5.1 kΩ from CC1 to GND and a separate 5.1 kΩ from CC2 to GND, so USB-C-to-C chargers supply 5 V. (One shared resistor does not work.) A 16-pin receptacle such as HRO TYPE-C-31-M-12 is the usual JLCPCB choice; a 6-pin power-only receptacle is fine too.
- **F1, PTC fuse**, 1812, about 2 A hold.
- **D1, TVS diode**, SMAJ5.0A (or similar 5 V unidirectional) from VBUS to GND, after the fuse.
- **JP1, power path jumper** (closed by default): joins USB 5 V (`VBUS_F`) to the system rail (`+5V_SYS`). J3 brings out `VBUS_F`, `+5V_SYS` and GND, so a battery/charger board can sit between them later with JP1 cut.
- **J3 pinout (1×7, 2.54 mm):** 1 `VBUS_F`, 2 `+5V_SYS`, 3 GND, 4 `+3V3`, 5 `I2C_SDA`, 6 `I2C_SCL`, 7 `BAT_STAT`. Pins 4-6 let a battery board put a MAX17048 fuel gauge (I2C address 0x36) on the card reader's bus; the PN532 is at 0x24, so they don't clash and no GPIO is used. `BAT_STAT` is the charger's open-drain charge or power-good output: solder jumper JP4 connects it to GPIO 1 in place of the SD card-detect (JP4 open, SD detect on GPIO 1, by default). 10 kΩ pull-up to 3V3 on `BAT_STAT`.

### Rails

```
USB-C ─ F1 ─┬─ D1 (TVS)
            │
          VBUS_F ── JP1 ──┬── +5V_SYS ──┬────────────── Amp Vin (U2)      wide trace, own branch
                          │             │
                          │             └── D2 (Schottky) ── +5V_DEV ── DevKit 5V pin (U1)
                          │
                       C1 bulk + C2

3.3 V LDO ── +3V3 ── PN532 ×2 (J4, J6), microSD (J5)
```

- **The amp gets its own branch** straight from the input, not through the DevKit, and the ESP32's Wi-Fi bursts don't share a thin trace with it.
- **D2, Schottky diode** (SS34 or similar, 3 A) from `+5V_SYS` to the DevKit's 5V pin. It stops the carrier's supply from back-feeding a computer when the DevKit's own USB port is also plugged in for flashing. The DevKit then sees about 4.6 V, which its LDO handles. Side effect: when only the DevKit's USB port is plugged in, the amp has no power. That's fine for flashing; play audio with the carrier's USB-C plugged in.
- **3.3 V for the readers and SD card.** With two readers the 3.3 V load is about 350 mA (ESP32 peak) + 2 × 150 mA (PN532s) + 100 mA (SD), which is too much for the DevKit's own regulator. So a separate 3.3 V LDO (U3, about 1 A, e.g. AMS1117-3.3 in SOT-223, or AP2114H-3.3) runs from `+5V_SYS` and powers the PN532s and the SD card. The DevKit's regulator then powers only the ESP32. Solder jumper JP2 can feed those parts from the DevKit's 3V3 instead, which is enough with only one reader fitted. Both rails share GND, and the SD signals are 3.3 V on each side.

### Decoupling and bulk capacitance (the crackle fix)

| Ref | Value | Where | Why |
|---|---|---|---|
| C1 | 100 µF, 10 V, low-ESR (polymer or electrolytic) | At the USB-C input, after the fuse | Holds the rail up through cable resistance |
| C2 | 10 µF X5R 0805 + 100 nF 0402 | Same | High-frequency path |
| C3 | 470 µF, 10 V electrolytic, through-hole or SMD can | Within 5 mm of the amp header's Vin pin | The amp pulls current in bursts at audio rate; this is the capacitor from the breadboard notes, now in the right place |
| C4 | 10 µF X5R + 100 nF | Directly at the amp header Vin/GND pins | |
| C5 | 22 µF + 100 nF | At the DevKit 5V pin | |
| C6, C8 | 10 µF + 100 nF each | At each PN532 connector (J4, J6), 3V3 to GND | PN532 RF field switches on and off while polling |
| C9 | 10 µF in, 22 µF out + 100 nF | At U3 | LDO stability |
| C7 | 10 µF + 100 nF | At the microSD socket | SD write bursts |
| FB1 | Ferrite bead, 600 Ω @ 100 MHz, ≥ 2 A, 0805 | In series in the DevKit branch (before D2) | Keeps Wi-Fi noise off the amp branch. Footprint shared with a 0 Ω link so it can be swapped. |

Layout rules that matter as much as the parts:

- **Solid ground pour on the bottom layer**, unbroken under the amp, the I2S traces and the SD traces. Stitch top-layer ground pours to it with vias every 5-10 mm.
- **5V to the amp and its ground return: at least 1.0 mm wide**, the shortest possible run from C1 to C3/C4.
- **I2S lines (BCLK, LRC, DIN)**: route together, over unbroken ground, as short as possible. 33 Ω series resistors (R1-R3, 0402) near the DevKit header damp ringing; they can be 0 Ω if not needed.
- Keep the I2S lines away from the USB-C input and the speaker leads.

### Amp mute (fitted by default)

- Q1, a 2N7002 N-MOSFET, pulls the amp's SD pin to GND when its gate is high. Gate goes to GPIO 18 through 100 Ω, with a 100 kΩ pull-**up** to 3V3 so the amp is **muted by default**: during boot, during deep sleep, and whenever the firmware hasn't started audio. The firmware drives GPIO 18 low to unmute.
- With Q1 off, the amp's SD pin is left at its module default (average of L+R on the Adafruit board), so nothing else changes.
- Benefit: no pop at power-up or wake, and the amp draws 0.6 µA in shutdown instead of 2.75 mA idle, which matters on battery. Needs a few lines of firmware (drive GPIO 18 low before starting I2S). Q1 is fitted by default; leave it unfitted only to keep the breadboard behaviour while the firmware catches up.

### Amp gain

A 3-way solder jumper JP3 on the amp's GAIN pin: open = 9 dB (current), to GND = 12 dB, to GND through a 100 kΩ resistor (R4) = 15 dB. (Tying GAIN to Vin gives 6 dB, not 15 dB, so it isn't offered.)

Start at 9 dB. The firmware's limiter keeps samples under -1 dBFS, so the gain only sets how close full volume gets to the amp's clipping point at 5 V. Move to 12 dB only if full volume is audibly short of clipping on the bench.

## Module footprints

### U1: ESP32-S3-DevKitC-1

- Two `PinSocket_1x22_P2.54mm_Vertical` footprints.
- **Row spacing.** Espressif's drawing for the genuine DevKitC-1 v1.1 gives a 25.4 mm wide board, with the rows 1.27 mm in from each long edge, so **22.86 mm (0.9 in) centre to centre**. There is no published drawing for the AYWHP clone. Clones with two USB-C ports are often wider, and at least one user reports **25.4 mm (1.0 in)** on a board sold as a DevKitC-1. So the footprint covers both:
  - Make a custom KiCad footprint with the J1-side row fixed and **two parallel rows of holes on the J3 side**, at 22.86 mm and 25.4 mm. Wire each pair of holes together. Solder the 1×22 socket into whichever row fits the board.
  - Before ordering, put the DevKit on a breadboard or measure with calipers to confirm which row it is, and that the clone's pin order matches the table above. The silkscreen on most clones follows Espressif's order.
  - If it's 22.86 mm, the extra row is harmless. If the board is wider than 28 mm, check that nothing tall sits beside the J3 row.
- **USB ports at a board edge** so the DevKit can still be flashed in the case.
- **Antenna end:** the ESP32-S3 module's PCB antenna is at the end opposite the USB ports. Either let it overhang the carrier, or keep a copper keep-out (both layers, no pour, no traces) under the antenna and 5 mm beyond it. Nothing tall or metal within 15 mm of it.
- The BOOT and RST buttons stay on the DevKit and stay reachable.

### U2: MAX98357A

- One `PinSocket_1x7_P2.54mm_Vertical`. Adafruit order: LRC, BCLK, DIN, GAIN, SD, GND, Vin. **Clones reorder this**; check the actual board.
- Place it close to the DevKit's J1 pins 8-10, with C3/C4 between it and the input.

### J5: microSD socket

- Push-push microSD socket (Hirose DM3 or a JLCPCB basic/extended part with a KiCad footprint), at a board edge so the card can be swapped without opening the case.
- 3.3 V only, no level shifter needed. The breadboard's SD breakout is on 5 V, which is right for that kind of module: it has its own 3.3 V regulator and a level shifter. The carrier's socket has neither, so it goes on the 3.3 V rail, never 5 V. 10 kΩ pull-ups on CS, MOSI, MISO, and DAT1/DAT2 (unused in SPI mode).
- Card-detect switch to GPIO 1 with a 10 kΩ pull-up (optional; firmware ignores it today).

### J4 and J6: PN532 readers

- Elechouse V3 header for I2C: GND, VCC, SDA, SCL (check the silkscreen; order differs by clone). DIP switch set to I2C (1 ON, 2 OFF).
- 4.7 kΩ I2C pull-ups to 3V3 as do-not-fit footprints (the module has its own).
- J4 and J6 are identical footprints with the same pin order; only the I2C bus differs. Silkscreen them `NFC CARD` and `NFC FIGURE`.
- Optional future P-MOSFET high-side switch (Q2, e.g. AO3401) on the readers' 3V3, gate on GPIO 21, so a battery build can turn both readers off in deep sleep. One switch covers both readers. Bridged by default with a solder jumper. Fit it for battery builds: two readers left powered draw tens of mA in sleep.
- Route each reader's SDA/SCL pair together with a ground, and keep the two buses apart from each other and from the I2S lines. The JST leads to the readers should be as short as the case allows (under 15 cm).

### Buttons

- Six 12 mm tactile switches (THT, with key caps) along one edge, spaced 15-20 mm apart: vol −, back, play/pause, forward, vol +, with power set apart from the rest so it isn't hit by accident.
- Rev A keeps the buttons on the carrier. A later revision will move them to a separate button board that sits in the case. To make that easy, also place a do-not-fit 7-pin JST-PH footprint (6 buttons + GND) wired in parallel with the switches.
- No resistors needed (firmware uses the internal pull-ups). Optional 100 nF from each button net to GND, do-not-fit by default.

### Speaker

The MAX98357A's speaker outputs are on the module's own terminal, not its 7-pin header, so the carrier can't route them. The speaker wires go to the amp terminal. J2 (2-pin JST-PH) on the carrier is optional: a short pigtail from the amp terminal to J2 lets the speaker unplug.

The amp is not the limit on loudness or clarity; the speaker, its box and the grille are. At 5 V the MAX98357A gives 2.5 W into 4 Ω at 1 % THD, which with the driver below is about 84 dB at 1 m (estimate). Mounted in the case, not on the board:

- **Driver:** a 4 Ω full-range driver of about 50 mm. Recommended: Tectonic TEBM35C10-4 (51.8 mm across, 42.9 mm cut-out, 24.9 mm deep, 83 dB at 2.83 V / 1 m, Fs 145 Hz, Xmax 2.5 mm, 10 W). It fits the wedge's sloped face with the buttons above it. A generic 40 mm "4 Ω 3 W" speaker works for bring-up but is usually less sensitive and peakier.
- **Sealed back box:** about 0.3-0.45 L, printed, closed behind the driver, loosely filled with polyester wadding, cable hole sealed. Without it the case leaks through the card slot and ports, which thins the sound and rattles the boards.
- **Gasket and grille:** foam gasket between the driver frame and the front wall. Grille with at least 35 % open area over the cone, 2-3 mm holes, the wall thinned to 1.2-1.6 mm there. Narrow slots in a 2.4 mm wall sound muffled.
- **Mono:** one driver. Stereo isn't worth it in an 88 mm-wide case.
- **Firmware:** a 150 Hz high-pass, a compressor and a -1 dBFS limiter before I2S. They protect the small driver and make speech louder without clipping.

## NFC placement

Each PN532's antenna loop has to sit flat right next to where its tag goes: one beside the card slot, one just under the figure spot. Keep copper, metal and the speaker magnet away from both. Keep the two antennas **at least 50 mm apart** (more is better) and not facing each other, so one reader doesn't detune the other or read the other's tag. Two ways to mount them:

1. **PN532 on a lead (chosen for rev A).** Each PN532 mounts to the case with standoffs or double-sided tape, beside the card slot or under the figure spot, connected to J4 or J6 by a short 4-wire JST-PH lead. The carrier can sit anywhere in the case. Reads through 3-5 mm of plastic or wood.
2. **PN532 plugged straight onto the carrier** (not used). Only works if the carrier sits right under the top of the case. Then the carrier needs a **cut-out or copper keep-out under the whole antenna area** (no ground pour; a big copper plane under the loop detunes it), and the speaker at least 30 mm away.

Either way: keep the speaker magnet and the ESP32 at least 20-30 mm from the antenna, and no metal case top.

## Board outline

- **Target: about 90 × 60 mm, 2 layers, 1.6 mm FR-4**, rectangular with 2 mm corner radius. No enclosure yet, so the case will be designed around the board.
- **Mounting holes:** 4 × M3 (3.2 mm plated hole, 6.5 mm keep-out pad), 4 mm in from each corner. Add a fifth near the centre if the board flexes when buttons are pressed.
- Rough placement (top view, USB-C and microSD on edges that face the outside of the case):

```
 ┌──────────────────────────────────────────────────────────────┐
 │ (o)                                                      (o) │
 │  [USB-C J1]  F1 D1 C1  ──5V──►  [C3 470µF] [U2 amp 1x7]  J2  │
 │                                                              │
 │  ┌─ DevKit U1 (USB end) ─────────────────────── antenna ─┐ ⇢ │  ← overhang or keep-out
 │  │  J1 header row (all module signals)                   │   │
 │  │  J3 header row (all button signals)                   │   │
 │  └───────────────────────────────────────────────────────┘   │
 │  [microSD J5]  [J4 NFC card] [J6 NFC figure] [U3] [J3/JP1]   │
 │ (o) [vol-] [back] [play] [fwd] [vol+]              [power]   (o) │
 └──────────────────────────────────────────────────────────────┘
```

This is a starting point for placement, not a layout.

## Battery (future, not in rev A)

Rev A is USB-powered only. The board is ready for a battery without a respin.

**Cell.** A single-cell (1S) Li-ion pack. Recommended: 1S2P 18650 (about 6000 mAh, 21.6 Wh, about 37 × 65 × 19 mm), ready-made with a protection board, a 10 kΩ NTC and a keyed JST-PH lead. A 1S1P pack (about 3000 mAh) is the smaller option. The pack lies across the case under the carrier, so the case standoffs rise from 5 mm to about 23 mm.

**Step 1: rev A plus an add-on module on J3.**

- Cut JP1 and connect a charger/boost module to J3: `VBUS_F` in, `+5V_SYS` out.
- The module must share load (powers the player while charging, with no dropout on plug or unplug), give at least 1.5 A continuous and 2 A peak at 5 V, charge at about 1 A, and use the pack's NTC. Adafruit PowerBoost 1000C is one example (1 A rated, about 2.5 A peak limit): use it with the amp's peak level capped on battery. Avoid TP4056-plus-boost boards (no real load sharing) and IP5306 boards (they switch off at light load).
- Put a MAX17048 fuel gauge on the module, on J3's I2C pins, and the charger's status on `BAT_STAT` (JP4 to GPIO 1).
- Fit Q1 (amp mute) and Q2 (NFC power switch) so deep sleep actually saves power.
- Limitation: the DevKit's power LED, USB-serial chip and regulator draw several mA even in deep sleep, so standby lasts weeks, not months. Fine for testing.

**Step 2: rev B, charger on the board** (a larger design change, not in rev A):

```
USB-C ─ F1/TVS ─ BQ24074 power-path charger (1.5 A in, 4.4 V out on USB, NTC) ─┬─ VSYS 3.0-4.4 V
                       │                                                       ├─ TPS61022 boost ─ 5 V ─ amp (enabled with audio)
                 1S Li-ion pack                                                ├─ 3.3 V buck-boost (e.g. TPS63802) ─ ESP32-S3, PN532 ×2, microSD
                                                                               └─ MAX17048 fuel gauge (I2C 0x36)
```

- Solder down an ESP32-S3-WROOM-1 N16R8 module instead of the DevKit, with a USB-C data port for flashing, so standby current drops to tens of µA.
- Run the amp from the 5 V boost, not straight from the cell: from the cell it gives about 1.4 W at 3.7 V and gets quieter as the battery drains. If more volume is wanted, TI's TAS2563 (6.1 W into 4 Ω from 3.6 V, built-in boost, I2C setup) is the upgrade path, but its stock was thin at the time of writing.

**Runtime (estimates, to be measured).** Typical playback with Wi-Fi on and the readers polled in short bursts: about 8 h on one 3000 mAh cell with rev A plus a module, about 22 h on a 2P pack with rev B. Loud playback: about 5.5 h and 13 h. Polling both readers continuously adds about 0.66 W and roughly halves runtime, so a battery build should raise `NFC_POLL_GAP_MS` to 300-500 ms and power the readers down when idle.

**Safety.** Pack protection board, NTC on the charger, about 1 A charge current, keyed connector plus a polyfuse at the battery input, the pack held in a printed cradle behind screws (toy rules expect a tool to open the battery compartment), and a firmware cut-off at about 3.3 V under load. Buy cells or packs from a reputable seller.

## KiCad notes

- KiCad 9 or later. Keep the project in `esp/carrier/kicad/`.
- Custom footprints for U1 (both header rows in one footprint, with the antenna keep-out drawn on a user layer and as a rule area) and for the amp/PN532 headers with module outlines on the fab layer, so placement against the case is visible.
- Use KiCad's standard libraries where possible: `Connector_PinSocket_2.54mm`, `Connector_JST` (PH, `S*B-PH-K` side entry or `B*B-PH-K` top entry), `Button_Switch_THT`, `Fuse`, `Diode_SMD`.
- Net classes: `POWER` (5V_SYS, amp Vin, GND returns) at 1.0 mm min; `SIGNAL` at 0.25 mm.
- Run DRC with JLCPCB's limits (below) and add a 3D model check against the enclosure.

## JLCPCB ordering notes

- **PCB:** 2 layers, 1.6 mm, 1 oz copper, HASL lead-free (or ENIG), any colour. Minimum order 5.
- **Design rules:** keep ≥ 0.2 mm track and space and ≥ 0.3 mm via drill for margin over JLCPCB's 2-layer minimums.
- **Assembly (PCBA):** top side only, SMD parts only (USB-C, fuse, TVS, Schottky, passives, MOSFETs, microSD socket, optional LDO). Prefer **basic** parts to avoid per-part loading fees; check stock on the day. Hand-solder the through-hole headers, tactile switches, JST connectors and the 470 µF capacitor.
- **Files:** the KiCad "Fabrication Toolkit" plugin exports Gerbers, drill files, BOM and the placement (CPL) file in JLCPCB's format. Check the rotation of polarised parts (diodes, electrolytics, USB-C) in JLCPCB's preview before paying.
- Bare boards under 100 × 100 mm are a few dollars for 5; assembly adds setup and part costs, and shipping usually dominates small orders.

## Bring-up checklist

1. Before fitting modules: power from USB-C, check 5 V on the amp header and about 4.6 V on the DevKit 5V pin, and no short on 3V3.
2. Fit the DevKit only: flash, check serial output and Wi-Fi.
3. Fit the microSD and the card reader (J4): check the card mounts and a tag reads. Then fit the figure reader (J6) and check both read, one at a time and with tags on both.
4. Fit the amp and speaker: play the tone test at increasing volume and listen for crackle. Then play during a Wi-Fi download, the worst case.
5. If crackle remains: scope the 5V at the amp during playback; try FB1 vs 0 Ω, the I2S series resistors, and confirm it's not in the audio data.

## Decisions and open questions

Decided for rev A: board about 90 × 60 mm with the case designed around it; two PN532 readers on cables (card slot and figure spot); buttons on the carrier; USB power only, battery-ready; microSD on CS 4, SCK 6, MOSI 5, MISO 7 (confirmed on the breadboard).

Still open:

1. **DevKit header row spacing.** The footprint takes either 22.86 mm or 25.4 mm (see [U1](#u1-esp32-s3-devkitc-1)), so this doesn't block layout. A quick measurement before ordering confirms it. The amp's and PN532's header orders also need checking against the actual boards.
2. ~~Firmware for the second reader.~~ Done: both readers on `Wire` and `Wire1`, polled in turn, most recently placed tag wins (see `esp/README.md`). Still to test on hardware.
3. **Speaker driver.** The TEBM35C10-4 is the recommendation on paper. Compare it with a generic 40 mm speaker in a printed sealed test box before the case's speaker opening is fixed.
