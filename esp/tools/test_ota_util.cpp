// PC test for esp/ota_util.h:  g++ -std=c++17 -I esp esp/tools/test_ota_util.cpp -o /tmp/t && /tmp/t
// With an argument (version channel size sha) it prints the signed message,
// which esp/tools/test_signing.sh uses to check the Python signer agrees.
#include "ota_util.h"
#include <cstdio>
#include <cstdlib>

static int failures = 0;
static void expect(const char* a, const char* b, int want) {
  int got = otaCompareVersionsImpl(a, b);
  int sgn = (got > 0) - (got < 0);
  if (sgn != want) { printf("FAIL compare(%s, %s) = %d, want %d\n", a, b, sgn, want); failures++; }
}

int main(int argc, char** argv) {
  if (argc == 5) {
    char msg[256];
    otaSignedMessage(msg, sizeof msg, argv[1], argv[2], strtoul(argv[3], nullptr, 10), argv[4]);
    fputs(msg, stdout);
    return 0;
  }
  expect("2026.12.10", "2026.12.10", 0);
  expect("2026.12.10_1", "2026.12.10", 1);
  expect("2026.12.10_2", "2026.12.10_10", -1);
  expect("2026.12.11", "2026.12.10_9", 1);
  expect("2027.01.01", "2026.12.31_3", 1);
  expect("2026.9.01", "2026.10.01", -1);
  expect("dev", "2026.12.10", -1);
  expect("2026.12.10", "dev", 1);
  expect("dev", "dev", 0);
  expect("2026.12.10_x", "2026.12.10", -1);
  expect("2026.12.10-edge", "2026.12.10", -1);
  expect("", "2026.12.10", -1);
  printf(failures ? "%d failures\n" : "all version tests passed\n", failures);
  return failures != 0;
}
