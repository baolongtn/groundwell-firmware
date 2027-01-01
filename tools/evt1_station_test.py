#!/usr/bin/env python3
"""Tests for evt1_station.py (run from the tools folder: python3 evt1_station_test.py).
1. The decisions (parsing, tolerances, offsets) as plain functions.
2. The stages selftest, ec, light and temp end to end against the fake EVT1 board (fake_node_pty.py evt1) on a
   pseudo-terminal: Linux or macOS only, skipped on Windows. The fake's READ replies follow a fixed script."""
import csv, os, subprocess, sys, tempfile, time
import evt1_station as st

fails = 0
def check(c, msg):
    global fails
    if not c:
        print("FAIL", msg); fails += 1

# ---- parsing
checks, result = st.parse_selftest(["noise", "SELFTEST supply    PASS vdd=3.290 V (USB 3.0 to 3.4, coin cell 2.0 to 3.2)",
                                    "SELFTEST ec pads   WARN 900 ohm in air: stake wet or dirty? dry and repeat",
                                    "SELFTEST soil ntc  FAIL open or shorted (NTC, R5, the D8 power pin)",
                                    "SELFTEST RESULT FAIL fails=1 fw=0.14.0-evt1 mask=00"])
check(result == "FAIL" and [c[0] for c in checks] == ["supply", "ec pads", "soil ntc"], "selftest parse")
check([c[1] for c in checks] == ["PASS", "WARN", "FAIL"], "selftest statuses")
check(st.parse_selftest(["SELFTEST supply PASS x"])[1] is None, "selftest with no result line")
d = st.kvs("READ n=5 vdd=3.290 air_c_raw=24.62 ec_ohms=open ec_us=0 OK")
check(d["air_c_raw"] == "24.62" and st.num(d, "vdd") == 3.29 and st.num(d, "ec_ohms") is None and "OK" not in d, "kvs")

# ---- EC against standards (2% per C)
check(abs(st.ec_expected(1413, 25) - 1413) < 1e-9 and abs(st.ec_expected(1413, 20) - 1413 * 0.9) < 1e-9, "ec expected")
check(st.judge_ec(1413, 0.03, 25, 1440)[0] and not st.judge_ec(1413, 0.03, 25, 1460)[0], "ec 3% limit")
check(st.judge_ec(1413, 0.03, 22, 1328)[0], "ec at 22 C reads lower")          # 1413 * 0.94 = 1328.2
check(st.judge_ec(84, 0.20, 25, 99)[0] and not st.judge_ec(84, 0.20, 25, 102)[0], "ec 84 limit")
check(st.judge_ec(12880, 0.12, 25, 11500)[0] and not st.judge_ec(12880, 0.12, 25, 11300)[0], "ec 12880 limit")

# ---- light
check(st.judge_lux(5000, 5400)[0] and not st.judge_lux(5000, 5600)[0] and st.judge_lux(5000, 4500)[0], "lux 10%")

# ---- temperature offsets: fine / store an offset / fail
check(st.judge_temp(25.0, 24.6, 0.5, 1.5)[0] == "ok", "air within 0.5")
check(st.judge_temp(25.0, 24.4, 0.5, 1.5)[0] == "cal", "air 0.6 off: store")
check(st.judge_temp(25.0, 26.5, 0.5, 1.5)[0] == "cal", "air exactly 1.5: store")
check(st.judge_temp(25.0, 23.4, 0.5, 1.5)[0] == "fail", "air 1.6 off: fail")
check(st.judge_temp(25.0, 23.0, 0.5, 2.0)[0] == "cal", "soil 2.0 off: store")
check(st.judge_temp(25.0, 22.9, 0.5, 2.0)[0] == "fail", "soil 2.1 off: fail")
check(st.judge_rh(33.0, 35.9)[0] and not st.judge_rh(33.0, 36.1)[0] and st.judge_rh(75.3, 72.4)[0], "rh 3%")

# ---- end to end against the fake board: the normal run (1413 and 84), then --ec-full (12,880 too)
def end_to_end(full):
    here = os.path.dirname(os.path.abspath(__file__))
    fake = subprocess.Popen([sys.executable, os.path.join(here, "fake_node_pty.py"), "evt1"] + (["full"] if full else []), stdout=subprocess.PIPE, text=True)
    port = fake.stdout.readline().strip()
    log = os.path.join(tempfile.mkdtemp(), "evt1_log.csv")
    try:
        time.sleep(0.5)
        r = subprocess.run([sys.executable, os.path.join(here, "evt1_station.py"), "selftest", "ec", "light", "temp", "--port", port,
                            "--operator", "TEST", "--log", log, "--auto", "0.1", "--ec-temp-c", "25", "--ref-lux1", "1000", "--ref-lux2", "5000",
                            "--ref-air-c", "25.0", "--ref-rh", "33.0", "--ref-soil-c", "24.0"] + (["--ec-full"] if full else []),
                           capture_output=True, text=True, timeout=120)
        out = r.stdout + r.stderr
        rows = list(csv.DictReader(open(log))) if os.path.exists(log) else []
        stages = {x["stage"]: x for x in rows}
        check(r.returncode == 0, "station exit code " + str(r.returncode) + "\n" + out)
        check(all(stages.get(s, {}).get("result") == "PASS" for s in ("selftest", "ec", "light", "temp")), "all four stages PASS: " + str({k: v["result"] + v["reason"] for k, v in stages.items()}) + "\n" + out)
        ec = [d.split(":")[0] for d in stages.get("ec", {}).get("detail", "").split(";")[1:]]
        check(ec == (["1413", "84"] + (["12880"] if full else [])), f"ec standards used (full={full}): {ec}")
        check("20 g of the 1413" in out and (full or "12880 uS/cm" not in out), "it says how to mix the 84, and the normal run never asks for 12,880")
        check("(offset stored)" in stages.get("temp", {}).get("detail", ""), "the soil offset (1.0 C) was stored")
        check("calibration mask 16" in out and "INCOMPLETE" in out, "mask 16 = EC + light + soil offset, and moisture (not run here) is reported missing: " + out[-300:])
    finally:
        fake.terminate()

def low_end_fails():
    """A board that is right at 1413 and wrong at 84: the stage fails, and says why."""
    here = os.path.dirname(os.path.abspath(__file__))
    fake = subprocess.Popen([sys.executable, os.path.join(here, "fake_node_pty.py"), "evt1", "badlow"], stdout=subprocess.PIPE, text=True)
    port = fake.stdout.readline().strip()
    log = os.path.join(tempfile.mkdtemp(), "evt1_log.csv")
    try:
        time.sleep(0.5)
        r = subprocess.run([sys.executable, os.path.join(here, "evt1_station.py"), "ec", "--port", port, "--operator", "TEST", "--log", log,
                            "--auto", "0.1", "--ec-temp-c", "25"], capture_output=True, text=True, timeout=120)
        rows = list(csv.DictReader(open(log))) if os.path.exists(log) else []
        check(r.returncode != 0 and rows and rows[-1]["result"] == "FAIL" and rows[-1]["reason"] == "verify_84", "84 out of limits fails the stage: " + str(rows) + r.stdout[-300:])
        check("fresh mix" in r.stdout, "and it says to try a fresh mix first")
    finally:
        fake.terminate()

if os.name != "nt":
    end_to_end(full=False)
    end_to_end(full=True)
    low_end_fails()

print("evt1 station: all checks passed" if not fails else f"{fails} check(s) FAILED")
sys.exit(1 if fails else 0)
