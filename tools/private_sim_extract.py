#!/usr/bin/env python3
"""Cuts what tools/private_sim.cpp runs out of the hub: its packet handling (hub_packet.inc) and the private link's turns."""
import os, subprocess, sys
here = os.path.dirname(os.path.abspath(__file__))
subprocess.run([sys.executable, os.path.join(here, "hub_packet_test_extract.py")], check=True)
t = open(os.path.join(here, "hub_packet_test.cpp"), encoding="utf-8").read()
a, b = t.index("#include <cstdio>"), t.index("static const uint32_t NODE_INTERVAL_MS")
open(os.path.join(here, "private_stand.inc"), "w").write(t[a:b])
s = open(os.path.join(here, "..", "hub", "GroundwellHub", "private_hub.h"), encoding="utf-8").read()
def cut(a, b): i = s.index(a); return s[i:s.index(b, i)]
open(os.path.join(here, "private_peers.inc"), "w").write(cut("// ---- private peers (host", "// ---- end private peers"))
open(os.path.join(here, "private_turns.inc"), "w").write(cut("// ---- private turns (host", "// ---- end private turns"))
