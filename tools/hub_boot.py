#!/usr/bin/env python3
"""hub-boot.bin for a release: the part of a hub's flash under its app, for putting a blank hub on its feet from the
calibrate site (calibrate.groundwellgrows.com). It is the first 64 KB of GroundwellHub.ino.merged.bin: the bootloader, the
partition table and the first-slot marker. The app itself is the release's signed GroundwellHub.ino.bin, at 0x10000.

The site writes the pieces one by one and leaves the settings area (0x9000 to 0xE000) alone, so a hub that is set up keeps
its serial, Wi-Fi, links and calibration. That only works while the partition table stays as it is, so this script checks
the built table against hub/GroundwellHub/partitions.csv and the offsets the site uses, and fails the build if they moved.

  python3 tools/hub_boot.py build/hub/GroundwellHub.ino.merged.bin build/hub/GroundwellHub.ino.bin build/release
                                                 # build/release/hub-boot.bin and hub-boot.bin.sha256
"""
import csv, hashlib, os, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
TABLE = os.path.join(HERE, "..", "hub", "GroundwellHub", "partitions.csv")
LEN, PT = 0x10000, 0x8000
# What public/calibrate/firmware.js in groundwell-cloud counts on (name: offset, size).
SITE = {"nvs": (0x9000, 0x5000), "otadata": (0xE000, 0x2000), "app0": (0x10000, 0x1E0000)}


def table_csv(path=TABLE):
    with open(path, newline="") as f:
        rows = [[c.strip() for c in r] for r in csv.reader(f) if r and not r[0].lstrip().startswith("#")]
    return {r[0]: (int(r[3], 0), int(r[4], 0)) for r in rows}


def table_bin(b):
    out, p = {}, PT
    while b[p:p + 2] == b"\xaa\x50":
        off, size = struct.unpack_from("<II", b, p + 4)
        out[b[p + 12:p + 28].rstrip(b"\0").decode()] = (off, size)
        p += 32
    return out


def boot(merged, app, table):
    """The first 64 KB, or ValueError with what is wrong."""
    def need(ok, why):
        if not ok:
            raise ValueError(why)
    need(len(merged) >= LEN + len(app), "merged.bin is shorter than the app")
    need(merged[LEN:LEN + len(app)] == app, "merged.bin doesn't hold this app at 0x10000")
    need(merged[0] == 0xE9 and struct.unpack_from("<H", merged, 12)[0] == 13, "no ESP32-C6 bootloader at 0x0")
    need(table_bin(merged) == table, f"the built partition table isn't partitions.csv: {table_bin(merged)}")
    for name, at in SITE.items():
        need(table.get(name) == at, f"partition {name} moved to {table.get(name)}: change the calibrate site (groundwell-cloud public/calibrate/firmware.js) first")
    need(set(merged[0x9000:0xE000]) == {0xFF}, "the settings area isn't blank in merged.bin")
    return merged[:LEN]


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    try:
        b = boot(open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read(), table_csv())
    except ValueError as e:
        sys.exit(f"hub-boot.bin: {e}")
    os.makedirs(sys.argv[3], exist_ok=True)
    open(os.path.join(sys.argv[3], "hub-boot.bin"), "wb").write(b)
    sha = hashlib.sha256(b).hexdigest()
    open(os.path.join(sys.argv[3], "hub-boot.bin.sha256"), "w", newline="\n").write(sha + "\n")
    print(f"hub-boot.bin: {len(b)} bytes, sha256 {sha}")


if __name__ == "__main__":
    main()
