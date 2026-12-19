#!/usr/bin/env python3
"""
GROUNDWELL hub provisioning (hub firmware 0.15.0+). One hub at a time, over USB, after flashing.

Gives the hub its own identity from the cloud: Admin > Accounts > Make hubs downloads a CSV
(serial, hub, secret, claim_code, claim_url). This writes one row's hub ID and secret into the hub's flash,
and the claim code (so the hub's setup page can hand the customer straight to the app), restarts it, and checks the answer. The secret never leaves this computer except into the hub; the log keeps the
serial and the secret's fingerprint only. Stickers come from the same CSV (node tools/labels.mjs in the cloud repo).

Setup (once):   pip install pyserial
Run:            python provision_hub.py --csv groundwell-hubs-2026-12-15.csv --serial GW-0001
                python provision_hub.py --csv groundwell-hubs-2026-12-15.csv --next      the first row not in the log yet
Close Arduino's Serial Monitor and the web flasher first: only one program can hold the port.

Kit pairing (hub 0.15.6+, node 0.14.2+): --pair N pairs the kit's N sensors with the hub at the factory, so the kit
arrives paired. After provisioning, the hub opens pairing; power each of the kit's sensors up next to the hub (cell in,
or click its button). It waits until N new sensors are on the hub's list (IDENT mine=), closes pairing, and writes
one row to pair_log.csv with their addresses. --nodes MAC,MAC waits for those exact sensors instead. On a hub that
is already provisioned, --pair skips provisioning and only pairs.
                python provision_hub.py --csv hubs.csv --next --pair 2            a Balcony kit: hub + 2 sensors

After it says PASS, power the hub, join its hotspot "groundwell-GW-0001" with the password on its sticker (also printed
here and by labels.mjs), and the setup page asks only for Wi-Fi.
"""
import argparse
import csv
import datetime as dt
import hashlib
import hmac
import os
import re
import sys
import time

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import factory_cal as fc   # noqa: E402  (the serial helper)

LOG_FIELDS = ["time_utc", "operator", "serial", "hub", "secret_sha", "mac", "fw", "result", "reason"]
PAIR_FIELDS = ["time_utc", "operator", "serial", "hub", "nodes", "result", "reason"]
MAC_RE = re.compile(r"^[0-9A-F]{2}(:[0-9A-F]{2}){5}$")
HUB_RE = re.compile(r"^[A-Za-z0-9_.-]{1,32}$")
SECRET_RE = re.compile(r"^[A-Za-z0-9_-]{20,100}$")


# ---- pure parts (tested by provision_hub_test.py) --------------------------------------------------------
def fingerprint(secret):
    """What the hub prints as secret_sha: the first 8 bytes of SHA-256, in hex."""
    return hashlib.sha256(secret.encode()).hexdigest()[:16]


def hotspot_password(secret):
    """The provisioned hub's hotspot password (hotspotPass() in the hub sketch, tools/labels.mjs in the cloud)."""
    h = hmac.new(secret.encode(), b"groundwell-hotspot", hashlib.sha256).digest()
    return "".join("0123456789ABCDEFGHJKMNPQRSTVWXYZ"[b & 31] for b in h[:10])


def clean_claim(code):
    """'K7M2Q-9XH4T' -> 'K7M2Q9XH4T' (as the hub and the cloud clean it), or '' if it isn't a claim code."""
    c = re.sub(r"[^A-Z0-9]", "", (code or "").upper()).replace("O", "0").replace("I", "1").replace("L", "1")
    return c if re.fullmatch(r"[0-9A-HJKMNP-TV-Z]{10}", c) else ""


def load_rows(path):
    with open(path, newline="") as f:
        rows = list(csv.DictReader(f))
    for r in rows:
        if not HUB_RE.match(r.get("hub", "")) or not SECRET_RE.match(r.get("secret", "")):
            raise ValueError(f"{path}: row {r.get('serial') or r.get('hub')!r} has no valid hub and secret")
    return rows


def pick_row(rows, serial=None, done=()):
    """The row for --serial (case-insensitive, by serial or hub ID), or with serial None the first not in done."""
    if serial:
        s = serial.strip().lower()
        for r in rows:
            if s in (r.get("serial", "").lower(), r["hub"].lower()):
                return r
        return None
    for r in rows:
        if r["hub"].lower() not in done:
            return r
    return None


def done_hubs(log_path):
    """Hub IDs that already passed, from the log."""
    if not os.path.exists(log_path):
        return set()
    with open(log_path, newline="") as f:
        return {r["hub"].lower() for r in csv.DictReader(f) if r.get("result") == "PASS"}


def parse_ident(line):
    """IDENT reply -> dict (hub, provisioned, secret_sha, ap, fw, mine), or None."""
    if not line or not line.startswith("IDENT "):
        return None
    d = dict(re.findall(r"\b([a-z_]+)=(\S+)", line))
    d["provisioned"] = d.get("provisioned") == "1"
    return d


def check_ident(d, row):
    """'' if the hub now holds this row's identity, else the reason."""
    if d is None:
        return "no_ident_reply"
    if not d["provisioned"]:
        return "not_provisioned"
    if d.get("hub", "").lower() != row["hub"].lower():
        return "wrong_hub"
    if d.get("secret_sha") != fingerprint(row["secret"]):
        return "wrong_secret"
    if d.get("appw") != hotspot_password(row["secret"]):
        return "wrong_hotspot_password"
    if clean_claim(row.get("claim_code")) and d.get("claim") != "1":
        return "claim_code_not_stored"
    return ""


def parse_mine(v):
    """IDENT mine= value -> list of node addresses ('-' none yet, 'all' an unprovisioned hub: None)."""
    if v == "all":
        return None
    return [m for m in (v or "").upper().split(",") if MAC_RE.match(m)]


def parse_nodes(text):
    """--nodes 'aa:bb:..,..' -> list of upper-case addresses; ValueError on anything else."""
    out = [m.strip().upper() for m in (text or "").split(",") if m.strip()]
    bad = [m for m in out if not MAC_RE.match(m)]
    if bad:
        raise ValueError(f"not a sensor address: {', '.join(bad)} (like D1:2C:3B:4A:5F:61)")
    return out


def pair_progress(before, now, want_n, want_macs):
    """New sensors on the hub's list since before, and whether pairing is done (want_macs all there, or want_n new)."""
    new = [m for m in now if m not in before]
    if want_macs:
        return new, all(m in now for m in want_macs)
    return new, len(new) >= want_n


# ---- station --------------------------------------------------------------------------------------------
def ident(node):
    return parse_ident(node.command("IDENT", r"^IDENT .* OK$", 6))


def reopen(port, verbose, seconds=20):
    """The hub's USB port goes away while it restarts: wait for it to come back."""
    end = time.time() + seconds
    while time.time() < end:
        try:
            node = fc.Node(port, verbose)
            time.sleep(2.5)                          # let it start before asking
            return node
        except Exception:                            # noqa: BLE001  (port not back yet)
            time.sleep(0.5)
    return None


def pair_log(path, args, row, result, nodes=(), reason=""):
    new = not os.path.exists(path)
    with open(path, "a", newline="") as f:
        w = csv.DictWriter(f, fieldnames=PAIR_FIELDS)
        if new:
            w.writeheader()
        w.writerow({"time_utc": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"), "operator": args.operator,
                    "serial": row.get("serial", ""), "hub": row["hub"], "nodes": " ".join(nodes), "result": result, "reason": reason})
    print(f"PAIR {result}  {row.get('serial') or row['hub']}  {' '.join(nodes)}  {reason}".rstrip())
    return result == "PASS"


def pair_kit(port, args, row, want_macs):
    """Open pairing on the hub and wait for the kit's sensors. True if they all paired."""
    node = fc.Node(port, args.verbose)
    time.sleep(1.5)
    d = ident(node)
    before = parse_mine(d.get("mine")) if d else None
    if before is None:
        node.close()
        return pair_log(args.pair_log, args, row, "FAIL", reason="not_provisioned" if d else "no_ident_reply")
    if want_macs and all(m in before for m in want_macs):
        node.close()
        return pair_log(args.pair_log, args, row, "PASS", want_macs, "already_paired")
    reply = node.command(f"PAIR {args.pair_s}", r"^(PAIR (open|FAIL)|ERR )", 6)
    if not reply or "PAIR open" not in reply:
        node.close()
        return pair_log(args.pair_log, args, row, "FAIL", reason=fc.kv(reply, "reason") or "hub_has_no_pairing (needs hub 0.15.6)")
    want = f"{len(want_macs)} sensor(s) {', '.join(want_macs)}" if want_macs else f"{args.pair} sensor(s)"
    print(f"Pairing open for {args.pair_s} s. Power up {want} right next to the hub now: put the cell in, or click its button.")
    end, new, done = time.time() + args.pair_s, [], False
    while time.time() < end and not done:
        time.sleep(5)
        d = ident(node)
        new, done = pair_progress(before, parse_mine(d.get("mine")) or [] if d else [], args.pair, want_macs)
        print(f"  {len(new)} paired: {' '.join(new) or '-'}")
    node.command("PAIR STOP", r"^PAIR closed", 6)
    node.close()
    return pair_log(args.pair_log, args, row, "PASS" if done else "FAIL", new, "" if done else "timeout")


def log(path, args, row, result, reason="", mac="", fw=""):
    new = not os.path.exists(path)
    with open(path, "a", newline="") as f:
        w = csv.DictWriter(f, fieldnames=LOG_FIELDS)
        if new:
            w.writeheader()
        w.writerow({"time_utc": dt.datetime.now(dt.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ"), "operator": args.operator,
                    "serial": row.get("serial", ""), "hub": row["hub"], "secret_sha": fingerprint(row["secret"]),
                    "mac": mac, "fw": fw, "result": result, "reason": reason})
    print(f"{result}  {row.get('serial') or row['hub']}  {reason}".rstrip())
    return result == "PASS"


def main():
    ap = argparse.ArgumentParser(description="GROUNDWELL hub provisioning")
    ap.add_argument("--csv", required=True, help="the CSV from Admin > Accounts > Make hubs")
    g = ap.add_mutually_exclusive_group(required=True)
    g.add_argument("--serial", help="serial or hub ID of the row to write, e.g. GW-0001")
    g.add_argument("--next", action="store_true", help="the first row that hasn't passed yet (by the log)")
    ap.add_argument("--port")
    ap.add_argument("--force", action="store_true", help="replace an identity the hub already holds")
    ap.add_argument("--operator", default=os.environ.get("USERNAME") or os.environ.get("USER") or "")
    ap.add_argument("--log", default="provision_log.csv")
    ap.add_argument("--pair", type=int, default=0, metavar="N", help="then pair the kit's N sensors with it (hub 0.15.6+)")
    ap.add_argument("--nodes", default="", help="pair these sensors (addresses, comma separated) instead of any N")
    ap.add_argument("--pair-s", type=int, default=600, help="how long pairing stays open (seconds, up to 900)")
    ap.add_argument("--pair-log", default="pair_log.csv")
    ap.add_argument("-v", "--verbose", action="store_true")
    args = ap.parse_args()
    try:
        want_macs = parse_nodes(args.nodes)
    except ValueError as e:
        sys.exit(str(e))
    if want_macs and not args.pair:
        args.pair = len(want_macs)
    if args.pair < 0 or not 30 <= args.pair_s <= 900:
        sys.exit("--pair needs a count of 1 or more, and --pair-s 30 to 900 seconds.")

    rows = load_rows(args.csv)
    row = pick_row(rows, args.serial, done_hubs(args.log) if args.next else ())
    if row is None:
        sys.exit("No such row in the CSV." if args.serial else "Every row in the CSV has passed already.")
    port = args.port or fc.find_port()
    node = fc.Node(port, args.verbose)
    time.sleep(1.5)
    before = ident(node)
    if before is None:
        node.close()
        sys.exit("The hub didn't answer IDENT. Is it running hub firmware 0.15.0 or later?")
    mac, fw = "", before.get("fw", "")
    if before["provisioned"] and not args.force:
        node.close()
        if args.pair and before.get("hub", "").lower() == row["hub"].lower():
            print(f"This hub is already {before['hub']}: pairing only.")
            sys.exit(0 if pair_kit(port, args, row, want_macs) else 1)
        if before.get("hub", "").lower() == row["hub"].lower():
            sys.exit(f"This hub is already {before['hub']}. Nothing to do (use --force to write it again).")
        sys.exit(f"This hub already holds {before['hub']}. Use --force to replace it, and retire that one in the cloud.")
    print(f"Writing {row.get('serial') or row['hub']} into the hub on {port} (firmware {fw}) ...")
    reply = node.command(f"PROVISION {row['hub']} {row['secret']} {clean_claim(row.get('claim_code'))}".rstrip(), r"^PROVISION (OK|FAIL)", 6)
    node.close()
    if not reply or "OK" not in reply:
        return sys.exit(0 if log(args.log, args, row, "FAIL", fc.kv(reply, "reason") or "no_reply", mac, fw) else 1)
    node = reopen(port, args.verbose)
    if node is None:
        return sys.exit(0 if log(args.log, args, row, "FAIL", "port_not_back", mac, fw) else 1)
    after = ident(node)
    node.close()
    why = check_ident(after, row)
    ok = log(args.log, args, row, "FAIL" if why else "PASS", why, mac, (after or {}).get("fw", fw))
    if ok:
        print(f"Sticker: {row.get('serial', '')}  claim code {row.get('claim_code', '')}  "
              f"hub Wi-Fi {after.get('ap')}  password {hotspot_password(row['secret'])}")
        if args.pair:
            ok = pair_kit(port, args, row, want_macs)
    sys.exit(0 if ok else 1)


if __name__ == "__main__":
    main()
