// Host test of the case button's press logic (node v0.14.2, hub 0.15.6): btnStep() cut from the node sketch must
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

// Hold the button for ms (polled every step ms from t), then let go; return the release event and count the marks.
static BtnEvent press(BtnState &b, uint32_t &t, uint32_t ms, uint32_t step, int &holdMarks, int &longMarks) {
  holdMarks = longMarks = 0;
  uint32_t end = t + ms;
  for (; (int32_t)(end - t) > 0; t += step) {
    BtnEvent e = btnStep(b, true, false, t);
    if (e == BTN_MARK_HOLD) holdMarks++;
    if (e == BTN_MARK_LONG) longMarks++;
    check(e == BTN_NONE || e == BTN_MARK_HOLD || e == BTN_MARK_LONG, "no action while held");
  }
  BtnEvent r = btnStep(b, false, false, t);
  t += 1000;                                          // well past the quiet time before the next press
  for (int i = 0; i < 3; i++) check(btnStep(b, false, false, t + i) == BTN_NONE, "idle after release");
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
    check(btnStep(b, false, true, t) == BTN_CLICK, "latched short click = click");
    check(btnStep(b, false, true, t + 250) == BTN_NONE, "latch again inside the quiet time = bounce");
    check(btnStep(b, false, true, t + 1000) == BTN_CLICK, "latched click after the quiet time");
    // Bounce on release after a hold: the poll right after sees the latch set by the bounce.
    t += 5000;
    btnStep(b, true, true, t);
    BtnEvent e = BTN_NONE;
    for (uint32_t x = t; x <= t + 3500; x += 250) e = btnStep(b, true, true, x);
    e = btnStep(b, false, true, t + 3750);
    check(e == BTN_HOLD, "hold released");
    check(btnStep(b, false, true, t + 4000) == BTN_NONE, "bounce latch after the hold is not a click");
    // Bounce on press: down, up for a moment, down again: one press, timed from the last touch.
    BtnState c = {};
    uint32_t u = base + 50000;
    btnStep(c, true, false, u);
    check(btnStep(c, false, false, u + 5) == BTN_NONE, "5 ms bounce on press is not a click");
    check(btnStep(c, true, false, u + 10) == BTN_NONE, "down again inside the quiet time ignored");
    check(btnStep(c, true, false, u + 500) == BTN_NONE, "then the real press starts");
    int marks = 0;
    for (uint32_t x = u + 500; x < u + 4000; x += 10) if (btnStep(c, true, false, x) == BTN_MARK_HOLD) marks++;
    check(marks == 1 && btnStep(c, false, false, u + 4000) == BTN_HOLD, "timed from the real press");
    // A button held at power-up (stuck from the start) never acts.
    BtnState d = {};
    for (uint32_t x = 0; x < 40000; x += 250) check(btnStep(d, true, false, base + x) != BTN_MARK_LONG || x < 31000, "stuck from boot");
    check(btnStep(d, false, false, base + 40000) == BTN_NONE, "stuck from boot: nothing on release");
  }
  printf(fails ? "%d FAILURES\n" : "button press: ALL PASS\n", fails);
  return fails ? 1 : 0;
}
