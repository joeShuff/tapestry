#pragma once

// Pure helpers for ota.cpp, kept free of Arduino types so they can be
// tested on a PC (see esp/tools/test_ota_util.cpp).

#include <stdio.h>
#include <string.h>

// Parses "yyyy.MM.dd" or "yyyy.MM.dd_rev". Returns false for anything else.
inline bool otaParseVersion(const char* v, int& y, int& m, int& d, int& rev) {
  if (!v) return false;
  int n = 0;
  rev = 0;
  if (sscanf(v, "%4d.%2d.%2d%n", &y, &m, &d, &n) != 3) return false;
  if (v[n] == '\0') return y > 2000 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
  int n2 = 0;
  if (v[n] != '_' || sscanf(v + n + 1, "%d%n", &rev, &n2) != 1 || v[n + 1 + n2] != '\0') return false;
  return rev >= 0 && y > 2000 && m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

inline int otaCompareVersionsImpl(const char* a, const char* b) {
  int ay, am, ad, ar, by, bm, bd, br;
  bool okA = otaParseVersion(a, ay, am, ad, ar);
  bool okB = otaParseVersion(b, by, bm, bd, br);
  if (!okA || !okB) return (okA ? 1 : 0) - (okB ? 1 : 0);   // unparsable sorts first
  if (ay != by) return ay < by ? -1 : 1;
  if (am != bm) return am < bm ? -1 : 1;
  if (ad != bd) return ad < bd ? -1 : 1;
  if (ar != br) return ar < br ? -1 : 1;
  return 0;
}

// The exact bytes the release signature covers. Signing the version and
// channel along with the hash stops an old signed manifest being replayed
// to downgrade a player. Must match esp/tools/sign_firmware.py.
inline int otaSignedMessage(char* out, size_t outLen, const char* version,
                            const char* channel, unsigned long size, const char* sha256hex) {
  return snprintf(out, outLen, "tapestry-fw\n%s\n%s\n%lu\n%s", version, channel, size, sha256hex);
}
