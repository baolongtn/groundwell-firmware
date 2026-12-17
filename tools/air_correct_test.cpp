// Host test of the hub board's air correction (hub 0.15.4): airCorrect() cut from local_sensors.h. A temperature offset,
// and the humidity worked out again so the water in the air stays the same. Run from the tools folder:
//   python3 -c "s=open('../hub/GroundwellHub/local_sensors.h').read(); a=s.index('static float airTOff = 0;'); b=s.index('static void lsBegin('); open('hub_air.inc','w').write(s[a:b])"
//   g++ -std=c++17 -Wall -o aircorr air_correct_test.cpp && ./aircorr
#include <math.h>
#include <cmath>
#include <cstdio>
#include "hub_air.inc"
static int fails = 0;
static void near(float a, float b, float tol, const char *m) { if (std::fabs(a - b) > tol) { printf("FAIL %s: %.3f, want %.3f\n", m, a, b); fails++; } }
int main() {
  float t = 33.3f, h = 25.0f;
  airCorrect(t, h);                                  // no offset: unchanged
  near(t, 33.3f, 1e-4f, "no offset t"); near(h, 25.0f, 1e-4f, "no offset rh");
  airTOff = -8.9f;                                   // 92 F read, about 76 F in the room
  airCorrect(t, h);
  near(t, 24.4f, 1e-3f, "offset t");
  near(h, 41.6f, 0.4f, "same water at 24.4 C");     // 25 % at 33.3 C holds about 12.8 hPa: 41.6 % at 24.4 C
  float dew1 = 0, dew2 = 0;                          // the dew point doesn't move
  auto dew = [](float tc, float rh) { float g = std::log(rh / 100.0f) + 17.62f * tc / (243.12f + tc); return 243.12f * g / (17.62f - g); };
  dew1 = dew(33.3f, 25.0f); dew2 = dew(t, h);
  near(dew2, dew1, 0.05f, "dew point kept");
  t = 30.0f; h = 95.0f; airCorrect(t, h);            // cooled past saturation: capped at 100 %
  near(h, 100.0f, 1e-4f, "capped");
  printf(fails ? "%d FAILURES\n" : "air correction: ALL PASS\n", fails);
  return fails ? 1 : 0;
}
