// Host test for the hub's event records and operation traces (hub/GroundwellHub/evr.h, v0.13.6).
//   g++ -std=c++17 -Wall -Wextra -Itools/host -DEVR_MIN_SEV=0 -o /tmp/evr_test tools/evr_test.cpp && /tmp/evr_test
//   g++ -std=c++17 -Wall -Wextra -Itools/host -o /tmp/evr_floor tools/evr_test.cpp && /tmp/evr_floor
// The first build keeps every record and checks the ring; the second (the hub's default, v0.15.6) checks that
// records below EVR_MIN_SEV are compiled out.
// Checks: records are numbered and kept across a crash or software restart but not a power cut; the ring keeps
// the newest EVR_LEN; routine checks keep only their result; an update's steps are dispatched, confirmed or failed
// in order; the confirmation at the next check closes the update.
#include <ctime>
#include "host/Arduino.h"
uint32_t fakeMs = 1000;
std::vector<std::string> serialLines;
FakeSerial Serial;
#include "host/esp_system.h"
esp_reset_reason_t fakeReset = ESP_RST_POWERON;
static time_t fakeTime(void *) { return 1800000000; }
#define time(x) fakeTime(x)
#include "../hub/GroundwellHub/evr.h"

static int fails = 0, passes = 0;
static void check(bool ok, const char *what) { printf("%s %s\n", ok ? "PASS" : "FAIL", what); ok ? passes++ : fails++; }
static const Evr &rec(int k) { return evrs.e[(evrs.head - 1 - k + EVR_LEN) % EVR_LEN]; }   // 0 = newest
static int kept(const char *name) { int n = 0; for (int k = 0; k < evrs.count; k++) if (!strcmp(rec(k).name, name)) n++; return n; }

int main() {
#if EVR_MIN_SEV > 0
  memset(&evrs, 0, sizeof evrs); fakeReset = ESP_RST_POWERON; evrInit();
  evr(M_NODE, S_ACT_LO, "LOW", "dropped");
  evr(M_HUB, S_DIAG, "LOWER", "dropped");
  evr(M_WIFI, S_ACT_HI, "MILESTONE", "kept");
  evr(M_WIFI, S_WARN_HI, "WARN", "kept");
  bool lo = false; evr(M_NODE, lo ? S_WARN_HI : S_ACT_LO, "RUNTIME", "a run-time severity is checked at run time");
  check(evrs.count == 2 && kept("LOW") == 0 && kept("LOWER") == 0 && kept("RUNTIME") == 0 && kept("MILESTONE") == 1 && kept("WARN") == 1,
        "default build: ACTIVITY_LO and DIAGNOSTIC records are dropped, milestones and warnings kept");
  printf("%d of %d passed\n", passes, passes + fails);
  return fails ? 1 : 0;
#endif
  memset(&evrs, 0x5A, sizeof evrs);                // what RAM holds at power-on
  fakeReset = ESP_RST_POWERON;
  evrInit();
  check(evrs.count == 0 && evrs.boot == 1 && evrKept == 0, "power-on: an empty ring, boot 1");
  evr(M_HUB, S_ACT_HI, "HUB_BOOT", "Hub %s started", "0.13.6");
  evr(M_WIFI, S_WARN_HI, "WIFI_DOWN", "Wi-Fi down");
  check(evrs.count == 2 && rec(0).seq == 2 && rec(0).sev == S_WARN_HI && !strcmp(rec(0).name, "WIFI_DOWN"), "records numbered, newest first");
  check(evrCount[M_WIFI][S_WARN_HI] == 1, "counted per module and severity");
  check(!serialLines.empty() && serialLines.back().find("EVR 000002 WIFI     WARNING_HI  WIFI_DOWN: Wi-Fi down") == 0,
        "Serial Monitor line: number, module, severity, name, message");

  fakeReset = ESP_RST_INT_WDT;                     // a crash: the records stay
  evrInit();
  check(evrs.count == 2 && evrs.boot == 2 && evrKept == 2 && rec(0).boot == 1, "after a watchdog reset the records are kept, boot 2");
  evr(M_HUB, S_ACT_HI, "HUB_BOOT", "again");
  check(rec(0).seq == 3 && rec(0).boot == 2, "numbering carries on across the restart");
  evrs.e[0].sev = 99;                              // damaged memory: start over
  fakeReset = ESP_RST_SW;
  evrInit();
  check(evrs.count == 0 && evrKept == 0, "a damaged ring is cleared, not served");
  fakeReset = ESP_RST_SW;
  for (int k = 0; k < 150; k++) evr(M_NODE, S_ACT_LO, "X", "record %d", k);
  char oldest[16]; snprintf(oldest, sizeof oldest, "record %d", 150 - EVR_LEN);
  check(evrs.count == EVR_LEN && !strcmp(rec(0).t, "record 149") && !strcmp(rec(EVR_LEN - 1).t, oldest), "the ring keeps the newest EVR_LEN");
  fakeReset = ESP_RST_POWERON;                    // the reset button: memory intact, records kept (v0.13.7)
  evrInit();
  check(evrs.count == EVR_LEN && evrKept == EVR_LEN, "the reset button keeps them, when the memory held");
  memset(&evrs, 0x5A, sizeof evrs);                // a power cut: scrambled memory
  evrInit();
  check(evrs.count == 0 && evrs.boot == 1, "a power cut clears them");

  // a routine check: only its result is kept
  int before = evrs.count;
  opBegin("AA:BB:CC:DD:EE:FF", "Routine check", true, false);
  opStep("Connect during its broadcast"); fakeMs += 800; opDone("connected (its signal -60 dBm)");
  opStep("Read its version and state"); opDone("0.13.6, linked, battery 3.01 V");
  opEnd(true, S_ACT_LO, "up to date (%s)", "0.13.6");
  check(evrs.count == before + 1 && !strcmp(rec(0).name, "OP_DONE"), "routine check: one record, its result");
  check(opChk.n == 2 && opChk.s[0].st == ST_OK && opChk.ok && !opUpd.t0, "routine check: kept as the last check, not as an update");
  opBegin("AA:BB:CC:DD:EE:FF", "Routine check", true, false);
  opStep("Connect during its broadcast"); opFail(S_DIAG, "no connection in 5 s"); opEnd(false, S_DIAG, "missed its broadcast (1 in a row)");
  check(evrs.count == before + 1 && opChk.s[0].st == ST_FAIL, "a missed broadcast on a routine check is kept quiet");

  // an update: every step dispatched and confirmed, in order
  before = evrs.count;
  opBegin("AA:BB:CC:DD:EE:FF", "Routine check", true, false);
  opStep("Connect during its broadcast"); opDone("connected");
  opStep("Read its version and state"); opDone("0.13.4, linked, battery 3.01 V");
  opBecome("Update 0.13.4 to 0.13.6");
  opStep("Check its battery"); opDone("3.01 V, enough (2.7 V needed)");
  opStep("Send the firmware");
  check(op.active && op.s[op.n - 1].st == ST_RUN, "the running step shows as running");
  for (uint32_t b = 0; b <= 1000; b += 100) { fakeMs += 1000; opProgress(b, 1000); }
  check(kept("XFER_PROGRESS") == 3, "progress kept at 25, 50 and 75%");
  opDone("1000 bytes in 20-byte packets, 7 receipts matched");
  opStep("Bootloader checks the image"); opDone("checksum OK");
  opEnd(true, S_ACT_HI, "%s sent and installed in %d s", "0.13.6", 12);
  opAwait("0.13.6");
  check(!opUpd.active && opUpd.ok && opUpd.n == 6 && opUpd.s[5].st == ST_WAIT, "update done, its last step waits for the confirmation");
  check(kept("OP_IS_UPDATE") == 1 && kept("STEP_START") == 3 && kept("STEP_OK") == 5 && kept("OP_DONE") == 2,
        "once it is an update, its steps are kept: dispatched and confirmed");
  int early = 0;
  for (int k = 0; k < evrs.count; k++) if (strstr(rec(k).t, "before it was an update")) early++;
  check(early == 2, "the steps it ran as a routine check are kept too, once it is an update");
  int ok = 1;
  for (int k = 0; k < evrs.count && k < 12; k++) if (rec(k).src != M_UPDATE && rec(k).seq > (uint32_t)before) ok = 0;
  check(ok, "all of them from the UPDATE module");
  opConfirm("11:22:33:44:55:66", "0.13.6");
  check(opUpd.s[5].st == ST_WAIT, "another node's check doesn't confirm it");
  opConfirm("AA:BB:CC:DD:EE:FF", "0.13.6");
  check(opUpd.s[5].st == ST_OK && opUpd.ok && !strcmp(rec(0).name, "UPD_CONFIRMED") && rec(0).sev == S_ACT_HI, "the next check confirms the new version");

  // a failed update: the step that was running fails, and the operation ends failed
  opBegin("AA:BB:CC:DD:EE:FF", "Recover an interrupted update", false, true);
  opStep("Connect to its bootloader"); opDone("connected on try 2 (next address), MTU 247");
  opStep("Send the firmware"); opFail(S_WARN_HI, "%s", "no receipt from the node at 16160 bytes");
  opEnd(false, S_WARN_HI, "failed (%s); retry 2 in 10 min", "no receipt");
  check(opUpd.s[1].st == ST_FAIL && !opUpd.ok && kept("STEP_FAIL") == 1 && rec(0).sev == S_WARN_HI && !strcmp(rec(0).name, "OP_FAILED"),
        "a failed step and a failed update, both WARNING_HI");
  opAwait("0.13.6");
  check(opUpd.n == 2, "a failed update waits for no confirmation");
  opConfirm("AA:BB:CC:DD:EE:FF", "0.13.4");
  check(strcmp(rec(0).name, "UPD_NOT_RUNNING") != 0, "nothing to confirm after a failure");

  // a confirmation that finds the old version
  opBegin("AA:BB:CC:DD:EE:FF", "Recover an interrupted update", false, true);
  opStep("Check that the new firmware started"); opWarn("its bootloader stayed in update mode: restarted it");
  check(op.s[0].st == ST_WARN && !strcmp(rec(0).name, "STEP_WARN") && rec(0).sev == S_WARN_LO, "a step done another way: a warning, and it goes on");
  opStep("Send the firmware"); opDone("ok");
  opEnd(true, S_ACT_HI, "sent");
  opAwait("0.13.6");
  opConfirm("AA:BB:CC:DD:EE:FF", "0.13.4");
  check(opUpd.s[2].st == ST_FAIL && !opUpd.ok && !strcmp(rec(0).name, "UPD_NOT_RUNNING") && rec(0).sev == S_WARN_HI,
        "the old version at the next check: the update is marked failed");

  // the hub's own update (v0.14.0): named "Hub", not a node
  opBegin("hub", "Hub update to 0.14.0", false, true);
  opStep("Download it from the cloud");
  check(strstr(rec(0).t, "Hub, step 1: Download it from the cloud") == rec(0).t, "the hub's own update: its records say Hub");
  for (uint32_t b = 0; b <= 1000; b += 250) opProgress(b, 1000);
  check(strstr(rec(0).t, "Hub: 75% downloaded") == rec(0).t, "the hub's own download: progress says downloaded");
  opDone("ok"); opEnd(true, S_ACT_HI, "installed");
  check(strstr(rec(0).t, "Hub, Hub update to 0.14.0: installed") == rec(0).t && !strcmp(opUpd.mac, "hub"), "and its result, kept as the last update");

  // long text is cut, never overrun
  std::string big(300, 'x');
  opBegin("AA:BB:CC:DD:EE:FF", "Recover an interrupted update", false, true);
  opStep(big.c_str()); opDone("%s", big.c_str()); opEnd(false, S_WARN_HI, "%s", big.c_str());
  check(strlen(opUpd.s[0].name) == sizeof opUpd.s[0].name - 1 && strlen(opUpd.result) == sizeof opUpd.result - 1 &&
        strlen(rec(0).t) == sizeof rec(0).t - 1, "long names and messages are cut to fit");
  for (int k = 0; k < 20; k++) opStep("step");
  check(op.n == OP_STEPS, "at most 16 steps per operation");

  printf("%d of %d passed\n", passes, passes + fails);
  return fails ? 1 : 0;
}
