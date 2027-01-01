// Host test of the hub's status light (v0.21.0): when it shows, and how. Cut from the sketch by the build:
//   python3 -c "s=open('../hub/GroundwellHub/GroundwellHub.ino').read(); a=s.index('// ---- status light (host'); b=s.index('// ---- end status light'); open('hub_led.inc','w').write(s[a:b])"
//   g++ -std=c++17 -Wall -Wextra -o /tmp/led led_test.cpp && /tmp/led
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include "hub_led.inc"
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
struct Seen { int onMs, blinks; };
static Seen watch(uint8_t show, uint32_t ms) {
  Seen s = {0, 0}; bool was = false;
  for (uint32_t t = 0; t < ms; t++) { bool on = ledPattern(show, t); s.onMs += on; s.blinks += on && !was; was = on; }
  return s;
}
int main() {
  // Normal running is dark, and a short cut is not worth a light (the mesh restarts every night).
  CHECK(ledPick(false, false, false, false, 0) == LED_DARK);
  CHECK(ledPick(false, false, false, false, LED_HELP_MS - 1) == LED_DARK);
  CHECK(watch(LED_DARK, 60000).onMs == 0);
  CHECK(ledPick(false, false, false, false, LED_HELP_MS) == LED_HELP);
  // What a person is doing now comes before trouble, and being busy before everything.
  CHECK(ledPick(false, false, false, true, LED_HELP_MS) == LED_LISTEN);
  CHECK(ledPick(false, false, true, true, LED_HELP_MS) == LED_WAIT);
  CHECK(ledPick(false, true, true, true, 0) == LED_BUSY);
  CHECK(ledPick(true, false, false, false, 0) == LED_BUSY);
  // Each rhythm, over 20 s. All start lit, so a new state shows at once.
  CHECK(watch(LED_BUSY, 20000).blinks == 50);
  CHECK(watch(LED_WAIT, 20000).blinks == 10 && watch(LED_WAIT, 20000).onMs == 10000);
  CHECK(watch(LED_LISTEN, 20000).blinks == 20 && watch(LED_LISTEN, 20000).onMs == 2400);
  CHECK(watch(LED_HELP, 20000).blinks == 2 && watch(LED_HELP, 20000).onMs == 2000);
  for (uint8_t s : {LED_BUSY, LED_WAIT, LED_LISTEN, LED_HELP}) CHECK(ledPattern(s, 0));
  int n = 0; bool was = false;
  for (uint32_t t = 0; t < LED_DONE_MS; t++) { bool on = ledDone(t); n += on && !was; was = on; }
  CHECK(n == 3 && !was);
  printf(fails ? "%d FAILED\n" : "status light: all passed\n", fails);
  return fails ? 1 : 0;
}
