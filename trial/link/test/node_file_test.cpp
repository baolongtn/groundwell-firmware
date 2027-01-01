// The signed trial node file, checked with the hub's own code: signature, board, and "newer than what the node runs".
// Args: key.der node-link-trial.bin <version the node runs now>
#include <cstdio>
#include <vector>
#include "fw_sign.h"
#include "node_dfu.h"
static std::vector<uint8_t> load(const char *p) { std::vector<uint8_t> v; FILE *f = fopen(p, "rb"); int c; while (f && (c = fgetc(f)) != EOF) v.push_back(c); if (f) fclose(f); return v; }
static int bad = 0;
static void CK(bool ok, const char *w) { printf("%s %s\n", ok ? "ok  " : "FAIL", w); bad += !ok; }
int main(int, char **a) {
  auto key = load(a[1]), b = load(a[2]); NodeFwHdr h;
  bool hdr = b.size() > NFW_HDR_LEN && nfwParseHdr(b.data(), h); CK(hdr, "header reads"); if (!hdr) return 1;
  CK(b.size() == NFW_HDR_LEN + h.datLen + h.binLen, "size matches the header");
  uint8_t s[32]; char m[160]; FwSha sh; sh.begin(); sh.add(b.data() + NFW_HDR_LEN, h.datLen + h.binLen); sh.end(s); fwNodeMsg(m, sizeof m, h);
  CK(!memcmp(s, h.sha, 32) && fwSigOk(key.data(), key.size(), m, h.sig, h.sigLen), "signed by the release key");
  CK(dfuSameBoard(h.ver, a[3]) && dfuBoardSlot(h.ver) == 0, "for the EVT1 board");
  CK(dfuVersionCompare(h.ver, a[3]) > 0, "a node on today's version gets it");
  CK(dfuVersionCompare(a[3], h.ver) <= 0, "the cloud's normal version doesn't replace it on the hub");
  CK(dfuVersionCompare("0.20.1-evt1", h.ver) > 0 && dfuVersionCompare("0.21.0-evt1", h.ver) > 0, "any later release replaces it");
  CK(dfuVersionCompare(a[3], "0.19.9-evt1") > 0 && dfuSameBoard(a[3], "0.19.9-evt1"), "after the trial the node gets the normal version again");
  return bad ? 1 : 0;
}
