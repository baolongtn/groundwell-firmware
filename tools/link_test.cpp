// The private link's shared code: encryption against mbedTLS, frames, playback, listening windows, and which radio to use.
//   g++ -std=c++17 -O2 -Wall -Wextra -o /tmp/link tools/link_test.cpp -lmbedcrypto && /tmp/link
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <mbedtls/aes.h>
#include <mbedtls/ccm.h>
#include "../node/GroundwellNode/gw_link.h"
static int bad = 0, n_ = 0;
#define CHECK(x) do { n_++; if (!(x)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)
static void aes(const uint8_t k[16], const uint8_t in[16], uint8_t out[16]) { mbedtls_aes_context c; mbedtls_aes_init(&c); mbedtls_aes_setkey_enc(&c, k, 128); mbedtls_aes_crypt_ecb(&c, MBEDTLS_AES_ENCRYPT, in, out); mbedtls_aes_free(&c); }
static void rnd(uint8_t *p, int n) { while (n--) *p++ = rand(); }

int main() {
  for (int r = 0; r < 4000; r++) {                  // the same bytes as mbedTLS, every length, both ways
    uint8_t k[16], no[13], ad[26], t[60], u[60], tag[8], ta2[8]; rnd(k, 16); rnd(no, 13); rnd(ad, 26); rnd(t, 60); memcpy(u, t, 60);
    uint8_t len = r % 60 + 1, al = r % 2 ? 26 : 14;
    mbedtls_ccm_context c; mbedtls_ccm_init(&c); mbedtls_ccm_setkey(&c, MBEDTLS_CIPHER_ID_AES, k, 128);
    uint8_t out[60]; mbedtls_ccm_encrypt_and_tag(&c, len, no, 13, ad, al, t, out, ta2, 8); mbedtls_ccm_free(&c);
    CHECK(gwlCcm(true, aes, k, no, ad, al, u, len, tag)); CHECK(!memcmp(u, out, len) && !memcmp(tag, ta2, 8));
    CHECK(gwlCcm(false, aes, k, no, ad, al, u, len, tag) && !memcmp(u, t, len));
    memcpy(u, out, len); tag[r % 8] ^= 1 << (r % 7); CHECK(!gwlCcm(false, aes, k, no, ad, al, u, len, tag));
  }
  uint8_t link[16], mac[6], ses[6], key[16], svc[29], p[140], q[140]; rnd(link, 16); rnd(mac, 6); rnd(ses, 6); rnd(svc, 29); gwlNodeKey(link, mac, key);
  uint16_t pan = gwlPan(link); CHECK(pan != 0xFFFF && pan != 0);
  uint8_t mac2[6]; memcpy(mac2, mac, 6); mac2[5] ^= 1; uint8_t key2[16]; gwlNodeKey(link, mac2, key2); CHECK(memcmp(key, key2, 16));
  GwlPeer peer = {}; GwlCtl c = {77, 2, 1, GWL_ON_BEAT, 70, 99, 3}, d; const uint8_t *dat; uint8_t dn;
  uint8_t used = gwlSeal(p, aes, key, pan, mac, ses, 5, c, svc, 29);
  CHECK(used == p[0] - 1 && p[0] <= 127 && used + 2 <= GWL_MAX && !memcmp(gwlMac(p), mac, 6));
  memcpy(q, p, 140); CHECK(gwlOpen(q, aes, key, peer, d, dat, dn) && dn == 29 && !memcmp(dat, svc, 29));
  CHECK(d.seq == 77 && d.at == 2 && d.copy == 1 && d.flags == GWL_ON_BEAT && d.answered == 70 && d.sent == 99 && d.falls == 3);
  memcpy(q, p, 140); CHECK(!gwlOpen(q, aes, key, peer, d, dat, dn));                       // played back
  gwlSeal(p, aes, key, pan, mac, ses, 4, c, svc, 29); CHECK(!gwlOpen(p, aes, key, peer, d, dat, dn));   // an older one
  for (int i = 0; i < used; i++) for (int b = 0; b < 8; b++) {                          // any changed bit, any place but the sequence byte's own
    GwlPeer pe = {}; gwlSeal(p, aes, key, pan, mac, ses, 6, c, svc, 29); p[i] ^= 1 << b; CHECK(!gwlOpen(p, aes, key, pe, d, dat, dn)); }
  gwlSeal(p, aes, key, pan, mac, ses, 6, c, svc, 29); CHECK(!gwlOpen(p, aes, key2, peer, d, dat, dn));   // another node's key
  CHECK(peer.s[0].top == 5);                                                               // a fake moves nothing
  uint8_t s2[6]; rnd(s2, 6); gwlSeal(p, aes, key, pan, mac, s2, 1, c, svc, 11); CHECK(gwlOpen(p, aes, key, peer, d, dat, dn) && dn == 11);   // it restarted
  gwlSeal(p, aes, key, pan, mac, ses, 5, c, svc, 29); CHECK(!gwlOpen(p, aes, key, peer, d, dat, dn));    // the old session is still remembered
  uint8_t junk[140]; for (int i = 0; i < 20000; i++) { rnd(junk, 140); GwlPeer pe = {}; CHECK(!gwlOpen(junk, aes, key, pe, d, dat, dn)); }
  for (uint32_t s = 0; s < 20000; s++) { uint16_t was = 0;                                 // repeats: in order, a frame and its answer apart, in time
    for (int i = 1; i < GWL_COPIES; i++) { uint16_t d = gwlDelay(i, gwlPick(mac, s, i)); CHECK(d >= was + 5 && d <= GWL_LAST_MS); was = d; } }
  CHECK(gwmGoPrivate(true, true, false, false, GWM_FALL, 9, 610000, UINT32_MAX, gwmCompareMs(20000)) && !gwmGoPrivate(true, true, false, false, GWM_DOOR, 0, 609000, 609000, gwmCompareMs(20000)) && gwmCompareMs(60000) == 1830000);

  for (uint32_t per : {60000u, 300000u, 1800000u}) for (uint32_t a : {1000u, 0xFFFFF000u}) {   // windows, also round the clock's wrap
    CHECK(!gwlDue(a + 500, a, per, 250, 4200)); CHECK(!gwlDue(a + per / 2, a, per, 250, 4200));
    for (int k = 1; k < 5; k++) for (int dr : {-40, 0, 40}) { CHECK(gwlDue(a + k * per + dr, a, per, 250, 4200)); CHECK(gwlDue(a + k * per + 3700 + dr, a, per, 250, 4200)); CHECK(!gwlDue(a + k * per + 4300 + dr, a, per, 250, 4200)); } }
  CHECK(!gwlDue(5000, 0, 5000, 250, 4200));          // fast readings: no windows
  CHECK(!gwlDue(60000 * 25, 0, 60000, 250, 4200));   // gone: no windows
  double on = 0; for (uint32_t t = 60000; t < 6000000; t += 10) on += gwlDue(t, 0, 60000, 250, 0); CHECK(on / 594000 < .006);   // heard at once: under 0.6% of the time

  const uint32_t NO = UINT32_MAX;                                                          // which radio
  CHECK(!gwmGoPrivate(false, true, false, false, GWM_BT, 0, 9e8, 9e8)); CHECK(!gwmGoPrivate(true, false, false, false, GWM_BT, 0, 9e8, 9e8));
  CHECK(!gwmGoPrivate(true, true, true, false, GWM_BT, 0, 9e8, 9e8)); CHECK(!gwmGoPrivate(true, true, false, true, GWM_BT, 0, 9e8, 9e8));
  CHECK(!gwmGoPrivate(true, true, false, false, GWM_BT, 0, 599000, NO) && gwmGoPrivate(true, true, false, false, GWM_BT, 0, 600000, NO));
  CHECK(!gwmGoPrivate(true, true, false, false, GWM_DOOR, 0, 200000, 179000) && gwmGoPrivate(true, true, false, false, GWM_DOOR, 0, 200000, 180000));
  CHECK(!gwmGoPrivate(true, true, false, false, GWM_FALL, 1, 1799000, 400000) && gwmGoPrivate(true, true, false, false, GWM_FALL, 1, 1800000, NO));
  CHECK(!gwmGoPrivate(true, true, false, false, GWM_FALL, 4, 43199000, NO) && gwmGoPrivate(true, true, false, false, GWM_FALL, 9, 43200000, NO));
  if (bad) printf("%d of %d FAILED\n", bad, n_); else printf("link: all %d checks passed\n", n_);
  return bad ? 1 : 0;
}
