#!/usr/bin/env python3
"""Serve the hub's page (hub/GroundwellHub/page.h) with made-up data, to look at it and change it without a hub.

  python3 tools/hub_page_demo.py [port] [good|bad|new|locked]      then open http://127.0.0.1:8099/

good: one node and the hub's own sensors, all fine. bad: no internet, a weak node with a flat battery.
new: nothing linked yet. locked: a password is set.
"""
import http.server, json, math, os, re, sys, time, urllib.parse

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
PORT = int(sys.argv[1]) if len(sys.argv) > 1 else 8099
MODE = sys.argv[2] if len(sys.argv) > 2 else "good"
T0 = time.time() - 51234
N, H, X = "F3:72:01:00:00:B6", "A0:F2:62:00:00:66", "DD:10:22:00:00:C1"
DID, PAIR, SETS = [], [0], {}


def page():
    s = open(os.path.join(ROOT, "hub", "GroundwellHub", "page.h"), encoding="utf-8").read()
    return re.search(r'R"HTML\((.*)\)HTML"', s, re.S).group(1)


def node(i, mac, **k):
    d = dict(i=i, mac=mac, type="random", probes="", online=True, seenS=3, freshS=21, firstS=51000, adv=11000, rx=850, lost=4, lossX10=4, ivlMs=60010,
             rssi=-63, rssiMin=-84, rssiMax=-55, mv=3020, pid=22, restarts=0, conn=False, air=True, lux=True, uvOk=False, fw="0.17.1-evt1", st="up to date (0.17.1-evt1)",
             upd=False, pct=0, fails=0, small=False, nextS=40000, checks=2, checkS=9000,
             diag="up=49000;rst=software;n=816;air=sht4x;airfail=0;light=veml6030;cal=1;link=1;win=0;tx=4;ivl=60;con=3;authfail=0;rwerr=0;brd=evt1;ecc=1;cm=1f", diagS=9000,
             set="v=0;t=0;b=evt1;x=0;c=1:60,2:5,3:300,4:250,5:4", setS=9000, setNote="", setWant=0, local=False, mine=True, other=False, hRx=59, hLost=0, hAdv=560, hRssi=-64,
             dtN=16, dtMed=60010, dtMin=59700, dtMax=60350, dtLast=60020, cloudS=81, airS=21, luxS=21, windowS=-1, hStale=0, stale=0, linkS=-1)
    d.update(k)
    return d


def diag(since):
    up = int(time.time() - T0); now = int(time.time()); bad = MODE == "bad"
    own = node(1, H, type="wired to this hub", local=True, mv=3300, rssi=0, hRssi=0, hAdv=0, fw="0.19.1", st="wired to this hub", checks=0, checkS=-1, nextS=0, diag="up=51000;rst=power-on;n=850;air=sht4x;airfail=0;light=veml6030;cal=1;ivl=60", set="", hRx=60)
    near = node(2, X, mine=False, other=True, rssi=-71, st="linked to another hub: left alone (to bring it here: Move on the admin site)", hRx=40, checks=1)
    nodes = [own, near] if MODE == "new" else [node(0, N, **(dict(hRssi=-88, hAdv=90, hRx=47, hLost=12, lost=40, mv=2640, dtMax=181000, freshS=75, cloudS=2400) if bad else {})), own, near]
    ev = [("WIFI", "WARNING_HI", "NET_STUCK", "Wi-Fi up, but nothing gets through for 22 min (11 uploads failed: connection refused): reconnecting")] if bad else []
    ev += [("UPDATE", "ACTIVITY_LO", "OP_DONE", "Node 00:00:B6, Routine check: up to date (0.17.1-evt1) (3 s)"), ("OPERATOR", "COMMAND", "CMD_PAGE", "Hub page: check"),
           ("WIFI", "ACTIVITY_HI", "WIFI_UP", "Wi-Fi up: Home, 192.168.1.67, channel 3, -42 dBm"), ("HUB", "ACTIVITY_HI", "HUB_BOOT", "Hub 0.19.0 started from slot app0 (last reset: power-on), boot 1")]
    recs = [dict(q=len(ev) - k, b=1, ms=51000000 - k * 9000000, e=now - 200 - k * 9000, m=e[0], s=e[1], n=e[2], t=e[3]) for k, e in enumerate(ev) if len(ev) - k > since]
    cnt = {m: [0] * 7 for m in "HUB WIFI CLOUD BLE NODE UPDATE SENSORS OPERATOR".split()}
    op = dict(node=N, what="Routine check", active=False, ok=True, loud=False, result="up to date (0.17.1-evt1)", startS=9003, endS=9000, bytes=0, total=0, xferMs=0,
              steps=[dict(n="Connect during its broadcast", st=2, d="connected (its signal -62 dBm)", ms=900), dict(n="Prove the link key", st=2, d="its proof checks out: it holds this hub's key", ms=200)])
    return dict(now="Resting until the next reading", uptimeS=up, epoch=now, expect=dict(nodeIvlS=60, uploadS=120, staleS=300, minMv=2700, nodeFw="0.17.1-evt1", bundled=True, checkS=86400, hourS=3600, copies=24),
                hub=dict(fw="0.19.1", id="gw-0001", ident=True, mine="" if MODE == "new" else N, slot="app0", trial=False, set="", reset="power-on", heap=90080, cpuMhz=80, chipX10=412, wifiPs="max", heapMin=48196, heapBlock=71668, sketch=1946528, slotSize=1966080,
                         nodeFw="0.17.1-evt1", nodeFwLen=176204, nodeFwFrom="kept", fwKey="0123456789abcdef", cfw=dict(set=True, tag="h0.19.0-n0.17.1-evt1", hub="0.19.1", node="0.17.1-evt1", st="up to date with h0.19.0-n0.17.1-evt1", err="", fails=0),
                         note="Firmware 0.19.1 passed its trial.", crash="", crashMine=False,
                         sens=dict(on=True, board=True, airTOff="-4.40", dht=False, ldr=False, i2c=True, mac=H, air="sht4x", light="veml6030", uv=False, i2cFound=True, cal=True, calAir=3270, calWater=1450, n=850, airFail=0, lastS=33, dtMs=59959, fast=False, cap=2423, ldrAdc=0)),
                wifi=dict(up=True, ssid="Home", ip="192.168.1.67", rssi=-42, ch=3, bssid="78:20:51:00:00:80", mac="A0:F2:62:00:00:64", host="gw-0001.local", mdns=True, ups=1, downS=-1, hotspot=False, hsName="", fail="", failCode=0, hsClients=0, updatePw=MODE == "locked"),
                ble=dict(scanning=False, all=10028 + up * 9, gw=136 + up, fresh=18 + up // 30, intervalMs=160, windowMs=40, hard=False, rest=True, dutyX10=47, hardN=840, pairS=max(0, int(PAIR[0] - time.time())), clears=99, job=False, jobNode="", jobS=-1),
                cloud=dict(on=True, tlsCheck=True, url="https://example.workers.dev/api/ingest", clock=True, code=-1 if bad else 200, lastS=45, okS=1500 if bad else 45, ms=2786, ok=420, fail=11 if bad else 0, err="connection refused" if bad else "", sent=2400,
                           q=40 if bad else 1, qMax=3000, c=40 if bad else 1, cMax=600, l=40 if bad else 1, lMax=600, s=1, sMax=300, streak=11 if bad else 0, oldestS=1500 if bad else 30),
                nodes=nodes, probes=[dict(name=s["name"], node=s["node"], kind="Capacitive", raw=s["raw"], pct=s["pct"], dry=s["dry"], wet=s["wet"], fcal=s["fcal"], qS=21) for s in live()["sensors"]],
                op=op, opUpd=None, opChk=None if MODE == "new" else op, evrBoot=1, evrSeq=len(ev), evrKept=0, evrAll=since == 0, evrCount=cnt, evr=recs)


def live():
    def s(i, name, mac, raw, **k):
        d = dict(id=i, name=name, kind="Capacitive", fcal=False, ivl=60.0, dft=[3000, 7500], node=mac, raw=raw, pct=round(max(0, min(100, (3400 - raw) * 100 / 1900))), dry=3400, wet=1500, thr=30, volt=3.02, air=True, temp=22.4, rh=46,
                 luxOk=True, lux=1240, uv=None, ec=612, soilC=20.3, brssi=-63, ageS=21, loss=0.4, wired=False, nfw="0.17.1-evt1", nst="")
        d.update(k); return d
    a = [] if MODE == "new" else [s(0, "Monstera", N, 2310)]
    return dict(uptime=int(time.time() - T0), fw="0.19.1", trial=False, pin=False, id="gw-0001", lock=MODE == "locked", rssi=-42, ip="192.168.1.67",
                cloud=dict(enabled=True, code=200, ageS=1500 if MODE == "bad" else 45, queued=1, sent=2400), sensors=a + [s(1, "Pothos", H, 2902, wired=True, ec=33500, soilC=21.1, lux=310)], nodes=[])


TABLE = [(2, "upload_s", 120, 30, 900, 1), (30, "own_report_s", 60, 5, 3600, 0), (15, "check_h", 24, 1, 168, 0), (17, "pair_rssi", -65, -90, -30, 0), (16, "update_min_v", 2.7, 2.4, 3.2, 0), (3, "stale_s", 300, 60, 7200, 0),
         (7, "scan_ivl_ms", 160, 20, 1000, 1), (8, "scan_win_ms", 40, 10, 1000, 1), (9, "cpu_mhz", 80, 0, 160, 1), (10, "wifi_ps", 2, 0, 2, 1), (40, "own_ec_settle_us", 20, 5, 1000, 0)]


class Hub(http.server.BaseHTTPRequestHandler):
    def out(self, b, ct="application/json", code=200):
        b = b if isinstance(b, bytes) else b.encode()
        self.send_response(code); self.send_header("Content-Type", ct); self.send_header("Content-Length", str(len(b))); self.end_headers(); self.wfile.write(b)

    def do_GET(self):
        u = urllib.parse.urlparse(self.path); q = dict(urllib.parse.parse_qsl(u.query))
        if u.path == "/": return self.out(page(), "text/html; charset=utf-8")
        if u.path == "/api/live": return self.out(json.dumps(live()))
        if u.path == "/api/diag": return self.out("locked", "text/plain", 401) if MODE == "locked" else self.out(json.dumps(diag(int(q.get("since", 0)))))
        if u.path == "/api/settings": return self.out(json.dumps(dict(ver=0, trial=False, trialS=0, s=[[i, k, SETS.get(i, d), d, a, b, f] for i, k, d, a, b, f in TABLE])))
        if u.path == "/api/history":
            n = 60 if q.get("range") == "live" else 144
            return self.out(json.dumps(dict(intervalMs=60000 if n == 60 else 600000, ageMs=0, series={str(s["id"]): [int(s["raw"] + 60 * math.sin(k / 9) - (n - k) * 1.5) for k in range(n)] for s in live()["sensors"]})))
        self.out("not in the demo", "text/plain", 404)

    def do_POST(self):
        b = dict(urllib.parse.parse_qsl(self.rfile.read(int(self.headers.get("Content-Length", 0))).decode(), keep_blank_values=True))
        DID.append((self.path, b, self.headers.get("X-GW")))
        if b.get("a") in ("pair", "unpair"): PAIR[0] = time.time() + 600 if b["a"] == "pair" else 0
        if self.path == "/api/settings":
            for p in b["c"].split(","):
                k, v = p.split("="); SETS[int(k)] = float(v) if v else next(d for i, _, d, *_ in TABLE if i == int(k))
        self.out('{"ok":true}')

    def log_message(self, *a): pass


if __name__ == "__main__":
    print(f"http://127.0.0.1:{PORT}/  ({MODE})")
    http.server.ThreadingHTTPServer(("127.0.0.1", PORT), Hub).serve_forever()
