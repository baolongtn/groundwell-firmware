#!/usr/bin/env python3
"""The settings catalog: every tunable value of the node and the hub (their SETS tables), as JSON for the cloud's
admin site. The firmware tables are the source; the cloud keeps a copy (groundwell-cloud/src/settings_catalog.json).

  python3 tools/settings_catalog.py            write tools/settings_catalog.json
  python3 tools/settings_catalog.py --check    fail if tools/settings_catalog.json is out of date (the GitHub build)

Copy the file into groundwell-cloud/src/ whenever it changes. Ids never change meaning: the cloud stores them.
"""
import json, os, re, sys

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
NODE = os.path.join(ROOT, "node", "GroundwellNode", "GroundwellNode.ino")
HUB = os.path.join(ROOT, "hub", "GroundwellHub", "GroundwellHub.ino")
OUT = os.path.join(ROOT, "tools", "settings_catalog.json")

NODE_BOARDS = ["evt1", "ldr", "i2c", "nano"]          # the node's readback says which one ("b=")
CONDS = {                                               # #if lines inside the node's table, and the boards they keep
    "GW_EVT1": {"evt1"},
    "!GW_EVT1": {"ldr", "i2c", "nano"},
    "LIGHT_SENSOR == LIGHT_LDR": {"ldr", "nano"},
}
FLAGS = ["radio", "boot", "recal", "cal", "int"]       # GWS_RADIO 1, GWS_BOOT 2, GWS_RECAL 4, GWS_CAL 8, GWS_INT 16
ROW = re.compile(r'^\s*\{\s*(\w+),\s*"(\w+)",\s*(GWS_\w+),\s*&(\w+),\s*([^,]+),\s*([^,]+),\s*([^,]+),\s*([^,]+?),\s*([^}]*?)\s*\},?\s*(//.*)?$')


def num(t, consts):
    t = t.strip()
    if t == "NAN":
        return None
    m = re.fullmatch(r"GW_ESP32 \? (\S+) : (\S+)", t)
    if m:
        return {"default": num(m.group(2), consts), "nano": num(m.group(1), consts)}
    t = t.rstrip("fF") if re.fullmatch(r"-?[\d.]+[fF]", t) else t
    if t in consts:
        return consts[t]
    v = float(t)
    return int(v) if v == int(v) and "." not in t else v


def table(path, boards):
    src = open(path, encoding="utf-8").read()
    consts = {k: int(v) for k, v in re.findall(r"(ID_\w+)\s*=\s*(\d+)", src)}
    a = src.index("static const GwSet SETS[] = {")
    b = src.index("};", a)
    rows, stack = [], []
    for line in src[a:b].splitlines()[1:]:
        s = line.strip()
        if s.startswith("#if "):
            stack.append(CONDS[s[4:].strip()])
            continue
        if s.startswith("#endif"):
            stack.pop()
            continue
        m = ROW.match(line)
        if not m:
            continue
        rid, key, typ, var, scale, lo, hi, dflt, flags, _ = m.groups()
        keep = set(boards)
        for c in stack:
            keep &= c
        fl = [n for i, n in enumerate(FLAGS) if f"GWS_{n.upper()}" in flags]
        d = num(dflt, consts)
        row = {"id": num(rid, consts), "key": key, "type": typ[4:].lower(), "var": var, "scale": num(scale, consts),
               "min": num(lo, consts), "max": num(hi, consts), "def": d["default"] if isinstance(d, dict) else d, "flags": fl}
        if isinstance(d, dict):
            row["defBy"] = {"nano": d["nano"]}
        if boards:
            row["boards"] = [x for x in boards if x in keep]
        rows.append(row)
    ids = [r["id"] for r in rows]
    if len(ids) != len(set(ids)):
        sys.exit(f"duplicate setting id in {path}")
    return rows


def build():
    return {"_note": "Made by groundwell-firmware/tools/settings_catalog.py from the SETS tables. Do not edit by hand.",
            "nodeBoards": NODE_BOARDS, "node": table(NODE, NODE_BOARDS), "hub": table(HUB, [])}


def main():
    text = json.dumps(build(), indent=1) + "\n"
    if "--check" in sys.argv:
        old = open(OUT, encoding="utf-8").read() if os.path.exists(OUT) else ""
        if old != text:
            sys.exit("tools/settings_catalog.json is out of date: run python3 tools/settings_catalog.py and copy it to groundwell-cloud/src/")
        print("settings catalog up to date:", len(build()["node"]), "node settings,", len(build()["hub"]), "hub settings")
        return
    open(OUT, "w", encoding="utf-8").write(text)
    print("wrote", OUT)


if __name__ == "__main__":
    main()
