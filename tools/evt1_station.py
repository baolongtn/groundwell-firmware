#!/usr/bin/env python3
"""
GROUNDWELL EVT1 bring-up station (node firmware 0.14+, EVT1 build). One board at a time, over USB.

Stages, in the order they should run (the whole process is in docs/EVT1.md):
  selftest  first power-up check, in air, nothing on the stake
  moist     moisture electrode, air and water points (runs factory_cal.py's flow)
  ec        soil conductivity: CAL EC in a 1413 uS/cm standard, read it back, then check the low end at 84 (--ec-full: 12,880 too)
  light     CAL LUX against a reference meter, then verify at a second level and in the dark
  temp      verify air temperature, humidity and soil temperature against references; apply an offset
            only when the error is between the "fine" and the "too far" limit; fail the unit past that

Setup (once):   pip install pyserial
Run:            python evt1_station.py                       every stage, prompts for each reference
                python evt1_station.py selftest              one stage
                python evt1_station.py ec light --operator BN
Close Arduino's Serial Monitor first: only one program can hold the port.
One row per stage goes to evt1_log.csv (appended): board, firmware, stage, PASS or FAIL, reason, details.

Every limit below is PROVISIONAL until the first EVT1 boards give real spreads: tighten them from the data,
and say so in docs/EVT1.md.
"""
import argparse
import csv
import datetime as dt
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import factory_cal as fc   # noqa: E402  (the serial helper and the moisture flow)

# ---- limits (provisional) -------------------------------------------------------------------------------
# (uS/cm at 25 C, allowed error)
EC_CAL = (1413, 0.03)       # the only standard to buy: CAL EC runs in it, then it is read back
EC_LOW = (84, 0.20)         # soil low end, every board; sets nothing. Mixed from the 1413 (EC_LOW_MIX); CO2 pickup and carry-over make it loose
EC_HIGH = (12880, 0.12)     # --ec-full only, a sample check; the 2 x 1 kOhm series resistors dominate here
# 17.5 times thinner by weight: KCl conducts about 4% better per gram when this thin, so it comes to 84, not 81.
EC_LOW_MIX = "20 g of the 1413 standard plus 330 g of deionized water, mixed the same day"
EC_ALPHA = 0.02             # standards and soil water change about 2% per C (the node uses the same)
LUX_VERIFY_TOL = 0.10       # second level: within 10% of the reference meter
LUX_DARK_MAX = 1.0          # lux, in a closed dark box
AIRT_FINE, AIRT_CAL_MAX = 0.5, 1.5        # C: within 0.5 leave it; to 1.5 store an offset; past that the unit fails
SOILT_FINE, SOILT_CAL_MAX = 0.5, 2.0
RH_TOL = 3.0                # %RH against a saturated-salt or reference hygrometer; no per-unit correction exists
LOG_FIELDS = ["time_utc", "operator", "mac", "fw", "stage", "result", "reason", "detail"]


# ---- pure decisions (tested by evt1_station_test.py) ----------------------------------------------------
def kvs(line):
    """key=value tokens of a node reply line."""
    return dict(re.findall(r"\b([a-z_0-9]+)=(\S+)", line or ""))


def num(d, key):
    try:
        return float(d[key])
    except (KeyError, ValueError):
        return None


def parse_selftest(lines):
    """-> (checks, result): checks = [(name, status, detail)], result = 'PASS', 'FAIL' or None (no result line)."""
    checks, result = [], None
    for ln in lines:
        m = re.match(r"^SELFTEST RESULT (PASS|FAIL)\b", ln)
        if m:
            result = m.group(1)
            continue
        m = re.match(r"^SELFTEST (\S+(?: \S+)?)\s+(PASS|FAIL|WARN)\s*(.*)$", ln)
        if m:
            checks.append((m.group(1).strip(), m.group(2), m.group(3)))
    return checks, result


def ec_expected(std_us, temp_c):
    return std_us * (1.0 + EC_ALPHA * (temp_c - 25.0))


def judge_ec(std_us, tol, temp_c, ec_us):
    """(ok, error as a fraction) of a measured conductivity against a standard at its temperature."""
    exp = ec_expected(std_us, temp_c)
    err = ec_us / exp - 1.0
    return abs(err) <= tol, err


def judge_lux(ref, lux, tol=LUX_VERIFY_TOL):
    err = lux / ref - 1.0
    return abs(err) <= tol, err


def judge_temp(ref, raw, fine, cal_max):
    """'ok' (leave it), 'cal' (store an offset) or 'fail', plus the error (reference minus reading)."""
    err = ref - raw
    if abs(err) <= fine:
        return "ok", err
    if abs(err) <= cal_max:
        return "cal", err
    return "fail", err


def judge_rh(ref, rh):
    err = rh - ref
    return abs(err) <= RH_TOL, err


# ---- station --------------------------------------------------------------------------------------------
class Station:
    def __init__(self, args, port):
        self.args, self.port = args, port
        self.node = None
        self.mac = self.fw = ""

    def open(self):
        self.node = fc.Node(self.port, self.args.verbose)
        time.sleep(1.5)
        info = self.node.command("INFO", r"^(INFO|ERR) ", 8)
        if not info or info.startswith("ERR"):
            sys.exit("The board didn't answer INFO. Is it running node firmware 0.14 or later, EVT1 build?")
        self.mac, self.fw = fc.kv(info, "mac"), fc.kv(info, "fw")
        if fc.kv(info, "board") != "evt1":
            sys.exit(f"This is not an EVT1 build (fw={self.fw}). Flash GroundwellNode-evt1.uf2 first.")

    def close(self):
        if self.node:
            self.node.close()
            self.node = None

    def log(self, stage, result, reason="", detail=""):
        path = self.args.log
        new = not os.path.exists(path)
        with open(path, "a", newline="") as f:
            w = csv.DictWriter(f, fieldnames=LOG_FIELDS)
            if new:
                w.writeheader()
            w.writerow({"time_utc": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"),
                        "operator": self.args.operator, "mac": self.mac, "fw": self.fw, "stage": stage,
                        "result": result, "reason": reason, "detail": detail})
        print(f"{result:4}  {stage:8} {reason} {detail}".rstrip())
        return result == "PASS"

    def ref(self, name, prompt):
        v = getattr(self.args, name)
        if v is not None:
            return v
        if self.args.auto is not None:
            sys.exit(f"--auto needs --{name.replace('_', '-')}")
        return float(input(prompt + " ").strip())

    def read(self, n=5):
        line = self.node.command(f"READ {n}", r"^READ .* OK$", n + 12)
        return kvs(line) if line else None

    # -- stages
    def selftest(self):
        self.node.command("SELFTEST", r"^SELFTEST RESULT", 30)
        checks, result = parse_selftest(self.node.seen)
        for name, status, detail in checks:
            print(f"   {status:4} {name:10} {detail}")
        if result is None:
            return self.log("selftest", "FAIL", "no_result", "the board did not finish SELFTEST")
        bad = [n for n, s, _ in checks if s == "FAIL"]
        warn = [n for n, s, _ in checks if s == "WARN"]
        return self.log("selftest", result, ",".join(bad), ("warn=" + ",".join(warn)) if warn else "")

    def moist(self):
        ns = argparse.Namespace(operator=self.args.operator, log=self.args.moist_log, force=True,
                                cadence_s=self.args.cadence_s, auto=self.args.auto, verbose=self.args.verbose)
        self.close()                                   # factory_cal opens the port itself
        row = fc.run_unit(self.port, ns)
        self.open()
        return self.log("moist", row.get("result", "FAIL"), row.get("reason", ""),
                        f"air={row.get('air', '')} water={row.get('water', '')} span={row.get('span', '')}")

    def ec(self):
        details = []
        temp_c = self.ref("ec_temp_c", "Temperature of the standards in C (let both reach room temperature first):")
        for i, (std, tol) in enumerate([EC_CAL, EC_LOW] + ([EC_HIGH] if self.args.ec_full else [])):
            rinse = "rinse the stake twice in fresh deionized water" if std == EC_LOW[0] else "rinse the stake in deionized water"
            fc.ask(f"EC: {rinse}, blot it, then stand it in the {std} uS/cm standard up to the "
                   f"soil line (the seal band), 2 cm from the walls, no bubbles on the pads."
                   + (f" ({EC_LOW_MIX}.)" if std == EC_LOW[0] else ""), self.args.auto)
            if i == 0:
                line = self.node.command(f"CAL EC {std}", r"^CAL EC (PASS|FAIL)", 15)
                if not line or "PASS" not in line:
                    return self.log("ec", "FAIL", fc.kv(line, "reason") or "cal_no_reply", line or "")
                details.append("k=" + fc.kv(line, "k"))
                print(f"   {line}")
            r = self.read(5)
            if not r or "ec_us" not in r:
                return self.log("ec", "FAIL", "no_read", f"standard {std}")
            ok, err = judge_ec(std, tol, temp_c, float(r["ec_us"]))
            details.append(f"{std}:{err * 100:+.1f}%")
            print(f"   {std:>6} uS/cm  read {r['ec_us']:>6}  expected {ec_expected(std, temp_c):.0f}  error {err * 100:+.1f}%  (limit {tol * 100:.0f}%)  {'ok' if ok else 'OUT'}")
            if not ok:
                if std == EC_LOW[0]:
                    print("   The 1413 calibration is saved. Make a fresh mix, rinse twice and run ec again before blaming the board.")
                return self.log("ec", "FAIL", f"verify_{std}", ";".join(details))
        return self.log("ec", "PASS", "", ";".join(details))

    def light(self):
        ref1 = self.ref("ref_lux1", "Reference meter, level 1 (lux, 100 to 5000 is good; steady source, meter beside the light pipe):")
        fc.ask("LIGHT 1: finished board in its case (or light pipe fitted), lit by the steady source, reference meter at the same spot.", self.args.auto)
        line = self.node.command(f"CAL LUX {ref1}", r"^CAL LUX (PASS|FAIL)", 20)
        if not line or "PASS" not in line:
            return self.log("light", "FAIL", fc.kv(line, "reason") or "cal_no_reply", line or "")
        print(f"   {line}")
        scale = fc.kv(line, "scale")
        ref2 = self.ref("ref_lux2", "Reference meter, level 2 (a different level, 5 to 20 times away from level 1):")
        fc.ask("LIGHT 2: change the level (distance or dimmer), same spot, wait 10 s.", self.args.auto)
        r = self.read(5)
        if not r or "lux" not in r:
            return self.log("light", "FAIL", "no_read", "level 2")
        ok, err = judge_lux(ref2, float(r["lux"]))
        print(f"   level 2: read {r['lux']} lux, reference {ref2}, error {err * 100:+.1f}%  (limit {LUX_VERIFY_TOL * 100:.0f}%)")
        if not ok:
            return self.log("light", "FAIL", "linearity", f"scale={scale};level2:{err * 100:+.1f}%")
        fc.ask("LIGHT 3: dark box, nothing reaching the light pipe.", self.args.auto)
        r = self.read(5)
        if not r or "lux" not in r:
            return self.log("light", "FAIL", "no_read", "dark")
        if float(r["lux"]) > LUX_DARK_MAX:
            return self.log("light", "FAIL", "dark_offset", f"scale={scale};dark={r['lux']}")
        return self.log("light", "PASS", "", f"scale={scale};level2:{err * 100:+.1f}%;dark={r['lux']}")

    def temp(self):
        det = []
        fc.ask("TEMP: board in still air beside the reference thermometer and hygrometer, idle (no USB traffic) for 30 minutes or more; "
               "stake tip in the water bath beside it.", self.args.auto)
        ref_air = self.ref("ref_air_c", "Reference air temperature (C):")
        ref_rh = self.ref("ref_rh", "Reference humidity (%RH), from the saturated-salt jar or hygrometer:")
        ref_soil = self.ref("ref_soil_c", "Reference bath temperature at the stake tip (C):")
        r = self.read(5)
        if not r or "air_c_raw" not in r or "soil_c_raw" not in r:
            return self.log("temp", "FAIL", "no_read", "")
        for label, ref, key, fine, cal_max, cmd in (("air", ref_air, "air_c_raw", AIRT_FINE, AIRT_CAL_MAX, "AIRT"),
                                                    ("soil", ref_soil, "soil_c_raw", SOILT_FINE, SOILT_CAL_MAX, "SOILT")):
            verdict, err = judge_temp(ref, float(r[key]), fine, cal_max)
            print(f"   {label} temperature: reference {ref:.2f}, reading {float(r[key]):.2f}, error {err:+.2f} C -> {verdict}")
            det.append(f"{label}:{err:+.2f}")
            if verdict == "fail":
                return self.log("temp", "FAIL", f"{label}_error", ";".join(det))
            if verdict == "cal":
                line = self.node.command(f"CAL {cmd} {ref:.2f}", rf"^CAL {cmd} (PASS|FAIL)", 20)
                if not line or "PASS" not in line:
                    return self.log("temp", "FAIL", fc.kv(line, "reason") or f"{label}_cal", ";".join(det))
                print(f"   {line}")
                det[-1] += "(offset stored)"
        ok, err = judge_rh(ref_rh, float(r["rh"])) if "rh" in r else (False, 0.0)
        print(f"   humidity: reference {ref_rh:.1f}, reading {r.get('rh', '?')}, error {err:+.1f} %RH  (limit {RH_TOL})")
        det.append(f"rh:{err:+.1f}")
        if not ok:
            return self.log("temp", "FAIL", "rh_error", ";".join(det) + " (no per-unit fix: bad part or board)")
        return self.log("temp", "PASS", "", ";".join(det))

    def show(self):
        line = self.node.command("CAL SHOW", r"^CAL SHOW .* OK$", 5)
        print(f"   {line}")
        mask = int(fc.kv(line, "mask") or "0", 16)
        done = (mask & 0x07) == 0x07                    # moisture, EC and light are always calibrated; the temperature bits only when an offset was needed
        print(f"\n{self.mac}  firmware {self.fw}  calibration mask {mask:02x}  ({'complete' if done else 'INCOMPLETE: moisture, EC and light are missing a calibration'})")
        return line


STAGES = ["selftest", "moist", "ec", "light", "temp"]


def main():
    ap = argparse.ArgumentParser(description="GROUNDWELL EVT1 bring-up station")
    ap.add_argument("stages", nargs="*", help="stages to run (default: all): " + " ".join(STAGES))
    ap.add_argument("--port")
    ap.add_argument("--operator", default=os.environ.get("USERNAME") or os.environ.get("USER") or "")
    ap.add_argument("--log", default="evt1_log.csv")
    ap.add_argument("--moist-log", default="factory_cal_log.csv")
    ap.add_argument("--cadence-s", type=float, default=16)
    ap.add_argument("--ec-temp-c", type=float, help="temperature of the conductivity standards")
    ap.add_argument("--ec-full", action="store_true", help="after 1413 and 84, also verify at 12,880 uS/cm")
    ap.add_argument("--ref-lux1", type=float)
    ap.add_argument("--ref-lux2", type=float)
    ap.add_argument("--ref-air-c", type=float)
    ap.add_argument("--ref-rh", type=float)
    ap.add_argument("--ref-soil-c", type=float)
    ap.add_argument("--auto", type=float, default=None, help=argparse.SUPPRESS)
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args()
    stages = args.stages or STAGES
    for s in stages:
        if s not in STAGES:
            sys.exit(f"unknown stage {s}; choose from: {' '.join(STAGES)}")
    st = Station(args, args.port or fc.find_port())
    st.open()
    print(f"EVT1 board {st.mac}  firmware {st.fw}")
    results = []
    try:
        for s in stages:
            print(f"\n== {s}")
            results.append(getattr(st, s)())
            if not results[-1] and s in ("selftest",):
                print("Stopping: fix the board before calibrating it.")
                break
        print()
        st.show()
    finally:
        st.close()
    print(f"Log: {os.path.abspath(args.log)}")
    sys.exit(0 if results and all(results) else 1)


if __name__ == "__main__":
    main()
