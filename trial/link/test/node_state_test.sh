#!/bin/bash
# The node's way in and out of the trial (ltBoot, ltTick, ltClick in link_trial.h), run against stand-ins for the chip.
set -e
H="$(dirname "$0")/../../../node/GroundwellNode/link_trial.h"; T=$(mktemp -d)
{ cat <<'C'
#include <cstdint>
#include <cstdio>
#include <functional>
C
grep -E '^enum : uint8_t|^static const uint8_t LT_|^static const uint32_t LT_' "$H"
cat <<'C'
static uint8_t reg; static uint32_t nowMs; struct Reset {}; static std::function<uint8_t(uint32_t)> hub; static int bad = 0; static bool ran;
static uint8_t ltGet() { return reg; } static void ltSet(uint8_t v) { reg = v; } static uint32_t millis() { return nowMs; }
static uint8_t ltState() { return reg >> 6; } static void flash(int) {} static void randomSeed(uint32_t) {} static uint32_t ltRandom() { return 1; }
static uint8_t sn154; static void guardOn() {} static void guardOff() {} static void radioReset() {} static void hfOff() {} static void delay(int) {}
static uint8_t ltCall(uint32_t ms) { return hub(ms); } static void ltRestart() { throw Reset(); } static void ltRun() { ran = true; throw Reset(); }
struct { void println(const char *) {} void flush() {} template <class... A> void printf(A...) {} } Serial; static int dSent, dBusy, dStuck, dAnswer, dOther, dBadSum; struct { uint32_t POWER; } radio_, *NRF_RADIO = &radio_;
C
sed -n '/^\/\/ At every start, before/,$p' "$H"
cat <<'C'
static void CK(bool ok, const char *w) { printf("%s %s\n", ok ? "ok  " : "FAIL", w); bad += !ok; }
static bool boot() { ran = false; try { ltBoot(); } catch (Reset &) {} return ran; }               // true: the trial ran
static bool tick(uint32_t ms, bool busy = false) { nowMs = ms; try { ltTick(busy); } catch (Reset &) { return true; } return false; }
int main() {
  auto none = [](uint32_t) { return 0; }; auto yes = [](uint32_t) { return LT_ANSWER; }; auto back = [](uint32_t) { return LT_GO_BACK; };
  int calls = 0; hub = [&](uint32_t) { calls++; return 0; };
  reg = 0; CK(!boot() && !calls, "first start: a normal node at once, no call");
  CK(!tick(60000) && !tick(899000), "nothing in the first 15 minutes"); CK(!tick(2000000, true), "not while a hub is connected");
  CK(tick(900000) && !boot() && calls == 1 && ltState() == LT_IDLE, "then it calls; no answer: a normal node");
  hub = yes; CK(tick(900000) && boot() && ltState() == LT_IN, "the trial hub answers: the trial runs");
  CK(boot() && ltState() == LT_IN, "a hang or a click in the trial: it finds the hub and goes on");
  hub = none; CK(!boot() && ltState() == LT_DONE, "the trial hub is gone: done, asks for the normal firmware");
  CK(!tick(90000000) && !boot() && ltState() == LT_DONE, "done stays done");
  hub = yes; ltClick(); CK(boot() && ltState() == LT_IN, "a click near the trial hub starts it again");
  hub = back; CK(!boot() && ltState() == LT_DONE, "the hub says go back: done");
  reg = 0; hub = back; ltClick(); CK(!boot() && ltState() == LT_DONE, "called while the hub is going back: done");
  reg = 0; hub = none; int n = 0; while (tick(900000) && n < 100) { boot(); n++; } CK(ltState() == LT_DONE && n >= 31 && n <= 33, "no trial hub for 8 hours: stops calling, asks for the normal firmware");
  reg = 0; hub = yes; ltClick(); n = 0; while (boot() && n < 50) n++; CK(n < 10 && ltState() == LT_DONE, "crashes again and again: gives up, a normal node");
  reg = 0; CK(!boot() && ltState() == LT_IDLE, "supply lost: a normal node, and it calls again later");
  return bad ? 1 : 0;
}
C
} > $T/t.cpp
g++ -std=c++17 -O1 -Wall -Wno-unused -o $T/t $T/t.cpp && $T/t
