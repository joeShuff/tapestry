// Two PN532 NFC readers: one beside the card slot, one under the figure dock.
//
// Every PN532 has the same fixed I2C address (0x24), so each reader has its
// own I2C bus: the card reader on Wire, the figure reader on Wire1.
//
// The readers are polled one at a time, and each one's RF field is switched
// off straight after its poll. That way only one field is ever on, so the two
// antennas don't disturb each other, and each reader's field is on for only a
// few milliseconds per poll (which also saves power for a battery build).
//
// What plays when both readers have a tag: the tag placed most recently wins.
// When the playing tag is lifted and the other reader still has one, that one
// takes over (FALLBACK_TO_OTHER_TAG). At boot, with tags already on both, the
// card slot wins.
//
// The sketch includes this file after its configuration block, so it uses the
// pin and timing constants defined there.

#pragma once

#include <Wire.h>
#include <Adafruit_PN532.h>

struct NfcReader {
  const char* name;
  TwoWire* wire;
  int sda;
  int scl;
  Adafruit_PN532 pn532;
  bool ok = false;           // found at boot
  String uid = "";           // tag on this reader now, "" if none
  uint32_t lastSeen = 0;     // millis() of the last successful read of uid
  uint32_t placedSeq = 0;    // higher = placed more recently
  bool ignored = false;      // tag still on, but passed over (see FALLBACK_TO_OTHER_TAG)
};

NfcReader readers[] = {
  { "card",   &Wire,  PN532_SDA,        PN532_SCL,        Adafruit_PN532(-1, -1, &Wire) },
  { "figure", &Wire1, PN532_FIGURE_SDA, PN532_FIGURE_SCL, Adafruit_PN532(-1, -1, &Wire1) },
};
constexpr int READER_COUNT = sizeof(readers) / sizeof(readers[0]);

uint32_t nextPlacedSeq = 1;
int nextReader = 0;
uint32_t lastPollAt = 0;

// PN532_I2C_ADDRESS (0x24) comes from Adafruit_PN532.h.

// Switches the reader's RF field off. The next InListPassiveTarget turns it
// back on by itself.
void rfFieldOff(NfcReader& r) {
  uint8_t cmd[] = { 0x32, 0x01, 0x00 };   // RFConfiguration, item 1 (RF field), off
  if (!r.pn532.sendCommandCheckAck(cmd, sizeof(cmd), NFC_TIMEOUT_MS)) return;

  // The library only waits for the ACK. Read the reply too, once the PN532
  // says it's ready (bit 0 of the status byte that starts every I2C read),
  // so it can't be mistaken for the next command's ACK.
  uint32_t start = millis();
  do {
    r.wire->requestFrom((uint8_t)PN532_I2C_ADDRESS, (uint8_t)16);
    int status = r.wire->available() ? r.wire->read() : 0;
    while (r.wire->available()) r.wire->read();
    if (status & 1) return;
    delay(1);
  } while (millis() - start < NFC_TIMEOUT_MS);
}

void setupReaders() {
  for (NfcReader& r : readers) {
    Serial.printf("\nInitialising %s reader (SDA %d, SCL %d)...\n", r.name, r.sda, r.scl);

    r.wire->begin(r.sda, r.scl);
    r.pn532.begin();

    uint32_t version = r.pn532.getFirmwareVersion();

    if (!version) {
      Serial.printf("No PN532 found for the %s reader.\n", r.name);
      continue;
    }

    r.pn532.SAMConfig();
    // Give up after a couple of tries when no tag is there, instead of the
    // PN532's default of searching forever with its field on.
    r.pn532.setPassiveActivationRetries(NFC_RETRIES);
    rfFieldOff(r);
    r.ok = true;

    Serial.printf("%s reader ready (PN532 firmware %d.%d).\n",
                  r.name, (int)(version >> 16) & 0xFF, (int)(version >> 8) & 0xFF);
  }

  bool any = false;
  for (NfcReader& r : readers) any |= r.ok;

  if (!any) {
    Serial.println("ERROR: no PN532 reader found. Check the wiring and the I2C DIP switch.");
  }
}

// Reads one reader and updates its tag state.
void pollReader(NfcReader& r) {
  uint8_t uid[7];
  uint8_t uidLength;

  bool found = r.pn532.readPassiveTargetID(PN532_MIFARE_ISO14443A, uid, &uidLength, NFC_TIMEOUT_MS);
  rfFieldOff(r);

  uint32_t now = millis();

  if (found) {
    String s = "";

    for (uint8_t i = 0; i < uidLength; i++) {
      if (uid[i] < 0x10) s += "0";
      s += String(uid[i], HEX);
    }

    s.toUpperCase();

    if (s != r.uid) {
      Serial.printf("Tag %s placed on the %s reader.\n", s.c_str(), r.name);
      r.uid = s;
      r.placedSeq = nextPlacedSeq++;
      r.ignored = false;
    }

    r.lastSeen = now;
  } else if (r.uid != "" && now - r.lastSeen >= NFC_REMOVE_MS) {
    Serial.printf("Tag %s lifted from the %s reader.\n", r.uid.c_str(), r.name);
    r.uid = "";
    r.ignored = false;
  }
}

// Polls the next reader in turn (never both at once) and returns the UID that
// should be playing, or "" for none. Call it every loop().
String pollReaders() {
  static String active = "";

  if (millis() - lastPollAt >= NFC_POLL_GAP_MS) {
    for (int i = 0; i < READER_COUNT; i++) {
      NfcReader& r = readers[nextReader];
      nextReader = (nextReader + 1) % READER_COUNT;

      if (r.ok) {
        pollReader(r);
        break;
      }
    }

    lastPollAt = millis();
  }

  // Most recently placed tag wins.
  NfcReader* best = nullptr;

  for (NfcReader& r : readers) {
    if (r.uid == "" || r.ignored) continue;
    if (!best || r.placedSeq > best->placedSeq) best = &r;
  }

  String next = best ? best->uid : "";

  // The playing tag was lifted and another one is still on its reader.
  if (!FALLBACK_TO_OTHER_TAG && active != "" && next != "" && next != active) {
    bool activeStillOn = false;
    for (NfcReader& r : readers) activeStillOn |= r.uid == active;

    if (!activeStillOn) {
      best->ignored = true;   // stays parked until it's lifted and put back
      next = "";
    }
  }

  active = next;
  return active;
}
