// g++ -std=c++17 -O2 -Wall -Wextra -o /tmp/trial trial/link/test/trial_test.cpp && /tmp/trial
#include <cstdio>
#include <cstdlib>
#include <random>
#include "../LinkTrialHub/trial_stats.h"
static int bad = 0;
#define CK(c, m) do { bool ok_ = (c); printf("%s %s\n", ok_ ? "ok  " : "FAIL", m); bad += !ok_; } while (0)

// A whole trial on a made-up link: each Bluetooth copy gets through with chance cb, each private copy with cp, each answer with ca.
struct Out { GsCell b[2], p[2]; GsNode d; };
static Out run(double hours, double cb, double cp, double ca, uint32_t t0, int ppm, double offFrom = -1, double offTo = -1, double restartAt = -1, unsigned seed = 1) {
  std::mt19937 g(seed); auto U = [&] { return std::uniform_real_distribution<>(0, 1)(g); };
  TrialStats s; uint32_t end = (uint32_t)(hours * 3600000); uint32_t boot = 77, seq = 0, base = 1234; uint16_t asked = 0, acked = 0, sent = 0;
  const uint32_t TURN = 180000; int tn = -1; uint8_t link = GL_NONE;
  struct Ev { uint32_t t; uint8_t link, copy; };
  uint32_t nextTurn = 0; bool restarted = false;
  auto at = [&](uint32_t t) { while (nextTurn <= t) { tn++; link = tn & 1; s.listen(link, (tn >> 1) & 1, t0 + nextTurn); nextTurn += TURN; } };
  for (uint32_t cyc = base; cyc < end; cyc += GT_CYCLE_MS + (int)(GT_CYCLE_MS * (double)ppm / 1e6)) {
    double h = cyc / 3600000.0;
    if (restartAt > 0 && h > restartAt && !restarted) { restarted = true; boot = 99; seq = 0; asked = acked = sent = 0; cyc += 3700; }
    bool off = h >= offFrom && h < offTo;
    for (int c = 0; c < GT_COPIES; c++) {
      uint32_t t = cyc + c * GT_BLE_GAP_MS + (uint32_t)(U() * 10); at(t); s.tick(t0 + t);
      if (!off && link == GL_BLE && U() < cb) { GtMsg m{7, (uint16_t)boot, seq, (uint16_t)(t - cyc), (uint8_t)c, 3000, asked, acked, sent}; s.heard(GL_BLE, m, -70, t0 + t); }
    }
    asked++;
    for (int c = 0; c < GT_COPIES; c++) {
      uint32_t t = cyc + GT_PRIV_AT_MS + gtPrivDelay(c); at(t); s.tick(t0 + t); sent++;
      if (!off && link == GL_PRIV && U() < cp) { GtMsg m{7, (uint16_t)boot, seq, (uint16_t)(t - cyc), (uint8_t)c, 3000, asked, acked, sent}; s.heard(GL_PRIV, m, -72, t0 + t); if (U() < ca) { acked++; break; } }
    }
    seq++;
  }
  s.tick(t0 + end);
  Out o; o.d = s.node[0]; for (int b = 0; b < 2; b++) { o.b[b] = o.d.cell[0][b]; o.p[b] = o.d.cell[1][b]; }
  return o;
}
static double loss(const GsCell &c) { return c.due ? 100.0 * (c.due - c.got) / c.due : -1; }

int main() {
  GtMsg m{0xABCD, 0x1234, 0x89ABCDEF, 5040, 3, 2987, 500, 499, 612}, r{}; uint8_t b[GT_LEN], p[64];
  gtPack(m, b); CK(gtUnpack(b, GT_LEN, r) && !memcmp(&m, &r, sizeof m), "message survives packing");
  b[9] ^= 4; CK(!gtUnpack(b, GT_LEN, r), "a changed byte is refused"); b[9] ^= 4;
  uint8_t ad[6] = {1, 2, 3, 4, 5, 0xC6}; uint8_t n = gtBlePdu(ad, b, p);
  CK(n <= 39 && p[1] == n - 2 && n - 8 <= 31, "Bluetooth advert fits in 31 bytes of data");
  CK(p[11] == 3 + GT_LEN && p[12] == 0xFF && p[8] == 2, "advert fields add up");
  n = gt154Frame(9, 0xABCD, b, p); CK(p[0] == n + 1 && p[0] <= 127 && gt154Parse(p, r) && r.seq == m.seq, "private frame survives");
  p[4] ^= 1; CK(!gt154Parse(p, r), "another network's frame is refused");
  CK(GT_PRIV_AT_MS + gtPrivDelay(15) + 20 < GT_PRIV_END_MS && GT_BLE_GAP_MS * 15 + 30 < GT_BLE_END_MS && GT_PRIV_END_MS < GT_CYCLE_MS, "both bursts fit in their windows");

  Out o = run(24, .08, .6, .95, 1000, 40);
  double expB = 100 * pow(.92, 16); GsCell B = gsSum(o.b[0], o.b[1]), P = gsSum(o.p[0], o.p[1]);
  printf("     24 h: Bluetooth %u due, %.1f%% lost (should be near %.1f%%); private %u due, %.2f%% lost, %.2f copies each\n", B.due, loss(B), expB, P.due, loss(P), (double)P.tries / P.got);
  CK(fabs(loss(B) - expB) < 2.5, "Bluetooth loss comes out as put in"); CK(loss(P) < .2, "private loss comes out as put in");
  CK(B.due > 3800 && P.due > 3800, "most readings count"); CK(fabs((double)B.due - P.due) < .1 * B.due, "both links get about the same share");
  CK(o.b[0].due > 1900 && o.b[1].due > 1900 && o.p[0].due > 1900 && o.p[1].due > 1900, "quiet and busy Wi-Fi get the same share");
  CK(gsVerdict(B, P) == GV_BETTER && gsVerdict(P, B) == GV_WORSE, "verdict: private better, and the reverse");
  o = run(24, 1, 1, 1, 1000, -40); B = gsSum(o.b[0], o.b[1]); P = gsSum(o.p[0], o.p[1]);
  CK(loss(B) == 0 && loss(P) == 0, "a perfect link loses nothing, also round each change of turn"); CK(gsVerdict(B, P) == GV_SAME, "verdict: the same");
  o = run(24, 1, 1, 1, 0xFFFFFFFFu - 40000000u, 40); CK(loss(gsSum(o.b[0], o.b[1])) == 0 && loss(gsSum(o.p[0], o.p[1])) == 0 && o.b[0].due > 1900, "the clock's 49-day wrap does no harm");
  o = run(12, 1, 1, 1, 5, 40, -1, -1, 6); CK(loss(gsSum(o.b[0], o.b[1])) == 0 && loss(gsSum(o.p[0], o.p[1])) == 0 && gsSum(o.b[0], o.b[1]).due > 1900, "a node restart isn't a loss");
  o = run(12, 1, 1, 1, 5, 40, 6, 6.5); double l = loss(gsSum(o.b[0], o.b[1])); printf("     half an hour out of range in 12 h: %.1f%% lost\n", l); CK(l > 3 && l < 5.5, "out of range for half an hour: counted as lost once it is back");
  o = run(12, 1, 1, 1, 5, 40, 11, 12); CK(loss(gsSum(o.b[0], o.b[1])) == 0, "a node that went silent for good isn't counted, it is shown as silent");
  o = run(1, .5, .5, 1, 5, 40); CK(gsVerdict(gsSum(o.b[0], o.b[1]), gsSum(o.p[0], o.p[1])) == GV_MORE, "verdict: an hour isn't enough");
  { TrialStats s; s.listen(GL_BLE, 0, 0); GtMsg a{7, 1, 5, 500, 2, 3000, 0, 0, 0}; s.heard(GL_BLE, a, -70, 10500); uint32_t k = s.node[0].anchorMs;
    s.heard(GL_BLE, a, -70, 10900); a.seq = 4; s.heard(GL_BLE, a, -70, 11000); CK(k == 10000 && s.node[0].anchorMs == k && s.node[0].anchorSeq == 5, "old copies handed over again change nothing"); }
  { TrialStats s; uint32_t seq = 0; bool same = true; uint32_t t = 0;                 // settings in turns: set 0 loses every 2nd, the others none
    for (int k = 0; k < 80; k++) { s.set = k % GS_SETS; s.listen(GL_PRIV, k / GS_SETS & 1, t); uint32_t end = t + 61700;
      for (; seq * 10000 + GT_PRIV_END_MS <= end; seq++) { if (seq * 10000 + 5000 < t) continue; if (k % GS_SETS == 0 && seq % 2) continue;
        GtMsg a{7, 1, seq, 5000, (uint8_t)(k % GS_SETS == 1 ? 3 : 0), 3000, 0, 0, 0}; s.tick(seq * 10000 + 5000); s.heard(GL_PRIV, a, -70, seq * 10000 + 5000); }
      t = end; s.tick(t); }
    GsNode &d = s.node[0]; GsCell c[GS_SETS]; uint32_t due = 0, got = 0; for (int i = 0; i < GS_SETS; i++) { c[i] = gsSum(d.by[i][0], d.by[i][1]); due += c[i].due; got += c[i].got; same &= i ? loss(c[i]) == 0 : loss(c[i]) > 35 && loss(c[i]) < 65; }
    GsCell p = gsSum(d.cell[1][0], d.cell[1][1]); printf("     settings: %.0f%% %.0f%% %.0f%% %.0f%% lost, %u each\n", loss(c[0]), loss(c[1]), loss(c[2]), loss(c[3]), c[1].due);
    CK(same && due == p.due && got == p.got, "each setting gets its own losses, and they add up to the link's"); CK(gsPick(c) == 2, "picks the setting that loses least and needs fewest copies"); }
  { TrialStats s; s.listen(GL_PRIV, 0, 0); GtMsg a{7, 0, 0, 0, 0, 3000, 0, 0, 0}; s.heard(GL_PRIV, a, -70, 500); CK(!s.node[0].used, "a call for the hub isn't counted"); }
  printf(bad ? "%d FAILED\n" : "all passed\n", bad); return bad != 0;
}
