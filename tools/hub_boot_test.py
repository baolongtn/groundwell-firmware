#!/usr/bin/env python3
"""Tests for hub_boot.py (run from the tools folder: python3 hub_boot_test.py)."""
import struct
import hub_boot as hb

fails = 0
def check(ok, what):
    global fails
    if not ok: fails += 1; print("FAIL", what)

table = hb.table_csv()
check(table["nvs"] == (0x9000, 0x5000) and table["app1"][0] == 0x1F0000, f"partitions.csv is read: {table}")
app = bytes([0xE9]) + bytes(range(256)) * 20
def build(tbl=table, chip=13, nvs=b"\xff"):
    m = bytearray(b"\xff" * 0x400000)
    m[0:16] = bytes([0xE9, 4, 2, 0x20]) + bytes(8) + struct.pack("<H", chip) + bytes(2)
    p = hb.PT
    for name, (off, size) in tbl.items():
        m[p:p + 32] = b"\xaa\x50\x01\x02" + struct.pack("<II", off, size) + name.encode().ljust(16, b"\0") + bytes(4); p += 32
    m[0x9000:0x9001] = nvs
    m[0x10000:0x10000 + len(app)] = app
    return bytes(m)
def refused(word, *a, **k):
    other = k.pop("app", app)
    t = k.pop("table", table)
    try: hb.boot(build(*a, **k), other, t)
    except ValueError as e: return word in str(e)
    return False

check(hb.boot(build(), app, table) == build()[:0x10000], "the first 64 KB")
moved = {**table, "nvs": (0xA000, 0x4000)}
check(refused("isn't partitions.csv", moved), "a table that isn't the csv")
check(refused("calibrate site", moved, table=moved), "a csv that moved away from what the site uses")
check(refused("bootloader", chip=9), "another chip")
check(refused("isn't blank", nvs=b"\x00"), "settings in the image")
check(refused("this app", app=app[:-1] + b"x"), "another build's app")
print("hub boot: all checks passed" if not fails else f"{fails} check(s) FAILED")
raise SystemExit(1 if fails else 0)
