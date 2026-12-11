# Tapestry carrier board: test board (rev A-test)

A first-spin, hand-solderable carrier for the ESP32-S3 DevKitC-1, the MAX98357A amp, the microSD breakout and two PN532 readers. It follows the rev A spec (`SPEC.md`, PR #4) with the changes listed under [Changes from the spec](#changes-from-the-spec).

![Top](fab/render-top.png)

| | |
|---|---|
| Size | 100 × 100 mm, 2 layers, 1.6 mm FR-4, 4 × M3 holes |
| Power | USB-C (power only) → 2 A PTC fuse → TVS → amp branch and DevKit branch (ferrite + Schottky). AMS1117-3.3 for the readers |
| Parts | SMD parts have JLCPCB/LCSC numbers. All passives 0805/1206 hand-solder pads, SOT-23/SOT-223/SMA, everything else through-hole |
| Checks | KiCad DRC: 0 errors, 0 unconnected pads. Schematic ↔ PCB netlist parity: 161/161 pins |

## Ordering from PCBWay

Upload **`fab/tapestry-carrier-revA-test-gerbers.zip`** at <https://www.pcbway.com/orderonline.aspx> (Quick-order PCB → "Add Gerber file"). Then:

| Option | Value |
|---|---|
| Layers | 2 |
| Size | 100 × 100 mm (read from the outline) |
| Quantity | 5 |
| Material / thickness | FR-4, 1.6 mm |
| Min track / spacing | 6/6 mil or larger (the board uses 0.25 mm tracks, 0.2 mm clearance) |
| Min hole | 0.3 mm (vias are 0.6/0.3 and 0.8/0.4 mm) |
| Copper | 1 oz |
| Surface finish | HASL lead-free (ENIG also fine) |
| Solder mask / silk | Any colour / white |
| Assembly | None. Every part is hand-solderable |

If you do want PCBWay to assemble the SMD parts: tick "PCB Assembly", upload `fab/tapestry-carrier-BOM.csv` and `fab/tapestry-carrier-CPL.csv` (top side, SMD only, do-not-fit parts left out). Assembly is quoted by hand, usually within 1-2 working days.

## Ordering from JLCPCB (with SMD assembly)

Upload the same Gerber zip at <https://cart.jlcpcb.com/quote>, choose the same board options, then turn on **PCB Assembly** (top side, Economic). When it asks for files, upload **`fab/tapestry-carrier-BOM-JLCPCB.csv`** (the BOM, with an `LCSC Part #` column) and **`fab/tapestry-carrier-CPL.csv`** (where each part goes). JLCPCB shows the assembly price at checkout.

- 13 lines, 27 SMD parts. 9 of the 13 lines are JLCPCB **Basic** parts (no loading fee). 4 are **Extended** (USB-C J1, fuse F1, TVS D1, ferrite FB1) and usually add a small loading fee each; check the current fee at checkout.
- The LCSC numbers were checked against JLCPCB's parts index on 2026-12-11. Stock moves daily, and the USB-C socket (C3151650) had only a few hundred in stock, so check it is still available.
- In the placement preview, check the orientation of D1, D2 (stripe = cathode), U3, Q2, Q3 and J1 against the silkscreen before paying. JLCPCB's rotation rules differ from KiCad's for some packages and it can be fixed in the preview.
- J1 (USB-C): JLCPCB's 3D model for C3151650 sits differently from KiCad's footprint, so the CPL moves J1 0.9 mm inwards, and U3, Q2 and Q3 are rotated 180° to match JLCPCB's models. In the preview, the model's shell pegs should drop into the four slots and its contacts sit on the six pads. If they still sit off, drag the part until they do, or tick "Confirm Parts Placement" so JLCPCB's engineers align it.
- Through-hole parts (headers, sockets, buttons, JST, C1, C3) are not in the JLCPCB BOM; solder those by hand.

Other files in `fab/`: `tapestry-carrier-schematic.pdf`, `schematic.png`, `render-top.png`, `render-bottom.png`, `tapestry-carrier-BOM-extras.csv` (sockets, key caps and cables to buy).

## Check before ordering or soldering

1. **DevKit row spacing.** The J3 side has two rows of holes, 22.86 mm (Espressif) and 25.4 mm (wide clones), wired together. Solder the 1×22 socket in whichever row fits; the other row stays empty.
2. **DevKit pin order.** The footprint uses Espressif's DevKitC-1 v1.1 order (J1: 3V3, 3V3, RST, 4, 5, 6, 7, 15, 16, 17, 18, 8, 3, 46, 9, 10, 11, 12, 13, 14, 5V, GND; J3: GND, TX, RX, 1, 2, 42, 41, 40, 39, 38, 37, 36, 35, 0, 45, 48, 47, 21, 20, 19, GND, GND). The DevKit's USB end goes to the left edge, marked `USB END`.
3. **Amp header order**: Adafruit order LRC, BCLK, DIN, GAIN, SD, GND, VIN (printed beside the socket). Clones differ.
4. **SD breakout header order**: GND, VCC, MISO, MOSI, SCK, CS (`G V MI MO CK CS` on the silk), the common 6-pin breakout.
5. **PN532 leads**: JST-PH 4-pin, GND, VCC, SDA, SCL at the carrier end. Set each module's DIP switch to I2C.

## Changes from the spec

| Spec (PR #4) | Test board | Why |
|---|---|---|
| Card reader I2C on GPIO 8/9 | **GPIO 10 (SDA) / 11 (SCL)** | GPIO 9 was suspected on the bench. 10/11 sit next to each other on J1 |
| Figure reader I2C on GPIO 14/47 | **GPIO 12 (SDA) / 13 (SCL)** | Keeps both buses on J1, beside the reader connectors |
| Future P-FET on both readers, bridged | **One AO3401A per reader, fitted.** GPIO 21 switches the card reader, GPIO 47 the figure reader. HIGH = reader off, LOW or floating = on (10k pull-down) | A PN532 that is mid-transfer when the ESP32 resets holds SCL low until its power is cycled. Firmware can now do that itself |
| microSD socket soldered on the board, 3.3 V | **1×6 header for the existing microSD breakout, fed from +5V_SYS** | It is the part that works on the bench, and it has its own regulator and level shifter. It also needed 5 V from outside the DevKit |
| — | **JP2 (open)**: links the carrier's 3.3 V to the DevKit's 3V3 pins | The DevKit's 5V pin measured 2.5 V on the bench. If the DevKit does not power up from the carrier through its 5V pin, bridge JP2 to run it from the carrier's regulator |
| Amp mute fitted | **Q1, R6, R7 not fitted** | With Q1 fitted the amp stays muted until firmware drives GPIO 18 low. Fit them once the firmware does |
| 90 × 60 mm | 100 × 100 mm | Room for hand soldering and 12 mm buttons; still in PCBWay's cheapest size band |
| Speaker pigtail J2, button JST | Left out | The speaker wires go to the amp's own terminal |
| — | **J7 spare header**: 3V3, GND, GPIO 8, 9, 14, 1 | For bench tests |

Unchanged: microSD CS 4, SCK 6, MOSI 5, MISO 7; I2S BCLK 15, LRC 16, DIN 17 (33 Ω series resistors, routed on the top layer only); buttons on GPIO 2 (power), 42 (play), 41 (back), 40 (fwd), 39 (vol −), 38 (vol +) with internal pull-ups; JP1 power-path jumper (closed) and J2 battery header (not fitted); JP3 gain jumper (open = 9 dB, 1-2 = 12 dB, 2-3 = 15 dB); antenna keep-out on both layers.

## Firmware changes for this board

The sketch still has the breadboard pins. For the carrier, change the defines to:

```cpp
// NFC readers - PN532 I2C, one bus each (both are at 0x24)
constexpr int NFC_CARD_SDA = 10;     // Wire
constexpr int NFC_CARD_SCL = 11;
constexpr int NFC_FIG_SDA  = 12;     // Wire1
constexpr int NFC_FIG_SCL  = 13;
constexpr int NFC_CARD_PWR_OFF = 21; // HIGH = card reader unpowered
constexpr int NFC_FIG_PWR_OFF  = 47; // HIGH = figure reader unpowered
constexpr int AMP_MUTE = 18;         // only if Q1 is fitted: LOW = play
```

Power-cycle a reader at boot (the reset that hung it may have been this boot) and whenever `begin()` or a read fails:

```cpp
void resetReader(TwoWire& bus, int sda, int scl, int pwrOffPin) {
  bus.end();
  pinMode(sda, INPUT); pinMode(scl, INPUT);   // don't feed the reader through its I/O lines
  pinMode(pwrOffPin, OUTPUT);
  digitalWrite(pwrOffPin, HIGH); delay(200);  // reader off
  digitalWrite(pwrOffPin, LOW);  delay(100);  // reader on, let it boot
  bus.begin(sda, scl);
}
```

## Bring-up

1. Before fitting modules: plug in USB-C. Expect 5 V on the amp socket VIN pin, about 4.6 V on the DevKit 5V pin (after D2), 3.3 V at J7 pin 1, and no short on any rail.
2. Fit the DevKit only and flash it. If it doesn't start from the carrier's USB-C alone, bridge JP2.
3. Fit the SD breakout and the card reader (J4); check the card mounts and a tag reads. Then toggle GPIO 21 and check the reader drops out and comes back. Repeat with the figure reader (J6, GPIO 47).
4. Fit the amp and speaker: play the tone test, then play during a Wi-Fi download and listen for crackle.

## How this was made and checked

- `tools/design.py` is the single source: every part, footprint, net and placement. `tools/build.sh` generates the KiCad libraries, schematic and PCB from it, autoroutes with Freerouting 2.6 (I2S restricted to the top layer), adds both-layer GND pours and 120+ stitching vias, runs DRC and exports the fab files. Made with KiCad 7.0.11; KiCad 8 and 9 open the project and upgrade the files.
- **KiCad DRC**: 0 errors, 0 unconnected pads. Left as warnings: silkscreen over copper (the library 12 mm button outline crosses its own pads; the fab clips it) and overlapping reference text.
- **kicad-happy** (schematic, PCB, Gerber, cross-domain, EMC and thermal analyzers) found nothing blocking. Triage:
  - `RS-002` "+3V3_DEV has no source": expected, the DevKit's own regulator drives it.
  - `UC-001/UC-002` "no TVS/decoupling on VBUS at J1": both sit just after the fuse on VBUS_F, as the spec asks.
  - `GP-001` reference-plane gaps on buttons, I2C and some I2S segments: two-layer board, slow signals; I2S is on the top layer over the bottom pour. Accepted for a test board.
  - `FD-001` no fiducials, `TE-001` no test points: not needed for hand assembly.
  - Thermal: worst part U3 at about 48 °C junction.
  - Not done: datasheet sync (no distributor API keys here), ERC (KiCad 7's CLI has none; the netlist parity check covers connectivity), SPICE.
