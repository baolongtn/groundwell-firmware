#!/usr/bin/env python3
"""Makes two throwaway keys, a fake hub image and node package, signs them with tools/fw_sign.py, then runs
tools/fw_sign_test.cpp (built to the path given) on the result.  python3 tools/fw_sign_test.py /tmp/fw_sign_test"""
import json, os, subprocess, sys, tempfile, zipfile
here = os.path.dirname(os.path.abspath(__file__))
t = tempfile.mkdtemp()
run = lambda *a, **k: subprocess.run(list(a), check=True, capture_output=True, **k).stdout
for name in ("key", "other"):
    open(f"{t}/{name}.pem", "wb").write(run("openssl", "genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-256"))
    open(f"{t}/{name}.der", "wb").write(run("openssl", "pkey", "-in", f"{t}/{name}.pem", "-pubout", "-outform", "DER"))
open(f"{t}/hub.bin", "wb").write(os.urandom(300_001))
open(f"{t}/hub.ino", "w").write('#define GW_FW_VERSION "9.0.0-crashtest"\n#define GW_FW_VERSION "0.14.0"\n')
open(f"{t}/node.ino", "w").write('static const char *FW_VERSION = "0.13.5";\n')
with zipfile.ZipFile(f"{t}/node.zip", "w") as z:
    z.writestr("manifest.json", json.dumps({"manifest": {"application": {"bin_file": "a.bin", "dat_file": "a.dat"}}}))
    z.writestr("a.bin", os.urandom(137_216)); z.writestr("a.dat", os.urandom(14))
out = run(sys.executable, f"{here}/fw_sign.py", "release", f"{t}/hub.bin", f"{t}/node.zip", f"{t}/out",
          "--key", f"{t}/key.pem", "--hub-ino", f"{t}/hub.ino", "--node-ino", f"{t}/node.ino").decode()
print(out.strip())
rel = json.load(open(f"{t}/out/release.json"))
assert rel["tag"] == "h0.14.0-n0.13.5" and rel["hub"]["ver"] == "0.14.0", rel
assert os.path.getsize(f"{t}/out/node-fw.bin") == rel["node"]["size"] == 256 + 14 + 137_216
# the same node package as an EVT1 build: the board ends the version, in the tag and under the signature
run(sys.executable, f"{here}/fw_sign.py", "release", f"{t}/hub.bin", f"{t}/node.zip", f"{t}/evt1", "--board", "evt1",
    "--key", f"{t}/key.pem", "--hub-ino", f"{t}/hub.ino", "--node-ino", f"{t}/node.ino")
r2 = json.load(open(f"{t}/evt1/release.json"))
assert r2["tag"] == "h0.14.0-n0.13.5-evt1" and r2["node"]["ver"] == "0.13.5-evt1", r2
# one release for both boards: the first build as before, the second in its own file, both signed
with zipfile.ZipFile(f"{t}/node2.zip", "w") as z:
    z.writestr("manifest.json", json.dumps({"manifest": {"application": {"bin_file": "a.bin", "dat_file": "a.dat"}}}))
    z.writestr("a.bin", os.urandom(137_000)); z.writestr("a.dat", os.urandom(14))
run(sys.executable, f"{here}/fw_sign.py", "release", f"{t}/hub.bin", f"{t}/node.zip", f"{t}/both", "--board", "evt1", "--also", f"dvt1={t}/node2.zip",
    "--key", f"{t}/key.pem", "--hub-ino", f"{t}/hub.ino", "--node-ino", f"{t}/node.ino")
r3 = json.load(open(f"{t}/both/release.json"))
assert r3["tag"] == "h0.14.0-n0.13.5" and r3["node"]["ver"] == "0.13.5-evt1" and r3["nodes"]["evt1"] == r3["node"], r3
d = r3["nodes"]["dvt1"]
assert d["ver"] == "0.13.5-dvt1" and d["file"] == "node-fw-dvt1.bin" and os.path.getsize(f"{t}/both/node-fw-dvt1.bin") == d["size"] == 256 + 14 + 137_000, d
for f, v in (("node-fw.bin", "0.13.5-evt1"), ("node-fw-dvt1.bin", "0.13.5-dvt1")):
    if subprocess.run([sys.argv[1], f"{t}/key.der", f"{t}/other.der", f"{t}/both/GroundwellHub.ino.bin", r3["hub"]["ver"], r3["hub"]["sig"], f"{t}/both/{f}", v]).returncode: sys.exit(1)
if subprocess.run([sys.argv[1], f"{t}/key.der", f"{t}/other.der", f"{t}/evt1/GroundwellHub.ino.bin",
                   r2["hub"]["ver"], r2["hub"]["sig"], f"{t}/evt1/node-fw.bin", r2["node"]["ver"]]).returncode: sys.exit(1)
sys.exit(subprocess.run([sys.argv[1], f"{t}/key.der", f"{t}/other.der", f"{t}/out/GroundwellHub.ino.bin",
                         rel["hub"]["ver"], rel["hub"]["sig"], f"{t}/out/node-fw.bin", rel["node"]["ver"]]).returncode)
