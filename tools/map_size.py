#!/usr/bin/env python3
"""What takes the hub's flash, per library: python3 map_size.py GroundwellHub.ino.map"""
import re, sys, collections
S = collections.Counter(); O = collections.Counter(); sec = None; on = False; pend = None
for l in open(sys.argv[1], errors="replace"):
    if l.startswith("Linker script and memory map"): on = True
    if not on: continue
    m = re.match(r"^(\.[\w.]+)", l)
    if m: sec = m[1]
    if not sec or not re.match(r"\.(flash|iram|dram0\.data|rodata|text)", sec): continue
    if re.match(r"^ \.\S+$", l): pend = True; continue
    m = re.match(r"^ (?:\.\S+|\*fill\*)?\s+0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(\S.*)$", l)
    if not m: continue
    n = int(m[2], 16); f = m[3].strip(); a = re.search(r"([^/\\]+\.a)\(([^)]+)\)", f)
    if int(m[1], 16) < 0x1000: continue
    S[a[1] if a else f.split("/")[-1]] += n
    if a: O[a[1] + ":" + a[2]] += n
print("  ".join(f"{k} {v}" for k, v in S.most_common(45)))
print("-- objects"); print("  ".join(f"{k} {v}" for k, v in O.most_common(45)))
