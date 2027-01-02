# groundwell-firmware

Firmware for GROUNDWELL: the XIAO nRF52840 sensor node and the XIAO ESP32-C6 hub. Current version: **node v0.21.3, hub v0.24.1** (the Arduino Nano ESP32 test node builds from the same sketch at the same version). The EVT1 board (rev 0.4: moisture, soil EC and temperature, SHT40, VEML6030) builds from the same node sketch with `GW_BOARD=BOARD_EVT1`; bring-up and calibration of each board: [docs/EVT1.md](docs/EVT1.md). Hubs for customers: factory provisioning and first setup, [docs/HUB_SETUP.md](docs/HUB_SETUP.md). A hub on v0.11.0 or older can't take browser updates: move it to v0.11.1 or later once over USB or with `espota.py` ([SETUP.md section 6](docs/SETUP.md#hub)). Update the hub from anywhere, from the cloud dashboard, or at home on its `/update` page; it updates its nodes over Bluetooth. Releases are signed, and the hub installs only what the GROUNDWELL release key signed ([SETUP.md section 6](docs/SETUP.md#6-update-over-the-air)). The hub can carry its own sensors too, wired like a node ([SETUP.md section 4b](docs/SETUP.md#4b-optional-sensors-on-the-hub)). A health check of the whole chain, nodes to cloud, with a live checklist of each node update and event records from every module, by severity: `http://plants.local/diag`.

**The private link (node 0.21.0, hub 0.24.0), a trial, off by default.** Readings over the product's own encrypted 802.15.4 link, with Bluetooth kept for pairing, settings, updates and as the way back: [docs/PRIVATE_LINK.md](docs/PRIVATE_LINK.md). The hub now also counts the readings each node lost.

**"It's me": double click the button (node 0.20.0, hub 0.23.0).** Double click a sensor's button (or the hub's) and it glows once; the app opens that plant (or the hub) and can send a notification. The app's "Which sensor is this?" makes the hub listen, so the answer comes in seconds. A single click still restarts, 0.6 s after it is let go. Holds are unchanged.

**A status light, and the EVT1 oscillator really off (node 0.19.0, hub 0.21.0).** The light is dark in normal running and shows during setup, pairing, updates and a long outage: [hub](docs/HUB_SETUP.md), [node](docs/EVT1.md#behaviours-worth-knowing). D10 on EVT1 boards rested low, which powered the unused 24 MHz oscillator (about 6 mA by design); it now rests high.

**The hub runs cooler (hub 0.19.0).** Its Bluetooth receiver rests between readings: it listens when one of its nodes is due, while pairing is open, for 5 minutes after a start, while a node is missing, and looks round for 70 s every 10 minutes. In a simulated day with one node that is about 5% of the time, not 25%. It reports the chip's temperature on its page (Details) and to the admin site.

**Hubs keep to their own nodes, and nodes spend less radio (node 0.17.0, hub 0.18.0).** A hub never connects to a node that isn't its own, unless you pair it, move it or ask for a check. A linked node takes a connection in one burst every 10 minutes (and for 10 minutes after a restart or after its hub was in), no longer broadcasts nonstop after a restart, and sends 16 copies of a reading, not 24. The hub listens hard at the moment a reading is due. By calculation that is about half the radio charge per reading; measure it with the PPK2. The hub's page at `http://gw-0001.local` is new: Health, Sensors, Nodes, Log, Details, Settings. Try it without a hub: `python3 tools/hub_page_demo.py`.

**Names, live readings and signs of life (node 0.16.0, hub 0.17.0).** A hub with an identity answers at its own name, `http://gw-0001.local`, and shows as `gw-0001` in the router's list. It uploads every 2 minutes without skipping, sends each reading within seconds while its page is open on the admin site, and takes Blink, Check nodes and Restart from there. An EVT1 node blinks green: 1 it started, 3 its hub linked it, 6 it started on new firmware. Arduino IDE network uploads and the breadboard sensors wired to a hub are gone, to make room (`HUB_BREADBOARD=1` brings the sensors back).

**One release serves both boards (hub 0.22.0).** `node-fw.bin` is the EVT1 node, `node-fw-dvt1.bin` the DVT1 node: the same sketch and version, built twice. Hubs update each node over Bluetooth with the build for its board. The DVT1 build has not run on a board yet. Breadboard nodes still build, and are flashed over USB or from a phone.

**Settings without a flash (node 0.15.0, hub 0.16.0).** Every tunable value of the node and the hub (intervals, radio power and bursts, what each reading and upload carries, filters, sensor timing, soil constants, calibration values) is in a table with fixed ids and hard limits, and changes from the admin site (Hub page > Settings) or `CFG` over USB. The hub applies its own at the next upload and writes each node's at the node's next broadcast. Changes that touch the radio or the cloud link run on trial and roll back by themselves if the device can't be reached; factory reset restores every default; calibration is never touched by "defaults". The list of settings, with limits, is `tools/settings_catalog.json`, made by `tools/settings_catalog.py` from the firmware tables: copy it to groundwell-cloud `src/` whenever a table changes (the build fails if it is stale).

The cloud (Cloudflare Worker + D1, dashboard, health engine) lives in [groundwell-cloud](https://github.com/baolongtn/groundwell-cloud).

| Folder | What it is |
|---|---|
| `node/GroundwellNode` | Arduino sketch for the XIAO nRF52840: capacitive soil probe, air, light and UV, broadcast as BTHome v2 |
| `hub/GroundwellHub` | Arduino sketch for the XIAO ESP32-C6: hears the nodes, reads its own sensors if wired (`local_sensors.h`, the node's code), serves the live dashboard and health checks, uploads to the cloud |
| `tools` | `factory_cal.py` (factory calibration fixture, nodes and the hub's own probe), `fake_node_pty.py` (fake node and hub for testing the fixture), `make_node_fw_h.py` (bundles the node firmware into the hub, and gzips the hub's pages with `make_pages_gz.py`), `check_shared_code.py` (the hub's copy of the node's sensor code must match), and host tests: hub packet handling, hub web update check, node update protocol against a simulated bootloader, link-key HMAC, packets, photoresistor, sensor math |
| `legacy/wired-prototype` | The original wired ESP32-C6 sketches and the light-sensor test sketch |
| `docs/SETUP.md` | Full setup guide: wiring, flashing, factory calibration, cloud, dashboards, verification |

## Quick start

**Node:** Arduino IDE, board package "Seeed nRF52 Boards" (not mbed), board "Seeed XIAO nRF52840", library "DHT sensor library" by Adafruit. Open `node/GroundwellNode` and upload. Then run factory calibration: `cd tools && python factory_cal.py --operator BN`.

**Test node on an Arduino Nano ESP32:** the same sketch builds for it (board package "esp32" 3.x, board "Arduino Nano ESP32"). It sends the same packet but is broadcast only, so the hub never links or updates it. It has its own pin map; see `docs/SETUP.md` section 2c.

**Hub:** board package "esp32" **3.x** (not 4.0), board "XIAO_ESP32C6", partition scheme **Huge APP** (only for the IDE's size check; the sketch brings its own two-slot table), library "DHT sensor library" by Adafruit. Optionally copy `hub/GroundwellHub/secrets.example.h` to `secrets.h` and fill it in; without it the hub opens a setup hotspot. Upload, then set an update password at `http://plants.local/setup`, and tick any sensors wired to the hub there.

**Without Arduino IDE:** every push builds both boards on GitHub (Actions > latest run > Artifacts): `.uf2` for the node, `.merged.bin` for the hub's web flasher, and the files for over-the-air updates.

Details in [`docs/SETUP.md`](docs/SETUP.md), sections 1, 2, 2b, 4 and 6.

## Secrets

`secrets.h` is git-ignored and optional. It only fills in an empty hub (or one whose `secrets.h` changed); day to day, settings live in the hub and change on `/setup`. Keep `INGEST_KEY.txt` outside the repo.
