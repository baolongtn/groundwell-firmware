// The words for a failed secure connection (v0.24.0). mbedTLS brings about 16 KB of them; the hub needs four, and the code
// for anything else. Having these here keeps that file out of the build, which makes the room for the private link.
// The codes: mbedtls/error.h, ssl.h, x509.h.
#include <mbedtls/error.h>
#include <stdio.h>

extern "C" const char *mbedtls_high_level_strerr(int) { return nullptr; }
extern "C" const char *mbedtls_low_level_strerr(int) { return nullptr; }
extern "C" void mbedtls_strerror(int code, char *out, size_t size) {
  unsigned e = code < 0 ? -code : code, high = e & 0xFF80;
  const char *t = high == 0x2700 ? "certificate not accepted" : high == 0x7F00 || high == 0x2880 ? "out of memory" : high == 0x6800 ? "timed out" :
                  high == 0x7280 ? "connection closed" : "secure connection failed";
  if (size) snprintf(out, size, "%s (-0x%04X)", t, e);
}
