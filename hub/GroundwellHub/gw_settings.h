// Settings that change without a flash (node 0.15.0, hub 0.16.0).
// Each device keeps a table of its tunable values: a stable id, a short key, the variable it drives, its unit
// scale, limits and default. What changes is kept as a list of overrides (id, value); everything not in the list
// is at its default. The list, its version and a trial flag live in one checksummed record in flash.
//
// Rules, the same on the node and the hub:
//   - Ids never change meaning and are never reused. A device ignores nothing: an id it doesn't know is an error.
//   - Every value is checked against the device's own limits before anything is applied. The device is the last
//     word on limits; the cloud's copy of the table only helps the person typing.
//   - A list from the cloud replaces the overrides as a whole ("these values, everything else at its default"),
//     so a device can never drift from what the cloud thinks it has.
//   - Calibration entries (GWS_CAL) are the exception: they are written to the device's own calibration records,
//     only when named, and a value of NAN ("-" in text) clears that calibration.
//   - A change that arrives over the radio runs on trial: if the device then can't be reached for a while, it goes
//     back to the values it had before (each sketch decides what "reached" means).
//
// The two copies (node/GroundwellNode and hub/GroundwellHub) must stay identical; the GitHub build checks it, and
// tools/settings_test.cpp tests it.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

enum : uint8_t { GWS_U8, GWS_I8, GWS_U16, GWS_U32, GWS_F32 };
enum : uint8_t {
  GWS_RADIO = 1,      // changes how the device talks: a bad value can cut it off (the trial protects it)
  GWS_BOOT  = 2,      // takes effect at the next restart
  GWS_RECAL = 4,      // changes the reading itself: calibration made before the change may be off
  GWS_CAL   = 8,      // a calibration value: written only when named, NAN clears it
  GWS_INT   = 16,     // whole numbers only
};
static const int GWS_MAX = 48;                       // most overrides a record holds

// One tunable value. ptr is the variable it drives; scale converts the setting's unit to the variable's
// (report_s = 60 drives REPORT_MS = 60000 with scale 1000).
struct GwSet { uint8_t id; const char *key; uint8_t type; void *ptr; float scale, min, max, def; uint8_t flags; };

// Overrides: ids ascending, at most GWS_MAX. v = NAN clears a calibration entry.
struct GwsList { uint8_t n; uint8_t id[GWS_MAX]; float v[GWS_MAX]; };

// What a device keeps in flash. cur: the overrides in force (ver). prev: the ones before a change on trial
// (prevVer). revVer: the last version that was rolled back. errVer: the last version refused, with its reason
// kept in RAM only.
struct GwsRec {
  uint32_t magic;
  uint16_t ver, prevVer, revVer, errVer;
  uint8_t trial, pad[3];
  GwsList cur, prev;
  uint32_t crc;
};
static const uint32_t GWS_MAGIC = 0x31535747;        // "GWS1"

static uint32_t gwsCrc(const void *d, size_t n) {    // CRC-32 (IEEE), bitwise: small, and only run on a save or a load
  const uint8_t *p = (const uint8_t *)d;
  uint32_t c = 0xFFFFFFFFu;
  while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1u))); }
  return ~c;
}
static void gwsSeal(GwsRec &r) { r.magic = GWS_MAGIC; r.crc = gwsCrc(&r, offsetof(GwsRec, crc)); }
static bool gwsSane(const GwsList &l) {
  if (l.n > GWS_MAX) return false;
  for (int i = 1; i < l.n; i++) if (l.id[i] <= l.id[i - 1]) return false;
  return true;
}
static bool gwsValid(const GwsRec &r) {
  return r.magic == GWS_MAGIC && r.crc == gwsCrc(&r, offsetof(GwsRec, crc)) && r.trial <= 1 && gwsSane(r.cur) && gwsSane(r.prev);
}
static void gwsBlank(GwsRec &r) { memset(&r, 0, sizeof r); gwsSeal(r); }

static const GwSet *gwsById(const GwSet *t, int n, uint8_t id) { for (int i = 0; i < n; i++) if (t[i].id == id) return &t[i]; return nullptr; }
static const GwSet *gwsByKey(const GwSet *t, int n, const char *key) {
  for (int i = 0; i < n; i++) {
    const char *a = t[i].key, *b = key;
    while (*a && *b && (*a == *b || (*b >= 'A' && *b <= 'Z' && *a == *b + 32))) { a++; b++; }   // keys are lower case; typed ones may not be
    if (!*a && !*b) return &t[i];
  }
  return nullptr;
}

static int gwsFind(const GwsList &l, uint8_t id) { for (int i = 0; i < l.n; i++) if (l.id[i] == id) return i; return -1; }
static bool gwsSetIn(GwsList &l, uint8_t id, float v) {   // add or replace, keeping ids ascending
  int i = gwsFind(l, id);
  if (i >= 0) { l.v[i] = v; return true; }
  if (l.n >= GWS_MAX) return false;
  int k = l.n;
  while (k > 0 && l.id[k - 1] > id) { l.id[k] = l.id[k - 1]; l.v[k] = l.v[k - 1]; k--; }
  l.id[k] = id; l.v[k] = v; l.n++;
  return true;
}
static void gwsDelIn(GwsList &l, uint8_t id) {
  int i = gwsFind(l, id);
  if (i < 0) return;
  for (int k = i; k + 1 < l.n; k++) { l.id[k] = l.id[k + 1]; l.v[k] = l.v[k + 1]; }
  l.n--;
}

// The variable's value in the setting's unit, and back.
static float gwsGet(const GwSet &s) {
  float raw = 0;
  switch (s.type) {
    case GWS_U8:  raw = *(const uint8_t *)s.ptr; break;
    case GWS_I8:  raw = *(const int8_t *)s.ptr; break;
    case GWS_U16: raw = *(const uint16_t *)s.ptr; break;
    case GWS_U32: raw = (float)*(const uint32_t *)s.ptr; break;
    default:      raw = *(const float *)s.ptr; break;
  }
  return s.scale == 1.0f ? raw : raw / s.scale;
}
static void gwsPut(const GwSet &s, float v) {
  float raw = v * s.scale;
  switch (s.type) {
    case GWS_U8:  *(uint8_t *)s.ptr  = (uint8_t)lroundf(raw); break;
    case GWS_I8:  *(int8_t *)s.ptr   = (int8_t)lroundf(raw); break;
    case GWS_U16: *(uint16_t *)s.ptr = (uint16_t)lroundf(raw); break;
    case GWS_U32: *(uint32_t *)s.ptr = (uint32_t)llroundf(raw); break;
    default:      *(float *)s.ptr    = raw; break;
  }
}

// nullptr if v may be stored, else why not (short, for a person).
static const char *gwsCheck(const GwSet &s, float v) {
  if (isnan(v)) return (s.flags & GWS_CAL) ? nullptr : "only a calibration can be cleared";
  if (!isfinite(v)) return "not a number";
  if (v < s.min) return "below its minimum";
  if (v > s.max) return "above its maximum";
  if ((s.flags & GWS_INT) && fabsf(v - roundf(v)) > 1e-4f) return "must be a whole number";
  return nullptr;
}

// Check a whole list against the table: every id known, every value in range. why: "13 above its maximum".
static bool gwsValidate(const GwSet *t, int n, const GwsList &l, char *why, size_t wn) {
  if (!gwsSane(l)) { snprintf(why, wn, "list out of order"); return false; }
  for (int i = 0; i < l.n; i++) {
    const GwSet *s = gwsById(t, n, l.id[i]);
    if (!s) { snprintf(why, wn, "%u unknown here", (unsigned)l.id[i]); return false; }
    const char *e = gwsCheck(*s, l.v[i]);
    if (e) { snprintf(why, wn, "%u %s", (unsigned)l.id[i], e); return false; }
  }
  return true;
}

// Every setting that isn't a calibration to its override or its default. Calibration entries are the sketch's.
static void gwsApply(const GwSet *t, int n, const GwsList &over) {
  for (int i = 0; i < n; i++) {
    if (t[i].flags & GWS_CAL) continue;
    int k = gwsFind(over, t[i].id);
    gwsPut(t[i], k >= 0 ? over.v[k] : t[i].def);
  }
}

// Drop the calibration entries from a list (they are written once, never kept as overrides).
static void gwsNoCal(const GwSet *t, int n, GwsList &l) {
  for (int i = l.n - 1; i >= 0; i--) { const GwSet *s = gwsById(t, n, l.id[i]); if (s && (s->flags & GWS_CAL)) gwsDelIn(l, l.id[i]); }
}

// Did any setting flagged f change between two override lists (defaults filled in)?
static bool gwsChanged(const GwSet *t, int n, const GwsList &a, const GwsList &b, uint8_t f) {
  for (int i = 0; i < n; i++) {
    if (!(t[i].flags & f) || (t[i].flags & GWS_CAL)) continue;
    int ka = gwsFind(a, t[i].id), kb = gwsFind(b, t[i].id);
    float va = ka >= 0 ? a.v[ka] : t[i].def, vb = kb >= 0 ? b.v[kb] : t[i].def;
    if (fabsf(va - vb) > 1e-6f * (fabsf(va) + 1.0f)) return true;
  }
  return false;
}

// A number, short: whole numbers without a point, others to 5 significant digits.
static int gwsFmt(char *out, size_t cap, float v) {
  if (isnan(v)) return snprintf(out, cap, "-");
  if (fabsf(v - roundf(v)) < 1e-6f && fabsf(v) < 1e9f) return snprintf(out, cap, "%ld", (long)lroundf(v));
  return snprintf(out, cap, "%.5g", (double)v);
}

// "id:value,id:value" for every setting in the table (calibration included: their variables hold the value in use).
static size_t gwsDump(const GwSet *t, int n, char *out, size_t cap) {
  size_t k = 0;
  if (cap) out[0] = 0;
  for (int i = 0; i < n && k + 16 < cap; i++) {
    char num[20];
    gwsFmt(num, sizeof num, gwsGet(t[i]));
    int w = snprintf(out + k, cap - k, "%s%u:%s", k ? "," : "", (unsigned)t[i].id, num);
    if (w < 0 || (size_t)w >= cap - k) { out[k] = 0; break; }
    k += (size_t)w;
  }
  return k;
}

// "id=value,id=value" (value "-" clears a calibration) into a list. Empty text is an empty list (all defaults).
static bool gwsParse(const char *s, GwsList &l) {
  l.n = 0;
  while (*s) {
    char *e;
    long id = strtol(s, &e, 10);
    if (e == s || *e != '=' || id < 1 || id > 255) return false;
    s = e + 1;
    float v;
    if (*s == '-' && (s[1] == ',' || s[1] == 0)) { v = NAN; s++; }
    else { v = strtof(s, &e); if (e == s) return false; s = e; }
    if (gwsFind(l, (uint8_t)id) >= 0 || !gwsSetIn(l, (uint8_t)id, v)) return false;
    if (*s == ',') s++;
    else if (*s) return false;
  }
  return true;
}

// Over the radio (node 0.15.0): one write per step, 20 bytes at most, so it fits the default ATT MTU.
//   'B' ver16          begin: empties the staging list
//   'S' id f32         stage a value (little-endian float)
//   'X' id             stage clearing a calibration
//   'C'                commit: check the staged list, then apply it on trial
//   'K'                keep: confirm the values on trial (sent by the hub on a later connection)
enum : uint8_t { GWS_OP_BEGIN = 'B', GWS_OP_SET = 'S', GWS_OP_CLEAR = 'X', GWS_OP_COMMIT = 'C', GWS_OP_KEEP = 'K' };
static size_t gwsOpSet(uint8_t *b, uint8_t id, float v) { b[0] = GWS_OP_SET; b[1] = id; memcpy(b + 2, &v, 4); return 6; }
static size_t gwsOpBegin(uint8_t *b, uint16_t ver) { b[0] = GWS_OP_BEGIN; b[1] = (uint8_t)(ver & 0xFF); b[2] = (uint8_t)(ver >> 8); return 3; }
