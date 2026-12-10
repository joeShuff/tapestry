// Host test for the two-reader rules in nfc_readers.h. Build from esp/:
//   g++ -std=gnu++17 -Itests/shim tests/nfc_arbitration_test.cpp -o /tmp/nfc_test && /tmp/nfc_test
// Builds and runs once with FALLBACK_TO_OTHER_TAG true; add -DFALLBACK=false for the other rule.
#include <cassert>
#include "Wire.h"
#include "Adafruit_PN532.h"

#ifndef FALLBACK
#define FALLBACK true
#endif

constexpr int PN532_SDA = 8, PN532_SCL = 9, PN532_FIGURE_SDA = 14, PN532_FIGURE_SCL = 47;
constexpr uint16_t NFC_TIMEOUT_MS = 100;
constexpr uint8_t NFC_RETRIES = 1;
constexpr uint32_t NFC_POLL_GAP_MS = 100;
constexpr uint32_t NFC_REMOVE_MS = 700;
constexpr bool FALLBACK_TO_OTHER_TAG = FALLBACK;

#include "../nfc_readers.h"

// Runs the poll loop for ms milliseconds and returns what should be playing.
String run(int ms) {
  String active;
  for (int i = 0; i < ms; i += 10) {
    fakeNow += 10;
    active = pollReaders();
  }
  return active;
}

int main() {
  TwoWire* card = &Wire;
  TwoWire* figure = &Wire1;
  setupReaders();

  assert(run(500) == "");

  tagOn[card] = "\x01\x02";
  assert(run(500) == "0102");                  // card plays

  tagOn[figure] = "\xAA\xBB";
  assert(run(500) == "AABB");                  // figure placed later wins

  tagOn[figure] = "";
  assert(run(1000) == (FALLBACK ? "0102" : "")); // figure lifted: card carries on, or pause

  tagOn[figure] = "\xAA\xBB";
  assert(run(500) == "AABB");                  // figure back: it wins again

  tagOn[card] = "";
  run(1000);
  tagOn[card] = "\x03\x04";
  assert(run(500) == "0304");                  // a new card wins over the figure

  tagOn[card] = "";
  assert(run(1000) == (FALLBACK ? "AABB" : ""));

  tagOn[figure] = "";
  assert(run(1000) == "");

  // A brief missed read (shorter than NFC_REMOVE_MS) doesn't count as lifted.
  tagOn[card] = "\x05\x06";
  assert(run(500) == "0506");
  tagOn[card] = "";
  assert(run(300) == "0506");
  tagOn[card] = "\x05\x06";
  assert(run(500) == "0506");

  std::puts("nfc arbitration: all checks passed");
}
