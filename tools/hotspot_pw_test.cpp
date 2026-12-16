// Host test of the provisioned hub's hotspot password (v0.15.0): hotspotPass() cut from the hub sketch must give the
// same 10 characters as tools/provision_hub.py and the cloud's tools/labels.mjs, or stickers would carry the wrong one.
// Run from the tools folder:
//   python3 -c "s=open('../hub/GroundwellHub/GroundwellHub.ino').read(); a=s.index('// ---- hotspot password'); b=s.index('// ---- end hotspot password'); open('hub_hotspot.inc','w').write(s[a:b])"
//   g++ -std=c++17 -Wall -o hotspotpw hotspot_pw_test.cpp -lmbedcrypto && ./hotspotpw
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <mbedtls/md.h>
#include "hub_hotspot.inc"
int main() {
  int fails = 0;
  struct { const char *secret, *want; } v[] = {
    {"AAAAAAAAAAAAAAAAAAAAAb_c-dZZZZZZZZZZZZZZZZZ", "QK920QHD3E"},   // the same vector is in provision_hub_test.py
  };
  for (auto &t : v) {
    char pw[11];
    hotspotPass(t.secret, pw);
    if (strcmp(pw, t.want)) { printf("FAIL %s -> %s, want %s\n", t.secret, pw, t.want); fails++; }
    for (char *c = pw; *c; c++) if (!strchr("0123456789ABCDEFGHJKMNPQRSTVWXYZ", *c)) { printf("FAIL character %c\n", *c); fails++; }
  }
  char a[11], b[11];
  hotspotPass("q-some-other-secret-1234567890", a);
  hotspotPass("q-some-other-secret-1234567891", b);
  if (!strcmp(a, b) || strlen(a) != 10) { printf("FAIL different secrets, same password\n"); fails++; }
  printf(fails ? "%d FAILURES\n" : "hotspot password: ALL PASS\n", fails);
  return fails ? 1 : 0;
}
