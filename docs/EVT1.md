# EVT1 board: flash, bring up and calibrate

For the GROUNDWELL EVT1 board, rev 0.4 (XIAO nRF52840 Plus, CR2032, SHT40, VEML6030, moisture electrode, soil EC pads, soil NTC, button). Node firmware v0.14.0 or later, built with `GW_BOARD=BOARD_EVT1`. Every limit below is **provisional** until the first boards give real spreads; tighten them from `evt1_log.csv` and say so here.

Status when this was written (2026-12-06): firmware and the station script pass their host tests and compile in CI, but nothing has run on a real EVT1 board yet. Rev 0.4 is not ordered.

## The easy way: the calibrate site

**calibrate.groundwellgrows.com** (Chrome or Edge on a computer, admins only) does everything below over USB with no Python: flash, self-test, calibrate, a hub's serial and sticker, and pairing a kit. It sends the same commands and uses the same limits as `tools/evt1_station.py`, `factory_cal.py` and `provision_hub.py`, and keeps the record in the cloud instead of CSV files. Its code is in groundwell-cloud (`public/calibrate`, `src/bench.js`). **Change a limit or a reply line here and change it there too** (`public/calibrate/rules.js`). The Python tools stay as the fallback. It has not been tried on a real board yet (2026-12-31).

It flashes a hub from the release's `GroundwellHub.ino.bin` plus `hub-boot.bin` (`tools/hub_boot.py`), and leaves the settings area alone unless you tick "Start clean".

## What you need

| Item | For |
|---|---|
| USB cable, a computer with Python 3 and `pip install pyserial` | everything (close Arduino Serial Monitor first) |
| `GroundwellNode-evt1.uf2` from the release or CI artifact | flashing |
| Two beakers of deionized water, a clean towel | moisture |
| Conductivity standard: 1413 uS/cm. Low-end check (84): mix 20 g of the 1413 with 330 g of deionized water, the same day, and let both reach room temperature. A scale that reads to 1 g is enough. Dilute the 1413, not the 12,880: that one needs about 1 g in 165 g, where a small weighing error is a big one (12,880 itself is only for `--ec-full` sample checks) | EC |
| Reference lux meter, steady lamp, dark box | light |
| Reference thermometer (0.1 C), still-air spot, small water bath, reference hygrometer or saturated-salt jars (33% MgCl2, 75% NaCl) | temperature, humidity |
| Optional: Nordic PPK2 on JP1 | sleep current (once, on the first board) |

## First power-up rules (read before the cable goes in)

1. **Check for shorts first.** With nothing plugged in, meter 3V3 to GND and the USB 5 V to GND at the test points. No near-zero reading.
2. **USB only, no coin cell, for the first power-up and for every flash.** On the XIAO nRF52840 the BAT pads are charged from USB. If BT1 reaches the XIAO's BAT pads, a CR2032 plugged in with USB attached gets charged, which a primary cell must never be. Confirm in the KiCad schematic how BT1 is wired (BAT pad, or 3V3 behind Q1/D1/D2) before the first cell goes in. Until that is confirmed: cell in only with USB unplugged.
3. Expect `supply` to read 3.0 to 3.4 V on USB and 2.0 to 3.2 V on a coin cell.
4. A first-board `electrode` FAIL is more likely a wrong provisional limit than a bad board: read the count, check it is stable, then widen or fix.

## Hub boards (XIAO ESP32-C6 on the same PCB)

Flash the hub build (not the node build); for a hub going to a customer, provision it too ([HUB_SETUP.md](HUB_SETUP.md)). Blank board over USB: `GroundwellHub.ino.merged.bin` at address 0 with Espressif's web flasher in Chrome. **That file erases the hub's saved settings every time** (Wi-Fi, node link key, identity), whatever the erase box says: a hub that is already set up takes `GroundwellHub.ino.bin` on its `/update` page, or an update from the cloud dashboard ([HUB_SETUP.md](HUB_SETUP.md#updating-a-hub-thats-in-use)). Then join its hotspot to set Wi-Fi.
- The hub's SHT40 (0x44, D4/D5) is read automatically. The VEML6030 is ignored: the hub has no driver for it.
- SW1 (D9) works like the XIAO's BOOT button (hub 0.15.6): click to restart, hold 3 s for the setup hotspot, hold 10 s for a factory reset. See [HUB_SETUP.md](HUB_SETUP.md#the-customers-first-setup).
- The soil queue and upload need no extra setup; the current cloud ignores the new `soil` array until the feed-level cloud change lands.

## Per-board process

1. **Look.** Solder jumper JP2 (24 MHz oscillator option) open, stake clean, no flux residue on the EC pads. Fit the CR2032 last.
2. **Flash over USB.** Double-tap reset, drop the UF2 on the XIAO drive. The first line on the serial port should say `fw=` and the version, ending in `-evt1`. (From release `h0.16.0-n0.15.1-evt1` on, a paired board gets later versions from its hub over Bluetooth, coin cell in. The hub refuses to put a build for another board on it.)
3. **Run the station:** `python tools/evt1_station.py --operator YOU`. It walks the stages below and appends one row per stage to `evt1_log.csv`. A single stage can be rerun by name (`evt1_station.py ec`).
4. **Label** the board with its MAC and the date once every stage says PASS and the final line reads `calibration mask` with bits 07 or more set.
5. **Radio check.** Put the board next to a hub for 5 minutes (a provisioned hub pairs it only after `PAIR` on its serial port, or Add a sensor in the app; then click the board's button): the dashboard shows the node, moisture, EC, soil temperature, air, humidity and lux, and the diag line shows `brd=evt1`. Until `CAL EC` has run, node 0.14.1 and later flag EC as not calibrated (top bit of the value) and the Environment tab shows the feed level as "needs calibration".

### Stages

| Stage | What it does | PASS means |
|---|---|---|
| `selftest` | Supply, SHT40, air read, VEML6030, light, electrode in air, EC pads open and not shorted, NTC, button. In air, stake dry. | every check PASS (a WARN is allowed, read it) |
| `moist` | The existing air/water calibration (`factory_cal.py`): `CAL AIR`, `CAL WATER`, verify in water at 95% or more and in air at 5% or less. EVT1 limits: air count 1800 to 4000, water 200 to 3200, span 400 or more. | stored and verified |
| `ec` | `CAL EC 1413` in the 1413 standard (stores the cell constant K), then read it back within 3%, then check the low end in the 84 mix within 20%, all with 2% per C compensation. If only 84 fails, the calibration is saved: make a fresh mix, rinse twice and run `ec` again before blaming the board. `evt1_station.py ec --ec-full` also verifies at 12,880 uS/cm (12%): run it on a few boards before units ship, not on every board. Stake in to the soil line (the seal band), 2 cm from the beaker walls, no bubbles. Rinse in deionized water and blot first, and between standards. | cell constant stored, 1413 within 3%, 84 within 20% (`--ec-full`: 12,880 within 12% too) |
| `light` | `CAL LUX <ref>` with the board in its case under a steady lamp beside the reference meter (stores a 1-point scale, allowed 0.2 to 8), then verify at a second level 5 to 20 times away (within 10%) and in the dark box (under 1 lx). | scale stored, linearity and dark OK |
| `temp` | Air and soil temperature against references after 30 idle minutes: within 0.5 C leave alone; up to 1.5 C air or 2.0 C soil stores an offset (`CAL AIRT`, `CAL SOILT`); beyond that the unit fails. Humidity within 3 %RH of the reference. | within limits |

## Calibration policy: what is per unit and why

| Channel | Per-unit step | Why |
|---|---|---|
| Soil moisture | Air and water two-point (`CAL AIR`, `CAL WATER`) | Electrode and peak-detector spread is large |
| Soil EC | Cell constant K at 1413 uS/cm (`CAL EC 1413`), plus a low-end check at 84 mixed from the same bottle; 12,880 is a sample check (`--ec-full`) | Pad geometry and plating set K, and one point measures it. The 84 is a second dip in a much weaker solution, near real soil, so it catches a bubble on the pads, leakage and a linearity error. It can't catch a bad bottle of 1413: both come from it; decide per-unit versus one lot constant after the first 10 boards show the spread |
| Light | 1-point scale through the real case (`CAL LUX`) | The light pipe transmission dominates the error; the part itself is about 10% |
| Air temperature | Verify; offset only if 0.5 to 1.5 C off | SHT40 is factory calibrated |
| Soil temperature | Verify; offset only if 0.5 to 2.0 C off | NTC 10k B3380 tolerance plus self-heating |
| Humidity | Verify only; a miss fails the unit | SHT40 is factory calibrated; a miss means flux, contamination or a damaged part, which a per-unit offset would hide |

Commands on the node (serial, 115200): `SELFTEST`, `READ [n]` (raw and calibrated values; `ec_asym` is how far the two EC drive directions disagree, about 1% on a good board, and over a few percent means the sense node isn't settling or a pad is fouled), `CAL SHOW`, `CAL AIR`, `CAL WATER`, `CAL EC <uS/cm>`, `CAL LUX <lux>`, `CAL AIRT <C>`, `CAL SOILT <C>`, each of those with `CLEAR`, and `CAL CLEAR ALL`. The calibration mask (CAL SHOW, SELFTEST result, `cm=` in the diag line): bit 1 moisture, 2 EC, 4 light, 8 air offset, 16 soil offset.

## Behaviours worth knowing

- One reading per sensor per wake. Soil EC and soil temperature are sent on every reading, not alternately.
- **Its radio (node 0.17.0):** linked, it takes a connection in one burst every 10 minutes, and in every burst for 10 minutes after a restart. Click SW1 when you don't want to wait.
- **The light (node 0.19.0), green, dark in normal running:** 1 blink, it started. One long glow, a double click: "it's me" (node 0.20.0). Double flash every 2 s, it waits for a hub (only without a link, for 10 minutes after a restart). 3 blinks, its hub linked it. 6 blinks, it started on new firmware. One flash every 5 s, fast readings. During a Bluetooth update it shows nothing for 2 to 3 minutes: leave the button alone.
- The button is polled every 250 ms rather than interrupt driven (the core's GPIO interrupt costs about 11 uA asleep). The pin's SENSE latch catches a click shorter than the poll. Node 0.20.0: a double click is "it's me", one long green glow, and the app opens that plant (hub 0.23.0); the poll runs every 20 ms while a click waits for its partner. Node 0.14.2: click restarts (like SW2; from node 0.17.2 and hub 0.19.2 the computer's serial port comes back by itself too. A double click does not open the bootloader: that stays on the XIAO's own button); hold 3 s (one blink) and let go for 5 minutes of fast readings; hold 10 s (two blinks) and let go for a factory reset, which forgets the hub link and keeps every calibration (three blinks, then a restart that opens the 10-minute link window). Held over 30 s: stuck, nothing happens. Bring-up check: click once with USB serial open and look for `Button: restarting` and the boot banner.
- Light is skipped below 2.55 V supply (the VEML6030 needs 2.5 V). Expect light to drop out first as the coin cell ages.
- D10 is the oscillator enable. **Low powers the 24 MHz oscillator** (Q1 is a P-FET), about 6 mA by the design figure, so it is held high. Firmware before node 0.19.0 and hub 0.21.0 held it low and ran the oscillator all the time: measure a board at JP1 before and after the update. DHT support is compiled out on EVT1.
- Moisture count is supply dependent; `MOIST_VDD_SLOPE` is 0 until measured.

## Open items (do on the first boards)

1. PPK2 sleep current at JP1 (target about 5 uA sleeping, 2.8 to 4 years at one reading per 30 min).
2. Supply sweep 2.0 to 3.3 V of the electrode count in air and in water, then set `MOIST_VDD_SLOPE`.
3. Electrode versus EC cross-sensitivity at 0.5, 2 and 5.3 MHz (see the feed-level notes).
4. EC K spread across boards, then pick per-unit or lot constant. Tighten every limit from `evt1_log.csv`.
5. Light calibration with the real production case, not the bench pipe.
6. Oscillator-mode firmware (JP2 fitted) is not written.
7. Hub and cloud for a 30-minute cadence: `NODE_INTERVAL_MS`, `STALE_MS` and offline logic assume 60 s; per-node interval handling is needed before EVT1 nodes run at their real rate.

## Cloud changes (later)

Rebase cloud PR #1 (feed level) onto current main; flag EC as needs-calibration when the cell constant is still the default (diag carries `ecc` and `cm`); upload the calibration mask from the hub; low-battery threshold near 2.6 V with light dropping out near 2.65 V; light and DLI handling at 30-minute sampling; per-node interval and offline handling.
