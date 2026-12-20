// Event records and operation traces for the hub (v0.13.6).
//
// Event records, after JPL's EVRs: every part of the hub reports what it does as a record with a sequence number,
// the module that sent it, a severity (F Prime's set), an event name and a message. Records print on Serial
// Monitor ("EVR 000123 UPDATE   ACTIVITY_HI STEP_OK: ...") and show on /diag. The ring sits in memory that a
// software restart, a crash or a watchdog reset leaves alone, so after the hub restarts itself the records that
// led up to it are still there, marked with the boot they came from. A power cut clears them.
//
// Operation traces: a node check, link or update is a checklist. Each step is dispatched, then confirmed with what
// was seen, or failed with the reason. Every transition is also an event record (module UPDATE). /diag shows the
// running operation live, the last update or link, and the last routine check. Routine checks are quiet: their
// steps go to Serial Monitor only, and only their result is kept.
#pragma once
#include <Arduino.h>
#include <esp_attr.h>
#include <esp_system.h>
#include <time.h>

enum EvrSrc : uint8_t { M_HUB, M_WIFI, M_CLOUD, M_BLE, M_NODE, M_UPDATE, M_SENS, M_OPS, M_COUNT };
static const char *const EVR_SRC[M_COUNT] = {"HUB", "WIFI", "CLOUD", "BLE", "NODE", "UPDATE", "SENSORS", "OPERATOR"};
// F Prime severities, lowest first. FATAL: the hub restarts itself; WARNING_HI: something failed; WARNING_LO:
// worth a look; COMMAND: an operator action; ACTIVITY_HI: a milestone or a confirmed step; ACTIVITY_LO: routine
// progress; DIAGNOSTIC: detail for debugging.
enum EvrSev : uint8_t { S_DIAG, S_ACT_LO, S_ACT_HI, S_CMD, S_WARN_LO, S_WARN_HI, S_FATAL, S_COUNT };
static const char *const EVR_SEV[S_COUNT] = {"DIAGNOSTIC", "ACTIVITY_LO", "ACTIVITY_HI", "COMMAND", "WARNING_LO", "WARNING_HI", "FATAL"};

struct Evr { uint32_t seq, ms, epoch; uint16_t boot; uint8_t src, sev; char name[20]; char t[128]; };   // v0.13.7: 128, 96 cut steps short
static const int EVR_LEN = 48;                     // about 8 KB of RAM (90 before v0.15.6, 15 KB); the page keeps more once it has them
static const uint32_t EVR_MAGIC = 0x45565231;      // "EVR1"
struct EvrRing { uint32_t magic, size, seq; uint16_t head, count, boot, spare; Evr e[EVR_LEN]; };
__NOINIT_ATTR static EvrRing evrs;
static SemaphoreHandle_t evrLock = nullptr;
static uint16_t evrKept = 0;                       // records carried over from before this boot
static uint16_t evrCount[M_COUNT][S_COUNT];        // records kept this boot, per module and severity

static bool evrValid() {
  if (evrs.magic != EVR_MAGIC || evrs.size != sizeof evrs || evrs.head >= EVR_LEN || evrs.count > EVR_LEN) return false;
  for (int k = 0; k < evrs.count; k++) {
    const Evr &e = evrs.e[(evrs.head - 1 - k + EVR_LEN) % EVR_LEN];
    if (e.src >= M_COUNT || e.sev >= S_COUNT || !memchr(e.name, 0, sizeof e.name) || !memchr(e.t, 0, sizeof e.t)) return false;
  }
  return true;
}

// First thing in setup(): keeps the records from before a restart whenever they come through it intact. A software
// restart, a crash or a watchdog reset always leaves them; the reset button reads as a power-on on the C6, and
// may leave them too (v0.13.7: on 2026-11-29 a restart by hand wiped the records of a 5-hour stall). A real power
// cut scrambles the memory, and the check below turns that away.
static void evrInit() {
  bool keep = evrValid();
  if (!keep) { memset(&evrs, 0, sizeof evrs); evrs.magic = EVR_MAGIC; evrs.size = sizeof evrs; }
  evrKept = keep ? evrs.count : 0;
  evrs.boot++;
  evrLock = xSemaphoreCreateMutex();
}

static void evrLockTake() { if (evrLock) xSemaphoreTake(evrLock, portMAX_DELAY); }
static void evrLockGive() { if (evrLock) xSemaphoreGive(evrLock); }

// quiet: Serial Monitor only, not kept (routine detail that would push real events out of the ring).
static void evrV(uint8_t src, uint8_t sev, const char *name, bool quiet, const char *fmt, va_list ap) {
  char b[sizeof evrs.e[0].t];
  vsnprintf(b, sizeof b, fmt, ap);
  if (src >= M_COUNT) src = M_HUB;
  if (sev >= S_COUNT) sev = S_DIAG;
  uint32_t seq = 0;
  if (!quiet) {
    time_t now = time(nullptr);
    evrLockTake();
    seq = ++evrs.seq;
    Evr &e = evrs.e[evrs.head];
    e.seq = seq; e.ms = millis(); e.epoch = now > 1700000000 ? (uint32_t)now : 0; e.boot = evrs.boot;
    e.src = src; e.sev = sev;
    strlcpy(e.name, name, sizeof e.name);
    strlcpy(e.t, b, sizeof e.t);
    evrs.head = (evrs.head + 1) % EVR_LEN;
    if (evrs.count < EVR_LEN) evrs.count++;
    if (evrCount[src][sev] < 65535) evrCount[src][sev]++;
    evrLockGive();
  }
  Serial.printf("EVR %06lu %-8s %-11s %s: %s\n", (unsigned long)seq, EVR_SRC[src], EVR_SEV[sev], name, b);
}
static void evrEmit(uint8_t src, uint8_t sev, const char *name, const char *fmt, ...) __attribute__((format(printf, 4, 5)));
static void evrEmit(uint8_t src, uint8_t sev, const char *name, const char *fmt, ...) {
  va_list ap; va_start(ap, fmt); evrV(src, sev, name, false, fmt, ap); va_end(ap);
}
// v0.15.6: records below EVR_MIN_SEV are compiled out, text and all (smaller image, fewer records in the ring).
// The default keeps ACTIVITY_HI milestones, operator commands, warnings and FATAL; it drops ACTIVITY_LO and
// DIAGNOSTIC (link window, pairing closed, sensor config, transfer progress, the periodic HEALTH line).
// Build with -DEVR_MIN_SEV=0 to get every record back. A severity worked out at run time is checked at run time.
#ifndef EVR_MIN_SEV
  #define EVR_MIN_SEV 2                  // = S_ACT_HI (a number, so #if can read it)
#endif
static_assert(S_ACT_HI == 2, "the EVR_MIN_SEV default (2) must stay ACTIVITY_HI");
#define evr(src, sev, ...) do { if ((uint8_t)(sev) >= (uint8_t)(EVR_MIN_SEV)) evrEmit((src), (sev), __VA_ARGS__); } while (0)
static void evrQ(uint8_t src, uint8_t sev, const char *name, bool quiet, const char *fmt, ...) __attribute__((format(printf, 5, 6)));
static void evrQ(uint8_t src, uint8_t sev, const char *name, bool quiet, const char *fmt, ...) {
  va_list ap; va_start(ap, fmt); evrV(src, sev, name, quiet, fmt, ap); va_end(ap);
}

// ---------------- operation traces ----------------
// Step states: waiting, running, done, failed, done with a warning (it went on, but not as planned).
// The step names are also in diag_page.h (PLAN), which lists the steps still to come.
enum : uint8_t { ST_WAIT, ST_RUN, ST_OK, ST_FAIL, ST_WARN };
struct OpStep { char name[36]; char detail[64]; uint8_t st; uint32_t t0, t1; };
static const int OP_STEPS = 16;
struct OpTrace {
  char mac[18], what[40], result[96], want[16];
  bool active, ok, routine, loud;
  uint8_t n;
  uint32_t t0, t1, bytes, total, xferT0;
  OpStep s[OP_STEPS];
};
static OpTrace op, opUpd, opChk;                   // running; last update, link or recovery; last routine check

// Who an operation is about: "Node CC:1F:C1" (the last three bytes) or, for the hub's own updates (v0.14.0), "Hub".
__attribute__((unused)) static const char *opNode() { return strlen(op.mac) == 17 ? op.mac + 9 : op.mac[0] ? op.mac : "?"; }
static const char *opWho() {
  static char w[24];
  if (strlen(op.mac) == 17) snprintf(w, sizeof w, "Node %.8s", op.mac + 9); else strlcpy(w, "Hub", sizeof w);
  return w;
}
static bool opQuiet(uint8_t sev) { return !op.loud && sev == S_DIAG; }

// routine: a check (kept as the last check, not the last update). loud: its steps are kept as records too.
static void opBegin(const char *mac, const char *what, bool routine, bool loud) {
  evrLockTake();
  memset(&op, 0, sizeof op);
  strlcpy(op.mac, mac, sizeof op.mac);
  strlcpy(op.what, what, sizeof op.what);
  op.active = true; op.routine = routine; op.loud = loud; op.t0 = millis();
  evrLockGive();
  uint8_t sev = loud ? S_ACT_HI : S_DIAG;
  evrQ(M_UPDATE, sev, "OP_START", opQuiet(sev), "%s: %s started", opWho(), what);
}

// A check that turns into a link or an update: shown and kept as one from here on. The steps it already ran
// were quiet (Serial only): they are kept now, so the records tell the whole operation (v0.13.7).
static void opBecome(const char *what) {
  static OpStep done[OP_STEPS];
  bool wasLoud;
  uint8_t n;
  evrLockTake();
  strlcpy(op.what, what, sizeof op.what);
  wasLoud = op.loud;
  op.routine = false; op.loud = true;
  n = op.n;
  memcpy(done, op.s, sizeof done);
  evrLockGive();
  evr(M_UPDATE, S_ACT_HI, "OP_IS_UPDATE", "%s: %s", opWho(), what);
  if (wasLoud) return;
  for (int k = 0; k < n; k++) {
    const OpStep &s = done[k];
    if (s.st == ST_RUN || s.st == ST_WAIT) continue;
    evr(M_UPDATE, s.st == ST_FAIL ? S_WARN_HI : s.st == ST_WARN ? S_WARN_LO : S_ACT_HI, s.st == ST_FAIL ? "STEP_FAIL" : s.st == ST_WARN ? "STEP_WARN" : "STEP_OK",
        "%s, step %d, %s: %s (%.1f s, before it was an update)", opWho(), k + 1, s.name, s.detail, (s.t1 - s.t0) / 1000.0f);
  }
}

static void opStep(const char *name) {
  uint8_t n;
  evrLockTake();
  if (op.n && op.s[op.n - 1].st == ST_RUN) { op.s[op.n - 1].st = ST_OK; op.s[op.n - 1].t1 = millis(); }
  if (op.n < OP_STEPS) {
    OpStep &s = op.s[op.n++];
    memset(&s, 0, sizeof s);
    strlcpy(s.name, name, sizeof s.name);
    s.st = ST_RUN; s.t0 = millis();
  }
  n = op.n;
  evrLockGive();
  uint8_t sev = op.loud ? S_ACT_LO : S_DIAG;
  evrQ(M_UPDATE, sev, "STEP_START", opQuiet(sev), "%s, step %u: %s", opWho(), n, name);
}

// Closes the running step: done, failed or done with a warning, with what was seen. One record each.
static void opMarkV(uint8_t st, uint8_t sev, const char *evName, const char *fmt, va_list ap) {
  char d[sizeof op.s[0].detail], name[sizeof op.s[0].name] = "";
  vsnprintf(d, sizeof d, fmt, ap);
  uint8_t n = 0;
  float secs = 0;
  evrLockTake();
  if (op.n && op.s[op.n - 1].st == ST_RUN) {
    OpStep &s = op.s[op.n - 1];
    s.st = st; s.t1 = millis();
    strlcpy(s.detail, d, sizeof s.detail);
    strlcpy(name, s.name, sizeof name);
    n = op.n; secs = (s.t1 - s.t0) / 1000.0f;
  }
  evrLockGive();
  if (n) evrQ(M_UPDATE, sev, evName, opQuiet(sev), "%s, step %u, %s: %s (%.1f s)", opWho(), n, name, d, secs);
}
static void opDone(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void opDone(const char *fmt, ...) {         // the step did what it should
  va_list ap; va_start(ap, fmt); opMarkV(ST_OK, op.loud ? S_ACT_HI : S_DIAG, "STEP_OK", fmt, ap); va_end(ap);
}
static void opWarn(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void opWarn(const char *fmt, ...) {         // it didn't, but the operation goes on another way
  va_list ap; va_start(ap, fmt); opMarkV(ST_WARN, S_WARN_LO, "STEP_WARN", fmt, ap); va_end(ap);
}
static void opFail(uint8_t sev, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
static void opFail(uint8_t sev, const char *fmt, ...) {   // it failed: WARNING_HI, or lower when it's expected now and then
  va_list ap; va_start(ap, fmt); opMarkV(ST_FAIL, sev, "STEP_FAIL", fmt, ap); va_end(ap);
}

// Transfer progress, with a record at each quarter.
static void opProgress(uint32_t bytes, uint32_t total) {
  if (!total) return;
  evrLockTake();
  if (!op.xferT0) op.xferT0 = millis();
  uint8_t before = op.total ? (uint8_t)(op.bytes * 4ULL / op.total) : 0, after = (uint8_t)(bytes * 4ULL / total);
  op.bytes = bytes; op.total = total;
  uint32_t ms = millis() - op.xferT0;
  evrLockGive();
  if (after > before && after < 4)
    evr(M_UPDATE, S_ACT_LO, "XFER_PROGRESS", "%s: %u%% %s (%lu of %lu bytes, %.2f KB/s)", opWho(), after * 25, strlen(op.mac) == 17 ? "sent" : "downloaded",
        (unsigned long)bytes, (unsigned long)total, ms ? bytes / 1.024f / ms : 0.0f);
}

// Finishes the operation. sev: the record for the result (a missed broadcast on a routine check is DIAGNOSTIC).
static void opEnd(bool ok, uint8_t sev, const char *fmt, ...) __attribute__((format(printf, 3, 4)));
static void opEnd(bool ok, uint8_t sev, const char *fmt, ...) {
  char r[sizeof op.result];
  va_list ap; va_start(ap, fmt); vsnprintf(r, sizeof r, fmt, ap); va_end(ap);
  evrLockTake();
  if (op.n && op.s[op.n - 1].st == ST_RUN) { op.s[op.n - 1].st = ok ? ST_OK : ST_FAIL; op.s[op.n - 1].t1 = millis(); }
  op.active = false; op.ok = ok; op.t1 = millis();
  strlcpy(op.result, r, sizeof op.result);
  float secs = (op.t1 - op.t0) / 1000.0f;
  if (op.routine) opChk = op; else opUpd = op;
  evrLockGive();
  evrQ(M_UPDATE, sev, ok ? "OP_DONE" : "OP_FAILED", opQuiet(sev), "%s, %s: %s (%.0f s)", opWho(), op.what, r, secs);
}

// After a good transfer: the update's last step waits for the node's next check to report the new version.
static void opAwait(const char *want) {
  evrLockTake();
  if (!op.routine && opUpd.ok && opUpd.n < OP_STEPS) {   // only a good transfer has something to confirm
    strlcpy(opUpd.want, want, sizeof opUpd.want);
    OpStep &s = opUpd.s[opUpd.n++];
    memset(&s, 0, sizeof s);
    snprintf(s.name, sizeof s.name, "Confirm it runs %s", want);
    strlcpy(s.detail, "at its next broadcast", sizeof s.detail);
    s.st = ST_WAIT; s.t0 = millis();
  }
  evrLockGive();
}

// Called with the version a node reports at a check: closes the waiting confirmation of its last update.
static void opConfirm(const char *mac, const char *ver) {
  bool hit = false, good = false;
  uint32_t secs = 0;
  char want[sizeof opUpd.want] = "";
  evrLockTake();
  OpStep *s = opUpd.n ? &opUpd.s[opUpd.n - 1] : nullptr;
  if (s && s->st == ST_WAIT && !strcmp(opUpd.mac, mac)) {
    hit = true;
    good = !strcmp(ver, opUpd.want);
    strlcpy(want, opUpd.want, sizeof want);
    s->st = good ? ST_OK : ST_FAIL; s->t1 = millis();
    snprintf(s->detail, sizeof s->detail, good ? "it reports %s" : "it reports %s: the update didn't take", ver);
    if (!good) opUpd.ok = false;
    secs = (s->t1 - opUpd.t0) / 1000;
  }
  evrLockGive();
  if (!hit) return;
  if (good) evr(M_UPDATE, S_ACT_HI, "UPD_CONFIRMED", "Node %s: update confirmed, it runs %s (%lu min %lu s from the start)",
                mac + 9, ver, (unsigned long)(secs / 60), (unsigned long)(secs % 60));
  else evr(M_UPDATE, S_WARN_HI, "UPD_NOT_RUNNING", "Node %s: after its update it reports %s, not %s", mac + 9, ver, want);
}
