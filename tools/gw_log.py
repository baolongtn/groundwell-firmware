#!/usr/bin/env python3
"""
Writes what a GROUNDWELL hub and node say over USB to a file, with the time on every line. Leave it running overnight.

Setup (once):  python -m pip install pyserial
Run:           python gw_log.py                             (hub on COM30, node on COM23)
               python gw_log.py --hub COM5 --node COM7
Type to a board: node INFO      node CFG SET private 1      hub CFG      (then Enter)
Stop:          Ctrl+C

The file is groundwell-serial-<date>-<time>.log in your Downloads folder. Close every other serial monitor first: only
one program can hold a port. A board that restarts drops its port for a moment; this waits and carries on.
Once a minute it notes what it counted: private readings answered and not, moves between the two radios, and crashes.
"""
import argparse, datetime as dt, os, queue, re, sys, threading, time

try:
    import serial
except ImportError:
    sys.exit("pyserial is missing. Run:  python -m pip install pyserial")

COUNT = {"answered": re.compile(r"Private link: #\d+ answered"), "no answer": re.compile(r"Private link: #\d+ got no answer"),
         "node to Bluetooth": re.compile(r"Radio: restarting into Bluetooth"), "node to private": re.compile(r"Radio: restarting into the private link"),
         "crash": re.compile(r"Guru Meditation|abort\(\)|Backtrace|assert failed"), "hub start": re.compile(r"rst:0x")}


class Screen:
    """Prints from a thread of its own. Clicking in a Windows console stops printing until Esc; the file must go on."""
    def __init__(self):
        self.q = queue.Queue(2000)
        threading.Thread(target=self.run, daemon=True).start()

    def run(self):
        while True:
            print(self.q.get()[:220], flush=True)

    def put(self, line):
        try:
            self.q.put_nowait(line)
        except queue.Full:
            pass                                        # it is in the file


class Log:
    def __init__(self, path):
        self.f, self.lock, self.n = open(path, "a", encoding="utf-8", newline="\n"), threading.Lock(), {k: 0 for k in COUNT}
        self.screen = Screen()

    def put(self, who, text, show=True):
        line = f"{dt.datetime.now().strftime('%m-%d %H:%M:%S.%f')[:-3]} {who:4} {text}"
        with self.lock:
            self.f.write(line + "\n")
            self.f.flush()
            for k, r in COUNT.items():
                if who != "--" and r.search(text):
                    self.n[k] += 1
        if show:
            self.screen.put(line)


SAY = {"hub": [], "node": []}                       # lines typed here, waiting for their port


def follow(log, who, port, ask, stop):
    """Reads one port until told to stop, and opens it again each time it goes away."""
    was = None
    while not stop.is_set():
        try:
            s = serial.Serial()
            s.port, s.baudrate, s.timeout = port, 115200, 0.5
            # The hub's USB restarts the chip on some DTR and RTS changes: leave both alone. The node only talks with DTR on.
            s.dtr, s.rts = who == "node", False
            s.open()
        except (serial.SerialException, OSError, ValueError) as e:
            if was is not False:
                log.put("--", f"{who} on {port}: not there, or another program has it open. Waiting. ({str(e)[:90]})")
            was = False
            stop.wait(1)
            continue
        log.put("--", f"{who} on {port}: open")
        was, buf, asked = True, b"", time.time() - 590 if ask else 0
        try:
            while not stop.is_set():
                got = s.read(512)
                if got:
                    buf += got
                    *lines, buf = buf.split(b"\n")
                    for raw in lines:
                        t = raw.decode("utf-8", "replace").strip("\r")
                        if t.strip():
                            log.put(who, t)
                    if len(buf) > 4000:
                        log.put(who, buf.decode("utf-8", "replace")); buf = b""
                while SAY[who]:
                    t = SAY[who].pop(0)
                    log.put("--", f"typed to {who}: {t}")
                    s.write((t + "\n").encode())
                if ask and time.time() - asked > 600:   # its own counts, every 10 minutes
                    asked = time.time()
                    s.write((ask + "\n").encode())
        except (serial.SerialException, OSError, TypeError) as e:
            log.put("--", f"{who} on {port}: went away ({str(e)[:60]})")
        try:
            s.close()
        except Exception:
            pass
        stop.wait(0.3)


def typed(log):
    """Lines typed in this window: the first word says which board."""
    for line in sys.stdin:
        who, _, text = line.strip().partition(" ")
        if who.lower() in SAY and text.strip():
            SAY[who.lower()].append(text.strip())
        elif line.strip():
            print("Start with  hub  or  node,  for example:  node INFO")


def awake():
    """Windows: no sleep while this runs (the screen may still go dark)."""
    if os.name == "nt":
        import ctypes
        ctypes.windll.kernel32.SetThreadExecutionState(0x80000000 | 0x00000001)


def main():
    a = argparse.ArgumentParser(description="Logs a hub and a node over USB.")
    a.add_argument("--hub", default="COM30"); a.add_argument("--node", default="COM23")
    a.add_argument("--out", default=os.path.join(os.path.expanduser("~"), "Downloads")); a.add_argument("--hours", type=float, default=0)
    a = a.parse_args()
    path = os.path.join(a.out if os.path.isdir(a.out) else ".", dt.datetime.now().strftime("groundwell-serial-%Y-%m-%d-%H%M.log"))
    log, stop, t0 = Log(path), threading.Event(), time.time()
    awake()
    log.put("--", f"writing to {path}. Ctrl+C stops.")
    ts = [threading.Thread(target=follow, args=(log, w, p, q, stop), daemon=True) for w, p, q in (("hub", a.hub, None), ("node", a.node, "INFO"))]
    for t in ts:
        t.start()
    threading.Thread(target=typed, args=(log,), daemon=True).start()
    try:
        last = time.time()
        while not a.hours or time.time() - t0 < a.hours * 3600:
            time.sleep(0.5)
            if time.time() - last >= 60:
                last = time.time()
                log.put("--", "so far: " + ", ".join(f"{k} {v}" for k, v in log.n.items()), show=int(last - t0) // 60 % 10 == 0)
    except KeyboardInterrupt:
        pass
    stop.set()
    for t in ts:
        t.join(2)
    log.put("--", "stopped. " + ", ".join(f"{k} {v}" for k, v in log.n.items()))
    time.sleep(0.3)
    print("The log:", path)


if __name__ == "__main__":
    main()
