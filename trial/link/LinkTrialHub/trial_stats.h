#pragma once
// Counting for the link trial. Plain C++, tested on a computer (test/trial_test.cpp).
//
// The node sends every reading over both links. The hub listens to one link at a time, in turns, so neither is slowed by
// the other. A reading counts for a link only if the hub listened to that link for the whole time the node was sending on
// it. It is "lost" if not one copy came through.
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "trial_packet.h"

enum : uint8_t { GL_BLE = 0, GL_PRIV = 1, GL_NONE = 2 };

static const int GS_SETS = 4;         // settings of the private link that can be tried against each other
struct GsCell { uint32_t due, got, tries; int32_t rssi; };     // tries: which copy came through first (1 = the first one), summed over got
struct GsNode {
  uint16_t id, boot;
  bool used;
  uint32_t anchorSeq, anchorMs;      // this cycle began at this time on the hub's clock
  uint32_t judge;                    // next cycle to judge
  uint32_t lastMs;                   // last heard, on either link
  uint16_t mv, asked, acked, sent;   // the node's own counts
  uint32_t seen[2][16];              // cycle + 1 heard on each link, by cycle % 16
  uint8_t  first[2][16];
  int8_t   rs[2][16];
  int8_t   lastCopy, lastLink;
  GsCell   cell[2][2];               // [link][0 quiet Wi-Fi, 1 busy Wi-Fi]
  uint16_t held[2][2];               // readings lost since it was last heard: counted once it is heard again
  GsCell   by[GS_SETS][2];           // the private link again, by setting
  uint16_t heldBy[GS_SETS][2];
};
struct GsTurn { uint8_t link, busy; uint32_t from, to; bool open; uint8_t set; };

class TrialStats {
 public:
  static const int N = 4, TURNS = 6;
  GsNode node[N];
  TrialStats() { clear(); }
  void clear() { memset(node, 0, sizeof node); memset(turn, 0, sizeof turn); nt = 0; }
  void clearCells() { for (auto &d : node) { memset(d.cell, 0, sizeof d.cell); memset(d.held, 0, sizeof d.held); memset(d.by, 0, sizeof d.by); memset(d.heldBy, 0, sizeof d.heldBy); } }

  void listen(uint8_t link, uint8_t busy, uint32_t now) {       // from now on the hub listens to this link (GL_NONE: to neither)
    if (nt && turn[(nt - 1) % TURNS].open) { GsTurn &t = turn[(nt - 1) % TURNS]; t.to = now; t.open = false; }
    if (link == GL_NONE) return;
    turn[nt % TURNS] = {link, busy, now, now, true, set}; nt++;
  }

  uint8_t set = 0;                                  // the private link's setting for the turns that follow (see GS_SETS)

  void heard(uint8_t link, const GtMsg &m, int8_t rssi, uint32_t now) {
    if (!m.boot) return;                                        // a node calling for the hub: answered, not counted
    GsNode *d = find(m.node);
    if (!d) return;
    if (d->used && d->boot == m.boot) {                         // an old copy the Bluetooth library hands over again: no news
      int32_t ds = (int32_t)(m.seq - d->anchorSeq);
      if ((ds < 0 && ds >= -2) || (ds == 0 && link == d->lastLink && m.copy <= d->lastCopy) || (ds == 0 && link == GL_BLE && d->lastLink == GL_PRIV)) return;
    }
    uint32_t began = now - m.at;
    if (d->boot != m.boot || !d->used || (int32_t)(m.seq - d->anchorSeq) < -2) {     // new, or it restarted: start afresh from here
      d->used = true; d->boot = m.boot; d->judge = m.seq; memset(d->seen, 0, sizeof d->seen); memset(d->held, 0, sizeof d->held); memset(d->heldBy, 0, sizeof d->heldBy);
    }
    if ((int32_t)(m.seq - d->judge) > 360) d->judge = m.seq;    // an hour away: not a loss of the link, the node was off
    d->anchorSeq = m.seq; d->anchorMs = began; d->lastMs = now; d->lastCopy = m.copy; d->lastLink = link;
    d->mv = m.mv; d->asked = m.privAsked; d->acked = m.privAcked; d->sent = m.privSent;
    int k = m.seq % 16;
    if (d->seen[link][k] != m.seq + 1) { d->seen[link][k] = m.seq + 1; d->first[link][k] = m.copy; d->rs[link][k] = rssi; }
    for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) { d->cell[a][b].due += d->held[a][b]; d->held[a][b] = 0; }
    for (int c = 0; c < GS_SETS; c++) for (int b = 0; b < 2; b++) { d->by[c][b].due += d->heldBy[c][b]; d->heldBy[c][b] = 0; }
  }

  void tick(uint32_t now) {
    for (auto &d : node) {
      if (!d.used) continue;
      while ((int32_t)(now - began(d, d.judge)) > (int32_t)GT_CYCLE_MS + 300) { judge(d, d.judge, now); d.judge++; }
    }
  }

  // Seconds since a node was last heard.
  static uint32_t quietS(const GsNode &d, uint32_t now) { return (now - d.lastMs) / 1000; }

 private:
  GsTurn turn[TURNS]; uint32_t nt;
  GsNode *find(uint16_t id) {
    for (auto &d : node) if (d.used && d.id == id) return &d;
    for (auto &d : node) if (!d.used) { memset(&d, 0, sizeof d); d.id = id; return &d; }
    return nullptr;
  }
  static uint32_t began(const GsNode &d, uint32_t seq) { return d.anchorMs + (seq - d.anchorSeq) * GT_CYCLE_MS; }
  int busyIf(uint8_t link, uint32_t a, uint32_t b, uint32_t now) const {     // busy (bit 0) and setting, if one turn on this link covered a..b, else -1
    for (uint32_t i = nt > TURNS ? nt - TURNS : 0; i < nt; i++) {
      const GsTurn &t = turn[i % TURNS]; uint32_t to = t.open ? now : t.to;
      if (t.link == link && (int32_t)(a - t.from) >= 0 && (int32_t)(to - b) >= 0) return t.busy | t.set << 1;
    }
    return -1;
  }
  void judge(GsNode &d, uint32_t seq, uint32_t now) {
    uint32_t t0 = began(d, seq); int k = seq % 16;
    for (uint8_t l = 0; l < 2; l++) {
      int b = l == GL_BLE ? busyIf(l, t0 - 60, t0 + GT_BLE_END_MS, now) : busyIf(l, t0 + GT_PRIV_AT_MS - 60, t0 + GT_PRIV_END_MS, now);
      if (b < 0) continue;
      GsCell *y = l == GL_PRIV ? &d.by[b >> 1][b & 1] : nullptr; uint16_t *hy = y ? &d.heldBy[b >> 1][b & 1] : nullptr; b &= 1;
      if (d.seen[l][k] == seq + 1) { GsCell &c = d.cell[l][b]; c.due++; c.got++; c.tries += d.first[l][k] + 1; c.rssi += d.rs[l][k]; if (y) { y->due++; y->got++; y->tries += d.first[l][k] + 1; y->rssi += d.rs[l][k]; } }
      else { if (d.held[l][b] < 65535) d.held[l][b]++; if (hy && *hy < 65535) (*hy)++; }
    }
  }
};

static inline GsCell gsSum(const GsCell &a, const GsCell &b) { return {a.due + b.due, a.got + b.got, a.tries + b.tries, a.rssi + b.rssi}; }

// The setting that lost the least; if two are level, the one that needed fewer copies. Clearly better only: otherwise the first.
static inline int gsPick(const GsCell c[GS_SETS]) {
  int best = 0;
  for (int i = 1; i < GS_SETS; i++) {
    if (c[i].due < 20 || !c[i].got) continue;
    if (c[best].due < 20 || !c[best].got) { best = i; continue; }
    float li = (float)(c[i].due - c[i].got) / c[i].due, lb = (float)(c[best].due - c[best].got) / c[best].due;
    float ti = (float)c[i].tries / c[i].got, tb = (float)c[best].tries / c[best].got;
    if (li < lb - .02f || (li < lb + .02f && ti < tb - .3f)) best = i;
  }
  return best;
}

// Is private worse, better, or too close to call? 95% margin on the difference of the two loss rates (with a count added to
// each side, so "no losses at all" still has a margin).
enum : uint8_t { GV_MORE = 0, GV_SAME = 1, GV_BETTER = 2, GV_WORSE = 3 };
static inline uint8_t gsVerdict(const GsCell &ble, const GsCell &priv, float *diff = nullptr, float *margin = nullptr) {
  float nb = ble.due + 2.0f, np = priv.due + 2.0f, pb = (ble.due - ble.got + 1.0f) / nb, pp = (priv.due - priv.got + 1.0f) / np;
  float d = pp - pb, m = 1.96f * sqrtf(pb * (1 - pb) / nb + pp * (1 - pp) / np);
  if (diff) *diff = d * 100;
  if (margin) *margin = m * 100;
  if (ble.due < 300 || priv.due < 300) return GV_MORE;
  return d > m ? GV_WORSE : d < -m ? GV_BETTER : GV_SAME;
}
