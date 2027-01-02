#!/usr/bin/env python3
"""
Walks through the private link's test cases on real boards, and decides pass or fail from what the boards say on USB.

Setup (once):  python -m pip install pyserial
Run:           python link_cases.py                    the list: pick a case by name
               python link_cases.py --run close,click  these, one after another
               python link_cases.py --auto             all that need nobody at the desk
               python link_cases.py --report           the results so far
Close gw_log.py and other serial monitors first. Needs hub 0.24.1 and node 0.21.2 or later. gw_log.py must be next to this
file. Results: link-tests.csv. Everything the boards said: a groundwell-serial log. Both in --out (this folder by default).
What each case is for and what isn't covered: docs/PRIVATE_LINK_TESTS.md.
"""
import argparse, csv, datetime as dt, os, re, sys, threading, time, urllib.request
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gw_log

SPEED = float(os.environ.get("LINK_SPEED", "1"))      # above 1 only for the test of this script, with pretend boards
now = lambda: time.time() * SPEED
nap = lambda s: time.sleep(s / SPEED)
NODE_FW, HUB_FW, FAST_S = (0, 21, 2), (0, 24, 1), 20   # readings every 20 s while testing: three times as quick
READING = re.compile(r"Reading (\S+) #(\d+) (private|bluetooth)(?: try (\d+))? (-?\d+) dBm(?: (\d+) mV)?")


class Fail(Exception):
    pass


class Boards(gw_log.Log):
    """The log file, plus every line in memory with its time."""
    def __init__(self, path):
        super().__init__(path)
        self.lines, self.stop = [], threading.Event()

    def put(self, who, text, show=False):
        self.lines.append((now(), who, text))
        super().put(who, text, show or (who == "--" and "not there" in text))

    def find(self, who, rx, since):
        return [(t, re.search(rx, x)) for t, w, x in list(self.lines) if t >= since and w == who and re.search(rx, x)]

    def wait(self, who, rx, secs, since=None, why=""):
        since = now() if since is None else since
        end, said = since + secs, 0
        while True:
            f = self.find(who, rx, since)
            if f:
                return f[0][1]
            left = end - now()
            if left <= 0:
                raise Fail(f"{why or rx}: not seen in {secs / 60:.0f} min")
            if now() - said > 30:
                said = now()
                print(f"   waiting for: {why or rx} (up to {left / 60:.0f} min more)", flush=True)
            nap(0.25)

    def say(self, who, cmd, want=None, secs=8):
        since = now()
        gw_log.SAY[who].append(cmd)
        return self.wait(who, want, secs * max(1, SPEED / 10), since, f"the {who}'s answer to {cmd}") if want else None


def link_stats(lines, mac, since=0, until=9e99, skip=0):
    """Heard and lost per link, from the numbers the node gives its readings (1 byte). A reading lost between two that came
    over the same link counts for that link; one lost around a change of link is counted apart."""
    s = {k: dict(heard=0, lost=0, tries=[], dbm=[]) for k in ("private", "bluetooth")}
    s["change"], s["mv"], s["runs"], last, n_since = 0, [], 0, None, 0
    for t, w, x in lines:
        m = w == "hub" and since <= t <= until and READING.search(x)
        if not m or m[1] != mac:
            continue
        pid, link = int(m[2]), m[3]
        gap = (pid - last[0]) % 256 if last else 1
        if last and gap == 0:
            continue
        n_since = n_since + 1 if last and last[1] == link else 0
        if last and last[1] != link:
            s["runs"] += 1
        if n_since >= skip or not last:
            s[link]["heard"] += 1
        if 1 < gap < 50:
            if last[1] != link:
                s["change"] += gap - 1
            elif n_since >= skip:
                s[link]["lost"] += gap - 1
        if m[4]:
            s[link]["tries"].append(int(m[4]))
        s[link]["dbm"].append(int(m[5]))
        if m[6] and int(m[6]):
            s["mv"].append(int(m[6]))
        last = (pid, link)
    return s


mean = lambda v: sum(v) / len(v) if v else 0
pct = lambda l: 100 * l["lost"] / max(1, l["lost"] + l["heard"])


def words(l):
    return f"{l['lost']} of {l['lost'] + l['heard']} lost ({pct(l):.1f}%), {mean(l['dbm']):.0f} dBm" + (f", {mean(l['tries']):.1f} tries" if l["tries"] else "")


class Bench:
    def __init__(self, a, b):
        self.a, self.b, self.mac, self.ip, self.place = a, b, a.mac, a.ip, ""

    # ---- pieces ----
    def do(self, text):
        print(f"\n   >> {text}")
        input("      Press Enter when that's done. ")
        return now()

    def info(self, who):
        since = now()
        for _ in range(4):
            try:
                return self.b.say(who, "INFO", r"INFO fw=(\d+)\.(\d+)\.(\d+)\S* mac=(\S+).*")
            except Fail:
                pass
        raise Fail(f"the {who} doesn't answer on {getattr(self.a, who)}. Is its serial monitor still open somewhere, or are the two ports swapped?")

    def find_ip(self):
        for _, m in reversed(self.b.find("hub", r"WiFi OK (\d+\.\d+\.\d+\.\d+)", 0)):
            self.ip = self.ip or m[1]
        return self.ip

    def reading(self, link, secs, since=None, why=None):
        return self.b.wait("hub", rf"Reading {re.escape(self.mac)} #\d+ {link}", secs, since, why or f"a reading over {'the private link' if link == 'private' else 'Bluetooth'}")

    def private(self, secs=780, since=None):             # 10 minutes after a start, or 3 after the hub was in
        self.reading("private", secs, since, "the node back on the private link")

    def sure(self):
        """On the private link before a case starts."""
        t = now() - 3 * FAST_S
        if not self.b.find("hub", rf"Reading {re.escape(self.mac)} #\d+ private", t):
            print("   First: the node has to be on the private link.")
            self.private()

    def watch(self, secs, what, since=None):
        since = now() if since is None else since
        said = now()
        while now() < since + secs:
            nap(0.5)
            if now() - said > 60:
                said = now()
                s = link_stats(self.b.lines, self.mac, since)
                print(f"   {what}: {(since + secs - now()) / 60:.0f} min left. Private {words(s['private'])}", flush=True)
        return link_stats(self.b.lines, self.mac, since)

    def new_fw(self, was, secs):
        """Asks the node for its version until it is another one. It restarts on the way, so no answer is fine."""
        since = now()
        while now() < since + secs:
            nap(20)
            try:
                n = self.b.say("node", "INFO", r"INFO fw=(\d+)\.(\d+)\.(\d+)\S* mac=(\S+).*")
                if n.groups()[:3] != was.groups()[:3]:
                    return n
            except Fail:
                pass
        raise Fail(f"the node still has {was[1]}.{was[2]}.{was[3]} after {secs / 60:.0f} min")

    def need(self, ok, text):
        if not ok:
            raise Fail(text)

    # ---- the cases ----
    def versions(self):
        "Both boards answer and have firmware that can do this."
        n, h = self.info("node"), self.info("hub")
        v = lambda m: tuple(int(m[i]) for i in (1, 2, 3))
        self.mac = n[4][-5:]
        self.need("board=hub" in h[0] and "board=hub" not in n[0], "the two ports are swapped: start again with --hub and --node the other way round")
        self.need(v(n) >= NODE_FW, f"the node has {'.'.join(map(str, v(n)))}, this needs 0.21.2")
        self.need(v(h) >= HUB_FW, f"the hub has {'.'.join(map(str, v(h)))}, this needs 0.24.1")
        self.need("link=yes" in n[0], "the node isn't linked to a hub")
        return f"node {self.mac} {'.'.join(map(str, v(n)))}, hub {'.'.join(map(str, v(h)))}"

    def setup(self):
        "Switches the private link on, with a reading every 20 s, and times how long the change takes."
        self.b.say("hub", "CFG SET private 1", "CFG SAVED OK")
        self.b.say("node", f"CFG SET report_s {FAST_S}", "CFG SAVED OK")
        self.b.say("node", "CFG SET private 1", "CFG SAVED OK")
        t = self.do("Click the node's button once. (It restarts, so the hub learns its new settings.)")
        self.reading("bluetooth", 180, t - 20)
        self.private(780, t)
        return f"private after {(now() - t) / 60:.1f} min"

    def close(self):
        "Normal running: 30 readings."
        self.sure()
        s = self.watch(30 * FAST_S, "normal running")["private"]
        self.need(s["heard"] >= 25, f"only {s['heard']} readings in 10 min")
        self.need(s["lost"] <= 1, words(s))
        self.need(mean(s["tries"]) <= 2.5, f"too many tries: {words(s)}")
        return words(s)

    def busywifi(self):
        "The hub's own Wi-Fi kept busy for 10 minutes: its page is loaded again and again."
        self.sure()
        self.need(self.find_ip(), "don't know the hub's address: add --ip")
        ok, bad, end = [0], [0], now() + 600

        def pull():
            while now() < end:
                try:
                    urllib.request.urlopen(f"http://{self.ip}/api/diag", timeout=10).read()
                    ok[0] += 1
                except Exception:
                    bad[0] += 1
                    time.sleep(0.5)
        for _ in range(3):
            threading.Thread(target=pull, daemon=True).start()
        s = self.watch(600, "busy Wi-Fi")["private"]
        text = f"{words(s)}; pages {ok[0]} loaded, {bad[0]} failed"
        self.need(ok[0] >= 30, "the hub's page hardly loaded, so this was no test: " + text)
        self.need(s["lost"] <= 2, text)
        self.need(bad[0] <= ok[0] * 0.1, "the private link squeezes the hub's Wi-Fi: " + text)
        return text

    def click(self):
        "A click restarts the node into Bluetooth, and it comes back by itself."
        self.sure()
        t = self.do("Click the node's button once.")
        self.reading("bluetooth", 180, t - 20)
        self.private(780, t)
        return f"back on private after {(now() - t) / 60:.1f} min"

    def ping(self):
        "A double click (\"it's me\") reaches the hub within a minute, and the node comes back."
        self.sure()
        t = self.do("Double click the node's button.")
        self.b.wait("node", r"Button: double click", 30, t - 20, "the double click on the node")
        self.reading("bluetooth", 60, t - 20)
        quick = now() - t
        self.private(900, t)
        return f"hub heard it {max(0, quick):.0f} s after you pressed Enter; private again after {(now() - t) / 60:.1f} min"

    def fast(self):
        "Hold 3 seconds: fast readings over Bluetooth, then back."
        self.sure()
        t = self.do("Hold the node's button for 3 seconds, and let go at the green blink.")
        self.b.wait("node", r"Button: FAST", 30, t - 20, "the long press on the node")
        self.watch(180, "fast readings", t)
        n = link_stats(self.b.lines, self.mac, t, t + 180)["bluetooth"]["heard"]
        self.need(n >= 15, f"only {n} fast readings heard in 3 min (up to 36)")
        self.private(1080, t + 180)
        return f"{n} fast readings in 3 min; private again after {(now() - t) / 60:.1f} min"

    def nodepower(self):
        "The node loses power for 10 seconds, like a battery change."
        self.sure()
        t = self.do("Unplug the node's USB, count to 10, plug it back in. (No coin cell.)")
        self.reading("bluetooth", 240, t)
        self.private(780, t)
        return f"private again after {(now() - t) / 60:.1f} min"

    def hubblink(self):
        "The hub loses power for 20 seconds: the node stays on the private link."
        self.sure()
        t0 = now()
        t = self.do("Unplug the hub, count to 20, plug it back in.")
        self.private(300, t)
        falls = self.b.find("node", r"no answer on the private link", t0)
        s = self.watch(300, "after the hub's restart")["private"]
        self.need(s["lost"] <= 2, "still losing readings after the restart: " + words(s))
        return f"{'the node fell back to Bluetooth once, ' if falls else ''}after the restart {words(s)}"

    def hubout(self):
        "The hub is off for 5 minutes: the node goes to Bluetooth, and the hub finds it there."
        self.sure()
        t0 = self.do("Unplug the hub and leave it off. Don't plug it in yet.")
        self.b.wait("node", r"into Bluetooth: no answer", 420, t0 - 120, "the node giving up on the private link")
        fell = now()
        t = self.do("Plug the hub back in.")
        self.reading("bluetooth", 420, t)
        found = now() - t
        t = self.do("Click the node's button once. (That skips the 30 minutes it would wait.)")
        self.private(780, t)
        return f"gave up {max(0, fell - t0) / 60:.1f} min after Enter, found on Bluetooth {found / 60:.1f} min after power, private again"

    def recover(self):
        "Nobody helps: the hub's private link goes off and on, and the node finds its own way back (45 minutes)."
        self.sure()
        t = now()
        self.b.say("hub", "CFG SET private 0", "CFG SAVED OK")
        try:
            self.b.wait("node", r"into Bluetooth: no answer", 300, t, "the node giving up on the private link")
            self.reading("bluetooth", 300, t)
        finally:
            self.b.say("hub", "CFG SET private 1", "CFG SAVED OK")
        self.private(2700, now())
        return f"private again {(now() - t) / 60:.0f} min after it broke, with no help"

    def switchoff(self):
        "Switching the node's private link off and on again."
        self.sure()
        t = now()
        self.b.say("node", "CFG SET private 0", "CFG SAVED OK")
        try:
            self.reading("bluetooth", 180, t)
        finally:
            nap(3 * max(1, SPEED / 20))
            self.b.say("node", "CFG SET private 1", "CFG SAVED OK", 30)
        self.private(780, now())
        return "off to Bluetooth, and back"

    def router(self):
        "Wi-Fi gone for a few minutes: readings keep coming and are sent later."
        self.sure()
        t0 = now()
        self.do("Turn the router off (or block the hub's Wi-Fi). Leave it off.")
        self.b.wait("hub", r"\[WiFi down", 300, t0, "the hub noticing that Wi-Fi is gone")
        s = self.watch(300, "without Wi-Fi")["private"]
        t = self.do("Turn the router back on.")
        self.b.wait("hub", r"\[WiFi OK", 900, t, "the hub back on Wi-Fi")
        self.b.wait("hub", r"Upload .*HTTP 200 \(queued 0\)", 600, t, "the saved readings uploaded")
        self.need(s["lost"] <= 3, "readings lost while Wi-Fi was gone: " + words(s))
        return f"without Wi-Fi: {words(s)}; all uploaded afterwards"

    def checknow(self):
        "The hub asks the node over to Bluetooth, as it does every day."
        self.sure()
        t = self.do("On the admin site, open the hub and press \"Check nodes\".")
        self.b.wait("node", r"into Bluetooth: the hub wants in", 420, t - 30, "the node opening Bluetooth for the hub")
        self.private(900, now())
        return f"checked, private again after {(now() - t) / 60:.1f} min"

    def setting(self):
        "A setting from the admin site reaches a node on the private link."
        self.sure()
        t = self.do("Needs the admin page that knows the private link. Admin site > the hub > Settings > this node: keep \"Private link\" at 1, set \"Radio power\" to 8, save.")
        self.b.wait("node", r"into Bluetooth: the hub wants in", 600, t - 30, "the node opening Bluetooth for the hub")
        since = now()
        while True:
            try:
                if self.b.say("node", "CFG", r"CFG tx_dbm\s+id=\S+\s+value=(\S+)", 20)[1] == "8":
                    break
            except Fail:
                pass                                      # restarting
            self.need(now() - since < 600, "the node still has its old radio power")
            nap(20)
        self.private(1500)
        print("   Set it back to its default on the admin site when you're done.")
        return f"in force after {(now() - t) / 60:.1f} min"

    def update(self):
        "A wireless update while on the private link."
        self.sure()
        was = self.info("node")
        t = self.do(f"Open http://{self.find_ip() or 'the hub'}/update and upload a node-fw.bin newer than {was[1]}.{was[2]}.{was[3]} under Nodes.")
        n = self.new_fw(was, 2400)
        took = now() - t
        self.private(900)
        return f"{was[1]}.{was[2]}.{was[3]} to {n[1]}.{n[2]}.{n[3]} in {took / 60:.0f} min, private again"

    def updatecut(self):
        "The hub loses power in the middle of a node update. The node must survive and get it later."
        self.sure()
        was = self.info("node")
        t = self.do(f"Upload a node-fw.bin newer than {was[1]}.{was[2]}.{was[3]} on /update. When the hub's page shows the update at about 30%, unplug the hub, count to 10, plug it in.")
        t = self.do("Is the hub back on? Then wait for the node.")
        self.b.wait("hub", rf"Reading {re.escape(self.mac)} #\d+ ", 3600, t, "the node heard again")
        done = self.info("node").groups()[:3] != was.groups()[:3]
        print("   The node is alive" + (" and has the new firmware." if done else ", on its old firmware. Upload the file again and give it 15 min."))
        if not done:
            t = self.do("Upload the same file again.")
            self.new_fw(was, 2400)
        return "survived the cut" + (", and finished by itself" if done else ", and took the update the second time")

    def many(self):
        "Every node on this hub for 30 minutes: switch the private link on for all of them first."
        t = now()
        self.watch(1800, "all nodes")
        macs = sorted({m[1] for _, m in self.b.find("hub", READING.pattern, t)})
        self.need(len(macs) >= 2, f"only {len(macs)} node heard. This needs 2 or more")
        r = {m: link_stats(self.b.lines, m, t) for m in macs}
        text = "; ".join(f"{m} {words(s['private']) if s['private']['heard'] else 'Bluetooth only'}" for m, s in r.items())
        self.need(all(s["private"]["heard"] for s in r.values()), "not all on the private link: " + text)
        self.need(all(pct(s["private"]) <= 3.4 for s in r.values()), text)
        return f"{len(macs)} nodes: {text}"

    def spot(self):
        "One place, on a coin cell: both links in turn, for about 2 hours (--hours). The range test."
        name = self.place = input("   Name of the spot (for example: Alina's room, wet pot): ").strip() or "unnamed"
        if input("   Is the node on USB now, to be set up? (y/n) ").strip().lower().startswith("y"):
            self.b.say("node", f"CFG SET report_s {FAST_S}", "CFG SAVED OK")
            self.b.say("node", "CFG SET private 2", "CFG SAVED OK")
            self.do("Click its button, and wait until this window has shown it over Bluetooth once.")
        self.do("Unplug the node's USB. THEN put the coin cell in. Put it in its place, near the hub's height if you can.")
        t = now()
        self.reading("(?:private|bluetooth)", 900, t, "the node from its new place")
        secs, said = self.a.hours * 3600, 0
        while now() < t + secs:
            nap(1)
            if now() - said > 300:
                said = now()
                s = link_stats(self.b.lines, self.mac, t, skip=2)
                print(f"   {(t + secs - now()) / 60:.0f} min left. Private: {words(s['private'])}. Bluetooth: {words(s['bluetooth'])}", flush=True)
        return self.verdict(name, link_stats(self.b.lines, self.mac, t, skip=2))

    def verdict(self, name, s):
        p, b = s["private"], s["bluetooth"]
        text = f"{name}: private {words(p)}; Bluetooth {words(b)}; {s['change']} lost around changes; battery {min(s['mv'] or [0])} to {max(s['mv'] or [0])} mV"
        self.need(min(p["heard"] + p["lost"], b["heard"] + b["lost"]) >= 100, "too few readings to say (100 on each link): " + text)
        self.need(pct(p) <= pct(b) + 1, "private loses more than Bluetooth here: " + text)
        return text

    def soak(self):
        "Left alone for --hours (8 for a night), at whatever rate is set (finish puts it back to one a minute)."
        self.sure()
        t = now()
        s = self.watch(self.a.hours * 3600, "left alone")
        text = f"{self.a.hours:g} h: private {words(s['private'])}, {s['runs']} changes of link"
        text += f", {len(self.b.find('node', r'no answer on the private link', t))} of them for want of an answer"
        self.need(not self.b.find("hub", r"Guru Meditation|abort\(\)|Backtrace", t), "the hub crashed: " + text)
        up = self.b.find("hub", r"Upload .*HTTP 200", t)
        self.need(up and now() - up[-1][0] < 900, "uploads stopped: " + text)
        self.need(pct(s["private"]) <= 1, text)
        return text

    def finish(self):
        "Puts the node back to one reading a minute. The private link stays on."
        self.b.say("node", "CFG DEFAULT report_s", "CFG SAVED OK", 30)
        self.b.say("node", "CFG SET private 1", "CFG SAVED OK", 30)
        self.do("Click the node's button once.")
        return "normal settings"


# name, minutes, who has to be there
CASES = [("versions", 1, "auto"), ("setup", 12, "you"), ("close", 10, "auto"), ("busywifi", 10, "auto"), ("switchoff", 13, "auto"), ("recover", 40, "auto"),
         ("click", 11, "you"), ("ping", 13, "you"), ("fast", 17, "you"), ("nodepower", 11, "you"), ("hubblink", 8, "you"), ("hubout", 20, "you"), ("router", 20, "you"),
         ("checknow", 8, "you"), ("setting", 15, "you"), ("update", 25, "you"), ("updatecut", 40, "you"), ("many", 30, "more nodes"), ("spot", 130, "coin cell"), ("soak", 480, "auto"), ("finish", 1, "you")]


def results(path):
    last = {}
    if os.path.exists(path):
        with open(path, newline="", encoding="utf-8") as f:
            for r in csv.DictReader(f):
                last[r["case"]] = r
    return last


def table(path):
    last = results(path)
    print(f"\n{'case':11}{'about':>8}  {'needs':11}{'last result'}")
    for name, mins, who in CASES:
        r = [v for k, v in last.items() if k == name or k.startswith(name + ", ")]
        print(f"{name:11}{mins:>5} min  {who:11}" + (" | ".join(f"{x['result']} {x['when'][5:16]}" for x in r) if r else "-"))


def main():
    a = argparse.ArgumentParser(description="Test cases for the private link, on real boards.")
    a.add_argument("--hub", default="COM23"); a.add_argument("--node", default="COM30"); a.add_argument("--mac", default="", help="the node's last two pairs, like EC:9F, when it isn't on USB")
    a.add_argument("--ip", default="", help="the hub's address, if it can't be found"); a.add_argument("--run", default=""); a.add_argument("--auto", action="store_true")
    a.add_argument("--report", action="store_true"); a.add_argument("--hours", type=float, default=2.25); a.add_argument("--out", default=os.path.dirname(os.path.abspath(__file__)))
    a = a.parse_args()
    path = os.path.join(a.out, "link-tests.csv")
    if a.report:
        for k, r in results(path).items():
            print(f"{r['when']}  {r['result']:4}  {r['case']:10} {r['detail']}")
        return
    names = [c[0] for c in CASES]
    todo = [c[0] for c in CASES if c[2] == "auto" and c[0] != "soak"] if a.auto else [x.strip() for x in a.run.split(",") if x.strip()]
    wrong = [x for x in todo if x not in names]
    if wrong:
        sys.exit(f"No such case: {', '.join(wrong)}. There are: {', '.join(names)}")
    b = Boards(os.path.join(a.out, dt.datetime.now().strftime("groundwell-serial-%Y-%m-%d-%H%M%S.log")))
    gw_log.awake()
    for w, p in (("hub", a.hub), ("node", a.node)):
        threading.Thread(target=gw_log.follow, args=(b, w, p, None, b.stop), daemon=True).start()
    bench = Bench(a, b)
    nap(1)

    def one(name):
        fn, t, bench.place = getattr(bench, name), now(), ""
        print(f"\n== {name}: {fn.__doc__}")
        try:
            if not bench.mac and name != "versions":
                bench.versions()
            res, detail = "PASS", fn()
        except Fail as e:
            res, detail = "FAIL", str(e)
        except KeyboardInterrupt:
            res, detail = "STOP", "stopped by hand"
        print(f"== {name}: {res}. {detail}")
        b.put("--", f"case {name}: {res}. {detail}")
        new = not os.path.exists(path)
        with open(path, "a", newline="", encoding="utf-8") as f:
            w = csv.writer(f)
            if new:
                w.writerow(["when", "case", "result", "minutes", "node", "detail"])
            w.writerow([dt.datetime.now().strftime("%Y-%m-%d %H:%M"), name + (f", {bench.place}" if bench.place else ""), res, f"{(now() - t) / 60:.1f}", bench.mac, detail])
        return res

    if todo:
        r = [(n, one(n)) for n in todo]
        print("\n" + ", ".join(f"{n} {x}" for n, x in r))
        b.stop.set()
        sys.exit(0 if all(x == "PASS" for _, x in r) else 1)
    while True:
        table(path)
        try:
            x = input("\nCase (or several with commas, q to stop): ").strip()
        except (EOFError, KeyboardInterrupt):
            break
        if x in ("q", "quit", "exit"):
            break
        for n in [y.strip() for y in x.split(",") if y.strip()]:
            one(n) if n in names else print(f"No such case: {n}")
    b.stop.set()


if __name__ == "__main__":
    main()
