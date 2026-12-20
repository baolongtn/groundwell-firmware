// Host test for gw_settings.h (settings that change without a flash, node 0.15.0 / hub 0.16.0).
//   g++ -std=c++17 -Wall -Wextra -o /tmp/settings tools/settings_test.cpp && /tmp/settings
#include "../node/GroundwellNode/gw_settings.h"
#include <assert.h>

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)

// A small table shaped like the node's.
static uint32_t REPORT_MS = 60000;
static uint16_t ADV_MS = 250;
static uint8_t  BURST_S = 6;
static int8_t   TX = 4;
static float    JUMP = 3.0f;
static float    CAL_K = NAN;
static const GwSet T[] = {
  {1,  "report_s", GWS_U32, &REPORT_MS, 1000, 5,    3600, 60,   GWS_RADIO | GWS_INT},
  {4,  "adv_ms",   GWS_U16, &ADV_MS,    1,    100,  1000, 250,  GWS_RADIO | GWS_INT},
  {5,  "burst_s",  GWS_U8,  &BURST_S,   1,    3,    30,   6,    GWS_RADIO | GWS_INT},
  {6,  "tx_dbm",   GWS_I8,  &TX,        1,    -8,   8,    4,    GWS_RADIO | GWS_INT},
  {9,  "jump_c",   GWS_F32, &JUMP,      1,    0.5f, 20,   3.0f, 0},
  {42, "ec_k",     GWS_F32, &CAL_K,     1,    0.05f, 20,  NAN,  GWS_CAL},
};
static const int N = sizeof T / sizeof T[0];

int main() {
  // Units: report_s = 120 drives REPORT_MS = 120000, and reads back as 120.
  gwsPut(T[0], 120); CHECK(REPORT_MS == 120000); CHECK(gwsGet(T[0]) == 120);
  gwsPut(T[3], -8);  CHECK(TX == -8); CHECK(gwsGet(T[3]) == -8);
  gwsPut(T[4], 2.25f); CHECK(fabsf(JUMP - 2.25f) < 1e-6f);
  gwsPut(T[0], 3600); CHECK(REPORT_MS == 3600000UL);   // 60 min: the largest a node takes

  // Limits and types.
  CHECK(gwsCheck(T[0], 5) == nullptr);
  CHECK(gwsCheck(T[0], 4) != nullptr);                  // below 5 s
  CHECK(gwsCheck(T[0], 3601) != nullptr);               // above 60 min
  CHECK(gwsCheck(T[0], 60.5f) != nullptr);              // whole seconds only
  CHECK(gwsCheck(T[0], NAN) != nullptr);                // only calibration clears
  CHECK(gwsCheck(T[0], INFINITY) != nullptr);
  CHECK(gwsCheck(T[5], NAN) == nullptr);                // a calibration may be cleared
  CHECK(gwsCheck(T[4], 0.4f) != nullptr);
  CHECK(gwsCheck(T[4], 0.5f) == nullptr);

  // Lookup, typed keys in any case.
  CHECK(gwsByKey(T, N, "report_s") == &T[0]);
  CHECK(gwsByKey(T, N, "REPORT_S") == &T[0]);
  CHECK(gwsByKey(T, N, "report") == nullptr);
  CHECK(gwsById(T, N, 42) == &T[5]);
  CHECK(gwsById(T, N, 2) == nullptr);

  // Lists stay sorted, replace in place, delete.
  GwsList l = {};
  CHECK(gwsSetIn(l, 9, 1.0f)); CHECK(gwsSetIn(l, 1, 300)); CHECK(gwsSetIn(l, 5, 10));
  CHECK(l.n == 3 && l.id[0] == 1 && l.id[1] == 5 && l.id[2] == 9);
  CHECK(gwsSetIn(l, 5, 12)); CHECK(l.n == 3 && l.v[1] == 12);
  gwsDelIn(l, 5); CHECK(l.n == 2 && l.id[1] == 9);
  gwsDelIn(l, 77); CHECK(l.n == 2);
  GwsList full = {};
  for (int i = 1; i <= GWS_MAX; i++) CHECK(gwsSetIn(full, (uint8_t)i, 1));
  CHECK(!gwsSetIn(full, 200, 1));                       // a full list refuses more

  // Parse what the cloud sends, and refuse what it shouldn't.
  CHECK(gwsParse("1=300,6=8,42=-", l));
  CHECK(l.n == 3 && l.id[0] == 1 && l.v[0] == 300 && l.id[1] == 6 && l.v[1] == 8 && l.id[2] == 42 && isnan(l.v[2]));
  CHECK(gwsParse("", l) && l.n == 0);                   // empty: everything at its default
  CHECK(gwsParse("9=-0.75", l) && l.n == 1 && fabsf(l.v[0] + 0.75f) < 1e-6f);   // "-0.75" is a number, not a clear
  CHECK(gwsParse("9=1e1", l) && l.v[0] == 10);
  CHECK(!gwsParse("1=", l));
  CHECK(!gwsParse("=5", l));
  CHECK(!gwsParse("1=5,1=6", l));                       // the same id twice
  CHECK(!gwsParse("1=5;6=4", l));
  CHECK(!gwsParse("0=5", l));
  CHECK(!gwsParse("256=5", l));
  CHECK(!gwsParse("1=5x", l));

  // Validate a whole list.
  char why[48];
  CHECK(gwsParse("1=300,6=8", l) && gwsValidate(T, N, l, why, sizeof why));
  CHECK(gwsParse("1=2", l) && !gwsValidate(T, N, l, why, sizeof why) && !strcmp(why, "1 below its minimum"));
  CHECK(gwsParse("2=5", l) && !gwsValidate(T, N, l, why, sizeof why) && !strcmp(why, "2 unknown here"));
  CHECK(gwsParse("9=-", l) && !gwsValidate(T, N, l, why, sizeof why));
  CHECK(gwsParse("42=-", l) && gwsValidate(T, N, l, why, sizeof why));

  // Apply: listed values, the rest at defaults; calibration left alone.
  CAL_K = 2.5f;
  CHECK(gwsParse("1=300,9=4", l));
  gwsApply(T, N, l);
  CHECK(REPORT_MS == 300000 && JUMP == 4 && ADV_MS == 250 && BURST_S == 6 && TX == 4 && CAL_K == 2.5f);
  l.n = 0;
  gwsApply(T, N, l);
  CHECK(REPORT_MS == 60000 && JUMP == 3.0f);

  // gwsNoCal drops calibration entries; gwsChanged sees radio changes only.
  CHECK(gwsParse("1=300,9=4,42=1.5", l));
  gwsNoCal(T, N, l);
  CHECK(l.n == 2 && gwsFind(l, 42) < 0);
  GwsList a = {}, b = {};
  CHECK(gwsParse("9=4", b) && !gwsChanged(T, N, a, b, GWS_RADIO));
  CHECK(gwsParse("6=4", b) && !gwsChanged(T, N, a, b, GWS_RADIO));   // 4 dBm is the default: no change
  CHECK(gwsParse("6=8", b) && gwsChanged(T, N, a, b, GWS_RADIO));
  CHECK(gwsParse("1=60", a) && gwsParse("", b) && !gwsChanged(T, N, a, b, GWS_RADIO));

  // Readback.
  REPORT_MS = 60000; ADV_MS = 250; BURST_S = 6; TX = -4; JUMP = 1.5f; CAL_K = NAN;
  char out[200];
  gwsDump(T, N, out, sizeof out);
  CHECK(!strcmp(out, "1:60,4:250,5:6,6:-4,9:1.5,42:-"));
  char tiny[20];
  gwsDump(T, N, tiny, sizeof tiny);                     // cut at a whole entry, never mid-number
  CHECK(strlen(tiny) < sizeof tiny && (tiny[strlen(tiny) - 1] != ','));
  char f[20];
  gwsFmt(f, sizeof f, 0.02f); CHECK(!strcmp(f, "0.02"));
  gwsFmt(f, sizeof f, 75000); CHECK(!strcmp(f, "75000"));
  gwsFmt(f, sizeof f, 2.55f); CHECK(!strcmp(f, "2.55"));

  // Record: checksum, damage, sanity.
  GwsRec r;
  gwsBlank(r);
  CHECK(gwsValid(r));
  r.ver = 7; CHECK(!gwsValid(r));                       // changed without a new seal
  gwsSeal(r); CHECK(gwsValid(r));
  r.cur.n = 2; r.cur.id[0] = 5; r.cur.id[1] = 1; gwsSeal(r); CHECK(!gwsValid(r));   // out of order
  r.cur.id[0] = 1; r.cur.id[1] = 5; gwsSeal(r); CHECK(gwsValid(r));
  r.trial = 3; gwsSeal(r); CHECK(!gwsValid(r));
  CHECK(gwsCrc("123456789", 9) == 0xCBF43926u);        // the CRC-32 check value
  CHECK(sizeof(GwsRec) <= 512);                         // fits an NVS blob and a LittleFS block comfortably

  // Radio steps: what the hub writes decodes back to the same values.
  uint8_t w[8];
  CHECK(gwsOpBegin(w, 0x1234) == 3 && w[0] == 'B' && w[1] == 0x34 && w[2] == 0x12);
  CHECK(gwsOpSet(w, 6, -8.0f) == 6 && w[0] == 'S' && w[1] == 6);
  float back; memcpy(&back, w + 2, 4); CHECK(back == -8.0f);

  printf(fails ? "settings: %d FAILED\n" : "settings: all passed\n", fails);
  return fails ? 1 : 0;
}
