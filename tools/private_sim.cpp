// The private link over days: the hub's own code for when to listen and what to count, against model nodes that follow
// gw_link.h's rules. Radio chances are set low on purpose. From the tools folder:
//   python3 private_sim_extract.py && g++ -std=c++17 -O2 -Wall -Wno-unused -o /tmp/privsim private_sim.cpp && /tmp/privsim
#include "private_stand.inc"
#include <random>
#include <tuple>
#include <algorithm>
static uint32_t NODE_INTERVAL_MS = 60000; static const uint32_t CLIMATE_MS = 60000;
#include "../hub/GroundwellHub/bthome.h"
SemaphoreHandle_t lock; Preferences prefs;
volatile uint32_t advHeard = 0, advFresh = 0, advTotal = 0, freshTotal = 0;
uint8_t hSlot = 0, hSlots = 1; uint32_t hSlotAt = 0;
#include "hub_packet.inc"
#include "../hub/GroundwellHub/gw_link.h"
static uint8_t listenMode = LISTEN_BASE; static bool jobBusy = false, otaBusy = false;
struct { int status() { return 3; } } WiFi;
#define WL_CONNECTED 3
#include "private_peers.inc"
#include "private_turns.inc"

static std::mt19937 rg(7);
static bool chance(double p) { return std::uniform_real_distribution<>(0, 1)(rg) < p; }
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

struct Sim {
  struct N {
    char mac[18]; bool want = true; double ppm = 0; uint8_t how = GWM_BT, falls = 0, miss = 0, pid = 0; bool priv = false, up = false, conn = false;
    uint64_t upAt = 0, next = 0, hubIn = 0, t0 = 0; bool on = false; int copy = 0; uint32_t seq = 0, answered = 0;
    uint64_t btEnd = 0, btNext = 0; bool door = false; uint32_t made = 0, doors = 0, fallsAll = 0, sent = 0;
  } n[8];
  int N_ = 1; double q = 1; bool hubPriv = true, oldHub = false; uint64_t hubAt = 0, hubOffFrom = 0, hubOffTo = 0; uint32_t got = 0, per = 60000;
  uint64_t highMs = 0, offMs = 0, tot = 0; uint8_t pm = PRIV_OFF; uint64_t jobEnd = 0; int jobN = -1; uint32_t rx0 = 0;
  void hubReset(uint64_t t) {
    hubAt = t; memset(nodes, 0, sizeof nodes); memset(nodePriv, 0, sizeof nodePriv); memset(privPeers, 0, sizeof privPeers); memset(nodeSet, 0, sizeof nodeSet); memset(sensors, 0, sizeof sensors);
    memset(nodeDay, 0, sizeof nodeDay);
    qCount = cCount = lCount = sCount = 0; jobBusy = false; bleHardUntil = 0; pm = PRIV_OFF; listenMode = LISTEN_BASE; fakeMs = 1;
  }
  void restart(N &x, uint64_t t, uint8_t how, uint32_t wait) {
    x.up = false; x.upAt = t + 600 + rg() % 1400; x.how = how; x.on = false; x.btEnd = 0;
    x.next = how == GWM_PRIVATE && wait > 1500 ? x.upAt + wait - 1000 : x.upAt + 300;
    x.priv = how == GWM_PRIVATE; x.hubIn = 0; x.miss = 0;
    if (how == GWM_DOOR) x.doors++;
    if (how == GWM_FALL) x.fallsAll++;
  }
  PrivPeer *peer(const char *m) { PrivPeer *f = nullptr; for (auto &p : privPeers) { if (p.used && !strcmp(p.mac, m)) return &p; if (!p.used && !f) f = &p; } if (f) { memset(f, 0, sizeof *f); f->used = true; strcpy(f->mac, m); } return f; }
  void hear(N &x, bool priv, bool conn) { int i = findNode(x.mac, false); uint32_t a = i < 0 ? 0 : nodes[i].rx; BTHomePacket p; memset(&p, 0, sizeof p); p.hasPid = true; p.pid = x.pid; p.hasMoist = true; p.moist = 40; p.hasVolt = true; p.volt = 3;
    handlePacket(x.mac, -72, 1, conn, p, false, priv); i = findNode(x.mac, false); if (i >= 0 && nodes[i].rx > a) got++; }
  void run(double hours, uint64_t start = 0) {
    mineOnlyMode = true; mineN = 0; for (int i = 0; i < N_; i++) { snprintf(n[i].mac, 18, "C0:00:00:00:00:%02X", i + 1); mineEdit(n[i].mac, true); n[i].next = 1000 + rg() % per; n[i].upAt = 500; n[i].ppm = (int)(rg() % 81) - 40; }
    hubReset(0); uint64_t slot = 0;
    for (uint64_t t = 0; t < (uint64_t)(hours * 3600000); t += 10) {
      bool hubUp = !(t >= hubOffFrom && t < hubOffTo); if (t == hubOffTo && hubOffTo) { hubReset(t); slot = 0; }
      if (hubUp) {
        fakeMs = (uint32_t)(t - hubAt) + 1;
        if (fakeMs - slot >= 300000) { slot = fakeMs; rotateHealthSlot(); }
        if (t % 100 == 0) listenMode = listenWant(fakeMs, false);
        pm = hubPriv && !oldHub ? privWant(fakeMs) : PRIV_OFF; tot += 10; highMs += pm == PRIV_HIGH ? 10 : 0; offMs += pm == PRIV_OFF ? 10 : 0;
        if (jobBusy && t >= jobEnd) { jobBusy = false; int i = findNode(n[jobN].mac, false); if (i >= 0) { nodes[i].nextCheckAt = (fakeMs + 86400000) | 1; nodeSet[i].repMs = per; strcpy(nodeSet[i].rb, n[jobN].want ? "v=3;t=0;c=1:60,28:1" : "v=0;t=0;c="); } n[jobN].conn = false; n[jobN].hubIn = t; }
      }
      for (int k = 0; k < N_; k++) {
        N &x = n[k];
        if (!x.up) { if (t >= x.upAt) x.up = true; else continue; }
        if (t >= x.next) {                            // a reading
          uint64_t beat = x.next; x.next += per + (int64_t)(per * x.ppm / 1e6) + (rg() % 3 - 1);
          x.pid++; x.seq++; x.made++;
          if (x.priv) { x.on = true; x.copy = 0; x.t0 = beat + GWL_SEND_AT_MS; }
          else { x.btEnd = t + 1000 + 4000; x.btNext = t + 1000; x.door = true; }
        }
        if (x.priv && x.on && t >= x.t0 + gwlDelay(x.copy, (uint32_t)rg())) {
          x.sent++; bool heard = hubUp && chance(q * (pm == PRIV_HIGH ? .9 : pm == PRIV_LOW ? .35 : 0)), ans = false, door = false;
          if (heard) {
            PrivPeer *p = peer(x.mac); int i = findNode(x.mac, false);
            door = i >= 0 && nodePriv[i] && fakeMs > 60000 && !jobBusy && (!nodes[i].nextCheckAt || (int32_t)(fakeMs - nodes[i].nextCheckAt) >= 0);
            bool fresh = !p->at || p->seq != x.seq; p->at = fakeMs | 1; p->seq = x.seq; p->anchor = fakeMs - (uint32_t)(t - x.t0); p->anchored = true;
            if (fresh) { hear(x, true, false); if (door) bleHardUntil = (fakeMs + 25000) | 1; }
            ans = chance(.5 + .5 * q);
          }
          x.copy++;
          if (ans) { x.on = false; x.miss = 0; if (++x.answered >= 60) x.falls = 0; if (door) { restart(x, t, GWM_DOOR, 0); continue; } }
          else if (x.copy >= GWL_COPIES) { x.on = false; if (++x.miss >= GWM_MISSES) { if (x.falls < 15) x.falls++; restart(x, t, GWM_FALL, 0); continue; } }
        }
        if (!x.priv && x.btEnd && t >= x.btNext && t < x.btEnd && !x.conn) {
          x.btNext += 250 + rg() % 11;
          if (hubUp && !jobBusy && chance(q * (listenMode == LISTEN_HARD ? .5 : listenMode == LISTEN_BASE ? .17 : 0))) {
            hear(x, false, true); int i = findNode(x.mac, false);
            if (i >= 0 && fakeMs > 60000 && (!nodes[i].nextCheckAt || (int32_t)(fakeMs - nodes[i].nextCheckAt) >= 0)) { jobBusy = true; jobN = k; jobEnd = t + 6000; x.conn = true; }
          }
        }
        uint64_t left = x.next > t ? x.next - t : 0;
        if (!x.priv && left > 2000 && left < per - 8000 && gwmGoPrivate(x.want, true, false, x.conn, x.how, x.falls, (uint32_t)(t - x.upAt), x.hubIn ? (uint32_t)(t - x.hubIn) : UINT32_MAX)) restart(x, t, GWM_PRIVATE, left);
      }
    }
  }
  uint32_t made() { uint32_t m = 0; for (int i = 0; i < N_; i++) m += n[i].made; return m; }
  double lost() { return 100.0 * (made() - got) / made(); }
  void say(const char *w) {
    uint32_t d = 0, f = 0, s = 0, ans = 0; int pr = 0; for (int i = 0; i < N_; i++) { d += n[i].doors; f += n[i].fallsAll; s += n[i].sent; ans += n[i].answered; pr += n[i].priv; }
    printf("%-46s %6u readings, %5.2f%% lost, %.2f tries, %u doors, %u falls, %d of %d private at the end; high %.2f%%, off %.1f%%\n", w, made(), lost(), ans ? (double)s / ans : 0, d, f, pr, N_, 100.0 * highMs / tot, 100.0 * offMs / tot);
  }
};

// Nodes that send in the same instant, to the 0.1 ms. Two frames that overlap are both lost (the worst case: really the
// stronger one often gets through). Their clocks differ by a few millionths, so they stay in step for a long time.
struct Crowd { uint32_t made = 0, lost = 0, falls = 0; double tries = 0; };
static Crowd crowd(int n, double spreadMs, double ppm, double q, bool pick, double hours) {
  struct M { double next, t; uint8_t mac[6]; uint32_t seq = 0; int copy = -1, run = 0; double ppm; } m[32]; Crowd r;
  for (int i = 0; i < n; i++) { m[i].next = 1000 + spreadMs * i; m[i].ppm = ppm * i; for (auto &b : m[i].mac) b = (uint8_t)rg(); }
  auto delay = [&](M &x) { int c = x.copy; return pick ? (double)gwlDelay(c, gwlPick(x.mac, x.seq, c)) : c == 0 ? 0. : c == 1 ? 8. : c == 2 ? 20. : c == 3 ? 40. : 40. + (c - 3) * 300; };
  const double AIR = 3.2;
  for (double beat = 0; beat < hours * 60; beat++) {
    for (int i = 0; i < n; i++) { m[i].copy = 0; m[i].seq++; m[i].t = m[i].next; m[i].next += 60000 * (1 + m[i].ppm / 1e6); r.made++; }
    for (;;) {                                        // the next frame on the air, and whoever talks over it
      int k = -1; for (int i = 0; i < n; i++) if (m[i].copy >= 0 && (k < 0 || m[i].t < m[k].t)) k = i;
      if (k < 0) break;
      int hit[32], h = 0; double end = m[k].t + AIR; hit[h++] = k;
      for (bool more = true; more;) { more = false; for (int i = 0; i < n; i++) { bool in = false; for (int j = 0; j < h; j++) in |= hit[j] == i; if (!in && m[i].copy >= 0 && m[i].t < end) { end = std::max(end, m[i].t + AIR); hit[h++] = i; more = true; } } }
      for (int j = 0; j < h; j++) { M &x = m[hit[j]]; double t0 = x.t - delay(x); r.tries++;
        if (h == 1 && chance(q)) { x.copy = -1; x.run = 0; continue; }
        if (++x.copy >= GWL_COPIES) { x.copy = -1; r.lost++; if (++x.run >= GWM_MISSES) { r.falls++; x.run = 0; } continue; }
        x.t = t0 + delay(x); }
    }
  }
  return r;
}

int main() {
  for (auto [n, spread, ppm, q, w] : {std::tuple{2, 0., 1., .9, "2 nodes in the same instant, clocks 1 ppm apart"}, {8, 0., 2., .9, "8 nodes in the same instant"}, {8, 2., 2., .9, "8 nodes, 2 ms apart"}, {8, 0., 2., .35, "8 nodes in the same instant, poor signal"}, {16, 0., 1., .9, "two homes with 8 each, all in the same instant"}}) {
    Crowd a = crowd(n, spread, ppm, q, false, 24), b = crowd(n, spread, ppm, q, true, 24);
    printf("%-50s fixed repeats: %5.2f%% lost, %u falls.  By chance: %5.2f%% lost, %u falls, %.2f tries\n", w, 100. * a.lost / a.made, a.falls, 100. * b.lost / b.made, b.falls, b.tries / b.made);
    CHECK(100. * b.lost / b.made < (q < .5 ? 2 : .1) && b.falls == 0);
  }
  { Sim s; s.run(72); s.say("one node, good signal, 3 days"); CHECK(s.lost() < .5 && s.n[0].priv && s.n[0].fallsAll == 0 && s.n[0].doors >= 2); CHECK(100.0 * s.highMs / s.tot < 2 && 100.0 * s.offMs / s.tot > 85);
    int i = findNode(s.n[0].mac, false); uint32_t rx, lo; daySum(i, rx, lo); printf("     the hub says: %u heard, %u lost in a day; %u lost in all, %u missing in truth\n", rx, lo, nodes[i].lost, s.made() - s.got); CHECK(rx > 1300 && nodes[i].lost + 3 >= s.made() - s.got && nodes[i].lost <= s.made() - s.got); }
  { Sim s; s.N_ = 8; s.run(48); s.say("eight nodes, good signal, 2 days"); CHECK(s.lost() < 1); for (int i = 0; i < 8; i++) CHECK(s.n[i].priv); CHECK(100.0 * s.highMs / s.tot < 8); }
  for (double q : {.35, .2, .12}) {                   // a weak signal: no worse than Bluetooth alone at the same spot
    Sim b; b.N_ = 4; b.q = q; for (auto &x : b.n) x.want = false; b.run(48); char t[60]; snprintf(t, sizeof t, "four nodes, %.0f%% get through, Bluetooth only", q * 100); b.say(t); double was = b.lost();
    Sim s; s.N_ = 4; s.q = q; s.run(48); snprintf(t, sizeof t, "four nodes, %.0f%% get through, private", q * 100); s.say(t); CHECK(s.lost() < was + 1.5);
  }
  for (uint32_t per : {300000u, 1800000u}) {           // slow readings: no worse than Bluetooth alone
    Sim b; b.N_ = 2; b.per = per; for (auto &x : b.n) x.want = false; b.run(240); char t[60]; snprintf(t, sizeof t, "a reading every %u min, 10 days, Bluetooth only", per / 60000); b.say(t);
    Sim s; s.N_ = 2; s.per = per; s.run(240); snprintf(t, sizeof t, "a reading every %u min, 10 days, private", per / 60000); s.say(t); CHECK(s.lost() < b.lost() + 1.5);
  }
  { Sim s; s.N_ = 2; s.oldHub = true; s.run(48); s.say("a hub without the private link"); CHECK(s.lost() < 3 && s.n[0].fallsAll >= 3 && s.n[0].fallsAll <= 9); }
  { Sim s; s.N_ = 3; s.hubOffFrom = 20 * 3600000ull; s.hubOffTo = 20 * 3600000ull + 20000; s.run(40); s.say("the hub restarts (20 s)"); CHECK(s.lost() < 1.5); for (int i = 0; i < 3; i++) CHECK(s.n[i].priv); }
  { Sim s; s.N_ = 3; s.hubOffFrom = 20 * 3600000ull; s.hubOffTo = 22 * 3600000ull; s.run(40); double away = 100.0 * 120 * 3 / s.made(); s.say("the hub is off for 2 hours"); CHECK(s.lost() < away + 2); for (int i = 0; i < 3; i++) CHECK(s.n[i].priv); }
  { Sim s; s.n[0].want = false; s.run(24); s.say("switched off: Bluetooth, as before"); CHECK(s.lost() < .5 && !s.n[0].priv && s.n[0].sent == 0 && s.highMs == 0); }
  strcpy(nodeSet[0].rb, "v=1;c=128:1"); CHECK(!privMeant(0)); strcpy(nodeSet[0].rb, "v=1;c=28:10"); CHECK(!privMeant(0)); strcpy(nodeSet[0].rb, "v=1;c=5:4,28:1;x=0"); CHECK(privMeant(0)); strcpy(nodeSet[0].rb, "v=1;c=28:2"); CHECK(privMeant(0)); strcpy(nodeSet[0].rb, "v=1;c=28:0"); CHECK(!privMeant(0));
  if (fails) printf("%d FAILURES\n", fails); else puts("private sim: ALL PASS");
  return fails ? 1 : 0;
}
