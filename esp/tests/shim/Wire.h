// Minimal stand-ins for the Arduino pieces nfc_readers.h uses, so its
// arbitration logic can be tested on a computer. Not used by the firmware.
#pragma once
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <string>

#define HEX 16

struct SerialShim {
  template <class... A> void printf(const char* f, A... a) { std::printf(f, a...); }
  void println(const char* s) { std::puts(s); }
};
inline SerialShim Serial;

struct String : std::string {
  using std::string::string;
  String() {}
  String(const std::string& s) : std::string(s) {}
  String(uint8_t v, int) { char b[4]; std::snprintf(b, sizeof(b), "%x", v); assign(b); }
  void toUpperCase() { for (auto& c : *this) c = std::toupper(c); }
};

inline uint32_t fakeNow = 0;
inline uint32_t millis() { return fakeNow; }

inline void delay(uint32_t ms) { fakeNow += ms; }

// Every read finds the PN532 ready (status byte 1).
struct TwoWire {
  int left = 0;
  void begin(int, int) {}
  uint8_t requestFrom(uint8_t, uint8_t n) { left = n; return n; }
  int available() { return left; }
  int read() { left--; return 1; }
};
inline TwoWire Wire, Wire1;
