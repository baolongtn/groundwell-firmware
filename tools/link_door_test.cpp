// Host test of the node's link door (v0.17.0): when a burst takes a connection. Cut from the sketch by the build:
//   python3 -c "s=open('../node/GroundwellNode/GroundwellNode.ino').read(); a=s.index('// ---- link door'); b=s.index('// ---- end link door'); open('link_door.inc','w').write(s[a:b])"
//   g++ -std=c++17 -Wall -o /tmp/door link_door_test.cpp && /tmp/door
#include <cstdint>
#include <cstdio>
static const uint32_t DOOR_MS = 10UL * 60 * 1000;
#include "link_door.inc"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
// A day of readings every `every` ms after the 10 minutes that follow a restart: how many bursts are doors, and the longest wait for one.
static int day(uint32_t every, uint32_t &worst, int &n) {
  uint32_t last = 0, now = 0; int doors = 0; worst = 0; n = 0;
  for (now = every; now < 86400000u; now += every) {
    n++;
    uint32_t since = now - last;
    if (linkDoor(true, false, false, UINT32_MAX, since, every)) { doors++; if (since > worst) worst = since; last = now; }
  }
  return doors;
}
int main() {
  CHECK(linkDoor(false, false, false, UINT32_MAX, 0, 60000));          // not linked: always
  CHECK(linkDoor(true, true, false, UINT32_MAX, 60000, 60000));        // just restarted
  CHECK(linkDoor(true, false, true, UINT32_MAX, 60000, 60000));        // on trial, or FAST
  CHECK(linkDoor(true, false, false, 120000, 60000, 60000));           // its hub was in 2 minutes ago: a move or an update goes on
  CHECK(!linkDoor(true, false, false, 11 * 60000, 60000, 60000));
  CHECK(linkDoor(true, false, false, UINT32_MAX, UINT32_MAX, 60000));  // never opened yet
  uint32_t w; int n;
  int d = day(60000, w, n);
  CHECK(w == 600000 && d >= 143 && d <= 144);                          // one burst in ten, never more than 10 minutes apart
  printf("60 s readings: %d doors in %d bursts a day\n", d, n);
  d = day(300000, w, n); CHECK(w == 600000);
  d = day(1800000, w, n); CHECK(d == n);                               // a 30 minute node: every burst
  d = day(5000, w, n); CHECK(w <= 600000 && d < 150);
  printf(fails ? "%d FAILURES\n" : "link door: all passed\n", fails);
  return fails ? 1 : 0;
}
