#!/usr/bin/env python3
"""Tests for provision_hub.py (run from the tools folder: python3 provision_hub_test.py).
1. CSV loading, row choice, IDENT parsing and the identity check, as plain functions.
2. End to end against a fake 0.15 hub (fake_node_pty.py hub15) on a pseudo-terminal: Linux or macOS only."""
import csv, os, subprocess, sys, tempfile, time
import provision_hub as ph

fails = 0
def check(c, msg):
    global fails
    if not c:
        print("FAIL", msg); fails += 1

d = tempfile.mkdtemp()
path = os.path.join(d, "hubs.csv")
SECRET1, SECRET2 = "A" * 21 + "b_c-d" + "Z" * 17, "q" * 43
with open(path, "w", newline="") as f:
    w = csv.writer(f)
    w.writerow(["serial", "hub", "secret", "claim_code", "claim_url"])
    w.writerow(["GW-0001", "gw-0001", SECRET1, "K7M2Q-9XH4T", "https://app/claim?c=K7M2Q9XH4T"])
    w.writerow(["GW-0002", "gw-0002", SECRET2, "AB12C-DE34F", "https://app/claim?c=AB12CDE34F"])
rows = ph.load_rows(path)
check(len(rows) == 2, "two rows")
check(ph.pick_row(rows, "gw-0002")["secret"] == SECRET2 and ph.pick_row(rows, "GW-0001")["hub"] == "gw-0001", "pick by serial or hub, any case")
check(ph.pick_row(rows, "GW-0009") is None, "unknown serial")
check(ph.pick_row(rows, None, {"gw-0001"})["hub"] == "gw-0002" and ph.pick_row(rows, None, {"gw-0001", "gw-0002"}) is None, "next row")
bad = os.path.join(d, "bad.csv")
open(bad, "w").write("serial,hub,secret\nGW-1,gw-1,short\n")
try:
    ph.load_rows(bad); check(False, "short secret refused")
except ValueError:
    pass
check(len(ph.fingerprint(SECRET1)) == 16, "fingerprint is 16 hex")
check(ph.hotspot_password(SECRET1) == "QK920QHD3E", "hotspot password vector (same as hotspot_pw_test.cpp and labels.mjs)")
check(ph.clean_claim("k7m2q-9xh4t") == "K7M2Q9XH4T" and ph.clean_claim("K7M2Q-9XH4I") == "K7M2Q9XH41" and ph.clean_claim("short") == "", "claim code cleaning")
idl = f"IDENT hub=gw-0001 provisioned=1 secret_sha={ph.fingerprint(SECRET1)} ap=groundwell-GW-0001 appw={ph.hotspot_password(SECRET1)} claim=1 fw=0.15.1 mine=- OK"
i = ph.parse_ident(idl)
check(i["provisioned"] and i["hub"] == "gw-0001" and i["ap"] == "groundwell-GW-0001", "parse IDENT")
check(ph.check_ident(i, rows[0]) == "", "identity matches")
check(ph.check_ident(i, rows[1]) == "wrong_hub", "other row")
check(ph.check_ident(dict(i, secret_sha="0" * 16), rows[0]) == "wrong_secret", "secret mismatch")
check(ph.check_ident(dict(i, appw="groundwell"), rows[0]) == "wrong_hotspot_password", "hotspot password mismatch")
check(ph.check_ident(dict(i, claim="0"), rows[0]) == "claim_code_not_stored", "claim code not stored")
check(ph.check_ident(ph.parse_ident("IDENT hub=hub-4b64 provisioned=0 secret_sha=none OK"), rows[0]) == "not_provisioned", "not provisioned")
check(ph.check_ident(None, rows[0]) == "no_ident_reply" and ph.parse_ident("noise") is None, "no reply")
check(ph.parse_mine("-") == [] and ph.parse_mine("all") is None and ph.parse_mine("d1:00:00:00:00:01,junk") == ["D1:00:00:00:00:01"], "mine list")
check(ph.parse_nodes(" d1:00:00:00:00:01 ,D1:00:00:00:00:02") == ["D1:00:00:00:00:01", "D1:00:00:00:00:02"], "--nodes parsed")
try:
    ph.parse_nodes("D1:00:00"); check(False, "--nodes refuses a short address")
except ValueError:
    pass
A, B, C = "D1:00:00:00:00:01", "D1:00:00:00:00:02", "D1:00:00:00:00:03"
check(ph.pair_progress([A], [A, B], 1, []) == ([B], True), "one new sensor is enough for --pair 1")
check(ph.pair_progress([A], [A, B], 2, []) == ([B], False), "--pair 2 waits for the second")
check(ph.pair_progress([], [A, B], 0, [A, C]) == ([A, B], False) and ph.pair_progress([], [A, C], 0, [A, C])[1], "--nodes waits for exactly those")

if os.name != "nt":
    here = os.path.dirname(os.path.abspath(__file__))
    fake = subprocess.Popen([sys.executable, os.path.join(here, "fake_node_pty.py"), "hub15"], stdout=subprocess.PIPE, text=True)
    port = fake.stdout.readline().strip()
    log = os.path.join(d, "provision_log.csv")
    run = lambda *a: subprocess.run([sys.executable, os.path.join(here, "provision_hub.py"), "--csv", path, "--port", port, "--log", log,
                                     "--operator", "TEST", *a], capture_output=True, text=True, timeout=90)
    try:
        time.sleep(0.5)
        r = run("--next")
        out = r.stdout + r.stderr
        check(r.returncode == 0 and "PASS  GW-0001" in out and "groundwell-GW-0001" in out and "password QK920QHD3E" in out, "first hub provisioned: " + out)
        r = run("--next")
        out = r.stdout + r.stderr
        check(r.returncode != 0 and "already holds gw-0001" in out, "a provisioned hub is not overwritten without --force: " + out)
        r = run("--serial", "GW-0002", "--force")
        out = r.stdout + r.stderr
        check(r.returncode == 0 and "PASS  GW-0002" in out, "--force replaces it: " + out)
        plog = os.path.join(d, "pair_log.csv")
        r = run("--serial", "GW-0002", "--pair", "2", "--pair-s", "60", "--pair-log", plog)
        out = r.stdout + r.stderr
        check(r.returncode == 0 and "pairing only" in out and "PAIR PASS  GW-0002  D1:00:00:00:00:01 D1:00:00:00:00:02" in out, "kit paired: " + out)
        pr = list(csv.DictReader(open(plog)))
        check(len(pr) == 1 and pr[0]["result"] == "PASS" and pr[0]["nodes"] == "D1:00:00:00:00:01 D1:00:00:00:00:02", "pair log row")
        r = run("--serial", "GW-0002", "--nodes", "D1:00:00:00:00:01", "--pair-log", plog)
        check(r.returncode == 0 and "already_paired" in r.stdout, "a sensor already on the list passes at once: " + r.stdout + r.stderr)
        rows_log = list(csv.DictReader(open(log)))
        check([x["result"] for x in rows_log] == ["PASS", "PASS"], "log rows")
        check(all(SECRET1 not in open(log).read() and SECRET2 not in open(log).read() for _ in [0]), "the log never holds a secret")
    finally:
        fake.terminate()

print("provision hub: all checks passed" if not fails else f"{fails} check(s) FAILED")
sys.exit(1 if fails else 0)
