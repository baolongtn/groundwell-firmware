#!/usr/bin/env python3
"""Runs link_cases.py against a pretend hub and node, 60 times as fast. Linux or Mac: python3 link_cases_test.py [cases]"""
import http.server, os, pty, random, re, subprocess, sys, tempfile, threading, time, tty
X, HERE = 60.0, os.path.dirname(os.path.abspath(__file__))
WHAT = sys.argv[1] if len(sys.argv) > 1 else "versions,setup,close,busywifi,switchoff,click,ping,fast,nodepower,hubblink,hubout,recover,checknow,setting,router,update,updatecut,many,spot,finish"
BREAK = os.environ.get("BREAK", "")                    # deaf: the private link loses a third. Cases must FAIL then
now = lambda: time.time() * X
D = tempfile.mkdtemp()


class Port:
    def __init__(self, name):
        self.link, self.buf = os.path.join(D, name), b""
        self.m, self.s = pty.openpty(); tty.setraw(self.m); tty.setraw(self.s); os.set_blocking(self.m, False)
        os.symlink(os.ttyname(self.s), self.link)
    def say(self, t):
        try: os.write(self.m, (t + "\r\n").encode())
        except OSError: pass
    def cmds(self):
        try: self.buf += os.read(self.m, 4096)
        except OSError: pass
        *l, self.buf = self.buf.split(b"\n")
        return [x.decode().strip() for x in l]


class Node:
    def __init__(self, mac, port=None):
        self.mac, self.port, self.fw, self.want, self.per, self.on = mac, port, "0.21.2", 0, 60, True
        self.tx = 4
        self.pid = 0; self.boot("bt")
    def boot(self, how, keep=False):
        self.mode, self.how, self.up, self.hubin, self.miss, self.ident = ("private" if how == "private" else "bluetooth"), how, now(), None, 0, False
        if not keep: self.next = now() + 1
        if how in ("bt",): self.pid = 0


hubp, nodep = Port("hub"), Port("node")
n1, n2 = Node("EC:9F", nodep), Node("E0:B6"); n2.want = 1
hub = dict(wifi=True, on=True, priv=0, at=now(), door=False, fastuntil=0, other=True)
lock, run = threading.Lock(), True


def log(n, t):
    if n.port and n.on: n.port.say(t)
def restart(n, how, say):
    log(n, "Radio: restarting " + say); n.boot(how, how == "private")


def world():
    status = 0
    while run:
        time.sleep(0.004)
        with lock:
            for c in hubp.cmds():
                if not hub["on"]: continue
                if c == "INFO": hubp.say("INFO fw=0.24.1 mac=A0:F2:62:78:3D:E6 board=hub interval_ms=60000 OK")
                elif c.startswith("CFG SET private"): hub["priv"] = int(c[-1]); hubp.say("CFG SAVED OK")
                else: hubp.say("ERR unknown command: " + c)
            for c in nodep.cmds():
                if not n1.on: continue
                if c == "INFO": nodep.say(f"INFO fw={n1.fw}-evt1 mac=F3:6C:A5:CA:{n1.mac} interval_ms=1 board=evt1 link=yes OK")
                elif c.startswith("CFG SET private"): n1.want = int(c[-1]); nodep.say("CFG SAVED OK")
                elif c.startswith("CFG SET report_s"): n1.per = int(c.split()[-1]); nodep.say("CFG SAVED OK")
                elif c == "CFG": nodep.say(f"CFG tx_dbm           id=6   value={n1.tx}        default=4"); nodep.say("CFG OK")
                elif c.startswith("CFG DEFAULT"): n1.per = 60; nodep.say("CFG SAVED OK")
            if hub["on"] and now() - status > 10:
                status = now(); hubp.say("[WiFi OK 127.0.0.1] Capacitive | node x" if hub["wifi"] else "[WiFi down ] Capacitive | node x")
                if hub["wifi"]: hubp.say("Upload 4 readings -> HTTP 200 (queued 0)  heap 93000 free, 60000 largest")
            for n in (n1, n2):
                if not n.on: continue
                if n.mode == "private" and n.want == 2 and now() - n.up > 600: restart(n, "door", "into Bluetooth: the hub wants in"); continue
                if n.mode == "private" and not n.want: restart(n, "bt", "into Bluetooth"); continue
                if now() >= n.next:
                    per = 5 if n.how == "fast" and now() - n.up < 300 else n.per
                    n.next += per; n.pid = (n.pid + 1) % 256
                    got = hub["on"] and (now() - hub["at"] > 5) and random.random() < (0.66 if BREAK == "deaf" and n.mode == "private" else 1)
                    if n.mode == "private":
                        got = got and hub["priv"]
                        if got:
                            hubp.say(f"Reading {n.mac} #{n.pid} private try 1 -60 dBm 3010 mV"); log(n, f"Private link: #{n.pid} answered on try 1"); n.miss = 0
                            if n is n1 and hub["door"]: hub["door"] = False; restart(n, "door", "into Bluetooth: the hub wants in")
                        else:
                            n.miss += 1; log(n, f"Private link: #{n.pid} got no answer in 16 tries ({n.miss} in a row)")
                            if n.miss >= 3 and n.want != 2: restart(n, "fall", "into Bluetooth: no answer on the private link")
                    elif got:
                        hubp.say(f"Reading {n.mac} #{n.pid} bluetooth -62 dBm 3010 mV")
                        if n.hubin is None: n.hubin = now()
                if n.mode == "bluetooth" and n.want:
                    up = now() - n.up
                    if n.want == 2:
                        if up > 600: restart(n, "private", "into the private link")
                    elif (n.how == "fall" and up > 1800) or (n.how == "fast" and up > 480) or (n.how not in ("fall", "fast") and ((n.hubin and now() - n.hubin > 180) or up > 600)): restart(n, "private", "into the private link")


threading.Thread(target=world, daemon=True).start()
class Page(http.server.BaseHTTPRequestHandler):         # the hub's page, for busywifi
    def do_GET(self): time.sleep(0.02); self.send_response(200); self.end_headers(); self.wfile.write(b"{}")
    def log_message(self, *a): pass
web = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Page); threading.Thread(target=web.serve_forever, daemon=True).start()
env = dict(os.environ, LINK_SPEED=str(X), PYTHONUNBUFFERED="1")
p = subprocess.Popen([sys.executable, os.path.join(HERE, "link_cases.py"), "--hub", hubp.link, "--node", nodep.link, "--out", D, "--run", WHAT, "--hours", "2.25", "--ip", f"127.0.0.1:{web.server_port}"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, env=env, text=True)
out = ""


def act(t):
    """What a person at the desk would do."""
    if "Click the node" in t or "Click its" in t: log(n1, "Button: restarting"); n1.boot("bt")
    elif "Double click" in t: log(n1, "Button: double click, it's me (2 minutes)"); n1.boot("door")
    elif "Hold the node" in t: log(n1, "Button: FAST readings for 5 minutes"); n1.boot("fast")
    elif "Unplug the node's USB, count" in t: n1.boot("bt")
    elif "Unplug the hub, count" in t: hub["at"] = now() + 2
    elif "Unplug the hub and leave" in t: hub["on"] = False
    elif "Plug the hub back" in t: hub["on"] = True; hub["at"] = now()
    elif "Check nodes" in t: hub["door"] = True
    elif "unplug the hub, count to 10" in t: hub["at"] = now() + 2
    elif "Upload the same file" in t: n1.fw = "0.21.4"; n1.boot("bt")
    elif "Radio power" in t: n1.tx = 8; hub["door"] = True
    elif "Turn the router off" in t: hub["wifi"] = False
    elif "Turn the router back" in t: hub["wifi"] = True
    elif "/update and upload" in t: n1.boot("door"); n1.fw = "0.21.3"; n1.boot("bt")
ask = ""
while True:
    c = p.stdout.read(1)
    if not c: break
    out += c; ask += c
    sys.stdout.write(c)
    if ask.endswith("Press Enter when that's done. "):
        time.sleep(0.15)
        with lock: act(ask.split(">>")[-1])
        p.stdin.write("\n"); p.stdin.flush(); ask = ""
    elif ask.endswith("wet pot): "): p.stdin.write("back room\n"); p.stdin.flush(); ask = ""
    elif ask.endswith("(y/n) "): p.stdin.write("y\n"); p.stdin.flush(); ask = ""
run = False
sys.exit(p.wait())
