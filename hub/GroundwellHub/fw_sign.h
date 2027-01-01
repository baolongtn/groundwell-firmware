// Signed firmware on the hub (v0.14.0): checks a hub image or a node bundle against the release key before it is
// installed or kept. The format and the signed lines are in tools/fw_sign.py. Host-tested (tools/fw_sign_test.cpp)
// against the ESP32's mbedtls API, which the host's mbedtls 2.28 shares for these calls (md and pk).
#pragma once
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "mbedtls/md.h"
#include "mbedtls/pk.h"

static const uint32_t NFW_HDR_LEN = 256;           // node bundle header
static const uint32_t NFW_PAYLOAD_AT = 4096;       // where the payload sits in the cache partition (header in sector 0)

// Where a download goes, a piece at a time (the hub's cloud update). Here, not in the sketch: the Arduino build
// declares the sketch's functions at its top, before any type the sketch itself defines.
typedef bool (*FwSink)(const uint8_t *d, size_t n, void *ctx);

// A node build the hub hands out (the sketch's nfws). Here for the same reason.
struct NodeFw { bool ok; char ver[16]; const uint8_t *bin, *dat; uint32_t binLen; uint16_t datLen; const char *from; };

struct NodeFwHdr {
  char ver[16];
  uint32_t datLen, binLen;
  uint8_t sha[32];
  uint8_t sigLen;
  uint8_t sig[80];
};

static bool fwVerOk(const char *v) {               // a plain version: 1 to 15 of 0-9 A-Z a-z . -
  size_t n = strnlen(v, 16);
  if (!n || n > 15) return false;
  for (size_t k = 0; k < n; k++) {
    char c = v[k];
    if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '.' || c == '-')) return false;
  }
  return true;
}

// The header's fields, checked for shape only (the signature is checked once the payload's hash is known).
static bool nfwParseHdr(const uint8_t *b, NodeFwHdr &h) {
  uint32_t hl;
  if (memcmp(b, "GWN1", 4)) return false;
  memcpy(&hl, b + 4, 4);
  if (hl != NFW_HDR_LEN) return false;
  memcpy(h.ver, b + 8, 16);
  if (!memchr(h.ver, 0, 16) || !fwVerOk(h.ver)) return false;
  memcpy(&h.datLen, b + 24, 4);
  memcpy(&h.binLen, b + 28, 4);
  memcpy(h.sha, b + 32, 32);
  h.sigLen = b[64];
  if (h.sigLen < 8 || h.sigLen > 80) return false;
  memcpy(h.sig, b + 65, h.sigLen);
  return h.datLen >= 2 && h.datLen <= 512 && h.binLen >= 1024 && h.binLen <= 800u * 1024 && h.binLen % 4 == 0;
}

struct FwSha {                                     // SHA-256 over a stream
  mbedtls_md_context_t c;
  bool ok = false;
  void begin() {
    mbedtls_md_init(&c);
    ok = !mbedtls_md_setup(&c, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 0) && !mbedtls_md_starts(&c);
  }
  void add(const uint8_t *p, size_t n) { if (ok) ok = !mbedtls_md_update(&c, p, n); }
  bool end(uint8_t out[32]) { bool r = ok && !mbedtls_md_finish(&c, out); mbedtls_md_free(&c); ok = false; return r; }
};

static void fwHex(const uint8_t *b, size_t n, char *out) {   // out: 2n + 1
  static const char H[] = "0123456789abcdef";
  for (size_t k = 0; k < n; k++) { out[2 * k] = H[b[k] >> 4]; out[2 * k + 1] = H[b[k] & 15]; }
  out[2 * n] = 0;
}

static bool fwUnhex(const char *s, uint8_t *out, size_t max, size_t &n) {
  size_t len = strlen(s);
  if (len % 2 || len / 2 > max) return false;
  for (size_t k = 0; k < len / 2; k++) {
    int v = 0;
    for (int d = 0; d < 2; d++) {
      char c = s[2 * k + d];
      int x = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
      if (x < 0) return false;
      v = v * 16 + x;
    }
    out[k] = (uint8_t)v;
  }
  n = len / 2;
  return true;
}

static void fwHubMsg(char *out, size_t n, const char *ver, uint32_t size, const uint8_t sha[32]) {
  char h[65];
  fwHex(sha, 32, h);
  snprintf(out, n, "groundwell-hub|%s|%lu|%s", ver, (unsigned long)size, h);
}

static void fwNodeMsg(char *out, size_t n, const NodeFwHdr &f) {
  char h[65];
  fwHex(f.sha, 32, h);
  snprintf(out, n, "groundwell-node|%s|%lu|%lu|%s", f.ver, (unsigned long)f.datLen, (unsigned long)f.binLen, h);
}

// True if sig (DER) is the release key's signature of msg. pub: the key as DER SubjectPublicKeyInfo (fw_pubkey.h).
static bool fwSigOk(const uint8_t *pub, size_t pubLen, const char *msg, const uint8_t *sig, size_t sigLen) {
  if (!pub || !pubLen) return false;
  uint8_t h[32];
  if (mbedtls_md(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), (const uint8_t *)msg, strlen(msg), h)) return false;
  mbedtls_pk_context pk;
  mbedtls_pk_init(&pk);
  bool ok = !mbedtls_pk_parse_public_key(&pk, pub, pubLen) && mbedtls_pk_get_type(&pk) == MBEDTLS_PK_ECKEY &&
            !mbedtls_pk_verify(&pk, MBEDTLS_MD_SHA256, h, sizeof h, sig, sigLen);
  mbedtls_pk_free(&pk);
  return ok;
}
