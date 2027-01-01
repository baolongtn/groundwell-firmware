#pragma once
// What the trial node sends, the same bytes over Bluetooth and over the private link. Plain C++, tested on a computer.
// The node's copy and the hub's copy of this file must be identical (the build checks it).
#include <stdint.h>
#include <string.h>

// One cycle, every 10 s: a Bluetooth burst like node 0.20.0's (16 copies, 250 ms apart), then the same reading over the
// private link, repeated until the hub answers or 16 copies are out.
static const uint32_t GT_CYCLE_MS     = 10000;
static const uint8_t  GT_COPIES       = 16;      // at most, on either link
static const uint32_t GT_BLE_GAP_MS   = 250;
static const uint32_t GT_BLE_END_MS   = 4300;    // the last Bluetooth copy is out well before this
static const uint32_t GT_PRIV_AT_MS   = 5000;    // the first private copy
static const uint32_t GT_PRIV_END_MS  = 8900;    // and the last one is out before this
static const uint16_t GT_BLE_COMPANY  = 0xFFFF;  // "no company": for tests. Not BTHome, so the normal hubs take no notice
static const uint16_t GT_PAN          = 0x6757;  // the private network's number
static const uint16_t GT_HUB_ADDR     = 0x0001;
static const uint8_t  GT_CHANNEL      = 25;      // 2475 MHz: above Wi-Fi channels 1 to 11
static const uint8_t  GT_LEN          = 23;
static const uint8_t  GT_MAGIC0 = 0x67, GT_MAGIC1 = 0x54, GT_VER = 1;

// When private copy n (0..15) goes out, in ms after GT_PRIV_AT_MS: four quick tries, then one every 300 ms.
static inline uint32_t gtPrivDelay(uint8_t n) { static const uint8_t q[4] = {0, 8, 20, 40}; return n < 4 ? q[n] : 300UL * (n - 3); }

struct GtMsg {
  uint16_t node, boot;      // who, and which start of it (random)
  uint32_t seq;             // cycle number since that start
  uint16_t at;              // ms since this cycle began, when this copy went out
  uint8_t  copy;            // 0..15
  uint16_t mv;              // supply
  uint16_t privAsked;       // private link: readings tried so far ...
  uint16_t privAcked;       // ... and answered by the hub
  uint16_t privSent;        // ... and copies sent
};

static inline void gtPut16(uint8_t *p, uint16_t v) { p[0] = v & 255; p[1] = v >> 8; }
static inline uint16_t gtGet16(const uint8_t *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

static inline void gtPack(const GtMsg &m, uint8_t *b) {
  b[0] = GT_MAGIC0; b[1] = GT_MAGIC1; b[2] = GT_VER;
  gtPut16(b + 3, m.node); gtPut16(b + 5, m.boot);
  gtPut16(b + 7, m.seq & 0xFFFF); gtPut16(b + 9, m.seq >> 16);
  gtPut16(b + 11, m.at); b[13] = m.copy; gtPut16(b + 14, m.mv);
  gtPut16(b + 16, m.privAsked); gtPut16(b + 18, m.privAcked); gtPut16(b + 20, m.privSent);
  uint8_t x = 0x5A; for (int i = 0; i < GT_LEN - 1; i++) x = (uint8_t)((x << 1 | x >> 7) ^ b[i]);
  b[GT_LEN - 1] = x;
}

static inline bool gtUnpack(const uint8_t *b, uint8_t n, GtMsg &m) {
  if (n < GT_LEN || b[0] != GT_MAGIC0 || b[1] != GT_MAGIC1 || b[2] != GT_VER) return false;
  uint8_t x = 0x5A; for (int i = 0; i < GT_LEN - 1; i++) x = (uint8_t)((x << 1 | x >> 7) ^ b[i]);
  if (b[GT_LEN - 1] != x) return false;
  m.node = gtGet16(b + 3); m.boot = gtGet16(b + 5); m.seq = gtGet16(b + 7) | (uint32_t)gtGet16(b + 9) << 16;
  m.at = gtGet16(b + 11); m.copy = b[13]; m.mv = gtGet16(b + 14);
  m.privAsked = gtGet16(b + 16); m.privAcked = gtGet16(b + 18); m.privSent = gtGet16(b + 20);
  return m.copy < GT_COPIES && m.at < GT_CYCLE_MS;
}

// Bluetooth advert, as it goes on the air: header, length, address (6), flags, then the message as "manufacturer data".
// Returns the whole length. 39 bytes at most.
static inline uint8_t gtBlePdu(const uint8_t addr[6], const uint8_t msg[GT_LEN], uint8_t *p) {
  uint8_t n = 2;
  memcpy(p + n, addr, 6); n += 6;
  p[n++] = 2; p[n++] = 0x01; p[n++] = 0x06;
  p[n++] = 3 + GT_LEN; p[n++] = 0xFF; gtPut16(p + n, GT_BLE_COMPANY); n += 2;
  memcpy(p + n, msg, GT_LEN); n += GT_LEN;
  p[0] = 0x42;                        // ADV_NONCONN_IND from a random address
  p[1] = n - 2;
  return n;
}

// Private frame (IEEE 802.15.4 data frame, answer wanted): length, header (9), the message; the radio adds the checksum.
// Returns the bytes to hand to the radio, without the checksum. p[0] counts it, as the radio wants.
static inline uint8_t gt154Frame(uint8_t sn, uint16_t src, const uint8_t msg[GT_LEN], uint8_t *p) {
  uint8_t n = 1;
  gtPut16(p + n, 0x8861); n += 2;     // data, answer wanted, one network number, short addresses
  p[n++] = sn;
  gtPut16(p + n, GT_PAN); n += 2; gtPut16(p + n, GT_HUB_ADDR); n += 2; gtPut16(p + n, src); n += 2;
  memcpy(p + n, msg, GT_LEN); n += GT_LEN;
  p[0] = n - 1 + 2;
  return n;
}

// The hub's side: the message inside a received frame (f[0] = length with checksum), or false.
static inline bool gt154Parse(const uint8_t *f, GtMsg &m) {
  return f[0] == 9 + GT_LEN + 2 && gtGet16(f + 1) == 0x8861 && gtGet16(f + 4) == GT_PAN && gtGet16(f + 6) == GT_HUB_ADDR && gtUnpack(f + 10, GT_LEN, m);
}
