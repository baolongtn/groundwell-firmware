# Hub: factory provisioning and a customer's first setup

Hub firmware 0.15.0 or later. Two parts: what happens once per hub before it ships, and what the customer does.

## At the factory (once per hub)

1. **Make the hubs in the cloud.** app.groundwellgrows.com, Admin > Accounts > Make hubs: a count and a start serial (`GW-0001`). It downloads a CSV with each hub's serial, hub ID, secret and claim code. **That file holds the only copy of the secrets.** Keep it private and delete it once every hub in it is provisioned.
2. **Print the stickers.** In the cloud repo: `node tools/labels.mjs groundwell-hubs-YYYY-MM-DD.csv`, then print the labels page. Each label has the serial, a QR code to the claim page, the claim code, and the hub's Wi-Fi hotspot name and password (worked out from the secret; the hub works out the same one). The secret itself is never on a label.
3. **Flash the hub** over USB: `GroundwellHub.ino.merged.bin` at address 0 with Espressif's web flasher (Chrome), or the Arduino IDE. Close the flasher afterwards.
4. **Provision it:** `python tools/provision_hub.py --csv groundwell-hubs-YYYY-MM-DD.csv --next` (or `--serial GW-0001`). It writes the hub ID and secret into the hub's flash, restarts it and checks the hub's answer. `PASS GW-0001` means done, and it prints the hotspot password to compare with the sticker. The run is logged to `provision_log.csv` (no secrets in it).
5. **Stick the label** with the same serial on the hub and the box.

A provisioned hub keeps its identity through settings changes and firmware updates. `PROVISION CLEAR` over USB removes it.

## The customer's first setup

1. **Plug the hub in.** It opens a Wi-Fi hotspot named after the serial on its sticker, `groundwell-GW-0001`, with the password printed on the sticker.
2. **Join it on a phone.** The setup page opens by itself. If it doesn't: turn mobile data off, stay connected when the phone says "no internet", and open `http://192.168.4.1/setup`.
3. **Pick the home Wi-Fi and enter its password.** It must be a 2.4 GHz network. Save. The hub restarts and joins it; the hotspot closes.
   - If the hub can't join (wrong password, a 5 GHz-only network, out of range), its hotspot comes back: after 3 refused passwords, or within 3 minutes. Join it again; the setup page says in words what went wrong.
4. **Claim the hub.** Back on the home Wi-Fi, scan the sticker's QR code (or open app.groundwellgrows.com and enter the code on the sticker). Sign in or make an account; the hub joins the customer's garden.
5. **Power up each sensor next to the hub.** In the 10 minutes after it powers up, a node links to the hub by itself. From then on its readings go to the app. A node that was powered up earlier: press its reset button near the hub.

To change Wi-Fi later (new router, moved house): hold the hub's button (BOOT on the XIAO, or the case button on the EVT1 board) for 3 seconds. The hotspot opens for 15 minutes.

## What a provisioned hub does differently

| | Provisioned (0.15.0+) | Not provisioned |
|---|---|---|
| Cloud name | its hub ID (`gw-0001`) | `home` if it was uploading before 0.15.0, else `hub-` and the end of its address |
| Cloud login | its own secret | the shared ingest key |
| Cloud URL | fixed to the GROUNDWELL cloud | set on the setup page |
| Nodes sent to the cloud | only the ones linked to it | every node it hears |
| Setup page | Wi-Fi only (rest under More settings) | Wi-Fi, cloud URL, key, hub name |
| Hotspot | `groundwell-GW-0001`, password on the sticker | `groundwell-setup-4B64`, password `groundwell` |

Every hub checks the cloud's certificate against Mozilla's root list (esp32 core 3.3.12 or later; `tlsCheck` in /diag says so). An older core still builds, without the check, and warns at compile time.

On a groundwell hub board, tick only "Read the board's air sensor" under More settings to have the hub report the room's temperature and humidity. The breadboard options drive pins that the board wires to its soil circuit.

Any hub still shows every node it hears on its own pages. A neighbour's node may not take the last two of the hub's eight places, so a hub can always hear a new node of its own.

## Not done yet

- **The app doesn't show the hub board's own air reading yet.** The hub uploads it (as its own node, with no probe), and it shows on the hub's pages; the app shows air per pot.
- **None of this has run on a provisioned hub yet.** First check on hardware: provision one hub, set it up from a phone, claim it, link a node, and confirm `tlsCheck: true` with uploads still answered 200.
