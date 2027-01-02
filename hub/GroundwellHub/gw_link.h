// The private link between a node and its hub (node 0.21.0, hub 0.24.0): IEEE 802.15.4, channel 25, encrypted.
// Plain C++, the same file in both sketches (the GitHub build checks it); tools/link_test.cpp tests it.
//
// The node sends each reading as one frame and repeats it until the hub answers, 16 copies at most. The answer is the
// 802.15.4 acknowledgement, which the hub's radio sends by itself. Its "frame pending" bit says: open Bluetooth, I have
// something for you (a check, settings, an update).
//
//   length | FCF 61 88 | sequence | PAN | to 0001 | from | version | node MAC (6) | session (6) | counter (4)
//          | encrypted: GwlCtl (17), the reading as its BTHome packet | check (8) | CRC (the radio's)
//
// Encryption: AES-128-CCM with an 8 byte check. Each node has its own key, made from the link key it shares with its hub.
// A nonce never repeats: the session is 6 random bytes, new at every start, and the counter goes up with every copy sent.
// The PAN comes from the link key as well, so a neighbour's hub doesn't answer.
// Known limits: the acknowledgement itself isn't encrypted (the radio makes it), so someone with a radio nearby could
// fake one and hide a reading. A recorded frame can't be played back within a session the hub still remembers.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "gw_hmac.h"

static const uint8_t  GWL_VERSION = 1, GWL_CHANNEL = 25, GWL_COPIES = 16;
static const uint16_t GWL_HUB = 0x0001;
static const uint8_t  GWL_HEAD = 9, GWL_CLEAR = 17, GWL_CTL = 17, GWL_TAG = 8, GWL_DATA_MAX = 31;
static const uint8_t  GWL_MAX = 1 + GWL_HEAD + GWL_CLEAR + GWL_CTL + GWL_DATA_MAX + GWL_TAG + 2;
static const uint16_t GWL_SEND_AT_MS = 2500;      // a reading goes out this long after its moment, so its length doesn't matter
static const uint16_t GWL_LAST_MS = 3700;         // the last copy goes out within this

// When copy n goes out, after the first. Three quick repeats, then spread out. Each wait has a part picked by chance
// (pick: gwlPick, new for every copy), so two nodes that send at the same moment don't meet again at every repeat. Their
// clocks can keep them in step for an hour. A frame takes 3 ms.
static inline uint16_t gwlDelay(uint8_t n, uint32_t pick) {
  return n == 0 ? 0 : n == 1 ? 6 + pick % 10 : n == 2 ? 22 + pick % 16 : n == 3 ? 46 + pick % 30 : 40 + (n - 3) * 300 - 150 + pick % 200;
}
static inline uint32_t gwlPick(const uint8_t mac[6], uint32_t seq, uint8_t n) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < 6; i++) h = (h ^ mac[i]) * 16777619u;
  for (int i = 0; i < 4; i++) h = (h ^ (uint8_t)(seq >> (8 * i))) * 16777619u;
  h = (h ^ n) * 16777619u;
  h ^= h >> 15; h *= 0x85EBCA6Bu; return h ^ h >> 13;
}

enum : uint8_t { GWL_ON_BEAT = 1 };                // flags: this reading is on the node's regular schedule
struct GwlCtl {
  uint32_t seq;                                     // readings made since the node's counter began
  uint16_t at;                                      // ms since this reading's sending moment
  uint8_t  copy, flags;
  uint32_t answered, sent;                          // readings the hub answered, and copies that went out, since the node started
  uint8_t  falls;                                   // times it went back to Bluetooth for want of an answer
};

typedef void (*GwlAes)(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]);   // one AES-128 block, by the chip

static inline void gwlPut(uint8_t *p, uint32_t v, uint8_t n) { while (n--) { *p++ = (uint8_t)v; v >>= 8; } }
static inline uint32_t gwlGet(const uint8_t *p, uint8_t n) { uint32_t v = 0; while (n--) v = v << 8 | p[n]; return v; }

// A node's own key, and its network number, from the link key. mac: as sent over the air, lowest byte first.
static inline void gwlNodeKey(const uint8_t link[16], const uint8_t mac[6], uint8_t out[16]) {
  uint8_t m[21], h[32];
  memcpy(m, "groundwell link", 15); memcpy(m + 15, mac, 6);
  gw_hmac_sha256(link, 16, m, sizeof m, h);
  memcpy(out, h, 16);
}
static inline uint16_t gwlPan(const uint8_t link[16]) {
  uint8_t h[32];
  gw_hmac_sha256(link, 16, (const uint8_t *)"groundwell pan", 14, h);
  uint16_t p = (uint16_t)(h[0] | h[1] << 8);
  return p == 0xFFFF || p == 0 ? 0x6757 : p;        // 0xFFFF is "everyone"
}

// AES-CCM (RFC 3610) with a 13 byte nonce and an 8 byte check. Works in place: text is encrypted or decrypted, tag is the
// check (written when sealing; compared when opening). False only when opening something that isn't genuine.
static inline bool gwlCcm(bool seal, GwlAes aes, const uint8_t key[16], const uint8_t nonce[13], const uint8_t *aad, uint8_t aadLen,
                          uint8_t *text, uint8_t len, uint8_t *tag) {
  uint8_t x[16], b[16], a[16], s[16], s0[16];
  a[0] = 1; memcpy(a + 1, nonce, 13); a[14] = a[15] = 0;
  aes(key, a, s0);
  b[0] = 0x59; memcpy(b + 1, nonce, 13); b[14] = 0; b[15] = len;      // has extra data, 8 byte check, 2 byte length
  aes(key, b, x);
  uint8_t at = 2;                                                     // the extra data, with its length in front
  x[1] ^= aadLen;
  for (uint8_t i = 0; i < aadLen; i++) { x[at++] ^= aad[i]; if (at == 16) { aes(key, x, b); memcpy(x, b, 16); at = 0; } }
  if (at) { aes(key, x, b); memcpy(x, b, 16); }
  for (uint8_t i = 0; i < len; i += 16) {
    uint8_t n = len - i < 16 ? len - i : 16;
    a[15] = (uint8_t)(i / 16 + 1);
    aes(key, a, s);
    if (seal) for (uint8_t k = 0; k < n; k++) x[k] ^= text[i + k];
    for (uint8_t k = 0; k < n; k++) text[i + k] ^= s[k];
    if (!seal) for (uint8_t k = 0; k < n; k++) x[k] ^= text[i + k];
    aes(key, x, b); memcpy(x, b, 16);
  }
  uint8_t bad = 0;
  for (uint8_t k = 0; k < GWL_TAG; k++) { uint8_t t = x[k] ^ s0[k]; if (seal) tag[k] = t; else bad |= tag[k] ^ t; }
  if (bad) memset(text, 0, len);
  return !bad;
}

static inline void gwlNonce(uint8_t out[13], const uint8_t *clear) {  // session, counter, and the low half of the MAC
  memcpy(out, clear + 7, 10); memcpy(out + 10, clear + 1, 3);
}

// A frame ready to send: p[0] is the length the radio needs (with its CRC). Returns the bytes used, p[0] included.
static inline uint8_t gwlSeal(uint8_t *p, GwlAes aes, const uint8_t nodeKey[16], uint16_t pan, const uint8_t mac[6], const uint8_t session[6],
                              uint32_t counter, const GwlCtl &c, const uint8_t *data, uint8_t n) {
  if (n > GWL_DATA_MAX) n = GWL_DATA_MAX;
  uint8_t *f = p + 1, *q = f + GWL_HEAD, *t = q + GWL_CLEAR;
  f[0] = 0x61; f[1] = 0x88; f[2] = (uint8_t)c.seq; gwlPut(f + 3, pan, 2); gwlPut(f + 5, GWL_HUB, 2); memcpy(f + 7, mac, 2);
  q[0] = GWL_VERSION; memcpy(q + 1, mac, 6); memcpy(q + 7, session, 6); gwlPut(q + 13, counter, 4);
  gwlPut(t, c.seq, 4); gwlPut(t + 4, c.at, 2); t[6] = c.copy; t[7] = c.flags; gwlPut(t + 8, c.answered, 4); gwlPut(t + 12, c.sent, 4); t[16] = c.falls;
  memcpy(t + GWL_CTL, data, n);
  uint8_t nonce[13]; gwlNonce(nonce, q);
  uint8_t len = GWL_CTL + n;
  gwlCcm(true, aes, nodeKey, nonce, f, GWL_HEAD + GWL_CLEAR, t, len, t + len);
  p[0] = GWL_HEAD + GWL_CLEAR + len + GWL_TAG + 2;
  return p[0] - 1;
}

// The node's MAC in a frame, or null if it isn't one of ours. Says nothing about whether it is genuine.
static inline const uint8_t *gwlMac(const uint8_t *p) {
  const uint8_t *f = p + 1;
  if (p[0] < GWL_HEAD + GWL_CLEAR + GWL_CTL + GWL_TAG + 2 || p[0] > GWL_MAX - 1 || f[0] != 0x61 || f[1] != 0x88 || f[GWL_HEAD] != GWL_VERSION) return nullptr;
  return f + GWL_HEAD + 1;
}

// What the hub remembers of one node: the sessions it has seen last, each with its highest counter.
struct GwlPeer { struct { uint8_t id[6]; uint32_t top; bool used; } s[4]; uint8_t at; };

// Opens a frame (in place). False: not genuine, or played back. data points into p.
static inline bool gwlOpen(uint8_t *p, GwlAes aes, const uint8_t nodeKey[16], GwlPeer &peer, GwlCtl &c, const uint8_t *&data, uint8_t &n) {
  if (!gwlMac(p)) return false;
  uint8_t *f = p + 1, *q = f + GWL_HEAD, *t = q + GWL_CLEAR;
  uint8_t len = p[0] - 2 - GWL_HEAD - GWL_CLEAR - GWL_TAG;
  uint32_t counter = gwlGet(q + 13, 4);
  int k = -1;
  for (int i = 0; i < 4; i++) if (peer.s[i].used && !memcmp(peer.s[i].id, q + 7, 6)) k = i;
  if (k >= 0 && counter <= peer.s[k].top) return false;
  uint8_t nonce[13]; gwlNonce(nonce, q);
  if (!gwlCcm(false, aes, nodeKey, nonce, f, GWL_HEAD + GWL_CLEAR, t, len, t + len)) return false;
  if (k < 0) { k = peer.at; peer.at = (peer.at + 1) % 4; memcpy(peer.s[k].id, q + 7, 6); peer.s[k].used = true; }
  peer.s[k].top = counter;
  c.seq = gwlGet(t, 4); c.at = (uint16_t)gwlGet(t + 4, 2); c.copy = t[6]; c.flags = t[7]; c.answered = gwlGet(t + 8, 4); c.sent = gwlGet(t + 12, 4); c.falls = t[16];
  data = t + GWL_CTL; n = len - GWL_CTL;
  return true;
}

// ---- when to listen (hub) ----
// anchor: when this node's last regular reading had its sending moment, on the hub's clock. True from a little before each
// next moment until the hub has that reading, or the node has given up on it. Clocks drift: 50 ms an hour or so each way.
static inline bool gwlDue(uint32_t now, uint32_t anchor, uint32_t period, uint32_t early, uint32_t late) {
  if (period < 20000) return false;
  uint32_t since = now - anchor;
  if (since + early < period || since > 20 * period) return false;
  early += period / 10000;
  uint32_t ph = since % period;
  return ph + early >= period || ph <= late;
}

// ---- which radio (node) ----
// How a node starts. It goes private only through a restart that asks for it, so any other start (power, button, crash)
// opens Bluetooth first, where a hub can always reach it.
enum : uint8_t { GWM_BT = 0, GWM_PRIVATE = 1, GWM_DOOR = 2, GWM_FALL = 3 };
static const uint32_t GWM_AFTER_HUB_MS = 180000, GWM_WINDOW_MS = 600000;
static const uint8_t  GWM_MISSES = 3;              // readings in a row without an answer: back to Bluetooth
// How long it stays on Bluetooth after falling back: 30 min, then 2, 6 and 12 h while the private link keeps failing.
static inline uint32_t gwmFallMs(uint8_t falls) { return (falls <= 1 ? 30UL : falls == 2 ? 120UL : falls == 3 ? 360UL : 720UL) * 60000UL; }
// "private" = 2 compares the two links at one spot: 30 readings on each in turn, 10 minutes at least, and no falling back.
static inline uint32_t gwmCompareMs(uint32_t period) { uint32_t t = 30 * period + period / 2; return t < 600000 ? 600000 : t; }
// On Bluetooth: time to go private? compare: gwmCompareMs, or 0. sinceHub: ms since a hub last proved the key (UINT32_MAX: not since the start).
static inline bool gwmGoPrivate(bool wanted, bool linked, bool trial, bool busy, uint8_t how, uint8_t falls, uint32_t up, uint32_t sinceHub, uint32_t compare = 0) {
  if (!wanted || !linked || trial || busy) return false;
  if (compare) return up >= compare;
  if (how == GWM_FALL) return up >= gwmFallMs(falls);
  if (sinceHub != UINT32_MAX) return sinceHub >= GWM_AFTER_HUB_MS;
  return up >= GWM_WINDOW_MS;
}
