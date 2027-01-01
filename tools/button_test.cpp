// Host test of the case button's press logic (node v0.14.2, hub 0.15.6): BtnState::step() cut from the node sketch must
// turn press lengths into the right action, mark 3 s and 10 s once each while held, ignore bounce and stuck buttons.
//   cd tools
//   python3 -c "s=open('../node/GroundwellNode/GroundwellNode.ino').read(); a=s.index('// ---- button press'); b=s.index('// ---- end button press'); open('node_button.inc','w').write(s[a:b])"
//   g++ -std=c++17 -Wall -Wextra -o button button_test.cpp && ./button
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include "node_button.inc"

static int fails = 0;
static void check(bool ok, const char *what) { if (!ok) { printf("FAIL %s\n", what); fails++; } }

// Hold the button for ms (polled every step ms from t), then let go; return the action it leads to (a click shows up
// BTN_DOUBLE_MS after the release, once no second click came) and count the marks.
static BtnEvent press(BtnState &b, uint32_t &t, uint32_t ms, uint32_t step, int &holdMarks, int &longMarks) {
  holdMarks = longMarks = 0;
  uint32_t end = t + ms;
  for (; (int32_t)(end - t) > 0; t += step) {
    BtnEvent e = b.step(true, false, t);
    if (e == BTN_MARK_HOLD) holdMarks++;
    if (e == BTN_MARK_LONG) longMarks++;
    check(e == BTN_NONE || e == BTN_MARK_HOLD || e == BTN_MARK_LONG, "no action while held");
  }
  BtnEvent r = b.step(false, false, t);
  for (uint32_t x = 20; x <= 1000 && r == BTN_NONE; x += 20) r = b.step(false, false, t + x);   // a click waits for a partner
  t += 1000;                                          // well past the quiet time before the next press
  for (int i = 0; i < 3; i++) check(b.step(false, false, t + i) == BTN_NONE, "idle after release");
  return r;
}

int main() {
  for (uint32_t base : {1000u, 0xFFFFF000u}) {        // also across the millis() wrap at 49.7 days
    for (uint32_t step : {1u, 250u}) {                // the hub polls every loop, the node every 250 ms
      BtnState b = {};
      uint32_t t = base;
      int h, l;
      check(press(b, t, 500, step, h, l) == BTN_CLICK && !h && !l, "0.5 s = click, no marks");
      check(press(b, t, 2750, step, h, l) == BTN_CLICK && !h && !l, "2.75 s = click");
      check(press(b, t, 3250, step, h, l) == BTN_HOLD && h == 1 && !l, "3.25 s = hold, one mark");
      check(press(b, t, 9750, step, h, l) == BTN_HOLD && h == 1 && !l, "9.75 s = hold");
      check(press(b, t, 10250, step, h, l) == BTN_LONG && h == 1 && l == 1, "10.25 s = factory reset, both marks once");
      check(press(b, t, 25000, step, h, l) == BTN_LONG && h == 1 && l == 1, "25 s = factory reset");
      check(press(b, t, 31000, step, h, l) == BTN_NONE, "31 s = stuck button, nothing");
      if (step == 1) check(press(b, t, 10, step, h, l) == BTN_NONE, "10 ms = glitch, nothing");
    }
    // The node's latch: a click shorter than one poll is seen only as "clicked" with the button up.
    BtnState b = {};
    uint32_t t = base;
    check(b.step(false, true, t) == BTN_NONE, "latched short click: waits for a second click");
    check(b.step(false, false, t + 300) == BTN_NONE, "still waiting at 300 ms");
    check(b.step(false, false, t + 620) == BTN_CLICK, "no second click: a click");
    check(b.step(false, true, t + 2000) == BTN_NONE && b.step(false, true, t + 2030) == BTN_NONE, "bounce 30 ms after a click is ignored");
    check(b.step(false, true, t + 2250) == BTN_DOUBLE, "latched second click 250 ms later = double click");
    check(b.step(false, false, t + 3000) == BTN_NONE, "and no click after it");
    // Bounce on release after a hold: the poll right after sees the latch set by the bounce.
    t += 5000;
    b.step(true, true, t);
    BtnEvent e = BTN_NONE;
    for (uint32_t x = t; x <= t + 3500; x += 250) e = b.step(true, true, x);
    e = b.step(false, true, t + 3750);
    check(e == BTN_HOLD, "hold released");
    check(b.step(false, true, t + 4000) == BTN_NONE, "bounce latch after the hold is not a click");
    // Bounce on press: down, up for a moment, down again: one press, timed from the last touch.
    BtnState c = {};
    uint32_t u = base + 50000;
    c.step(true, false, u);
    check(c.step(false, false, u + 5) == BTN_NONE, "5 ms bounce on press is not a click");
    check(c.step(true, false, u + 10) == BTN_NONE, "down again inside the quiet time ignored");
    check(c.step(true, false, u + 500) == BTN_NONE, "then the real press starts");
    int marks = 0;
    for (uint32_t x = u + 500; x < u + 4000; x += 10) if (c.step(true, false, x) == BTN_MARK_HOLD) marks++;
    check(marks == 1 && c.step(false, false, u + 4000) == BTN_HOLD, "timed from the real press");
    // Double click, polled (hub every loop, node every 20 ms while a click waits).
    for (uint32_t st : {1u, 20u}) {
      BtnState q = {};
      uint32_t v = base + 80000, x = v;
      for (; x < v + 120; x += st) check(q.step(true, false, x) == BTN_NONE, "first click held");
      check(q.step(false, false, x) == BTN_NONE, "first click let go: waits");
      for (x += st; x < v + 320; x += st) check(q.step(false, false, x) == BTN_NONE, "gap");
      for (; x < v + 420; x += st) check(q.step(true, false, x) == BTN_NONE, "second click held");
      check(q.step(false, false, x) == BTN_DOUBLE, "double click");
      bool any = false;
      for (x += st; x < v + 2000; x += st) any |= q.step(false, false, x) != BTN_NONE;
      check(!any, "nothing after a double click");
      // Two clicks too far apart: the first is a click (the node restarts on it, so the second never counts).
      BtnState r = {};
      uint32_t y = v + 10000, z = y;
      for (; z < y + 100; z += st) r.step(true, false, z);
      r.step(false, false, z);
      BtnEvent e2 = BTN_NONE;
      for (z += st; z < y + 900 && e2 == BTN_NONE; z += st) e2 = r.step(false, false, z);
      check(e2 == BTN_CLICK, "a slow second click: the first is a click");
      // A click, then a hold: the hold counts, the click is dropped.
      BtnState h = {};
      uint32_t w = v + 20000, u2 = w;
      for (; u2 < w + 100; u2 += st) h.step(true, false, u2);
      h.step(false, false, u2);
      for (u2 += st; u2 < w + 300; u2 += st) check(h.step(false, false, u2) == BTN_NONE, "gap before the hold");
      BtnEvent eh = BTN_NONE; int mk = 0;
      for (; u2 < w + 4000; u2 += st) { BtnEvent k = h.step(true, false, u2); if (k == BTN_MARK_HOLD) mk++; else check(k == BTN_NONE, "nothing but the mark while held"); }
      eh = h.step(false, false, u2);
      check(eh == BTN_HOLD && mk == 1, "click then hold = hold");
      bool any2 = false;
      for (u2 += st; u2 < w + 6000; u2 += st) any2 |= h.step(false, false, u2) != BTN_NONE;
      check(!any2, "and no click after it");
    }
    // A button held at power-up (stuck from the start) never acts.
    BtnState d = {};
    for (uint32_t x = 0; x < 40000; x += 250) check(d.step(true, false, base + x) != BTN_MARK_LONG || x < 31000, "stuck from boot");
    check(d.step(false, false, base + 40000) == BTN_NONE, "stuck from boot: nothing on release");
  }
  printf(fails ? "%d FAILURES\n" : "button press: ALL PASS\n", fails);
  return fails ? 1 : 0;
}
