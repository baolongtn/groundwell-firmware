// Host-side test of the EVT1 calibration math (v0.14.0): the checks behind CAL LUX, CAL AIRT and CAL SOILT.
// The functions are cut from the node sketch, between its cal math markers.
// Run from the tools folder:
//   python3 -c "s=open('../node/GroundwellNode/GroundwellNode.ino').read(); a=s.index('// ---- cal math'); b=s.index('// ---- end cal math'); open('node_cal.inc','w').write(s[a:b])"
//   g++ -std=c++17 -Wall -Wextra -o calmath cal_math_test.cpp && ./calmath
#include <cstdio>
#include <cstdint>
#include <cmath>
#include <cstring>
// the node's EVT1 settings (same values as the sketch)
static const float LUX_SCALE_MIN = 0.2f, LUX_SCALE_MAX = 8.0f;
static const float LUX_CAL_MIN = 50.0f, LUX_CAL_MAX = 100000.0f;
#include "node_cal.inc"

int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); fails++; } } while (0)
#define NEAR(a, b, tol) (fabsf((a) - (b)) <= (tol))

int main() {
  // stats
  float v[5] = {100, 102, 98, 101, 99}, mean, spread;
  calStats(v, 5, mean, spread);
  CHECK(NEAR(mean, 100.0f, 1e-4f) && NEAR(spread, 4.0f, 1e-4f));
  float one[1] = {7.5f};
  calStats(one, 1, mean, spread);
  CHECK(NEAR(mean, 7.5f, 1e-6f) && spread == 0.0f);

  // CAL LUX: a light pipe passing 40% (measured 400 against a 1000 lux reference) -> scale 2.5
  float scale;
  CHECK(calLuxCheck(1000.0f, 400.0f, 5.0f, scale) == nullptr && NEAR(scale, 2.5f, 1e-4f));
  CHECK(calLuxCheck(1000.0f, 1000.0f, 0.0f, scale) == nullptr && NEAR(scale, 1.0f, 1e-6f));
  // limits of the scale: 0.2 and 8 pass, just outside fail
  CHECK(calLuxCheck(1000.0f, 5000.0f, 0.0f, scale) == nullptr && NEAR(scale, 0.2f, 1e-5f));
  CHECK(calLuxCheck(1000.0f, 4999.0f, 0.0f, scale) == nullptr);
  CHECK(calLuxCheck(1000.0f, 5001.0f, 0.0f, scale) != nullptr && !strcmp(calLuxCheck(1000.0f, 5001.0f, 0.0f, scale), "scale_out_of_range"));
  CHECK(calLuxCheck(1000.0f, 125.0f, 0.0f, scale) == nullptr && NEAR(scale, 8.0f, 1e-4f));
  CHECK(calLuxCheck(1000.0f, 124.0f, 0.0f, scale) != nullptr);
  // reference out of range, no light, unsteady light, NaN everywhere
  CHECK(!strcmp(calLuxCheck(49.0f, 50.0f, 0.0f, scale), "reference_out_of_range"));
  CHECK(!strcmp(calLuxCheck(100001.0f, 50.0f, 0.0f, scale), "reference_out_of_range"));
  CHECK(!strcmp(calLuxCheck(500.0f, 0.5f, 0.0f, scale), "no_light_measured"));
  CHECK(!strcmp(calLuxCheck(500.0f, 400.0f, 21.0f, scale), "light_unsteady"));       // spread over 5% of the reading
  CHECK(calLuxCheck(500.0f, 400.0f, 19.0f, scale) == nullptr);
  CHECK(calLuxCheck(NAN, 400.0f, 0.0f, scale) != nullptr);
  CHECK(calLuxCheck(500.0f, NAN, 0.0f, scale) != nullptr);
  CHECK(NEAR(scale, 1.0f, 1e-6f));                                                    // a failed check never leaves a scale behind

  // CAL AIRT / CAL SOILT
  float off;
  CHECK(calOffsetCheck(25.00f, 24.60f, 0.10f, 1.5f, off) == nullptr && NEAR(off, 0.40f, 1e-4f));
  CHECK(calOffsetCheck(25.00f, 25.90f, 0.10f, 1.5f, off) == nullptr && NEAR(off, -0.90f, 1e-4f));
  CHECK(calOffsetCheck(25.00f, 23.50f, 0.10f, 1.5f, off) == nullptr);                 // exactly at the limit
  CHECK(!strcmp(calOffsetCheck(25.00f, 23.40f, 0.10f, 1.5f, off), "offset_too_large"));
  CHECK(!strcmp(calOffsetCheck(25.00f, 26.60f, 0.10f, 1.5f, off), "offset_too_large"));
  CHECK(!strcmp(calOffsetCheck(25.00f, 25.00f, 0.31f, 1.5f, off), "temperature_unsteady"));
  CHECK(calOffsetCheck(25.00f, 25.00f, 0.30f, 1.5f, off) == nullptr);
  CHECK(!strcmp(calOffsetCheck(75.0f, 25.0f, 0.0f, 1.5f, off), "reference_out_of_range"));   // a typo like 750 for 25.0
  CHECK(!strcmp(calOffsetCheck(-25.0f, 25.0f, 0.0f, 1.5f, off), "reference_out_of_range"));
  CHECK(calOffsetCheck(25.0f, 23.0f, 0.0f, 2.0f, off) == nullptr);                    // the soil NTC allows 2 C
  CHECK(calOffsetCheck(25.0f, 22.9f, 0.0f, 2.0f, off) != nullptr);
  CHECK(calOffsetCheck(NAN, 25.0f, 0.0f, 1.5f, off) != nullptr);
  CHECK(calOffsetCheck(25.0f, NAN, 0.0f, 1.5f, off) != nullptr);
  CHECK(calOffsetCheck(25.0f, 25.0f, NAN, 1.5f, off) != nullptr);

  if (fails) { printf("%d check(s) FAILED\n", fails); return 1; }
  printf("cal math: all checks passed\n");
  return 0;
}
