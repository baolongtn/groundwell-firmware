#!/usr/bin/env python3
"""Signed firmware for GROUNDWELL (v0.14.0): the release key, the node bundle and release.json.

  python tools/fw_sign.py keygen                      # a new release key, printed once (PEM): paste it into the
                                                      # firmware repo's secret FW_SIGNING_KEY, and keep no copy
  python tools/fw_sign.py pubkey                      # hub/GroundwellHub/fw_pubkey.h from FW_SIGNING_KEY (or --key FILE)
  python tools/fw_sign.py release HUB.bin NODE.zip OUTDIR [--board evt1] [--also dvt1=NODE2.zip]
                                                      #        [--node-ino PATH] [--hub-ino PATH]
                                                      # OUTDIR/node-fw.bin and OUTDIR/release.json, signed
                                                      # --board: the board NODE.zip was built for. It ends the node
                                                      # version ("0.15.1-evt1"), as the node itself reports it; the
                                                      # hub only sends a build to nodes with the same ending
                                                      # --also: a second board's build of the same node version, as
                                                      # OUTDIR/node-fw-dvt1.bin. One release then serves both boards:
                                                      # its tag leaves the board out (h0.22.0-n0.19.0), "node" in
                                                      # release.json stays the first one (hubs before 0.22.0 know only
                                                      # that), and "nodes" lists every board

The key: ECDSA P-256. The private key lives only in the GitHub secret FW_SIGNING_KEY; the GitHub build signs each
release with it and builds its public key into the hub (fw_pubkey.h, not committed). The hub installs only what that
key signed, so neither the cloud nor the network between can hand it other firmware.

What is signed (SHA-256, then ECDSA), one line per file:
  groundwell-hub|<version>|<size>|<sha256 hex>                      the hub app image (GroundwellHub.ino.bin)
  groundwell-node|<version>|<dat bytes>|<bin bytes>|<sha256 hex>    the node bundle's payload (init packet, then image)

The node bundle (node-fw.bin): a 256-byte header, then the node's DFU init packet (.dat), then its image (.bin).
Header, little-endian: "GWN1", header length (256), version (16 bytes, NUL-padded), dat length, bin length,
SHA-256 of dat+bin (32), signature length (1), signature (DER, up to 80), zeros. hub/GroundwellHub/fw_sign.h reads it.
Uses the openssl command line (on every GitHub runner and in Git Bash on Windows).
"""
import hashlib, json, os, re, struct, subprocess, sys, tempfile, zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
HUB_INO = os.path.join(HERE, "..", "hub", "GroundwellHub", "GroundwellHub.ino")
NODE_INO = os.path.join(HERE, "..", "node", "GroundwellNode", "GroundwellNode.ino")
PUBKEY_H = os.path.join(HERE, "..", "hub", "GroundwellHub", "fw_pubkey.h")
HDR_LEN = 256
VER_RE = re.compile(r"^[0-9A-Za-z.\-]{1,15}$")


def openssl(args, data=None):
    r = subprocess.run(["openssl"] + args, input=data, capture_output=True)
    if r.returncode:
        sys.exit("openssl " + " ".join(args) + " failed: " + r.stderr.decode(errors="replace"))
    return r.stdout


class Key:
    """The private key in a temporary file (openssl needs one), from FW_SIGNING_KEY or --key FILE."""
    def __init__(self, path=None):
        pem = open(path, "rb").read() if path else os.environ.get("FW_SIGNING_KEY", "").encode()
        if b"PRIVATE KEY" not in pem:
            self.path = None
            return
        fd, self.path = tempfile.mkstemp(suffix=".pem")
        os.chmod(self.path, 0o600)
        with os.fdopen(fd, "wb") as f:
            f.write(pem.replace(b"\r\n", b"\n").strip() + b"\n")

    def __enter__(self): return self

    def __exit__(self, *a):
        if self.path: os.remove(self.path)

    def pub_der(self):
        return openssl(["pkey", "-in", self.path, "-pubout", "-outform", "DER"])

    def sign(self, msg):
        sig = openssl(["dgst", "-sha256", "-sign", self.path], msg.encode())
        if not 8 <= len(sig) <= 80: sys.exit("unexpected signature length %d: the key must be ECDSA P-256" % len(sig))
        return sig


def version_of(ino, name):
    src = open(ino, encoding="utf-8").read()
    found = re.findall(name + r'\s*=\s*"([^"]+)"', src) + re.findall(r'#define\s+' + name + r'\s+"([^"]+)"', src)
    found = [v for v in found if "crashtest" not in v]           # the hub's rollback test build isn't released
    if not found or not VER_RE.match(found[0]): sys.exit(f"no usable {name} in {ino}")
    return found[0]


def hub_msg(ver, size, sha): return f"groundwell-hub|{ver}|{size}|{sha}"
def node_msg(ver, dat_len, bin_len, sha): return f"groundwell-node|{ver}|{dat_len}|{bin_len}|{sha}"


def node_bundle(zpath, ver, key):
    with zipfile.ZipFile(zpath) as z:
        app = json.loads(z.read("manifest.json"))["manifest"]["application"]
        binb, dat = z.read(app["bin_file"]), z.read(app["dat_file"])
    if len(binb) % 4: sys.exit(f"node image is {len(binb)} bytes, not a multiple of 4")
    sha = hashlib.sha256(dat + binb).hexdigest()
    sig = key.sign(node_msg(ver, len(dat), len(binb), sha))
    hdr = struct.pack("<4sI16sII32sB80s", b"GWN1", HDR_LEN, ver.encode(), len(dat), len(binb), bytes.fromhex(sha), len(sig), sig)
    return hdr.ljust(HDR_LEN, b"\0") + dat + binb, sha, len(dat), len(binb)


def cmd_keygen():
    pem = openssl(["genpkey", "-algorithm", "EC", "-pkeyopt", "ec_paramgen_curve:P-256"])
    sys.stdout.write(pem.decode())
    sys.stderr.write("\nThat is the GROUNDWELL release key. Paste all of it, BEGIN and END lines included, into\n"
                     "GitHub > groundwell-firmware > Settings > Secrets and variables > Actions > New repository secret,\n"
                     "named FW_SIGNING_KEY. Then close this window: nothing else needs a copy.\n")


def cmd_pubkey(args):
    with Key(args[args.index("--key") + 1] if "--key" in args else None) as k:
        if not k.path:
            if os.path.exists(PUBKEY_H): os.remove(PUBKEY_H)
            print("No FW_SIGNING_KEY: the hub is built without a release key and refuses updates from the cloud.")
            return
        der = k.pub_der()
    arr = "\n".join("  " + ", ".join(f"0x{x:02x}" for x in der[i:i + 16]) + "," for i in range(0, len(der), 16))
    fp = hashlib.sha256(der).hexdigest()[:16]
    with open(PUBKEY_H, "w", newline="\n") as f:
        f.write("// Generated by tools/fw_sign.py pubkey from the release key (FW_SIGNING_KEY). Don't edit; don't commit.\n")
        f.write("#pragma once\n#define GW_FW_KEY 1\n")
        f.write(f'static const char FW_KEY_ID[] = "{fp}";   // first 16 hex digits of the SHA-256 of the key\n')
        f.write(f"static const uint8_t FW_PUBKEY[] = {{\n{arr}\n}};\n")
    print(f"fw_pubkey.h: release key {fp}")


def cmd_release(args):
    hub_bin, node_zip, out = args[0], args[1], args[2]
    node_ino = args[args.index("--node-ino") + 1] if "--node-ino" in args else NODE_INO
    hub_ino = args[args.index("--hub-ino") + 1] if "--hub-ino" in args else HUB_INO
    with Key(args[args.index("--key") + 1] if "--key" in args else None) as k:
        if not k.path: sys.exit("FW_SIGNING_KEY isn't set: nothing to sign with")
        hver, nver = version_of(hub_ino, "GW_FW_VERSION"), version_of(node_ino, "FW_VERSION")
        plain, board = nver, args[args.index("--board") + 1] if "--board" in args else ""
        if board: nver += "-" + board
        also = args[args.index("--also") + 1].split("=", 1) if "--also" in args else None
        if also and (len(also) != 2 or not board or also[0] == board): sys.exit("--also takes BOARD=NODE.zip, another board than --board")
        if not VER_RE.match(nver): sys.exit(f"node version {nver} is too long or has odd characters")
        hub = open(hub_bin, "rb").read()
        hsha = hashlib.sha256(hub).hexdigest()
        bundle, nsha, dlen, blen = node_bundle(node_zip, nver, k)
        rel = {
            "tag": f"h{hver}-n{plain if also else nver}",
            "hub": {"ver": hver, "file": "GroundwellHub.ino.bin", "size": len(hub), "sha": hsha, "sig": k.sign(hub_msg(hver, len(hub), hsha)).hex()},
            "node": {"ver": nver, "file": "node-fw.bin", "size": len(bundle), "datLen": dlen, "binLen": blen, "sha": nsha},
            "key": hashlib.sha256(k.pub_der()).hexdigest()[:16],
            "commit": os.environ.get("GITHUB_SHA", ""),
        }
        os.makedirs(out, exist_ok=True)
        if also:
            ver2, file2 = f"{plain}-{also[0]}", f"node-fw-{also[0]}.bin"
            if not VER_RE.match(ver2): sys.exit(f"node version {ver2} is too long or has odd characters")
            b2, sha2, dlen2, blen2 = node_bundle(also[1], ver2, k)
            rel["nodes"] = {board: rel["node"], also[0]: {"ver": ver2, "file": file2, "size": len(b2), "datLen": dlen2, "binLen": blen2, "sha": sha2}}
            open(os.path.join(out, file2), "wb").write(b2)
    open(os.path.join(out, "node-fw.bin"), "wb").write(bundle)
    open(os.path.join(out, "GroundwellHub.ino.bin"), "wb").write(hub)
    json.dump(rel, open(os.path.join(out, "release.json"), "w"), indent=1)
    print(f"release {rel['tag']}: hub {len(hub)} bytes, node bundle {len(bundle)} bytes, key {rel['key']}")


if __name__ == "__main__":
    a = sys.argv[1:]
    if not a: sys.exit(__doc__)
    {"keygen": lambda: cmd_keygen(), "pubkey": lambda: cmd_pubkey(a[1:]), "release": lambda: cmd_release(a[1:])}.get(a[0], lambda: sys.exit(__doc__))()
