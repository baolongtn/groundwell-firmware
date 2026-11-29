// Host test (v0.14.0): what tools/fw_sign.py signs, hub/GroundwellHub/fw_sign.h accepts, and nothing else.
//   g++ -std=c++17 -Wall -Wextra -o /tmp/fw_sign_test tools/fw_sign_test.cpp -lmbedcrypto
//   python3 tools/fw_sign_test.py /tmp/fw_sign_test       (makes the keys and files, then runs this)
// Args: key.der other.der hub.bin hubVer hubSigHex node-fw.bin nodeVer
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>
#include "../hub/GroundwellHub/fw_sign.h"

static int fails = 0, passes = 0;
static void check(bool ok, const char *what) { printf("%s %s\n", ok ? "PASS" : "FAIL", what); ok ? passes++ : fails++; }
static std::vector<uint8_t> load(const char *p) {
  std::vector<uint8_t> v; FILE *f = fopen(p, "rb"); if (!f) { perror(p); exit(2); }
  int c; while ((c = fgetc(f)) != EOF) v.push_back((uint8_t)c); fclose(f); return v;
}
static void sha(const uint8_t *p, size_t n, uint8_t out[32]) { FwSha s; s.begin(); s.add(p, n); s.end(out); }

static bool hubOk(const std::vector<uint8_t> &key, const std::vector<uint8_t> &img, const char *ver, const char *sigHex) {
  uint8_t h[32], sig[80]; size_t n; char msg[160];
  sha(img.data(), img.size(), h);
  if (!fwUnhex(sigHex, sig, sizeof sig, n)) return false;
  fwHubMsg(msg, sizeof msg, ver, img.size(), h);
  return fwSigOk(key.data(), key.size(), msg, sig, n);
}
// What the hub does with a node bundle: header, payload hash against it, then the signature.
static bool nodeOk(const std::vector<uint8_t> &key, const std::vector<uint8_t> &b) {
  NodeFwHdr h;
  if (b.size() < NFW_HDR_LEN || !nfwParseHdr(b.data(), h)) return false;
  if (b.size() != NFW_HDR_LEN + h.datLen + h.binLen) return false;
  uint8_t s[32]; char msg[160];
  sha(b.data() + NFW_HDR_LEN, h.datLen + h.binLen, s);
  if (memcmp(s, h.sha, 32)) return false;
  fwNodeMsg(msg, sizeof msg, h);
  return fwSigOk(key.data(), key.size(), msg, h.sig, h.sigLen);
}

int main(int argc, char **argv) {
  if (argc < 8) { fprintf(stderr, "run it from tools/fw_sign_test.py\n"); return 2; }
  auto key = load(argv[1]), other = load(argv[2]), hub = load(argv[3]), node = load(argv[6]);
  const char *ver = argv[4], *sig = argv[5], *nodeVer = argv[7];

  check(hubOk(key, hub, ver, sig), "hub image: release key signature accepted");
  { auto t = hub; t[t.size() / 2] ^= 1; check(!hubOk(key, t, ver, sig), "hub image: one flipped bit refused"); }
  { auto t = hub; t.pop_back(); check(!hubOk(key, t, ver, sig), "hub image: one byte short refused"); }
  check(!hubOk(key, hub, "9.9.9", sig), "hub image: signed for another version refused");
  check(!hubOk(other, hub, ver, sig), "hub image: another key refused");
  { std::string s = sig; s[10] = s[10] == '0' ? '1' : '0'; check(!hubOk(key, hub, ver, s.c_str()), "hub image: altered signature refused"); }
  check(!fwSigOk(nullptr, 0, "x", (const uint8_t *)"12345678", 8), "a hub built without a key refuses everything");

  NodeFwHdr h;
  check(nfwParseHdr(node.data(), h) && !strcmp(h.ver, nodeVer) && h.datLen >= 2, "node bundle: header read (version, init packet)");
  check(nodeOk(key, node), "node bundle: release key signature accepted");
  { auto t = node; t[NFW_HDR_LEN + 20 + 777] ^= 0x80; check(!nodeOk(key, t), "node bundle: one flipped bit in the image refused"); }
  { auto t = node; t[NFW_HDR_LEN + 3] ^= 1; check(!nodeOk(key, t), "node bundle: one flipped bit in the init packet refused"); }
  { auto t = node; memcpy(t.data() + 8, "0.13.9\0\0", 8); check(!nodeOk(key, t), "node bundle: version changed after signing refused"); }
  { auto t = node; t[40] ^= 1; check(!nodeOk(key, t), "node bundle: hash in the header changed refused"); }
  check(!nodeOk(other, node), "node bundle: another key refused");
  { auto t = node; t[0] = 'X'; check(!nodeOk(key, t), "node bundle: not a bundle (magic) refused"); }
  { auto t = node; t.resize(t.size() - 4); check(!nodeOk(key, t), "node bundle: cut short refused"); }
  // A hub signature can't pass for a node bundle: the signed lines name what they are.
  { auto t = node; uint8_t s[80]; size_t n; fwUnhex(sig, s, sizeof s, n); t[64] = (uint8_t)n; memcpy(t.data() + 65, s, n);
    check(!nodeOk(key, t), "node bundle: the hub image's signature refused"); }
  check(!fwVerOk("0.13.5;rm") && !fwVerOk("") && !fwVerOk("0123456789abcdef") && fwVerOk("0.14.0-rc1"), "versions: plain characters, 1 to 15");

  printf("%d of %d passed\n", passes, passes + fails);
  return fails ? 1 : 0;
}
