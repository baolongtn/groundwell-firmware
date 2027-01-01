# Hub: factory provisioning and a customer's first setup

Hub firmware 0.15.1 or later. Two parts: what happens once per hub before it ships, and what the customer does: **open the box, plug in, scan**.

## At the factory (once per hub)

1. **Make the hubs in the cloud.** app.groundwellgrows.com, Admin > Accounts > Make hubs: a count and a start serial (`GW-0001`). It downloads a CSV with each hub's serial, hub ID, secret and claim code. **That file holds the only copy of the secrets.** Keep it private and delete it once every hub in it is provisioned.
2. **Print the stickers.** In the cloud repo: `node tools/labels.mjs groundwell-hubs-YYYY-MM-DD.csv`, then print the labels page. Each label has one QR code, which joins a phone to the hub's setup hotspot (a standard Wi-Fi QR; the iPhone and Android cameras both read it), the serial, and in plain text the hotspot's name and password and the claim code for the app. The hotspot password is worked out from the secret, and the hub works out the same one; the secret itself is never on a label.
3. **Flash the hub** over USB: `GroundwellHub.ino.merged.bin` at address 0 with Espressif's web flasher (Chrome), or the Arduino IDE. Close the flasher afterwards. Flash first, provision second: a merged.bin flash erases everything the hub has saved, its identity included.
4. **Provision it:** `python tools/provision_hub.py --csv groundwell-hubs-YYYY-MM-DD.csv --next` (or `--serial GW-0001`). It writes the hub ID, the secret and the claim code into the hub's flash, restarts it and checks the hub's answer. `PASS GW-0001` means done, and it prints the hotspot password to compare with the sticker. The run is logged to `provision_log.csv` (no secrets in it).
5. **Stick the label** with the same serial on the hub and the box.

A provisioned hub keeps its identity through settings changes and firmware updates. `PROVISION CLEAR` over USB removes it.

## The customer's first setup

1. **Plug the hub in.** It opens its setup hotspot, `groundwell-GW-0001`.
2. **Scan the sticker's QR with the phone's camera** and tap Join. No password to type. The setup page opens by itself (the phone's "sign in to network" page). If it doesn't: stay connected when the phone says "no internet" and open `http://192.168.4.1/setup`.
3. **Pick the home Wi-Fi and enter its password.** The hub tries it straight away, with its hotspot still up, and the page says "Connected" or why not (password refused, network not found or 5 GHz only, router refused). Fix it and try again on the spot. The phone may drop off the hotspot for a few seconds while the hub moves it to the home network's channel; it rejoins by itself.
4. **Tap Finish setup.** The hotspot closes, the phone goes back to its own Wi-Fi, and the page opens the app with the hub's code already filled in. Sign in or make an account; the hub joins the customer's garden.
   - If that page closed first (an iPhone closes the "sign in to network" page when the hotspot goes away), open app.groundwellgrows.com on the home Wi-Fi: it shows "Found GW-0001 on your Wi-Fi. Add it?" This works for an hour after setup, while the hub is unclaimed, and only if the phone reaches the internet over IPv4 like the hub. Otherwise, enter the code printed on the sticker.
5. **Sensors.** A kit's sensors were paired with its hub at the factory (`provision_hub.py --pair`), so they just need their coin cells: their readings go to the app within a few minutes. To add a sensor later, see "Pairing a sensor" below.

**The hub's light (hub 0.21.0)** is dark in normal running. It shows only when there is something to know. It is the XIAO's yellow LED, and on the hub's own board (rev 0.5) also a green one at the top of the case.

| Light | Means |
|---|---|
| Slow blink, 1 s on and 1 s off | Your turn: the setup hotspot is open |
| Fast blink | Busy, wait: joining the Wi-Fi, or installing an update on the hub or a sensor |
| Double blink every 2 s | Listening for a new sensor ("Add a sensor" is open) |
| Three quick blinks | It worked: on the Wi-Fi, or a sensor linked |
| One long blink every 10 s | No Wi-Fi or internet for 10 minutes |

The hub's button (BOOT on the XIAO, or the case button on the EVT1 board) does three things by how long it is held, and acts when it is let go (hub 0.15.6):

| Press | Light | Does |
|---|---|---|
| Double click | one long glow | "It's me" (hub 0.23.0): the app shows this hub. |
| Click | none | Restarts the hub, 0.6 s after you let go (it waits to see if a second click comes). |
| Hold 3 s, let go | one blink | Opens the setup hotspot for 15 minutes: the way to change Wi-Fi (new router, moved house). Scan the sticker again. |
| Hold 10 s, let go | two blinks at 10 s, three before it restarts | Factory reset: forgets the Wi-Fi, the hub page's node settings and an unprovisioned hub's cloud settings, then restarts into setup. Keeps the identity on the sticker, the linked sensors and the board's calibration, so the customer just sets it up again from step 2. |

Held over 30 s, the button is taken as stuck and nothing happens. A restart or reset asked for while a firmware update is being written is skipped (BTN_BUSY in the hub's log): press again when it's done. Hubs before 0.15.6 open the hotspot as soon as 3 s pass and ignore clicks.

## Updating a hub that's in use

**Which file goes where.** `GroundwellHub.ino.merged.bin` only ever at `0x0` (it is the bootloader, partition table and app together, and erases the settings). `GroundwellHub.ino.bin` only at `0x10000` (the app alone, settings kept). One row in the web flasher, never both. A merged.bin written at `0x10000` boot-loops the hub, and because it runs past the end of the 4 MB flash it can wrap round and wipe the bootloader too (2026-12-16): after that only a merged.bin at `0x0` brings the hub back. The web flasher's "Failed to leave compressed flash mode" at 100% is harmless: press reset.

Don't flash `merged.bin` onto a hub that's set up: it starts at address 0 and covers the settings area (0x9000 to 0xE000), so it erases the Wi-Fi network, the node link key, sensor names and calibration, and a provisioned hub's identity. Instead:
- **From the cloud dashboard** (Admin > Hub and updates > Install), once the hub uploads. Signed releases only.
- **On the hub's `/update` page** with `GroundwellHub.ino.bin`. It needs an update password (setup page, More settings).
- After a `merged.bin` flash, set the hub up again, and provision it again if it had an identity (same CSV row, `--force`).

## Pairing a sensor (hub 0.15.6, node 0.14.2)

A sensor belongs to one hub, the one whose key it holds. Every hub in range hears every sensor, but a provisioned hub only sends the app the sensors paired with it.

- **A sensor pairs only when all of these hold:** it holds no key (new, or factory reset); it is in its 10-minute window after power-up or a click of its button; the hub's pairing is open; and it is next to the hub (signal -65 dBm or stronger, about an arm's length). So with several hubs nearby, the one you opened pairing on, and stand next to, gets it.
- **Opening pairing:** in the app, Settings > Add a sensor (open for up to 10 minutes, reaches the hub at its next upload, within about 2 minutes; a hub with nothing to upload never hears it, so use `PAIR` there). At the factory or the bench: serial `PAIR [seconds]` (default 600, up to 900), `PAIR STOP` to close. A hub that isn't provisioned keeps pairing open all the time.
- **Other hubs leave it alone (hub 0.18.0).** A hub connects to a node that isn't its own only to pair it, to take it over after Move on the admin site, or when asked to check it. It shows such a node as nearby and keeps no readings from it.
- **A paired sensor stays paired** through restarts, battery changes and updates. No other hub can write its key or update it. To pair it with a different hub: hold its button 10 s (factory reset: it forgets its hub, keeps its calibration), then Add a sensor on the new hub. Or move it on the admin site (below), which needs no button.
- **Hub status lines:** "not linked: Add a sensor in the app to pair it", "too far to pair (-78 dBm): bring it next to the hub", "linked to another hub: hold its button 10 s to free it, then Add a sensor".
- **A hub flashed with `merged.bin`** gets a new key, so its old sensors no longer recognise it: hold each one's button 10 s and pair it again.
- Old nodes (before 0.14.2) still take a key from any hub in their window; the hub itself (0.15.6) no longer writes over a node that holds a key, but a hub on older firmware nearby still can. Update nodes to 0.14.2.

## Moving a sensor to another hub (hub 0.15.5)

On the admin site, open the old hub, press **Move…** on the node, pick the new hub and leave "Hand the node over by radio" ticked. The pot's plant, name, settings and history move at once. Then, at the node's next broadcast, the old hub proves its own link and writes a one-time key from the cloud into the node, and the new hub proves that key and writes its own. No button press. Both hubs need 0.15.5 or later, and the old hub must still be within Bluetooth range of the node. The admin page shows the hand-over's progress; if it hasn't finished in 24 hours it expires: hold the node's button 10 s, then Add a sensor on the new hub. Neither hub's own key ever leaves it; the one-time key is erased in the cloud once the new hub reports success.

## What a provisioned hub does differently

| | Provisioned (0.15.0+) | Not provisioned |
|---|---|---|
| Cloud name | its hub ID (`gw-0001`) | `home` if it was uploading before 0.15.0, else `hub-` and the end of its address |
| Cloud login | its own secret | the shared ingest key |
| Cloud URL | fixed to the GROUNDWELL cloud | set on the setup page |
| Nodes sent to the cloud | only the ones linked to it | every node it hears |
| Pairs new sensors | only while pairing is open (app or `PAIR`), close by (0.15.6) | any new sensor close by, any time |
| Setup page | Wi-Fi only (rest under More settings); Finish opens the app with its code | Wi-Fi, cloud URL, key, hub name; Finish opens the hub's own dashboard |
| Hotspot | `groundwell-GW-0001`, password on the sticker (and in its QR) | `groundwell-setup-4B64`, password `groundwell` |

Every hub checks the cloud's certificate against Mozilla's root list (esp32 core 3.3.12 or later; `tlsCheck` in /diag says so). An older core still builds, without the check, and warns at compile time.

A groundwell hub board reads its own sensors like a node (hub 0.15.4): moisture, soil EC and temperature, air and light. A hub that was never set up finds the board by itself and turns them on; on a hub that was, tick "This hub's own sensors" under More settings. Leave the breadboard options off on the board: they drive pins that the board wires to its soil circuit. Hub 0.19.0 runs cooler, so set its air correction again after that update. Its air sensor reads warm, because the ESP32 next to it is always on: put a thermometer beside the hub for 30 minutes and enter how many °F warmer the hub reads under More settings (or `CAL AIRT <thermometer °C>` over USB). Humidity is corrected with it. Its moisture reads raw until calibrated: `CAL AIR` with the stake in air, then `CAL WATER` with it in water up to the soil line, over USB (or `tools/factory_cal.py`). Its readings go to the app as the hub's own pot.

The hub's own page (`http://gw-0001.local/`, with the hub's own ID, from hub 0.17.0; before that `plants.local`) shows every reading: soil EC and temperature on each card, and an "All sensors" list of everything the hub hears, marked "in the app" or "not linked here".

Any hub still shows every node it hears on its own pages. A neighbour's node may not take the last two of the hub's eight places, so a hub can always hear a new node of its own.

## Not done yet

- **Checked on real phones.** The flow is tested against a simulated hub (`tools/setup_page_test.mjs`), the cloud's two-household test and a headless browser, but not yet on an iPhone and an Android phone. Things to watch: does the camera join the hotspot from the QR, does the sign-in page open by itself, does the phone rejoin after the channel move, does Finish land in the app.
- **Hub board light and EC are uncalibrated.** Light reads through the case's light pipe with no scale yet; EC uses the default cell constant.
- **A hub on a mesh with one network name on several channels** may move its hotspot to the channel of a node it then doesn't join; it still connects, after the 30-second test.
