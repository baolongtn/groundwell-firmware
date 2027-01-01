# Fake GROUNDWELL node (firmware 0.6 / 0.9 serial protocol) on a pseudo-terminal, for testing factory_cal.py on Linux or macOS.
# Usage: python3 fake_node_pty.py good|fast|bad_probe|v09|hub|hub_off|evt1|hub15 (hub15: a 0.15 hub for provision_hub.py, IDENT and PROVISION; evt1: an EVT1 board for evt1_station.py; READ replies follow a fixed script, see EVT1_SCRIPT)   (hub: a 0.12 hub with its own probe; hub_off: its sensors switched off)   (prints the port; then run factory_cal.py --port <it> --auto 2 --cadence-s 3)
import os, pty, sys, time, select, random
scen = sys.argv[1]
master, slave = pty.openpty()
import tty; tty.setraw(slave)
print(os.ttyname(slave), flush=True)
AIR, WATER = 3115, (2800 if scen == 'bad_probe' else 1450)
medium, cal, pend, pid, after = 'air', None, {}, 0, 0
ident = None   # hub15: (hub, secret) once provisioned
mine, pair_at = [], 0   # hub15: its paired sensors; PAIR opened at (two kit sensors pair 2 s later)
import hashlib
# EVT1 (v0.14): state for SELFTEST / READ / CAL EC / CAL LUX / CAL AIRT / CAL SOILT / CAL SHOW
ec_k, lux_scale, airt_off, soilt_off, reads = None, 1.0, 0.0, 0.0, 0
# One tuple per READ, in the order evt1_station.py ec light temp asks (after selftest):
#   (ec_us, lux_raw, air_c_raw, rh, soil_c_raw)  ec: 1413, 84 ('evt1 badlow': 30% high), then with 'evt1 full' (--ec-full) 12880 | light: level 2 (5x), dark | temp
EVT1_FULL = [(12880, 400, 24.62, 33.4, 23.0)] if 'full' in sys.argv[2:] else []
EVT1_SCRIPT = [(1413, 400, 24.62, 33.4, 23.0), (109 if 'badlow' in sys.argv[2:] else 84, 400, 24.62, 33.4, 23.0), *EVT1_FULL,
               (0, 2000, 24.62, 33.4, 23.0), (0, 0.1, 24.62, 33.4, 23.0), (0, 400, 24.62, 33.4, 23.0)]
def evt1_mask(): return (1 if cal else 0) | (2 if ec_k else 0) | (4 if lux_scale != 1.0 else 0) | (8 if airt_off else 0) | (16 if soilt_off else 0)
dt_claim = 400 if scen == 'fast' else 30000 if scen in ('v09', 'hub') else 5000   # v09 and hub: 30 s until FAST
def w(s): os.write(master, (s + "\r\n").encode())
def raw(): return (AIR if medium == 'air' else WATER) + random.randint(-2, 2)
buf = b""; last = time.time(); fast_next = False
while True:
    r, _, _ = select.select([master], [], [], 0.05)
    if r:
        buf += os.read(master, 256)
        while b"\n" in buf:
            line, buf = buf.split(b"\n", 1); cmd = line.decode().strip().upper()
            if scen == 'hub15':     # hub 0.15: identity commands, case kept for the secret (like the real hub)
                orig = line.decode().strip()
                if orig.upper() == 'IDENT':
                    fp = hashlib.sha256(ident[1].encode()).hexdigest()[:16] if ident else 'none'
                    hid = ident[0] if ident else 'hub-4b64'
                    import hmac
                    pw = ''.join('0123456789ABCDEFGHJKMNPQRSTVWXYZ'[b & 31] for b in hmac.new(ident[1].encode(), b'groundwell-hotspot', hashlib.sha256).digest()[:10]) if ident else 'groundwell'
                    if pair_at and time.time() - pair_at > 2:
                        for m in ("D1:00:00:00:00:01", "D1:00:00:00:00:02"):
                            if m not in mine: mine.append(m)
                    w(f"IDENT hub={hid} provisioned={1 if ident else 0} secret_sha={fp} ap=groundwell-{'setup-4B64' if not ident else hid.upper()} appw={pw} claim={1 if ident and ident[2] else 0} fw=0.15.6 mine={(','.join(mine) or '-') if ident else 'all'} OK")
                elif orig.upper() == 'PAIR STOP':
                    pair_at = 0; w("PAIR closed OK")
                elif orig.upper().startswith('PAIR'):
                    pair_at = time.time(); w(f"PAIR open s={orig.split()[1] if len(orig.split()) > 1 else 600} rssi_min=-65 mine={','.join(mine) or '-'} OK")
                elif orig.upper().startswith('PROVISION '):
                    parts = orig.split()
                    if len(parts) in (3, 4) and 20 <= len(parts[2]) <= 100 and (len(parts) == 3 or len(parts[3]) == 10):
                        ident = (parts[1].lower(), parts[2], parts[3] if len(parts) == 4 else ''); w(f"PROVISION OK hub={ident[0]}: restarting")
                    else: w("PROVISION FAIL reason=bad_format")
                else: w("ERR hub sensors are off")
                continue
            if scen == 'hub_off': w('ERR hub sensors are off: tick "Sensors wired to this hub" at http://plants.local/setup'); continue
            if cmd == 'INFO': w(f"INFO fw={'0.12.0' if scen == 'hub' else '0.9.0' if scen == 'v09' else '0.14.0-evt1' if scen == 'evt1' else '0.6.0'} mac=AA:BB:CC:DD:1F:C1 " + ("board=hub " if scen == 'hub' else "board=evt1 " if scen == 'evt1' else "") + f"interval_ms={dt_claim} light=ldr " + (f"cal=yes air={cal[0]} water={cal[1]} OK" if cal else "cal=no OK"))
            elif cmd == 'FAST':   # like the real node: the reading already scheduled still comes 30 s after the last one
                if cal:                # the script re-sends FAST before each check: the second one is the air check
                    after += 1
                    if after >= 2: medium = 'air'
                if scen in ('v09', 'hub'): fast_next = True; w("FAST interval_ms=5000 for_s=300 OK")
                else: w("ERR unknown command: FAST")
            elif scen == 'evt1' and cmd == 'SELFTEST':
                for ln in ("supply    PASS vdd=3.290 V", "sht40     PASS answers at 0x44", "air       PASS 24.62 C 33.4 %RH", "veml6030  PASS answers at 0x10",
                           "light     PASS 3.1 lux", "electrode PASS count 3010 in air (expected 1800 to 4000)", "ec pads   PASS open in air: no leakage",
                           "soil ntc  PASS 23.0 C", "button    PASS reads high (not pressed)"): w("SELFTEST " + ln)
                w(f"SELFTEST RESULT PASS fails=0 fw=0.14.0-evt1 mask={evt1_mask():02x}")
            elif scen == 'evt1' and cmd.startswith('READ'):
                e, lx, ta, rh, ts = EVT1_SCRIPT[min(reads, len(EVT1_SCRIPT) - 1)]; reads += 1
                w(f"READ n=5 vdd=3.290 cap=3010.0 air_c_raw={ta:.2f} air_c={ta + airt_off:.2f} rh={rh:.2f} lux_raw={lx:.1f} lux={lx * lux_scale:.1f} "
                  + (f"ec_ohms={int(2000 * 1413 / e)} ec_us={e} " if e else "ec_ohms=open ec_us=0 ") + f"soil_c_raw={ts:.2f} soil_c={ts + soilt_off:.2f} nlux=5 nair=5 nsoil=5 OK")
            elif scen == 'evt1' and cmd.startswith('CAL EC '):
                ec_k = 2.8260; w(f"CAL EC PASS k={ec_k:.4f} ohms=2000 temp=25.0 standard={cmd.split()[2]} saved")
            elif scen == 'evt1' and cmd.startswith('CAL LUX '):
                ref = float(cmd.split()[2]); lux_scale = ref / 400.0; w(f"CAL LUX PASS scale={lux_scale:.4f} measured=400.0 ref={ref:.1f} saved")
            elif scen == 'evt1' and cmd.startswith(('CAL AIRT ', 'CAL SOILT ')):
                soil = cmd.startswith('CAL SOILT'); ref = float(cmd.split()[2]); meas = 23.0 if soil else 24.62
                if soil: soilt_off = ref - meas
                else: airt_off = ref - meas
                w(f"CAL {'SOILT' if soil else 'AIRT'} PASS offset={ref - meas:+.2f} measured={meas:.2f} ref={ref:.2f} saved")
            elif scen == 'evt1' and cmd == 'CAL SHOW':
                w(f"CAL SHOW moist={'yes' if cal else 'no'} ec={'yes' if ec_k else 'no'} lux={'yes' if lux_scale != 1.0 else 'no'} mask={evt1_mask():02x} OK")
            elif cmd in ('CAL AIR', 'CAL WATER'):
                medium = 'air' if cmd == 'CAL AIR' else 'water'; time.sleep(1)
                v = raw(); pend[medium] = v; w(f"CAL {medium.upper()} mean={v}.0 sd=1.1 n=20 OK")
                if len(pend) == 2:
                    a, wt = pend['air'], pend['water']
                    if wt > 2600: w(f"CAL RESULT FAIL reason=water_out_of_range air={a} water={wt}")
                    else: cal = (a, wt); after = 0; w(f"CAL RESULT PASS air={a} water={wt} span={a-wt} saved")
    if time.time() - last > 0.5:
        last = time.time(); pid += 1
        if fast_next and dt_claim == 5000: dt_claim = 5000
        claim_now = dt_claim
        if fast_next: dt_claim = 5000; fast_next = False   # this one still reports the old gap; the next ones 5 s
        v = raw()
        if cal: p = max(0, min(100, (cal[0] - v) * 100 / (cal[0] - cal[1]))); w(f"#{pid} dt={claim_now}ms  capacitive {v} = {p:5.1f}%  air 22.0 C 45%RH  light 900 lux (adc 1200)  VDD 3.30 V")
        else: w(f"#{pid} dt={claim_now}ms  capacitive {v} (uncal)  air 22.0 C 45%RH  light 900 lux (adc 1200)  VDD 3.30 V")
