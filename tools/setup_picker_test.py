#!/usr/bin/env python3
"""Host test of the hub setup page's network list (hub 0.15.3): netListHtml() and NETPICK_HTML cut from the hub sketch.
1. The rows, compiled with g++: escaping, signal bars, locks, which row is picked, "Other network...".
2. If Playwright and Chrome are installed (not in CI): the page in headless Chrome at phone width. Tapping a secured
   network shows its password box (required, with the cursor in it), an open one hides it, "Other" shows the name box,
   and the form posts what the hub expects. Run from the tools folder: python3 setup_picker_test.py"""
import os, re, subprocess, sys, tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
INO = open(os.path.join(HERE, "../hub/GroundwellHub/GroundwellHub.ino")).read()
fails = 0
def check(c, msg):
    global fails
    if not c:
        print("FAIL", msg); fails += 1

d = tempfile.mkdtemp()
a = INO.index("// ---- network list"); b = INO.index("// ---- end network list")
block = INO[a:b]
cut = block[:block.index("static const char NETPICK_HTML")]
open(os.path.join(d, "net.inc"), "w").write(cut)
open(os.path.join(d, "main.cpp"), "w").write(r'''
#include <cstdio>
#include <cstring>
#include <cstdint>
#include <cstddef>
#include "net.inc"
int main(int argc, char **argv) {
  const char *ssid[] = {"Fish Seven", "Cafe <Free> \"&'", "Weak", "Neighbour"};
  int8_t rssi[] = {-40, -60, -80, -70};
  bool lock[] = {true, false, true, true};
  static char out[20 * 420 + 200];
  netListHtml(out, sizeof out, ssid, rssi, lock, 4, argc > 1 ? argv[1] : "");
  fputs(out, stdout);
}''')
exe = os.path.join(d, "net")
r = subprocess.run(["g++", "-std=c++17", "-Wall", "-o", exe, os.path.join(d, "main.cpp")], capture_output=True, text=True)
check(r.returncode == 0, "compile: " + r.stderr)
rows = subprocess.run([exe, "Fish Seven"], capture_output=True, text=True).stdout
check(rows.count("<label class=net>") == 5, "4 networks and Other")
check('value="Cafe &lt;Free&gt; &quot;&amp;&#39;"' in rows and "Cafe <Free>" not in rows, "names escaped")
check(re.search(r'value="Fish Seven" data-lock=1 checked', rows) is not None, "saved network picked")
check(rows.count(" checked") == 1, "only one picked")
bars = [len(re.findall(r"<i class=on>", r)) for r in rows.split("<label class=net>")[1:5]]
check(bars == [4, 3, 1, 2], f"signal bars {bars}")
check(rows.count("&#128274;") == 3, "locks on secured networks")
other = subprocess.run([exe, "Hidden Net"], capture_output=True, text=True).stdout
check(re.search(r'value="" data-lock=1 checked><span class=nm>Other', other) is not None, "a saved network not in the list picks Other")
none = subprocess.run([exe, ""], capture_output=True, text=True).stdout
check(" checked" not in none, "nothing picked when nothing is saved")

try:
    from playwright.sync_api import sync_playwright
    chrome = next((p for p in ("/usr/bin/google-chrome", "/usr/bin/chromium") if os.path.exists(p)), None)
except ImportError:
    chrome = None
if chrome:
    m = re.search(r'NETPICK_HTML\[\] PROGMEM = R"HTML\((.*?)\)HTML"', block, re.S)
    head = INO[INO.index("static const char PAGE_HEAD[] PROGMEM ="):]
    head = "".join(re.findall(r'^\s*"((?:[^"\\]|\\.)*)"', head[:head.index(";\n")], re.M))   # the C string, joined
    style = head[head.index("<style>") + 7:head.index("</style>")]
    page = f"""<!doctype html><meta name=viewport content='width=device-width,initial-scale=1'><style>{style}</style><body><h1>groundwell hub</h1>
<form method=post action=/setup id=wf data-saved=""><label>Your Wi-Fi network</label><div class=nets>{none}</div>
<div id=oth><input name=ssid_o maxlength=32 placeholder="Network name" value=""></div>{m.group(1)}<button>Connect</button></form>"""
    f = os.path.join(d, "page.html"); open(f, "w").write(page)
    with sync_playwright() as p:
        br = p.chromium.launch(executable_path=chrome, args=["--no-sandbox"])
        pg = br.new_page(viewport={"width": 390, "height": 800}); errs = []
        pg.on("pageerror", lambda e: errs.append(str(e)))
        pg.goto("file://" + f)
        check(pg.is_hidden("#pw") and pg.is_hidden("#oth"), "nothing picked: no password or name box yet")
        pg.click("text=Fish Seven")
        check(pg.is_visible("#pw") and pg.eval_on_selector("#pass", "e => e.required && document.activeElement === e"), "secured network: password shown, required, focused")
        check(pg.inner_text("#pwn") == "Fish Seven", "password label names the network")
        pg.screenshot(path=os.path.join(d, "picker.png")); print("screenshot:", os.path.join(d, "picker.png"))
        pg.click("text=Cafe")
        check(pg.is_hidden("#pw"), "open network: no password box")
        pg.click("text=Other network")
        check(pg.is_visible("#oth") and pg.eval_on_selector("[name=ssid_o]", "e => document.activeElement === e"), "Other: name box shown and focused")
        pg.click("text=Fish Seven"); pg.fill("#pass", "hunter22")
        body = pg.evaluate("() => new URLSearchParams(new FormData(document.getElementById('wf'))).toString()")
        check("ssid=Fish+Seven" in body and "pass=hunter22" in body, "form posts " + body)
        check(not errs, f"page errors {errs}")
        br.close()
else:
    print("(browser part skipped: no Playwright or Chrome)")
print("setup picker: all checks passed" if not fails else f"{fails} check(s) FAILED")
sys.exit(1 if fails else 0)
