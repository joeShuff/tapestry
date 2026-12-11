// Fake PN532: reports whatever tag the test put on its I2C bus.
#pragma once
#include <map>
#include <string>
#include "Wire.h"

#define PN532_MIFARE_ISO14443A 0
#define PN532_I2C_ADDRESS (0x48 >> 1)

inline std::map<TwoWire*, std::string> tagOn;   // raw UID bytes per bus, "" = no tag

struct Adafruit_PN532 {
  TwoWire* wire;
  Adafruit_PN532(int, int, TwoWire* w) : wire(w) {}
  bool begin() { return true; }
  uint32_t getFirmwareVersion() { return 0x32010600; }
  bool SAMConfig() { return true; }
  bool setPassiveActivationRetries(uint8_t) { return true; }
  bool sendCommandCheckAck(uint8_t*, uint8_t, uint16_t) { return true; }
  bool readPassiveTargetID(uint8_t, uint8_t* uid, uint8_t* len, uint16_t) {
    const std::string& t = tagOn[wire];
    if (t.empty()) return false;
    *len = t.size();
    for (size_t i = 0; i < t.size(); i++) uid[i] = (uint8_t)t[i];
    return true;
  }
};
