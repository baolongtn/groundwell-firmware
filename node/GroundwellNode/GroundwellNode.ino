/*
  GROUNDWELL sensor node v0.19.0  (capacitive soil probe + air temperature/humidity + light + UV, one board;
                                   on the EVT1 board, soil EC and soil temperature too, no UV)
  Board:  Seeed XIAO nRF52840 (plain or Sense)
          Arduino IDE: Boards Manager URL
            https://files.seeedstudio.com/arduino/package_seeeduino_boards_index.json
          install "Seeed nRF52 Boards" (NOT the "mbed-enabled" one), select "Seeed XIAO nRF52840"
          The Bluefruit BLE library ships with that core.
          Library Manager: install "DHT sensor library" by Adafruit (accept its "Adafruit Unified Sensor" dependency).
          Only if you set LIGHT_SENSOR to LIGHT_I2C: also install "Adafruit VEML7700 Library"
          (accept its "Adafruit BusIO" dependency). The SHT4x, AHT20 and LTR390 need no library.

  Updates over Bluetooth
    From the hub (v0.10): the hub carries this firmware inside its own. Every burst accepts a connection, and
    a hub that proves it holds this node's link key (HMAC-SHA256 over a fresh random challenge) may start an
    update. A node with no key takes one from a hub in the 10 minutes after power-up or a reset ("pairing"; the
    hub only offers one while its pairing window is open, v0.15.6). From v0.14.2 a node that holds a key keeps
    it through resets: only its hub (with proof) or a hand-over can change it, and a factory reset (SW1 held
    10 s, or the serial command UNLINK) frees it.
    From a phone: for DFU_WINDOW_MS (10 min) after power-up or a reset, the node advertises continuously and,
    if it isn't paired, accepts an update without the key: nRF Connect for Mobile > connect to "GW" > DFU >
    GroundwellNode.ino.zip. From v0.14.2 a paired node refuses that (anyone in range could have flashed it):
    free it first (SW1 held 10 s), or flash it over USB.
    Serial command UNLINK forgets the link key.
  v0.12: the rod probe is gone (the capacitive probe is the soil sensor), so the packet is 3 bytes shorter and
  pins D2, D3 and D4 are free.
  v0.13 (battery prep): one reading a minute instead of every 30 s. The XIAO's unused 2 MB QSPI flash chip is
  put to sleep at boot (it idles at about 20 uA otherwise). The DHT11 can be powered from D3 instead of 3V3, so
  its 100 to 150 uA standby current only flows for about 3 s a minute: move its VCC wire to D3. Left on 3V3 it
  works as before. FAST now takes effect within 5 s. New serial command SETTLE shows how long the capacitive
  probe takes to settle after power-up.
  v0.13.1: fixes linking, and every write over Bluetooth that the node accepts. Its reply to an accepted write
  left out the written data, which the SoftDevice requires, so the reply was never sent and the hub waited 30 s:
  "key write got no reply in 30 s". Refusals were answered, which is why only a link that should succeed failed.
  A reply the SoftDevice rejects now counts in the node's self-report (rwerr).
  v0.13.2: the link key and key proof arrive whole. Bluefruit runs a write-authorize callback later, on its
  callback task, by default, and hands it a copy of the write that stops after the first data byte. So the node
  saved a key that was all but one byte garbage, and checked every proof against garbage: "proof was refused".
  The link callbacks now run at once, on the Bluetooth event itself, with the full data.
  v0.13.3: no change on the node; the version moves with the hub's transfer fixes, so a linked node has a newer
  firmware to receive over the air (the first end-to-end test of the hub's updates).
  v0.13.4: no change on the node either: a newer version for the second over-the-air test (the hub now restarts
  a bootloader that stays in update mode after a good transfer).
  v0.13.5: each burst really is 6 s now. Bluefruit starts every advertising run with its fast phase, 30 s by
  default, and only applies a shorter stop time after it, so every "6 s" burst lasted 30 s (5x the radio time,
  and the hub took each one for a link window and checked the node every 10 minutes). The fast phase is set
  to the burst length. On the ESP32 test node, the DHT11 is read with a bounded timing loop (see readDHT).

  DVT1 (GW_BOARD = BOARD_DVT1): the same sketch for the DVT1 board (Raytac MDBT50Q-1MV2: the same nRF52840 and pins).
    Its version ends in "-dvt1", so a hub never puts an EVT1 build on it, or this one on an EVT1 node. No flash chip to put
    to sleep. The Raytac module comes blank: load the XIAO nRF52840 bootloader once over SWD. Not run on a board yet.
  v0.21.6: the same code as 0.21.5, to test an update over the air from it on USB.
  v0.21.5: a node on USB no longer freezes after an update over the air. 0.21.3 took it off USB but left the USB hardware
    on. The bootloader starts the new firmware without a reset, and its USB driver then waited for ever for hardware that
    was already on: no radio and no USB until the reset button. An update FROM 0.21.3 or 0.21.4 on USB still freezes.
  v0.21.4: in the dark a reading takes about 1 s, not 5. The light sensor's library tried 7 ranges one after another and
    waited at each. A private reading has to be ready 2.5 s after its moment: at night they all went out late, the 16
    copies in one burst instead of spread out, and the first one after each change of radio was nearly lost.
  v0.21.3: on USB, the computer finds the node again after an update over the air, and after a factory reset from the hub.
    Both restarted without leaving USB first: the port was there but hung, until the node's next restart.
  v0.21.2: private link repeats at times picked by chance, so two nodes that send together don't meet at every repeat.
    "private" = 2 is a test: 30 readings on each link in turn, to compare them at one spot.
  v0.21.1: the private link sends at once in a noisy spot too: its check for a free channel was 24 dB too strict.
  v0.21.0 (EVT1, DVT1): the private link, switched off. Setting 28 "private" = 1 sends readings over IEEE 802.15.4 instead
    of Bluetooth: encrypted, answered by the hub, repeated up to 16 times until the answer comes (private_link.h, gw_link.h).
    - Every start opens Bluetooth first, for pairing, checks, settings and updates. It goes private 3 minutes after the hub
      was in, or 10 minutes after a start, and back when the hub asks, after 3 readings without an answer, or at any use of
      the button. After falling back it stays on Bluetooth 30 minutes, then 2, 6 and 12 hours.
    - With "private" at 0 nothing changes. INFO says which radio is in use and what came of each try.
  v0.20.0: double click SW1 to say "it's me". A long green glow, then for 2 minutes every reading carries BTHome's
    "trigger" flag (device-info bit 2), starting with one sent at once, outside the schedule. Hub 0.23.0 tells the app,
    which opens that plant and can send a notification. A single click still restarts, a moment later (BtnState waits
    600 ms for a second click, polling every 20 ms meanwhile). Hold 3 s and 10 s are unchanged.
  v0.19.0 (EVT1): the 24 MHz oscillator is really off, and a light that shows when the node waits to be paired.
    - D10 was held low to keep the oscillator off. Low turns it ON (Q1 is a P-FET): about 6 mA all the time, by the
      board's design figure, which empties a CR2032 in about a day and a half. D10 now rests high.
    - Green only, dark in normal running: a double flash every 2 s while it waits for a hub, a flash at each fast reading,
      and the button's answers (1 at 3 s, 2 at 10 s, 3 for a factory reset; blue and red before). A board with one
      green light shows the same.
  v0.18.0: factory reset over the air. Its own hub, after the key proof, writes an all-zero link key: the node forgets its
    hub and its settings and restarts as a new node, as after holding SW1 for 10 s. Calibration stays.
  v0.17.2: on USB, a click of SW1 is like the XIAO's reset button for the computer too. The bootloader waits half a
  second with USB off after the reset button, but not after a restart from software, so USB was gone for a few
  milliseconds only: a computer could drop the serial port and never find it again. The node now leaves USB first.
  v0.17.1: every reading goes out again. In 0.17.0 the bursts that take no connection, nine in ten for a linked node,
    were refused by the radio and never sent (see advertise()).
  v0.17.0: a linked node spends its radio on its own hub only.
    - After a restart it no longer broadcasts nonstop for 10 minutes. That is for a node no hub has linked yet.
    - Most bursts take no connection. Listening after each packet for one, and answering phones that ask for a name,
      was about a fifth of the radio's use. It opens a door for its hub every 10 minutes (DOOR_MS), and keeps it open
      for 10 minutes after a restart, after its hub was in, while settings are on trial and in FAST mode. So a move, an
      update or new settings start within 10 minutes, or at once after a click of the button.
    - A burst is 4 s (16 copies), not 6 s. The hub (0.18.0) listens hard at the moment a reading is due. A door burst
      is 6 s, so there is time to connect.
    - Anyone who connects without the link key is put out after 15 s, and nobody stays longer than a minute.

  v0.16.0: the light says what happened (EVT1 board). During an update over Bluetooth a node shows nothing for about two
  minutes, and nothing when it is back either, so a good update looked like a dead board (2026-12-31). Now, green:
      1 blink    it started
      3 blinks   its hub just linked it
      6 blinks   it started on a new firmware: the update worked
  A few milliamps for under two seconds, only at these moments.

  v0.15.1: no change on the node. The release now carries the EVT1 build (the breadboard nodes are retired), so hubs
  can update EVT1 nodes over Bluetooth, and this is the first version for them to receive that way.

  v0.15.0: settings without a flash. Every tunable value in the settings block (report interval, burst, radio power,
  what each reading carries, the air filter, sensor timing, the EVT1 soil constants, and the calibration values) is
  in one table, SETS, with fixed ids and hard limits. The admin site sets them through the hub (hub 0.16.0+), which
  writes them over Bluetooth after proving the link key; or type CFG over USB:
      CFG                     every setting: value, default, limits, and which are changed
      CFG SET <key> <value>   one value (a calibration value "-" clears that calibration)
      CFG DEFAULT <key>       one back to its default;  CFG DEFAULTS: all of them (calibration stays)
  Safety: a value outside its limits is refused whole; the record in flash is checksummed and falls back to the
  defaults if damaged; a change from the hub that touches the radio runs on trial, and goes back to the values before
  unless the hub reaches the node again within 5 readings and 20 minutes; a factory reset (SW1 held 10 s) puts every
  setting back to its default. Calibration is never touched by "defaults". window_s takes effect at the next restart.

  v0.14.0: builds for the GROUNDWELL EVT1 circuit board (rev 0.4): set GW_BOARD to BOARD_EVT1. It adds soil
  conductivity (EC) and soil temperature, which the cloud turns into a "feed level", and the commands that
  bring a new board up: SELFTEST, READ and the CAL commands below. Nothing changes on the breadboard build.

  EVT1 board (GW_BOARD = BOARD_EVT1, board rev 0.4)
    One PCB: XIAO nRF52840 Plus, CR2032, SHT40 (0x44) and VEML6030 light sensor (0x10) on I2C (D4/D5, 10k
    pull-ups on the board), and a stake with three sensors. No UV sensor, no DHT11 and no photoresistor:
      moisture electrode  D3 drives a 2 MHz square wave through 10k; a peak detector on A2 reads it
                          (same 0..4095 scale and CAL AIR / CAL WATER as the v2.0 probe; LOWER = wetter)
      EC pads             two gold pads, driven alternately from D7 and D6 through a 10k reference and
                          two 1k resistors, read on A0. Equal time each way, so the pads never plate or drift.
      soil NTC            10k B3380 at the tip, powered from D8 through 10k, read on A1
      button SW1          D9 to GND (v0.14.2). Double click (v0.20.0): "it's me", a long glow, the app shows this
                          plant. Click: restart, like the reset button. Hold 3 s (one blink), let go:
                          FAST readings for 5 minutes. Hold 10 s (two blinks), let go: factory reset, which forgets
                          the hub link and keeps the calibration (three blinks, then it restarts). Held over 30 s:
                          taken as stuck, nothing happens. Polled four times a second, not an interrupt: the core's
                          attachInterrupt() runs the GPIOTE in event mode, which costs about 11 uA all the time;
                          polling costs under 1 uA. The pin's SENSE latch catches a click shorter than the poll.
      OSC_EN              D10, held high: LOW powers the 24 MHz oscillator option (solder jumper JP2), not used yet
    Every reading carries soil EC (BTHome 0x56, uS/cm, bulk soil at the soil's own temperature) and soil
    temperature (0x58, 0.35 C steps). The cloud corrects EC to 25 C and for moisture; the node sends what it measures.
    v0.14.2: SW1 does three things by how long it is held (see "button SW1" above); it used to start FAST on a half-second press.
    v0.14.2: a paired node keeps its hub through resets. A key write or a Bluetooth update now needs proof of the key
    it holds; only a node with no key takes either without proof, in its window. Pair with "Add a sensor" in the app.
    v0.14.1: light from the raw count at Vishay's corrected 0.0042 lux per count (VEML7700 and VEML6030; the Adafruit
    library still uses the old 0.0036 and its 4th-order correction). Against the old reading: about 15% higher in a
    room (under 1,000 lux), lower in bright light, where the old correction ran away (2x at 20,000 lux), and direct
    sun now reads instead of being dropped (the old value passed 140,000 lux from about 30,000). A CAL LUX already
    stored was made against the old number: run it again.
    v0.14.1: the EC value says whether the pads are calibrated. Until CAL EC has measured this board's cell
    constant, EC is sent with its top bit set (32768 plus the value at the default 1.0 /cm), so the cloud shows
    "needs calibration" instead of a feed level worked out from a guess. Real values stay under 32768 uS/cm (bulk
    soil never comes close; sea water is about 50,000 in solution, far less in soil). READ also prints ec_asym:
    how far the two drive directions disagree. Over a few percent means the sense node isn't settling or a pad
    is fouled; check EC_SETTLE_US and the pads before trusting the numbers.
    The light sensor is a Vishay VEML6030 behind a light pipe. Its registers match the VEML7700, and the Adafruit
    VEML7700 library does not check the chip ID, so it reads it as it is. The current datasheet gives both parts
    0.0042 lux per count (old VEML6030 documents say 0.0036, which would read 14% off). Below 2.55 V supply the
    chip is out of spec, so the node leaves light out of the packet then.
    Bring-up and calibration, over USB serial (tools/evt1_station.py drives all of it):
      SELFTEST             first power-up check: every part answers, readings are plausible, nothing shorted
      READ [n]             n readings (default 5), 1 s apart, averaged: raw and calibrated values on one line
      CAL AIR / CAL WATER  moisture electrode, as on the breadboard build (limits are wider for the EVT1 electrode)
      CAL EC <uS/cm>       stake in a conductivity standard up to the soil line (1413 uS/cm KCl is the usual
                           one): measures the pads' cell constant and saves it to flash
      CAL LUX <lux>        one point, through the light pipe, against a reference meter: saves a lux scale
      CAL AIRT <C>         air temperature offset against a reference thermometer, after a thermal soak
      CAL SOILT <C>        soil NTC offset against a reference thermometer, stake in a water bath
      CAL SHOW             every calibration value on one line
      CAL CLEAR ALL        erase every calibration of this board (CAL EC CLEAR, CAL LUX CLEAR, ... erase one)
    There is no per-unit humidity command on purpose: the SHT40 is factory calibrated, so a humidity error means a
    bad part or board (flux residue, damage), and the fixture script fails the unit instead of hiding it.
    EVT1 builds report their version as "0.14.2-evt1", and the hub never updates a node built for another
    board with its own bundled firmware: flash EVT1 boards over USB or from nRF Connect.
  Diagnostics (v0.11): a read-only characteristic reports uptime, why it last restarted, readings sent,
  air-sensor read failures, sensors, calibration, link, update window, radio power, interval, connections
  and failed link-key attempts. The hub reads it at each check and shows it on http://plants.local/diag.

  What it does
    Every REPORT_MS (60 s) it reads the capacitive probe, air temperature/humidity and light, then broadcasts one
    BTHome v2 packet for ADV_BURST_S (6 s) and lets the radio sleep until the next reading:
      packet id, air temperature + humidity (best sensor found; skipped if a read fails or looks like a glitch),
      illuminance in lux, supply voltage (the hub and cloud derive battery level from it),
      capacitive probe: factory-calibrated moisture (BTHome moisture %, 0 = air, 100 = water)
                        or, before factory calibration, its raw count (0..4095, LOWER = wetter)
      UV index:         only with an LTR390 fitted
    Low power, on USB or battery alike: the CPU sleeps between readings, the capacitive probe and photoresistor
    are powered only while reading, the I2C sensors sit in standby between readings, the QSPI flash chip sleeps,
    the DHT11 is powered only while reading (if its VCC is on D3), and the radio is off except for the 6 s
    burst after each reading.

  Air and light sensors (LIGHT_I2C wiring): found automatically at boot, best first
      temperature/humidity  Sensirion SHT40/41/45 (0x44) -> AHT20 (0x38) -> DHT11 on D6
      light                 VEML7700 (0x10) -> LTR390 ambient light (0x53)
      UV index              LTR390 (0x53)
    With the photoresistor wiring (LIGHT_LDR) there is no I2C bus: DHT11 + GL5539 only.
    A reading that jumps more than 3 C or 15 %RH from the last one is held back until the next reading
    confirms it, so a single corrupted DHT11 frame never reaches the dashboard.

  Factory calibration (v0.6), over USB serial at 115200, one command per line:
      INFO                 firmware, address, calibration
      CAL AIR              probe clean, dry, in open air: averages 20 readings over 10 s
      CAL WATER            probe in distilled water up to its max line: same
                           After both, the node checks the limits below and saves to its own flash.
      CAL SET <air> <water>  enter the two points by hand (same limit checks)
      CAL CLEAR            erase the calibration (the node goes back to sending raw counts)
      FAST                 readings every 5 s for the next 5 minutes (factory checks and bench tests)
      SETTLE               capacitive probe output every 10 ms for 500 ms after power-up (v0.13): hold the
                           probe still in air or water, run it a few times, and see where it stops moving
    Every reply starts with INFO or CAL and ends in OK, PASS or FAIL, so tools/factory_cal.py can drive it.
    The calibration lives on the node, so a node ships calibrated with no plant and no hub settings.

  Wiring choice: pick one with LIGHT_SENSOR in the settings below.
    LIGHT_LDR (default)  GL5539 photoresistor on D7 + A5, DHT11 on D6
    LIGHT_I2C            I2C bus on D4 (SDA) / D5 (SCL) for any mix of SHT4x, AHT20, VEML7700, LTR390;
                         the photoresistor is not used (D5 is the I2C clock; the LTR390 or VEML7700
                         measures light); the DHT11 on D6 is still used if no SHT4x/AHT20 is found.
  The packet, hub and cloud are identical either way.

  Wiring
    Capacitive v2.0 probe (3-wire cable)
      black  GND   -> XIAO GND
      red    VCC   -> XIAO D1    (powered only while reading)
      yellow AOUT  -> XIAO D0/A0
    DHT11 module (3 pins, labels vary: S/DATA, +/VCC, -/GND)
      S / DATA     -> XIAO D6                                            (was D5 before v0.4)
      + / VCC      -> XIAO D3    for battery (v0.13): powered only while reading. 3V3 still works, always on.
      - / GND      -> XIAO GND
      Bare 4-pin DHT11 (no module board): add a 10 kOhm pull-up from DATA to the same pin as its VCC (D3 or 3V3).
      Never pull DATA up to 3V3 while VCC is on D3: the sensor would draw power through its data pin.
    GL5539 photoresistor (LIGHT_LDR, default)
      leg 1        -> XIAO D7    (powered only for a few ms per reading)
      leg 2        -> XIAO D5/A5
      1 kOhm       -> between XIAO D5/A5 and GND   (set LDR_FIXED_OHMS to 10000 if you fit a 10k)
      Either leg; polarity doesn't matter. Face it up at leaf height.
    I2C breakouts (LIGHT_I2C): SHT40 (Adafruit 4885), AHT20 (4566), VEML7700 (4162), LTR390 (4831), any mix.
      All of them share the same four wires (daisy-chain STEMMA QT boards, or wire them in parallel):
      SDA          -> XIAO D4    (the XIAO's I2C pins)
      SCL          -> XIAO D5
      VIN / VCC    -> XIAO 3V3
      GND          -> XIAO GND
      Light sensors: face up with a clear view of the window. Temperature/humidity: in open air at the plant,
      away from the board and out of direct sun. Anything not found at boot is simply left out of the packet.
    Power: USB-C or a battery; the firmware runs the same low-power cycle on both. If you fit a coin cell to
    the BAT pads, remove it before plugging USB in (the onboard charger would try to charge it).

  Test node on an Arduino Nano ESP32 (bench use, until more XIAOs arrive)
    The same sketch also builds for the Arduino Nano ESP32, with either board package: "esp32" 3.x by
    Espressif (the one the hub uses) or Arduino's own "Arduino ESP32 Boards" (2.0.x), board "Arduino Nano
    ESP32", Pin Numbering "By Arduino pin (default)". It sends the same BTHome
    packet, so the hub shows it like any other node, and it takes the same serial commands, so
    tools/factory_cal.py calibrates it the same way. What's different:
      - Its adverts are non-connectable. The hub reads them but never connects, so it never links or
        updates this node over Bluetooth: flash it over USB.
      - It runs on USB only and never sleeps (tens of mA), so it says nothing about battery life.
        It reports a fixed 3.30 V supply, because the ESP32 can't measure its own rail.
      - Its ADC isn't referenced to the supply like the nRF52840's. The sketch reads calibrated
        millivolts and scales them to the 3.3 V rail, so the same 0..4095 math holds, but the input
        tops out near 3.1 V: the photoresistor saturates around 70,000 lux. Run factory calibration on it;
        the capacitive probe then reads on the same scale.
    Nano ESP32 wiring (every analog input on ADC1, A0..A3; D and A pins are separate pins on the Nano)
      Capacitive   black GND -> GND, red VCC -> D2, yellow AOUT -> A0
      DHT11        DATA -> D6, VCC -> 3V3 or D3 (never 5V: the Nano's pins are 3.3 V only), GND -> GND
      GL5539       leg 1 -> D7, leg 2 -> A3, 1 kOhm between A3 and GND
      I2C sensors  (LIGHT_I2C) SDA -> A4, SCL -> A5
*/

static const char *FW_VERSION = "0.21.6";      // EVT1 builds report "0.15.0-evt1" (see fwText)

// ---------------- board choice (v0.13) ----------------
#define BOARD_PROTO    1                         // XIAO with a v2.0 capacitive probe and breakout sensors (wiring above)
#define BOARD_EVT1     2                         // GROUNDWELL EVT1 circuit board (see "EVT1 board" in the header)
#define BOARD_DVT1     3                         // GROUNDWELL DVT1 circuit board: Raytac MDBT50Q-1MV2 (same nRF52840, same pins), no flash chip
#ifndef GW_BOARD
#define GW_BOARD       BOARD_PROTO               // <-- change to BOARD_EVT1 for the EVT1 board (CI: -DGW_BOARD=BOARD_EVT1)
#endif
#define GW_DVT1 (GW_BOARD == BOARD_DVT1)
#define GW_EVT1 (GW_BOARD == BOARD_EVT1 || GW_DVT1)   // the soil, air, light and button circuits are the same on both
#if GW_DVT1
#define GW_BOARD_NAME "dvt1"
#else
#define GW_BOARD_NAME "evt1"
#endif

// ---------------- light sensor choice ----------------
#define LIGHT_LDR      1                         // GL5539 photoresistor + DHT11, no I2C (the parts in hand)
#define LIGHT_I2C      2                         // I2C sensors on D4/D5: SHT4x / AHT20 / VEML7700 / LTR390
#define LIGHT_VEML7700 LIGHT_I2C                 // older name for the same wiring
#define LIGHT_SENSOR   LIGHT_LDR                 // <-- change to LIGHT_I2C when you fit I2C sensors
#if GW_EVT1
#undef LIGHT_SENSOR
#define LIGHT_SENSOR   LIGHT_I2C                 // EVT1 always has the SHT40 and VEML6030 on D4/D5
#endif

// ---------------- board ----------------
#if defined(ARDUINO_ARCH_NRF52)
#define GW_NRF52 1                               // Seeed XIAO nRF52840: the product node
#define GW_ESP32 0
#elif defined(ARDUINO_ARCH_ESP32)
#define GW_NRF52 0
#define GW_ESP32 1                               // Arduino Nano ESP32: bench test node (see the header)
#if !defined(ARDUINO_NANO_ESP32)
#warning "ESP32 build: the pins below are for the Arduino Nano ESP32; check them against your board"
#endif
#else
#error "GroundwellNode builds for the Seeed XIAO nRF52840, or as a test node for the Arduino Nano ESP32"
#endif
#if GW_EVT1 && !GW_NRF52
#error "The EVT1 and DVT1 boards carry an nRF52840: build them for the XIAO nRF52840"
#endif

#if GW_NRF52
#include <bluefruit.h>
#include "gw_hmac.h"
#include <Adafruit_LittleFS.h>
#include <InternalFileSystem.h>
using namespace Adafruit_LittleFS_Namespace;
#else
#include <BLEDevice.h>
#include <BLEAdvertising.h>
#include <Preferences.h>
#endif
#include <DHT.h>
#include "gw_settings.h"                               // settings that change without a flash (v0.15.0)
#if LIGHT_SENSOR == LIGHT_I2C
#include <Wire.h>
#include <Adafruit_VEML7700.h>
#endif

// ---------------- settings ----------------
static uint32_t REPORT_MS       = 60000; // new reading every 60 s (soil changes over hours; v0.9 to v0.12: 30 s)
static uint32_t FAST_REPORT_MS  = 5000;  // after a FAST command, for FAST_FOR_MS
static uint32_t FAST_FOR_MS     = 300000;
static uint16_t ADV_INTERVAL_MS = 250;   // within a burst, repeat the packet every 250 ms ...
static uint8_t  ADV_BURST_S     = 4;     // ... for 4 s (~16 copies), then the radio sleeps (v0.17.0, was 6 s)
static const uint32_t DOOR_MS    = 10UL * 60 * 1000;   // a linked node takes a connection in one burst this often (v0.17.0) ...
static const uint8_t  DOOR_S     = 6;                   // ... and that burst lasts at least this long
static float    AIR_JUMP_C      = 3.0f;  // air readings that jump more than this from the last one ...
static float    AIR_JUMP_RH     = 15.0f;
static float    AIR_CONFIRM_C   = 1.5f;  // ... are held until the next reading lands within this of them
static float    AIR_CONFIRM_RH  = 6.0f;
static int8_t   TX_POWER_DBM    = 4;     // 0 or 4; raise to 8 if the hub is far away
static uint32_t DFU_WINDOW_MS   = 10UL * 60 * 1000;   // Bluetooth updates accepted this long after a reset (0 = never); window_s, from the next restart
static uint16_t CAP_SETTLE_MS   = 150;   // capacitive probe power-up settle
static uint8_t  OVERSAMPLE      = GW_ESP32 ? 64 : 16;   // the ESP32's ADC is noisier: average more
#define DHT_TYPE DHT11                           // DHT22 if you upgrade the sensor
// DHT11 powered from PIN_DHT_POWER (v0.13). Its datasheet asks for 1 s after power-up before the first command,
// and each read returns the sensor's previous measurement, so the first read after power-up may be stale.
// The node reads twice and sends the second; the serial line shows the first too ("1st ..."). If the two
// always agree on your sensors, set DHT_SECOND_MS to 0: the DHT11 is then on for about 1.2 s a minute, not 3.3 s.
static uint16_t DHT_WARMUP_MS   = 1200;
static uint16_t DHT_SECOND_MS   = 2100;  // the DHT library allows one real read per 2 s

// Photoresistor model (LIGHT_LDR only). lux = 10 * (LDR_R10_OHMS / R) ^ (1 / LDR_GAMMA)
// GL5539 datasheet: 50 to 100 kOhm at 10 lux, gamma about 0.8. Parts vary by up to about +-40%:
// to trim a node, hold a phone light-meter app beside it in steady light and adjust LDR_R10_OHMS
// (higher R10 -> higher lux) until the two agree.
static float    LDR_FIXED_OHMS  = 1000.0f; // bottom resistor, A5 to GND (1k spreads 10..100,000 lux)
static float    LDR_R10_OHMS    = 75000.0f;
static float    LDR_GAMMA       = 0.8f;
static const uint16_t LDR_SETTLE_MS   = 5;

// Factory calibration limits for the capacitive probe (raw counts, 12-bit, ratiometric to VDD).
// A unit outside these fails calibration: wrong timer chip, damaged coating, probe not in water, and so on.
#if GW_EVT1
// EVT1 electrode: wider limits until EVT1 boards give real numbers (the peak detector is new; tune and tighten).
static const uint16_t CAL_AIR_MIN   = 1800, CAL_AIR_MAX   = 4000;
static const uint16_t CAL_WATER_MIN = 200,  CAL_WATER_MAX = 3200;
static const uint16_t CAL_SPAN_MIN  = 400;   // air minus water
#else
static const uint16_t CAL_AIR_MIN   = 2400, CAL_AIR_MAX   = 3900;
static const uint16_t CAL_WATER_MIN = 300,  CAL_WATER_MAX = 2600;
static const uint16_t CAL_SPAN_MIN  = 700;   // air minus water
#endif
static const float    CAL_SD_MAX    = 15.0f; // counts; a probe still moving or settling fails
static const uint8_t  CAL_SAMPLES   = 20;    // 20 readings ...
static const uint16_t CAL_GAP_MS    = 500;   // ... 0.5 s apart = 10 s
static const char    *CAL_FILE      = "/gwcal.bin";

#if GW_EVT1
// EVT1 soil sensing (v0.13). Values from the EVT1 schematic; see "EVT1 board" in the header.
static const uint8_t  MOIST_PWM_TOP   = 8;       // 16 MHz / 8 = 2 MHz square wave into the moisture electrode
static uint16_t MOIST_SETTLE_MS = 5;       // the peak detector (1 nF, 1 MOhm bleed) settles in about 1 ms
static const float    EC_R_REF        = 10000.0f;// R6, from EC_DRV_A to the sense node
static const float    EC_R_SERIES     = 2000.0f; // R7 + R8, 1 kOhm in series with each pad
static uint8_t  EC_FLIPS        = 32;      // polarity flips per reading (equal time each way: no net DC)
static uint16_t EC_SETTLE_US    = 20;      // after each flip, before the sample
static const float    EC_K_DEFAULT    = 1.0f;    // cell constant, 1/cm, until CAL EC measures this board's pads
static const float    EC_K_MIN = 0.05f, EC_K_MAX = 20.0f;
static float    EC_ALPHA        = 0.02f;   // conductivity rises about 2% per C (KCl standards and soil water)
static const char    *EC_FILE         = "/gwec.bin";
static const float    NTC_R_TOP       = 10000.0f;// R5, from NTC_PWR to the sense node
static const float    NTC_R25         = 10000.0f;// NCP15XH103F03RC: 10 kOhm at 25 C ...
static float    NTC_BETA        = 3380.0f; // ... B(25/50) = 3380 K
static uint16_t NTC_SETTLE_MS   = 10;      // 10k into the 100 nF filter: 1 ms time constant
static const uint16_t BUTTON_POLL_MS  = 250;     // SW1 is polled, not an interrupt (see the header): a press must last about this long
static float    LIGHT_MIN_VDD   = 2.55f;   // VEML6030 operating voltage is 2.5 V minimum: below this, no light reading
static const float    MOIST_VDD_REF   = 3.0f;    // the electrode count is normalised to this supply ...
static float    MOIST_VDD_SLOPE = 0.0f;    // ... by this many counts per volt (0 until the EVT1 supply sweep gives it; see the bring-up plan)
// Calibration extras (CAL LUX, CAL AIRT, CAL SOILT), one record in flash.
static const char    *CAL2_FILE       = "/gwcal2.bin";
static const float    LUX_SCALE_MIN = 0.2f, LUX_SCALE_MAX = 8.0f;   // a light pipe can pass 15% to 70%; outside this the unit is wrong
static const float    LUX_CAL_MIN = 50.0f, LUX_CAL_MAX = 100000.0f; // reference level for CAL LUX
static const float    T_OFF_MAX = 1.5f;                              // largest air temperature offset CAL AIRT will store, C
static const float    SOILT_OFF_MAX = 2.0f;                          // and for the soil NTC, C
#endif

// ---------------- settings over the air (v0.15.0) ----------------
// Every value above that a person may tune without a flash, with its limits. The hub writes them over Bluetooth
// (from the admin site), or type CFG commands over USB. Ids are fixed forever: the cloud's catalog uses them
// (tools/settings_catalog.py reads this table). Defaults are the values above. See gw_settings.h for the rules.
static uint8_t  SEND_MASK       = 31;    // what each reading carries besides moisture and supply: 1 air, 2 light, 4 UV, 8 soil EC, 16 soil temperature
static uint8_t  PRIVATE_LINK    = 0;     // v0.21.0: 1 = readings go over the private link (private_link.h), 0 = Bluetooth only, 2 = a test: both in turn
static float    windowSet       = 600;   // window_s: DFU_WINDOW_MS from the next restart (a running window never grows or shrinks)
static float    calAirSh = NAN, calWaterSh = NAN, ecKSh = NAN, luxSh = NAN, airTSh = NAN, soilTSh = NAN;   // calibration in use, "-" when none
enum : uint8_t { ID_CAL_AIR = 40, ID_CAL_WATER = 41, ID_EC_K = 42, ID_LUX_SCALE = 43, ID_AIRT_OFF = 44, ID_SOILT_OFF = 45 };
static const GwSet SETS[] = {
  // id key               type     variable          scale  min      max       default             flags
  {1,  "report_s",        GWS_U32, &REPORT_MS,       1000, 5,       3600,     60,                 GWS_RADIO | GWS_INT},
  {2,  "fast_s",          GWS_U32, &FAST_REPORT_MS,  1000, 2,       60,       5,                  GWS_INT},
  {3,  "fast_for_s",      GWS_U32, &FAST_FOR_MS,     1000, 30,      3600,     300,                GWS_INT},
  {4,  "adv_ms",          GWS_U16, &ADV_INTERVAL_MS, 1,    100,     1000,     250,                GWS_RADIO | GWS_INT},
  {5,  "burst_s",         GWS_U8,  &ADV_BURST_S,     1,    3,       30,       4,                  GWS_RADIO | GWS_INT},
  {6,  "tx_dbm",          GWS_I8,  &TX_POWER_DBM,    1,    -8,      8,        4,                  GWS_RADIO | GWS_INT},
  {7,  "window_s",        GWS_F32, &windowSet,       1,    60,      1800,     600,                GWS_BOOT | GWS_INT},
  {8,  "send",            GWS_U8,  &SEND_MASK,       1,    0,       31,       31,                 GWS_INT},
  {9,  "air_jump_c",      GWS_F32, &AIR_JUMP_C,      1,    0.5f,    20,       3.0f,               0},
  {10, "air_jump_rh",     GWS_F32, &AIR_JUMP_RH,     1,    2,       50,       15.0f,              0},
  {11, "air_confirm_c",   GWS_F32, &AIR_CONFIRM_C,   1,    0.2f,    10,       1.5f,               0},
  {12, "air_confirm_rh",  GWS_F32, &AIR_CONFIRM_RH,  1,    1,       30,       6.0f,               0},
  {13, "cap_settle_ms",   GWS_U16, &CAP_SETTLE_MS,   1,    20,      1000,     150,                GWS_RECAL | GWS_INT},
  {14, "oversample",      GWS_U8,  &OVERSAMPLE,      1,    1,       64,       GW_ESP32 ? 64 : 16, GWS_INT},
#if !GW_EVT1
  {15, "dht_warm_ms",     GWS_U16, &DHT_WARMUP_MS,   1,    1000,    3000,     1200,               GWS_INT},
  {16, "dht_second_ms",   GWS_U16, &DHT_SECOND_MS,   1,    0,       5000,     2100,               GWS_INT},
#endif
#if LIGHT_SENSOR == LIGHT_LDR
  {17, "ldr_r10_ohm",     GWS_F32, &LDR_R10_OHMS,    1,    10000,   300000,   75000,              GWS_RECAL},
  {18, "ldr_gamma",       GWS_F32, &LDR_GAMMA,       1,    0.4f,    1.2f,     0.8f,               GWS_RECAL},
  {19, "ldr_fixed_ohm",   GWS_F32, &LDR_FIXED_OHMS,  1,    100,     100000,   1000,               GWS_RECAL},
#endif
#if GW_EVT1
  {20, "ec_flips",        GWS_U8,  &EC_FLIPS,        1,    2,       128,      32,                 GWS_RECAL | GWS_INT},
  {21, "ec_settle_us",    GWS_U16, &EC_SETTLE_US,    1,    5,       1000,     20,                 GWS_RECAL | GWS_INT},
  {22, "ec_alpha",        GWS_F32, &EC_ALPHA,        1,    0,       0.05f,    0.02f,              0},
  {23, "moist_settle_ms", GWS_U16, &MOIST_SETTLE_MS, 1,    1,       100,      5,                  GWS_RECAL | GWS_INT},
  {24, "moist_vdd_slope", GWS_F32, &MOIST_VDD_SLOPE, 1,    -2000,   2000,     0,                  GWS_RECAL},
  {25, "ntc_settle_ms",   GWS_U16, &NTC_SETTLE_MS,   1,    1,       200,      10,                 GWS_INT},
  {26, "light_min_v",     GWS_F32, &LIGHT_MIN_VDD,   1,    2.0f,    3.3f,     2.55f,              0},
  {27, "ntc_beta",        GWS_F32, &NTC_BETA,        1,    3000,    4500,     3380,               GWS_RECAL},
  {28, "private",         GWS_U8,  &PRIVATE_LINK,    1,    0,       2,        0,                  GWS_RADIO | GWS_INT},
#endif
  // Calibration (written to the board's own calibration records; "-" clears one). Limits as the CAL commands.
  {ID_CAL_AIR,   "cal_air",       GWS_F32, &calAirSh,   1, 0,     4095,  NAN, GWS_CAL | GWS_INT},
  {ID_CAL_WATER, "cal_water",     GWS_F32, &calWaterSh, 1, 0,     4095,  NAN, GWS_CAL | GWS_INT},
#if GW_EVT1
  {ID_EC_K,      "ec_k",          GWS_F32, &ecKSh,      1, 0.05f, 20,    NAN, GWS_CAL},
  {ID_LUX_SCALE, "lux_scale",     GWS_F32, &luxSh,      1, 0.2f,  8,     NAN, GWS_CAL},
  {ID_AIRT_OFF,  "air_t_off_c",   GWS_F32, &airTSh,     1, -1.5f, 1.5f,  NAN, GWS_CAL},
  {ID_SOILT_OFF, "soil_t_off_c",  GWS_F32, &soilTSh,    1, -2.0f, 2.0f,  NAN, GWS_CAL},
#endif
};
static const int N_SETS = sizeof SETS / sizeof SETS[0];
static const char *SET_FILE = "/gwset.bin";
static GwsRec setRec;                                     // the settings record (see "settings over the air" below)
static const uint8_t  SET_TRIAL_READINGS = 5;             // a change on trial stays only if the hub reaches the node within
static const uint32_t SET_TRIAL_MS = 20UL * 60 * 1000;    // 5 readings and 20 minutes (both must pass before it goes back)

// ---------------- pins ----------------
#if GW_EVT1
// EVT1 pin map: D0 EC_SENSE, D1 NTC_SENSE, D2 MOIST_ADC, D3 MOIST_DRV, D4 SDA, D5 SCL,
//               D6 EC_DRV_B, D7 EC_DRV_A, D8 NTC_PWR, D9 BTN, D10 OSC_EN (held high; low powers the JP2 oscillator).
static const int PIN_EC_SENSE  = A0;   // D0
static const int PIN_NTC_SENSE = A1;   // D1
static const int PIN_MOIST_ADC = A2;   // D2
static const int PIN_MOIST_DRV = D3;
static const int PIN_EC_DRV_B  = D6;
static const int PIN_EC_DRV_A  = D7;
static const int PIN_NTC_POWER = D8;
static const int PIN_BUTTON    = D9;
static const int PIN_CAP_AOUT  = A2;   // the shared capacitive code reads through readElectrode() on EVT1
static const int PIN_CAP_POWER = D3;
static const int PIN_OSC_EN    = D10;  // OSC_EN: held high (low powers the oscillator). Never a DHT pin: the DHT code is compiled out on EVT1
static const int PIN_DHT       = D10;  // placeholder for the DHT object only; dht.begin() is never called on EVT1
__attribute__((unused)) static const char *I2C_PINS = "D4/D5";
#define OUTPUT_STRONG OUTPUT_H0H1
#elif GW_NRF52
static const int PIN_CAP_AOUT  = A0;   // D0
static const int PIN_CAP_POWER = D1;
static const int PIN_DHT       = D6;
static const int PIN_DHT_POWER = D3;   // DHT11 VCC for battery use (v0.13); nothing happens if VCC stays on 3V3
#if LIGHT_SENSOR != LIGHT_I2C
static const int PIN_LDR_POWER = D7;
static const int PIN_LDR_SENSE = A5;   // D5
#endif
__attribute__((unused)) static const char *I2C_PINS = "D4/D5";
#define OUTPUT_STRONG OUTPUT_H0H1                // high drive: the capacitive probe pulls a few mA
#else
// Arduino Nano ESP32 (Arduino pin numbering). Every analog input is on ADC1 (A0..A3); A4/A5 are on ADC2
// and are the I2C pins. D0/D1 are the Nano's UART, so the probe power moves to D2.
static const int PIN_CAP_AOUT  = A0;
static const int PIN_CAP_POWER = D2;
static const int PIN_DHT       = D6;
static const int PIN_DHT_POWER = D3;
#if LIGHT_SENSOR != LIGHT_I2C
static const int PIN_LDR_POWER = D7;
static const int PIN_LDR_SENSE = A3;
#endif
__attribute__((unused)) static const char *I2C_PINS = "A4/A5";
#define OUTPUT_STRONG OUTPUT                     // ESP32 GPIOs drive about 20 mA by default
static const uint16_t ESP_VDD_MV = 3300;         // the Nano's 3.3 V rail: ADC scale and the reported supply
#endif

DHT dht(PIN_DHT, DHT_TYPE);
#if LIGHT_SENSOR == LIGHT_I2C
Adafruit_VEML7700 veml;
static bool vemlOk = false, shtOk = false, ahtOk = false, ltrOk = false;
#endif
static const char *airSrc = "dht11";
__attribute__((unused)) static uint16_t ldrAdc = 0;           // last raw photoresistor reading, for the serial log

static uint8_t packetId = 0;
static uint32_t identUntil = 0;   // v0.20.0: a double click of SW1 said "it's me": readings carry the trigger flag until then
static bool identNow = false;     // v0.20.0: take a reading now, outside the schedule, to say so at once
static const uint32_t IDENT_MS = 120000;

struct CalData { uint32_t magic; uint16_t air, water, version, check; };
static const uint32_t CAL_MAGIC = 0x31435747;        // "GWC1"
static CalData cal;
static bool calOk = false;
static uint16_t pendAir = 0, pendWater = 0;           // this session's CAL AIR / CAL WATER results
static uint32_t lastSentAt = 0;                       // for the dt= cadence check in the serial log

// Hub link (v0.10): the key the hub proved or set, kept in flash like the calibration (XIAO only)
#if GW_NRF52
static const char *KEY_FILE = "/gwkey.bin";
__attribute__((unused)) static const char *VER_FILE = "/gwver.bin";   // the version the last start ran (v0.16.0)
static const uint32_t KEY_MAGIC = 0x4B455931;        // "KEY1"
struct KeyData { uint32_t magic; uint8_t key[16]; uint32_t check; };
static uint8_t linkKey[16];
static volatile bool keyDirty = false, authed = false, keyFree = false;   // keyFree: asked to forget the key (v0.18.0)
static uint8_t nonce[16];
#endif
static volatile bool keyOk = false;                  // stays false on the ESP32 test node: it never links
static float lastVdd = 0;
static SemaphoreHandle_t wakeSem;                    // lets a Bluetooth event wake the main loop early
// Diagnostics (v0.11)
static uint32_t readings = 0, airFails = 0, connects = 0, authFails = 0, replyErrs = 0;   // replyErrs: v0.13.1
static uint32_t fastUntil = 0;                        // FAST command: 5 s readings until this millis()
static bool fastKick = false;                         // FAST just arrived: bring the next reading forward (v0.13)
static uint32_t dhtOnAt = 0;                          // when the DHT11's power pin went high this cycle
static bool dht1Ok = false;                           // the first DHT11 read after power-up, for the serial line
static float dht1T = 0, dht1H = 0;
static char fwText[24];                               // FW_VERSION plus the board ("0.13.0-evt1"), as the hub sees it
// Declared here, before any function: the Arduino IDE puts a prototype of every function above the first one.
struct AirFilter { bool have, pend; float t, h, pt, ph; };
#if GW_EVT1
struct EcCal { uint32_t magic; float k; uint32_t check; };   // EC cell constant from CAL EC, in flash
static const uint32_t EC_MAGIC = 0x31434547;         // "GEC1"
static float ecK = EC_K_DEFAULT;
static bool ecCalOk = false;
struct Cal2 { uint32_t magic, mask; float luxScale, airTOff, soilTOff; uint32_t check; };   // CAL LUX / AIRT / SOILT, in flash
static const uint32_t CAL2_MAGIC = 0x32434547;       // "GEC2"
static const uint32_t CM_MOIST = 1, CM_EC = 2, CM_LUX = 4, CM_AIRT = 8, CM_SOILT = 16;   // calibration mask bits (CAL SHOW, diag "cm")
static uint32_t cal2Mask = 0;                         // CM_LUX / CM_AIRT / CM_SOILT: which extras are stored
static float luxScale = 1.0f, airTOff = 0.0f, soilTOff = 0.0f;
static uint16_t lastEcUs = 0;                         // last soil reading, for INFO and the serial log
static float lastSoilC = 0;
static bool lastEcOk = false, lastSoilOk = false;
#endif

// ---------------- measurements ----------------
// One ADC sample as 0..4095 of the supply rail, the scale every reading below is written for.
static uint16_t adcRead(int pin) {
#if GW_NRF52
  return (uint16_t)analogRead(pin);                  // AR_VDD4: already ratiometric to VDD
#else
  // The ESP32's ADC has its own reference, so read calibrated millivolts and scale them to the 3.3 V rail.
  // The input range ends near 3.1 V, so readings close to the rail saturate a little below 4095.
  uint32_t c = ((uint32_t)analogReadMilliVolts(pin) * 4095u + ESP_VDD_MV / 2) / ESP_VDD_MV;
  return (uint16_t)(c > 4095u ? 4095u : c);
#endif
}

#if GW_EVT1
static uint16_t readElectrode();                     // EVT1 moisture electrode, defined with the soil readings below
static uint16_t probeScaleX100(uint16_t raw);        // defined with the factory calibration, used by READ
#endif
static uint16_t avgRead(int pin, uint8_t n) {
  adcRead(pin);                                      // discard the first sample after switching
  uint32_t acc = 0;
  for (uint8_t i = 0; i < n; i++) acc += adcRead(pin);
  return (uint16_t)(acc / n);
}

// Capacitive probe: power it, let the 555 + filter settle, read, power off.
// EVT1 board: its moisture electrode instead, on the same scale (LOWER = wetter), so calibration is unchanged.
static uint16_t readCapacitive() {
#if GW_EVT1
  return readElectrode();
#else
  digitalWrite(PIN_CAP_POWER, HIGH);
  delay(CAP_SETTLE_MS);
  uint16_t v = avgRead(PIN_CAP_AOUT, OVERSAMPLE);
  digitalWrite(PIN_CAP_POWER, LOW);
  return v;                                          // 0..4095 of VDD (ratiometric)
#endif
}

// Supply voltage through the SAADC's internal VDD channel (no divider, no leakage).
// The ESP32 test node can't measure its own rail, so it reports the nominal 3.30 V (it runs on USB).
static float readVDD() {
#if GW_ESP32
  return ESP_VDD_MV / 1000.0f;
#else
  volatile int16_t result = 0;
  NRF_SAADC->RESOLUTION = SAADC_RESOLUTION_VAL_12bit;
  NRF_SAADC->ENABLE = SAADC_ENABLE_ENABLE_Enabled;
  // analogRead() leaves channel 0 connected to the last pin it read. The SAADC samples every
  // connected channel in order, so with one result slot we would get that pin, not VDD.
  for (int i = 0; i < 7; i++) {
    NRF_SAADC->CH[i].PSELP = SAADC_CH_PSELP_PSELP_NC;
    NRF_SAADC->CH[i].PSELN = SAADC_CH_PSELN_PSELN_NC;
  }
  NRF_SAADC->CH[7].PSELN = SAADC_CH_PSELN_PSELN_NC;
  NRF_SAADC->CH[7].PSELP = SAADC_CH_PSELP_PSELP_VDD;
  NRF_SAADC->CH[7].CONFIG = (SAADC_CH_CONFIG_GAIN_Gain1_6 << SAADC_CH_CONFIG_GAIN_Pos) |
                            (SAADC_CH_CONFIG_REFSEL_Internal << SAADC_CH_CONFIG_REFSEL_Pos) |
                            (SAADC_CH_CONFIG_TACQ_10us << SAADC_CH_CONFIG_TACQ_Pos);
  NRF_SAADC->RESULT.PTR = (uint32_t)&result;
  NRF_SAADC->RESULT.MAXCNT = 1;
  NRF_SAADC->TASKS_START = 1;
  while (!NRF_SAADC->EVENTS_STARTED) {}
  NRF_SAADC->EVENTS_STARTED = 0;
  NRF_SAADC->TASKS_SAMPLE = 1;
  while (!NRF_SAADC->EVENTS_END) {}
  NRF_SAADC->EVENTS_END = 0;
  NRF_SAADC->TASKS_STOP = 1;
  while (!NRF_SAADC->EVENTS_STOPPED) {}
  NRF_SAADC->EVENTS_STOPPED = 0;
  NRF_SAADC->CH[7].PSELP = SAADC_CH_PSELP_PSELP_NC;
  NRF_SAADC->ENABLE = SAADC_ENABLE_ENABLE_Disabled;
  if (result < 0) result = 0;
  return result * 3.6f / 4096.0f;                    // gain 1/6, 0.6 V reference
#endif
}

// DHT11: 1 s minimum between reads (we read every 5 s). A failed read returns false and
// the packet simply omits temperature/humidity that cycle; the hub keeps the last values.
// isnan() is unreliable here: the core builds with fast-math, which lets the compiler assume
// NaN never happens. Check the float's exponent bits directly instead.
static bool finite32(float f) {
  uint32_t u;
  memcpy(&u, &f, sizeof u);
  return (u & 0x7F800000u) != 0x7F800000u;
}


// ---- sensor math (host-tested: tools/sensor_math_test.cpp) ----
// Sensirion / Aosong CRC-8: polynomial 0x31, initial value 0xFF.
static uint8_t crc8(const uint8_t *d, uint8_t n) {
  uint8_t c = 0xFF;
  for (uint8_t i = 0; i < n; i++) {
    c ^= d[i];
    for (uint8_t b = 0; b < 8; b++) c = (c & 0x80) ? (uint8_t)((c << 1) ^ 0x31) : (uint8_t)(c << 1);
  }
  return c;
}

// SHT4x frame: T msb, T lsb, crc, RH msb, RH lsb, crc (datasheet section 4.5).
__attribute__((unused)) static bool sht4xConvert(const uint8_t *d, float &tempC, float &rh) {
  if (crc8(d, 2) != d[2] || crc8(d + 3, 2) != d[5]) return false;
  uint16_t st = (uint16_t)((d[0] << 8) | d[1]), srh = (uint16_t)((d[3] << 8) | d[4]);
  tempC = -45.0f + 175.0f * st / 65535.0f;
  rh = -6.0f + 125.0f * srh / 65535.0f;
  if (rh < 0) rh = 0;
  if (rh > 100) rh = 100;
  return true;
}

// AHT20 frame: status, 20-bit RH, 20-bit T, crc (datasheet section 5.4). Bit 7 of status = busy.
__attribute__((unused)) static bool aht20Convert(const uint8_t *d, float &tempC, float &rh) {
  if ((d[0] & 0x80) || crc8(d, 6) != d[6]) return false;
  uint32_t srh = ((uint32_t)d[1] << 12) | ((uint32_t)d[2] << 4) | (d[3] >> 4);
  uint32_t st  = (((uint32_t)d[3] & 0x0F) << 16) | ((uint32_t)d[4] << 8) | d[5];
  rh = srh * 100.0f / 1048576.0f;
  tempC = st * 200.0f / 1048576.0f - 50.0f;
  return true;
}

// LTR390 (datasheet DS86-2015-0004): UV sensitivity 2300 counts per UV index at 18x gain, 20-bit;
// ambient light lux = 0.6 * counts / (gain * integration factor), integration factor 1 at 18-bit (100 ms).
__attribute__((unused)) static const uint8_t LTR_GAIN[5] = {1, 3, 6, 9, 18};
__attribute__((unused)) static float ltrUvIndex(uint32_t counts) { return counts / 2300.0f; }          // at 18x, 20-bit
__attribute__((unused)) static float ltrLux(uint32_t counts, uint8_t gainCode) { return 0.6f * counts / LTR_GAIN[gainCode]; }   // 18-bit

// Air glitch filter: a reading that jumps more than AIR_JUMP_* from the last accepted one is held back;
// it is accepted only if the next reading lands within AIR_CONFIRM_* of it (a real change persists,
// a corrupted DHT11 frame doesn't). Returns false for a held-back reading. (struct AirFilter is with the globals.)
static bool airFilter(AirFilter &f, float t, float h) {
  bool jump = f.have && (fabsf(t - f.t) > AIR_JUMP_C || fabsf(h - f.h) > AIR_JUMP_RH);
  bool confirmed = f.pend && fabsf(t - f.pt) <= AIR_CONFIRM_C && fabsf(h - f.ph) <= AIR_CONFIRM_RH;
  if (!jump || confirmed) { f.have = true; f.pend = false; f.t = t; f.h = h; return true; }
  f.pend = true; f.pt = t; f.ph = h;
  return false;
}
// ---- end sensor math ----

#if GW_EVT1
// ---- soil math (host-tested: tools/soil_math_test.cpp) ----
// EC divider: EC_DRV_A (D7) -> R6 10k -> EC_SENSE (A0) -> R8 1k -> pad A ~ soil ~ pad B -> R7 1k -> EC_DRV_B (D6).
// With D7 high and D6 low the sense node reads Rx / (Rref + Rx); flipped, it reads Rref / (Rref + Rx),
// where Rx is the soil plus the two 1k resistors. a and b are the mean counts (0..4095 of VDD) in each direction.
// Returns the soil's resistance in ohms, or a negative number for an open circuit (dry soil, stake out of the pot).
static float ecOhmsA(float a) { return (a < 4090.0f && a > 0.5f) ? EC_R_REF * a / (4095.0f - a) : -1.0f; }   // with the series 1k's
static float ecOhmsB(float b) { return (b > 5.0f && b < 4094.5f) ? EC_R_REF * (4095.0f - b) / b : -1.0f; }
static float ecSoilOhms(float a, float b) {
  float ra = ecOhmsA(a), rb = ecOhmsB(b), sum = 0; int n = 0;
  if (ra > 0) { sum += ra; n++; }
  if (rb > 0) { sum += rb; n++; }
  if (!n) return -1.0f;
  float r = sum / n - EC_R_SERIES;
  return r < 1.0f ? 1.0f : r;
}
// How far the two drive directions disagree, as a fraction of their mean (0 = perfect; -1 = one side unreadable).
// With a settled sense node and clean pads they agree within about 1%.
static float ecAsymmetry(float a, float b) {
  float ra = ecOhmsA(a), rb = ecOhmsB(b);
  if (ra <= 0 || rb <= 0) return -1.0f;
  return fabsf(ra - rb) / (0.5f * (ra + rb));
}
// What goes in the packet (BTHome 0x56): uS/cm, with the top bit set while the pads still use the default cell
// constant (no CAL EC yet). The cloud reads a set top bit as "needs calibration". Real values cap at 32767.
static uint16_t ecWire(uint16_t us, bool calibrated) {
  uint16_t v = us > 32767 ? 32767 : us;
  return calibrated ? v : (uint16_t)(v | 0x8000);
}
// Bulk soil conductivity at the soil's own temperature, uS/cm: cell constant (1/cm) over the resistance.
static uint16_t ecMicroSiemens(float ohms, float k) {
  if (ohms <= 0) return 0;                           // open circuit: nothing conducts
  float us = k * 1.0e6f / ohms;
  return (uint16_t)(us > 65535.0f ? 65535 : lroundf(us));
}
// Soil NTC: NTC_PWR (D8) -> R5 10k -> NTC_SENSE (A1) -> NTC -> GND. Beta equation, 25 C reference.
// Returns false for a reading off either end (NTC open or shorted).
static bool ntcCelsius(float counts, float &tC) {
  if (counts < 40.0f || counts > 4055.0f) return false;
  float r = NTC_R_TOP * counts / (4095.0f - counts);
  tC = 1.0f / (1.0f / 298.15f + logf(r / NTC_R25) / NTC_BETA) - 273.15f;
  return tC > -40.0f && tC < 85.0f;
}
// CAL EC: the cell constant that makes this resistance read a standard solution's conductivity.
// refUs25 is the standard's value at 25 C (1413 uS/cm for 0.01 M KCl); it reads higher when warmer.
static float ecCellConstant(float ohms, float refUs25, float tC) {
  float refT = refUs25 * (1.0f + EC_ALPHA * (tC - 25.0f));
  return refT * ohms / 1.0e6f;
}
// ---- end soil math ----
#endif

#if LIGHT_SENSOR == LIGHT_I2C
// ---------------- I2C sensors ----------------
static bool i2cWrite(uint8_t addr, const uint8_t *d, uint8_t n) {
  Wire.beginTransmission(addr);
  Wire.write(d, n);
  return Wire.endTransmission() == 0;
}
static bool i2cRead(uint8_t addr, uint8_t *d, uint8_t n) {
  if (Wire.requestFrom(addr, (size_t)n) != n) return false;
  for (uint8_t i = 0; i < n; i++) d[i] = (uint8_t)Wire.read();
  return true;
}
static bool regWrite(uint8_t addr, uint8_t reg, uint8_t v) { uint8_t d[2] = {reg, v}; return i2cWrite(addr, d, 2); }
static bool regRead(uint8_t addr, uint8_t reg, uint8_t *d, uint8_t n) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;   // repeated start
  return i2cRead(addr, d, n);
}

// Sensirion SHT40/41/45 at 0x44. Idles at about 0.1 uA between readings, no standby command needed.
static const uint8_t SHT4X = 0x44;
static bool sht4xBegin() {
  uint8_t c = 0x94;                                   // soft reset
  if (!i2cWrite(SHT4X, &c, 1)) return false;
  delay(2);
  c = 0x89;                                           // read serial number: proves it is an SHT4x
  if (!i2cWrite(SHT4X, &c, 1)) return false;
  delay(2);
  uint8_t d[6];
  return i2cRead(SHT4X, d, 6) && crc8(d, 2) == d[2] && crc8(d + 3, 2) == d[5];
}
static bool sht4xRead(float &tempC, float &rh) {
  uint8_t c = 0xFD, d[6];                             // high repeatability, heater off
  if (!i2cWrite(SHT4X, &c, 1)) return false;
  delay(10);
  return i2cRead(SHT4X, d, 6) && sht4xConvert(d, tempC, rh);
}

// Aosong AHT20 at 0x38. Sleeps on its own after each measurement.
static const uint8_t AHT20 = 0x38;
static bool aht20Begin() {
  delay(40);                                          // power-on time
  uint8_t st;
  if (!i2cRead(AHT20, &st, 1)) return false;
  if (!(st & 0x08)) {                                 // not calibrated yet: initialise
    uint8_t init[3] = {0xBE, 0x08, 0x00};
    if (!i2cWrite(AHT20, init, 3)) return false;
    delay(10);
  }
  return true;
}
static bool aht20Read(float &tempC, float &rh) {
  uint8_t cmd[3] = {0xAC, 0x33, 0x00}, d[7];
  if (!i2cWrite(AHT20, cmd, 3)) return false;
  delay(80);
  for (uint8_t tries = 0; tries < 4; tries++) {
    if (!i2cRead(AHT20, d, 7)) return false;
    if (!(d[0] & 0x80)) return aht20Convert(d, tempC, rh);
    delay(10);                                        // still busy
  }
  return false;
}

// Lite-On LTR390 at 0x53: UV and ambient light, one measurement at a time, standby (~1 uA) in between.
static const uint8_t LTR390 = 0x53;
static bool ltr390Begin() {
  uint8_t id;
  if (!regRead(LTR390, 0x06, &id, 1) || (id >> 4) != 0x0B) return false;   // PART_ID 0xB2
  return regWrite(LTR390, 0x00, 0x00);                // standby
}
// uv: UVS mode, else ambient light. resCode 0 = 20-bit (400 ms), 2 = 18-bit (100 ms).
static bool ltr390Measure(bool uv, uint8_t gainCode, uint8_t resCode, uint32_t &counts) {
  uint8_t rateCode = resCode == 0 ? 4 : 2;            // 500 ms or 100 ms period, at least the conversion time
  uint16_t convMs = resCode == 0 ? 400 : 100;
  uint8_t st, d[3];
  if (!regWrite(LTR390, 0x04, (uint8_t)((resCode << 4) | rateCode)) || !regWrite(LTR390, 0x05, gainCode)) return false;
  regRead(LTR390, 0x07, &st, 1);                      // clear any old data-ready flag
  if (!regWrite(LTR390, 0x00, (uint8_t)(0x02 | (uv ? 0x08 : 0x00)))) return false;   // enable, mode
  delay(convMs + 20);
  bool ready = false;
  for (uint8_t i = 0; i < 10 && !ready; i++) {
    ready = regRead(LTR390, 0x07, &st, 1) && (st & 0x08);
    if (!ready) delay(20);
  }
  bool ok = ready && regRead(LTR390, uv ? 0x10 : 0x0D, d, 3);
  regWrite(LTR390, 0x00, 0x00);                       // back to standby
  if (!ok) return false;
  counts = (uint32_t)d[0] | ((uint32_t)d[1] << 8) | (((uint32_t)d[2] & 0x0F) << 16);
  return true;
}
static bool ltr390Lux(float &lux) {
  uint32_t c;
  if (!ltr390Measure(false, 1, 2, c)) return false;  // 3x, 18-bit: 0.2 lux steps up to ~52,000 lux
  if (c >= 250000) {                                  // near full scale: retry at 1x (up to ~157,000 lux)
    if (!ltr390Measure(false, 0, 2, c)) return false;
    lux = ltrLux(c, 0);
  } else lux = ltrLux(c, 1);
  return true;
}
static bool readUV(float &uvi) {
  uint32_t c;
  if (!ltrOk || !ltr390Measure(true, 4, 0, c)) return false;   // 18x, 20-bit: the datasheet's UV calibration point
  uvi = ltrUvIndex(c);
  if (uvi > 25.5f) uvi = 25.5f;                       // BTHome u8 x0.1
  return true;
}
#else
static bool readUV(float &) { return false; }
#endif

// ---- DHT read (v0.13.5) ----
// On the ESP32 (the hub and the Nano test node) the DHT library reads with interrupts off, times each pulse by
// counting loop passes (about 100 ms per pulse on this chip) and doesn't stop at the first miss. One stumble by
// the sensor kept interrupts off for seconds, and the interrupt watchdog restarted the hub. This read times each
// pulse in microseconds and stops at the first one that runs long: interrupts are off for at most about 12 ms.
// The nRF52 keeps the library read, which leaves interrupts on there.
#if defined(ARDUINO_ARCH_ESP32)
static uint32_t dhtLevelUs(int level, uint32_t maxUs) {     // how long the line stays at level, in us; 0 = too long
  uint32_t t0 = micros();
  while (digitalRead(PIN_DHT) == level) if (micros() - t0 > maxUs) return 0;
  return micros() - t0 + 1;
}
static bool dhtSample(float &rh, float &tempC, bool) {
  uint8_t d[5] = {0, 0, 0, 0, 0};
  pinMode(PIN_DHT, INPUT_PULLUP);
  delay(1);
  pinMode(PIN_DHT, OUTPUT);
  digitalWrite(PIN_DHT, LOW);
  if (DHT_TYPE == DHT11) delay(20); else delayMicroseconds(1100);   // start signal
  pinMode(PIN_DHT, INPUT_PULLUP);                    // release: the sensor answers within 40 us
  noInterrupts();
  bool ok = dhtLevelUs(HIGH, 200) && dhtLevelUs(LOW, 150) && dhtLevelUs(HIGH, 150);
  for (uint8_t i = 0; ok && i < 40; i++) {           // each bit: about 50 us low, then 27 us (0) or 70 us (1) high
    uint32_t lo = dhtLevelUs(LOW, 150), hi = lo ? dhtLevelUs(HIGH, 150) : 0;
    ok = lo && hi;
    d[i / 8] = (uint8_t)((d[i / 8] << 1) | (hi > lo ? 1 : 0));
  }
  interrupts();
  if (!ok || (uint8_t)(d[0] + d[1] + d[2] + d[3]) != d[4]) return false;
  if (DHT_TYPE == DHT11) {                           // same conversions as the library
    rh = d[0] + d[1] * 0.1f;
    tempC = d[2];
    if (d[3] & 0x80) tempC = -1 - tempC;
    tempC += (d[3] & 0x0F) * 0.1f;
  } else {
    rh = ((d[0] << 8) | d[1]) * 0.1f;
    tempC = (((d[2] & 0x7F) << 8) | d[3]) * 0.1f;
    if (d[2] & 0x80) tempC = -tempC;
  }
  return true;
}
#else
static bool dhtSample(float &rh, float &tempC, bool force) {
  rh = dht.readHumidity(force);
  tempC = dht.readTemperature(false, force);
  return finite32(rh) && finite32(tempC);
}
#endif

static bool readDHT(float &tempC, float &rh) {
  float h = 0, t = 0;
  bool ok = dhtSample(h, t, false);
  if (!ok) {
    delay(50);                                       // one retry: a radio event can disturb the 4 ms bit stream
    ok = dhtSample(h, t, true);
  }
  if (!ok || !finite32(h) || !finite32(t) || !(h >= 0 && h <= 100) || !(t >= -40 && t <= 80)) return false;
  tempC = t;
  rh = h;
  return true;
}

// Best temperature/humidity source found at boot.
static bool readAir(float &tempC, float &rh) {
#if LIGHT_SENSOR == LIGHT_I2C
  if (shtOk) return sht4xRead(tempC, rh);
  if (ahtOk) return aht20Read(tempC, rh);
#endif
#if GW_EVT1
  return false;                                      // no DHT11 fallback on EVT1 (D10 is OSC_EN)
#else
  return readDHT(tempC, rh);
#endif
}

// ---------------- battery helpers (v0.13) ----------------
// The CPU sleeps in delay() (FreeRTOS idle on the XIAO), so these waits cost almost nothing.
static void sleepUntil(uint32_t t) {
  int32_t left = (int32_t)(t - millis());
  if (left > 0) delay((uint32_t)left);
}

// True when the air reading comes from the DHT11 (no SHT4x or AHT20 found on I2C).
static bool dhtInUse() {
#if GW_EVT1
  return false;                                      // no DHT11 on EVT1, and D10 is OSC_EN: never drive it as a DHT pin
#elif LIGHT_SENSOR == LIGHT_I2C
  return !shtOk && !ahtOk;
#else
  return true;
#endif
}

// DHT11 power from PIN_DHT_POWER. If its VCC is still on 3V3 this does nothing harmful: the pin just has
// nothing on it, and the sensor stays powered as before.
static void dhtPowerOn() {
#if !GW_EVT1
  digitalWrite(PIN_DHT_POWER, HIGH);
#endif
  dhtOnAt = millis();
}
static void dhtPowerOff() {
#if !GW_EVT1
  digitalWrite(PIN_DHT_POWER, LOW);
  pinMode(PIN_DHT, INPUT);    // the DHT library leaves its internal pull-up on, which would feed an unpowered sensor
#endif
}

// This cycle's air reading. With the DHT11: wait out its power-up time (the soil and light readings already ran
// meanwhile), read once, read again DHT_SECOND_MS later and send that one, then power it off.
static bool readAirCycle(float &tempC, float &rh) {
  if (!dhtInUse()) return readAir(tempC, rh);
  sleepUntil(dhtOnAt + DHT_WARMUP_MS);
  dht1Ok = readDHT(dht1T, dht1H);
  bool ok = dht1Ok;
  tempC = dht1T; rh = dht1H;
  if (DHT_SECOND_MS) {
    delay(DHT_SECOND_MS);
    ok = readDHT(tempC, rh);
  }
  dhtPowerOff();
  return ok;
}

#if GW_NRF52 && !GW_DVT1
// The XIAO nRF52840's 2 MB QSPI flash (P25Q16H) isn't used: calibration and the link key live in the nRF52's
// own flash. Left alone it idles in standby at about 20 uA, more than the rest of the sleeping board. Send it
// Deep Power-Down (0xB9) over plain SPI on its pins (P0.21 SCK, P0.25 CS, P0.20 IO0, P0.22 IO2/WP#,
// P0.23 IO3/HOLD#), then leave it deselected. It sleeps until the next power cycle; every boot sends it again.
static void flashSleep() {
  const uint32_t CS = 25, SCK = 21, IO0 = 20, IO2 = 22, IO3 = 23;
  const uint32_t OUT = (GPIO_PIN_CNF_DIR_Output << GPIO_PIN_CNF_DIR_Pos) |
                       (GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos);
  NRF_P0->OUTSET = (1UL << CS) | (1UL << IO2) | (1UL << IO3);   // deselected, write-protect and hold inactive
  NRF_P0->OUTCLR = (1UL << SCK) | (1UL << IO0);
  NRF_P0->PIN_CNF[CS] = OUT; NRF_P0->PIN_CNF[SCK] = OUT; NRF_P0->PIN_CNF[IO0] = OUT;
  NRF_P0->PIN_CNF[IO2] = OUT; NRF_P0->PIN_CNF[IO3] = OUT;
  delayMicroseconds(50);
  NRF_P0->OUTCLR = 1UL << CS;
  delayMicroseconds(1);
  for (int8_t b = 7; b >= 0; b--) {                 // SPI mode 0, MSB first: set data, then a rising clock edge
    if ((0xB9 >> b) & 1) NRF_P0->OUTSET = 1UL << IO0; else NRF_P0->OUTCLR = 1UL << IO0;
    delayMicroseconds(1);
    NRF_P0->OUTSET = 1UL << SCK;
    delayMicroseconds(1);
    NRF_P0->OUTCLR = 1UL << SCK;
  }
  delayMicroseconds(1);
  NRF_P0->OUTSET = 1UL << CS;                        // the command runs when CS goes high
  delayMicroseconds(20);
}
#endif

// SETTLE: the capacitive probe's output every 10 ms for 500 ms after power-up, to choose CAP_SETTLE_MS from
// data. Prints "SETTLE ms:count ..." and the first time after which every sample stays within 8 counts of the
// 500 ms value. CAP_SETTLE_MS is 150 and factory calibration was taken at 150: if you shorten it, recalibrate.
static void settleTest() {
  static const uint8_t N = 51;
  uint16_t v[N];
  digitalWrite(PIN_CAP_POWER, HIGH);
  uint32_t t0 = millis();
  for (uint8_t i = 0; i < N; i++) {
    sleepUntil(t0 + 10UL * i);
    v[i] = avgRead(PIN_CAP_AOUT, OVERSAMPLE);
  }
  digitalWrite(PIN_CAP_POWER, LOW);
  int settled = 0;
  for (int i = N - 1; i >= 0; i--) {
    if (abs((int)v[i] - (int)v[N - 1]) > 8) { settled = (i + 1) * 10; break; }
  }
  Serial.print("SETTLE ms:count");
  for (uint8_t i = 0; i < N; i++) Serial.printf(" %u:%u", 10u * i, v[i]);
  Serial.printf("\nSETTLE settled_ms=%d final=%u now_ms=%u OK\n", settled, v[N - 1], (unsigned)CAP_SETTLE_MS);
}

// Photoresistor on a divider: D7 (VDD) -> LDR -> A5 -> LDR_FIXED_OHMS -> GND.
// The ADC is referenced to VDD, so adc/4095 = Rf / (R + Rf) whatever the supply voltage.
__attribute__((unused)) static float ldrLux(uint16_t adc) {
  if (adc < 1) return 0.0f;                          // darker than about 0.1 lux, or the LDR is unplugged
  if (adc > 4094) adc = 4094;                        // saturated: brighter than the 1k divider can resolve
  float r = LDR_FIXED_OHMS * (4095.0f - adc) / adc;  // LDR resistance, ohms
  return 10.0f * powf(LDR_R10_OHMS / r, 1.0f / LDR_GAMMA);
}

#if LIGHT_SENSOR == LIGHT_I2C
// VEML7700 with automatic gain and integration time, so it covers a dim corner (a few lux)
// through direct sun (~100,000 lux) without saturating; shut down (0.5 uA) between readings.
// Falls back to the LTR390's ambient light sensor. Returns false if neither is fitted.
// Vishay corrected the resolution in both datasheets (VEML7700 and VEML6030 rev 1.8, 2024): 0.0042 lux per count at
// gain 2 and 800 ms, not the 0.0036 that the Adafruit library still uses, so the library's lux reads about 14% low.
// The lux is worked out here from the raw count, linear, as the datasheet gives it (v0.14.1). The app note's 4th-order
// "correction" is left out: applied to lux it runs past the part's own 140,000 lux full scale from about 20,000 lux (and adds 7% at 1,000, 48% at
// 10,000), so it can't be meant that way. Check bright-light linearity against a lux meter on EVT1 instead.
static const float VEML_RES = 0.0042f;               // lux per count at gain 2, 800 ms (Vishay doc 84366 rev 1.8 / 84286)
static float vemlLux(uint16_t als, float gain, int itMs) {
  if (gain <= 0 || itMs <= 0) return -1.0f;
  return als * VEML_RES * (800.0f / itMs) * (2.0f / gain);   // gain 1/8, 25 ms: 2.1504 lux per count, 140,925 full scale
}
// Its range (v0.21.4): one look at gain 1/8 and 100 ms, then straight to the range that suits it: 0.2 s in a lit room,
// 1 s in the dark. The library's auto range steps through them all and waits at each: 5 s in the dark, too long for the
// private link (GWL_SEND_AT_MS). Not its 800 ms: 0.0084 lux per count at 400 ms is plenty. Same aims as the library:
// over 100 counts where it can, and under 10,000, above which the part is less linear.
struct VemlRange {
  uint8_t gain, it; uint16_t ms; float x;
  static VemlRange look() { return {VEML7700_GAIN_1_8, VEML7700_IT_100MS, 100, 0.125f}; }
  static VemlRange pick(uint16_t c) {                // c: the count of the first look
    if (c > 20000)    return {VEML7700_GAIN_1_8, VEML7700_IT_25MS, 25, 0.125f};
    if (c > 10000)    return {VEML7700_GAIN_1_8, VEML7700_IT_50MS, 50, 0.125f};
    if (c > 100)      return look();
    if (c * 2 > 100)  return {VEML7700_GAIN_1_4, VEML7700_IT_100MS, 100, 0.25f};
    if (c * 8 > 100)  return {VEML7700_GAIN_1, VEML7700_IT_100MS, 100, 1.0f};
    if (c * 16 > 100) return {VEML7700_GAIN_2, VEML7700_IT_100MS, 100, 2.0f};
    if (c * 32 > 100) return {VEML7700_GAIN_2, VEML7700_IT_200MS, 200, 2.0f};
    return {VEML7700_GAIN_2, VEML7700_IT_400MS, 400, 2.0f};
  }
  uint16_t count() const {
    veml.enable(false);                              // set while it is shut down: no old measurement to wait for
    veml.setGain(gain);
    veml.setIntegrationTime(it, false);
    veml.enable(true);
    delay(2 * ms);                                   // twice its time, as the library does
    uint16_t c = veml.readALS(false);
    veml.enable(false);
    return c;
  }
};
static bool readLight(float &lux) {
  float v;
  if (vemlOk) {
    uint16_t c = VemlRange::look().count();
    VemlRange r = VemlRange::pick(c);
    if (r.gain != VEML7700_GAIN_1_8 || r.it != VEML7700_IT_100MS) c = r.count();
    v = vemlLux(c, r.x, r.ms);
  } else if (!ltrOk || !ltr390Lux(v)) return false;
  if (!finite32(v) || v < 0 || v > 140000) return false;
  lux = v;
  return true;
}
#else
// GL5539: power the divider, let the ADC input settle, read, power off.
static bool readLight(float &lux) {
  digitalWrite(PIN_LDR_POWER, HIGH);
  delay(LDR_SETTLE_MS);
  ldrAdc = avgRead(PIN_LDR_SENSE, OVERSAMPLE);
  digitalWrite(PIN_LDR_POWER, LOW);
  float v = ldrLux(ldrAdc);
  if (!finite32(v)) return false;
  lux = v > 140000.0f ? 140000.0f : v;
  return true;
}
#endif

// ---------------- flash storage ----------------
// XIAO: files in the nRF52's internal LittleFS. Nano ESP32: NVS (Preferences), because the Nano's default
// partition table has no LittleFS partition. Same records, same checks, either way.
#if GW_NRF52
static void storeBegin() { InternalFS.begin(); }
static bool storeRead(const char *path, void *buf, size_t n) {
  File f(InternalFS);
  if (!f.open(path, FILE_O_READ)) return false;
  bool ok = f.read(buf, n) == (int)n;
  f.close();
  return ok;
}
static bool storeWrite(const char *path, const void *buf, size_t n) {
  InternalFS.remove(path);                           // FILE_O_WRITE appends, so start fresh
  File f(InternalFS);
  if (!f.open(path, FILE_O_WRITE)) return false;
  bool ok = f.write((const uint8_t *)buf, n) == n;
  f.close();
  return ok;
}
static void storeRemove(const char *path) { InternalFS.remove(path); }
#else
static Preferences prefs;
static const char *prefKey(const char *path) { return path[0] == '/' ? path + 1 : path; }   // NVS keys: 15 chars max
static void storeBegin() { prefs.begin("groundwell", false); }
static bool storeRead(const char *path, void *buf, size_t n) {
  return prefs.isKey(prefKey(path)) && prefs.getBytes(prefKey(path), buf, n) == n;
}
static bool storeWrite(const char *path, const void *buf, size_t n) { return prefs.putBytes(prefKey(path), buf, n) == n; }
static void storeRemove(const char *path) { if (prefs.isKey(prefKey(path))) prefs.remove(prefKey(path)); }
#endif

#if GW_NRF52 || GW_EVT1
// Leave USB long enough for the computer to notice (v0.17.2): then it finds the port again after the restart, as it
// does after the reset button, where the bootloader waits 500 ms with USB off. On a coin cell there is no wait.
static const uint32_t USB_GONE_MS = 600;
static void leaveUsb() {
#if GW_NRF52
  if (!NRF_USBD->USBPULLUP) return;                  // not on USB
  NRF_USBD->USBPULLUP = 0;                           // the computer sees the board unplugged
  __DSB();
  delay(USB_GONE_MS);
#endif
}
#endif

#if GW_EVT1
// ---------------- EVT1 soil readings ----------------
// Moisture electrode: a 2 MHz square wave from D3 through R1 (10k) into the electrode, with a 1N4148 / 1 nF / 1M
// peak detector on A2 (after b-parasite). Wetter soil adds capacitance and shrinks the wave, so the count falls
// as the soil gets wetter, like the v2.0 probe. The PWM peripheral runs only for the few ms of the reading.
static uint16_t readElectrode() {
  HardwarePWM &pwm = HwPWM3;                         // PWM0..2 are left for analogWrite() and tone()
  pwm.setClockDiv(PWM_PRESCALER_PRESCALER_DIV_1);    // 16 MHz
  pwm.setMaxValue(MOIST_PWM_TOP);
  pwm.addPin(PIN_MOIST_DRV);
  pwm.writePin(PIN_MOIST_DRV, MOIST_PWM_TOP / 2);    // 50% duty
  delay(MOIST_SETTLE_MS);
  uint16_t v = avgRead(PIN_MOIST_ADC, OVERSAMPLE);
  if (MOIST_VDD_SLOPE != 0.0f) {                     // the peak detector's diode drop is not ratiometric: normalise to MOIST_VDD_REF
    float adj = (float)v + MOIST_VDD_SLOPE * (MOIST_VDD_REF - readVDD());
    v = (uint16_t)(adj < 0.0f ? 0.0f : adj > 4095.0f ? 4095.0f : adj + 0.5f);
  }
  pwm.removePin(PIN_MOIST_DRV);
  pwm.stop();
  pinMode(PIN_MOIST_DRV, OUTPUT);
  digitalWrite(PIN_MOIST_DRV, LOW);
  return v;                                          // 0..4095 of VDD
}

// EC pads: drive one way, sample, flip, sample, EC_FLIPS times, so the pads see no net DC (no plating, no drift).
// Both drive pins end low: no current flows between readings.
// (No default arguments here: the Arduino builder's generated prototypes would repeat them and fail to compile.)
static float readSoilOhmsAB(float &ma, float &mb) {
  uint32_t sa = 0, sb = 0;
  adcRead(PIN_EC_SENSE);                             // connect the ADC to the sense pin first
  for (uint8_t i = 0; i < EC_FLIPS; i++) {
    digitalWrite(PIN_EC_DRV_B, LOW);  digitalWrite(PIN_EC_DRV_A, HIGH);
    delayMicroseconds(EC_SETTLE_US);
    sa += adcRead(PIN_EC_SENSE);
    digitalWrite(PIN_EC_DRV_A, LOW);  digitalWrite(PIN_EC_DRV_B, HIGH);
    delayMicroseconds(EC_SETTLE_US);
    sb += adcRead(PIN_EC_SENSE);
  }
  digitalWrite(PIN_EC_DRV_B, LOW);
  ma = (float)sa / EC_FLIPS;
  mb = (float)sb / EC_FLIPS;
  return ecSoilOhms(ma, mb);
}
static float readSoilOhms() { float a, b; return readSoilOhmsAB(a, b); }

static bool readSoilTemp(float &tC) {
  digitalWrite(PIN_NTC_POWER, HIGH);
  delay(NTC_SETTLE_MS);
  uint16_t c = avgRead(PIN_NTC_SENSE, OVERSAMPLE);
  digitalWrite(PIN_NTC_POWER, LOW);
  return ntcCelsius(c, tC);
}

static uint32_t ecCheck(const EcCal &c) { uint32_t u; memcpy(&u, &c.k, 4); return u ^ 0x5A5AA5A5u; }
static void loadEcCal() {
  EcCal c;
  ecCalOk = storeRead(EC_FILE, &c, sizeof c) && c.magic == EC_MAGIC && c.check == ecCheck(c) && c.k >= EC_K_MIN && c.k <= EC_K_MAX;
  ecK = ecCalOk ? c.k : EC_K_DEFAULT;
}
// CAL EC <uS/cm>: stake in a conductivity standard up to the soil line (1413 uS/cm at 25 C is the usual one).
static void calEc(unsigned refUs) {
  if (refUs < 100 || refUs > 20000) { Serial.println("CAL EC FAIL reason=standard_out_of_range (100 to 20000 uS/cm)"); return; }
  float ohms = 0, tSum = 0;
  uint8_t tN = 0;
  for (uint8_t i = 0; i < 8; i++) {                  // 8 readings over about 2 s
    float r = readSoilOhms(), t;
    if (r <= 0) { Serial.println("CAL EC FAIL reason=open_circuit (are the pads in the solution?)"); return; }
    ohms += r / 8;
    if (readSoilTemp(t)) { tSum += t; tN++; }
    delay(250);
  }
  bool tOk = tN > 0;
  float tC = tOk ? tSum / tN : 25.0f;
  if (!tOk) Serial.println("CAL EC note: soil temperature failed, assuming 25 C");
  float k = ecCellConstant(ohms, (float)refUs, tC);
  if (k < EC_K_MIN || k > EC_K_MAX) { Serial.printf("CAL EC FAIL reason=cell_constant_out_of_range k=%.3f ohms=%.0f\n", k, ohms); return; }
  EcCal c = {EC_MAGIC, k, 0};
  c.check = ecCheck(c);
  if (!storeWrite(EC_FILE, &c, sizeof c)) { Serial.println("CAL EC FAIL reason=flash_write"); return; }
  loadEcCal();
  Serial.printf("CAL EC PASS k=%.4f ohms=%.0f temp=%.1f standard=%u saved\n", ecK, ohms, tC, refUs);
}

// Button SW1 (D9 to GND) is polled from the wait loop in loop(), four times a second (see the header).

// ---- button press (host-tested: tools/button_test.cpp; the hub has a word-for-word copy) ----
// One button, four actions, chosen by how long it is held and carried out when it is let go (v0.14.2, hub 0.15.6;
// the double click from node 0.20.0, hub 0.23.0):
//   click, under 3 s    BTN_CLICK   restart (after BTN_DOUBLE_MS, once it is clear no second click is coming)
//   double click        BTN_DOUBLE  "it's me": the app shows which plant or hub this is
//   held 3 to 10 s      BTN_HOLD    hub: open the setup hotspot; node: fast readings for 5 minutes
//   held 10 s or more   BTN_LONG    factory reset
// While it is held, step() returns BTN_MARK_HOLD once at 3 s and BTN_MARK_LONG once at 10 s, so the firmware can
// blink and the person knows when to let go. Acting on release means passing 3 s on the way to 10 s does nothing.
// A press held past 30 s is taken as a stuck or shorted button and does nothing when it ends, so a jammed case key
// never wipes a hub. Contact bounce: after a click the button is ignored for BTN_QUIET_MS (short, so a second click
// still counts); after a hold for BTN_QUIET_LONG_MS. clicked: a press came and went between two calls (the node's pin
// latch, which catches a click shorter than its poll); it counts only while the button is up and no press is being
// timed. A click waiting for its partner (pend) wants the caller to poll often: the node polls every 20 ms then.
// A click followed by a hold is a hold: the waiting click is dropped.
enum BtnEvent : uint8_t { BTN_NONE, BTN_MARK_HOLD, BTN_MARK_LONG, BTN_CLICK, BTN_HOLD, BTN_LONG, BTN_DOUBLE };
static const uint32_t BTN_HOLD_MS = 3000, BTN_LONG_MS = 10000, BTN_STUCK_MS = 30000;
static const uint32_t BTN_MIN_MS = 30, BTN_QUIET_MS = 60, BTN_QUIET_LONG_MS = 400, BTN_DOUBLE_MS = 600;
// A member function, not a free one: the Arduino build writes prototypes for free functions above every type, and
// "BtnEvent btnStep(...)" then fails to compile ("BtnEvent does not name a type").
struct BtnState {                                   // zero it to start
  bool held, ended, longEnd, pend; uint8_t marks; uint32_t since, endedAt, pendAt;
  BtnEvent shortPress(uint32_t now) {               // a click ended: the first of two, or the second
    if (pend && now - pendAt <= BTN_DOUBLE_MS) { pend = false; return BTN_DOUBLE; }
    pend = true; pendAt = now;
    return BTN_NONE;
  }
  BtnEvent step(bool down, bool clicked, uint32_t now) {
    bool quiet = ended && now - endedAt < (longEnd ? BTN_QUIET_LONG_MS : BTN_QUIET_MS);
    if (down) {
      if (!held) {
        if (quiet) return BTN_NONE;                     // bounce just after the last press
        held = true; since = now; marks = 0;
        return BTN_NONE;
      }
      uint32_t t = now - since;
      if (t >= BTN_HOLD_MS) pend = false;               // a click, then a hold: the hold counts, not the click
      if (t >= BTN_STUCK_MS) return BTN_NONE;
      if (t >= BTN_LONG_MS && marks < 2) { marks = 2; return BTN_MARK_LONG; }
      if (t >= BTN_HOLD_MS && marks < 1) { marks = 1; return BTN_MARK_HOLD; }
      return BTN_NONE;
    }
    if (held) {                                       // let go: decide by how long it was held
      held = false;
      ended = true; endedAt = now;
      uint32_t t = now - since;
      longEnd = t >= BTN_HOLD_MS;
      if (t >= BTN_STUCK_MS) return BTN_NONE;
      if (t >= BTN_LONG_MS) return BTN_LONG;
      if (t >= BTN_HOLD_MS) return BTN_HOLD;
      return t >= BTN_MIN_MS ? shortPress(now) : BTN_NONE;   // shorter: a glitch on the line, not a press
    }
    if (clicked && !quiet) { ended = true; endedAt = now; longEnd = false; return shortPress(now); }
    if (pend && now - pendAt > BTN_DOUBLE_MS) { pend = false; return BTN_CLICK; }   // no second click came
    return BTN_NONE;
  }
};
// ---- end button press ----

#if GW_EVT1
// The pin's SENSE latch (nRF52840): with SENSE set to low, the GPIO port sets a LATCH bit when the pin goes low and
// keeps it until it is cleared, even if the pin has gone high again. Reading it at each 250 ms poll catches a click
// shorter than the poll, with no interrupt and no extra current (the GPIOTE interrupt costs about 11 uA, see the header).
#if GW_NRF52
static NRF_GPIO_Type *btnPort = nullptr;
static uint32_t btnBit = 0;
static void buttonBegin() {
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  uint32_t p = g_ADigitalPinMap[PIN_BUTTON];         // D9 is P1.14 on the XIAO nRF52840
  btnPort = p >= 32 ? NRF_P1 : NRF_P0;
  btnBit = 1UL << (p & 31);
  uint32_t cnf = btnPort->PIN_CNF[p & 31] & ~GPIO_PIN_CNF_SENSE_Msk;
  btnPort->PIN_CNF[p & 31] = cnf | (GPIO_PIN_CNF_SENSE_Low << GPIO_PIN_CNF_SENSE_Pos);
  btnPort->LATCH = btnBit;                           // write 1 to clear
}
static bool buttonLatched() {
  if (!btnPort || !(btnPort->LATCH & btnBit)) return false;
  btnPort->LATCH = btnBit;
  return true;
}
#else
static void buttonBegin() { pinMode(PIN_BUTTON, INPUT_PULLUP); }
static bool buttonLatched() { return false; }
#endif
static void blink(int pin, int n) {                  // LEDs are active-low
  for (int i = 0; i < n; i++) { digitalWrite(pin, LOW); delay(120); digitalWrite(pin, HIGH); if (i + 1 < n) delay(120); }
}
#if GW_NRF52
// A short flash (v0.19.0): the light costs a few mA, so 30 ms rather than a blink where it repeats on a coin cell.
static void flash(int n) {
  for (int i = 0; i < n; i++) { digitalWrite(LED_GREEN, LOW); delay(30); digitalWrite(LED_GREEN, HIGH); if (i + 1 < n) delay(150); }
}
#endif
// "It's me" (v0.20.0): one long glow, unlike any other pattern. 0.7 s of light, only when someone double clicks.
static void glow() {
#if GW_NRF52
  digitalWrite(LED_GREEN, LOW); delay(700); digitalWrite(LED_GREEN, HIGH);
#endif
}
#if GW_NRF52
// Waiting for a hub: no link key, and inside the window after a restart in which a hub may link it. A double flash every
// 2 s, for 10 minutes at most: 18 s of light in all. Not while the button is held: its own blinks count then.
static const uint32_t WAIT_FLASH_MS = 2000;
static void waitingLight(bool held) {
  static uint32_t last = 0;
  if (keyOk || millis() >= DFU_WINDOW_MS || held || millis() - last < WAIT_FLASH_MS) return;
  last = millis();
  flash(2);
}
#endif
// What the last start ran, in flash, so a start on a new version is known for what it is: an update that worked.
static void sayStarted() {
  char was[24] = "";
  bool known = storeRead(VER_FILE, was, sizeof was);
  was[sizeof was - 1] = 0;
  bool updated = known ? strcmp(was, fwText) != 0 : keyOk;   // no record but linked: it came from a version before 0.16.0
  if (!known || updated) storeWrite(VER_FILE, fwText, sizeof fwText);
  if (updated) Serial.printf("Updated from %s to %s\n", known ? was : "an older version", fwText);
  blink(LED_GREEN, updated ? 6 : 1);
}
// Click: restart, the same as the reset button (the 10-minute link and update window opens again).
// Held 10 s: factory reset. The node forgets its hub (the link key) and restarts, so the next hub to reach it in the
// 10 minutes links it. Its factory calibration stays: a node must ship, and stay, calibrated without a plant.
static void buttonRestart(bool wipe) {
  if (wipe) {
#if GW_NRF52
    storeRemove(KEY_FILE);
    keyOk = false;
#endif
    storeRemove(SET_FILE);                           // v0.15.0: settings back to their defaults too
    Serial.println("Button held 10 s: factory reset (hub link and settings forgotten, calibration kept). Restarting.");
    blink(LED_GREEN, 3);
  } else {
    Serial.println("Button: restarting");
  }
  Serial.flush();
  delay(100);
  leaveUsb();
#if GW_NRF52
  NVIC_SystemReset();
#else
  ESP.restart();
#endif
}
#endif

// ---- cal math (host-tested: tools/cal_math_test.cpp) ----
// Mean and spread (largest minus smallest) of n samples.
static void calStats(const float *v, uint8_t n, float &mean, float &spread) {
  float sum = 0, lo = v[0], hi = v[0];
  for (uint8_t i = 0; i < n; i++) { sum += v[i]; if (v[i] < lo) lo = v[i]; if (v[i] > hi) hi = v[i]; }
  mean = sum / n;
  spread = hi - lo;
}
// CAL LUX: the scale that makes the measured light read the reference. Returns nullptr if it is fine, else why not.
static const char *calLuxCheck(float ref, float measured, float spread, float &scale) {
  scale = 1.0f;
  if (!(ref >= LUX_CAL_MIN && ref <= LUX_CAL_MAX)) return "reference_out_of_range";
  if (!(measured > 1.0f)) return "no_light_measured";
  if (spread > 0.05f * measured) return "light_unsteady";
  scale = ref / measured;
  if (!(scale >= LUX_SCALE_MIN && scale <= LUX_SCALE_MAX)) return "scale_out_of_range";
  return nullptr;
}
// CAL AIRT / CAL SOILT: offset = reference - measured, no larger than maxOff, and the readings steady to 0.3 C.
static const char *calOffsetCheck(float ref, float measured, float spread, float maxOff, float &off) {
  off = 0.0f;
  if (!(ref > -20.0f && ref < 60.0f)) return "reference_out_of_range";
  if (!(spread <= 0.3f)) return "temperature_unsteady";
  off = ref - measured;
  if (!(fabsf(off) <= maxOff)) return "offset_too_large";
  return nullptr;
}
// ---- end cal math ----

// ---------------- EVT1 calibration extras (v0.14.0) ----------------
// One small record, CAL2_FILE: the light scale and the two temperature offsets, each present only if its command ran.
static uint32_t cal2Sum(const Cal2 &c) {
  uint32_t a, b, d;
  memcpy(&a, &c.luxScale, 4); memcpy(&b, &c.airTOff, 4); memcpy(&d, &c.soilTOff, 4);
  return (a ^ (b * 2654435761u) ^ (d * 40503u) ^ (c.mask * 2246822519u)) ^ 0x5A5AA5A5u;
}
static void loadCal2() {
  Cal2 c;
  bool ok = storeRead(CAL2_FILE, &c, sizeof c) && c.magic == CAL2_MAGIC && c.check == cal2Sum(c);
  cal2Mask = 0; luxScale = 1.0f; airTOff = 0.0f; soilTOff = 0.0f;
  if (!ok) return;
  if ((c.mask & CM_LUX)   && c.luxScale >= LUX_SCALE_MIN && c.luxScale <= LUX_SCALE_MAX)    { cal2Mask |= CM_LUX;   luxScale = c.luxScale; }
  if ((c.mask & CM_AIRT)  && fabsf(c.airTOff) <= T_OFF_MAX)                                 { cal2Mask |= CM_AIRT;  airTOff = c.airTOff; }
  if ((c.mask & CM_SOILT) && fabsf(c.soilTOff) <= SOILT_OFF_MAX)                            { cal2Mask |= CM_SOILT; soilTOff = c.soilTOff; }
}
static bool saveCal2() {
  if (!cal2Mask) { storeRemove(CAL2_FILE); return true; }
  Cal2 c = {CAL2_MAGIC, cal2Mask, luxScale, airTOff, soilTOff, 0};
  c.check = cal2Sum(c);
  return storeWrite(CAL2_FILE, &c, sizeof c);
}
static uint32_t calMask() { return (calOk ? CM_MOIST : 0) | (ecCalOk ? CM_EC : 0) | cal2Mask; }

// n samples of one channel, 1 s apart (the soil NTC and the air sensor are slow to settle, light is steady or it isn't).
// which: 0 light (raw lux), 1 air temperature, 2 soil temperature. Returns how many samples were good.
static uint8_t calSample(uint8_t which, float *out, uint8_t n) {
  uint8_t got = 0;
  for (uint8_t i = 0; i < n; i++) {
    float v = 0, h = 0;
    bool ok = which == 0 ? readLight(v) : which == 1 ? readAir(v, h) : readSoilTemp(v);
    if (ok) out[got++] = v;
    if (i + 1 < n) delay(1000);
  }
  return got;
}
static void calLux(float ref) {
  float v[5], mean = 0, spread = 0, scale = 1.0f;
  uint8_t n = calSample(0, v, 5);
  if (n < 4) { Serial.println("CAL LUX FAIL reason=light_sensor_not_answering"); return; }
  calStats(v, n, mean, spread);
  const char *why = calLuxCheck(ref, mean, spread, scale);
  if (why) { Serial.printf("CAL LUX FAIL reason=%s ref=%.1f measured=%.1f spread=%.1f scale=%.3f\n", why, ref, mean, spread, scale); return; }
  luxScale = scale; cal2Mask |= CM_LUX;
  if (!saveCal2()) { Serial.println("CAL LUX FAIL reason=flash_write"); return; }
  Serial.printf("CAL LUX PASS scale=%.4f measured=%.1f ref=%.1f saved\n", luxScale, mean, ref);
}
static void calTemp(bool soil, float ref) {
  const char *name = soil ? "SOILT" : "AIRT";
  float v[5], mean = 0, spread = 0, off = 0;
  uint8_t n = calSample(soil ? 2 : 1, v, 5);
  if (n < 4) { Serial.printf("CAL %s FAIL reason=sensor_not_answering\n", name); return; }
  calStats(v, n, mean, spread);
  const char *why = calOffsetCheck(ref, mean, spread, soil ? SOILT_OFF_MAX : T_OFF_MAX, off);
  if (why) { Serial.printf("CAL %s FAIL reason=%s ref=%.2f measured=%.2f spread=%.2f offset=%+.2f\n", name, why, ref, mean, spread, off); return; }
  if (soil) { soilTOff = off; cal2Mask |= CM_SOILT; } else { airTOff = off; cal2Mask |= CM_AIRT; }
  if (!saveCal2()) { Serial.printf("CAL %s FAIL reason=flash_write\n", name); return; }
  Serial.printf("CAL %s PASS offset=%+.2f measured=%.2f ref=%.2f saved\n", name, off, mean, ref);
}
static void calClearExtra(uint32_t bit, const char *name) {
  cal2Mask &= ~bit;
  if (bit == CM_LUX) luxScale = 1.0f; else if (bit == CM_AIRT) airTOff = 0.0f; else soilTOff = 0.0f;
  Serial.printf("CAL %s CLEARED %s\n", name, saveCal2() ? "OK" : "FAIL reason=flash_write");
}
static void calShow() {
  Serial.printf("CAL SHOW moist=%s air=%u water=%u ec=%s k=%.4f lux=%s luxscale=%.4f airt=%s airt_off=%+.2f soilt=%s soilt_off=%+.2f mask=%02lx OK\n",
                calOk ? "yes" : "no", calOk ? cal.air : 0, calOk ? cal.water : 0, ecCalOk ? "yes" : "no", ecK,
                (cal2Mask & CM_LUX) ? "yes" : "no", luxScale, (cal2Mask & CM_AIRT) ? "yes" : "no", airTOff,
                (cal2Mask & CM_SOILT) ? "yes" : "no", soilTOff, (unsigned long)calMask());
}

// READ [n]: n readings of every channel, 1 s apart, averaged. Raw and calibrated values on one line, for the
// fixture script (verification against references, the EC-vs-moisture bench study, supply sweeps). "na" = no reading.
static void readCommand(unsigned n) {
  if (n < 1) n = 5;
  if (n > 30) n = 30;
  double sVdd = 0, sCap = 0, sLux = 0, sAir = 0, sRh = 0, sOhm = 0, sSoil = 0, sAsym = 0;
  unsigned nVdd = 0, nCap = 0, nLux = 0, nAir = 0, nOhm = 0, nSoil = 0, nAsym = 0;
  for (unsigned i = 0; i < n; i++) {
    float v = readVDD();                         sVdd += v; nVdd++;
    sCap += readCapacitive();                    nCap++;
    float lx;     if (v >= LIGHT_MIN_VDD && readLight(lx)) { sLux += lx; nLux++; }
    float t, h;   if (readAir(t, h)) { sAir += t; sRh += h; nAir++; }
    float ea, eb, o = readSoilOhmsAB(ea, eb);    if (o > 0) { sOhm += o; nOhm++; }
    float as = ecAsymmetry(ea, eb);              if (as >= 0) { sAsym += as; nAsym++; }
    float st;     if (readSoilTemp(st)) { sSoil += st; nSoil++; }
    if (i + 1 < n) delay(1000);
  }
  char f[24];
  Serial.printf("READ n=%u", n);
  if (nVdd)  Serial.printf(" vdd=%.3f", sVdd / nVdd);
  if (nCap)  { float c = (float)(sCap / nCap); Serial.printf(" cap=%.1f", c); if (calOk) Serial.printf(" cap_pct=%.2f", probeScaleX100((uint16_t)(c + 0.5f)) / 100.0f); }
  if (nAir)  Serial.printf(" air_c_raw=%.2f air_c=%.2f rh=%.2f", sAir / nAir, sAir / nAir + airTOff, sRh / nAir);
  if (nLux)  Serial.printf(" lux_raw=%.1f lux=%.1f", sLux / nLux, sLux / nLux * luxScale);
  if (nOhm)  { float o = (float)(sOhm / nOhm); snprintf(f, sizeof f, "%.0f", o); Serial.printf(" ec_ohms=%s ec_us=%u", f, ecMicroSiemens(o, ecK)); }
  else       Serial.print(" ec_ohms=open ec_us=0");
  if (nAsym) Serial.printf(" ec_asym=%.1f%%", 100.0 * sAsym / nAsym);
  if (nSoil) Serial.printf(" soil_c_raw=%.2f soil_c=%.2f", sSoil / nSoil, sSoil / nSoil + soilTOff);
  Serial.printf(" nlux=%u nair=%u nsoil=%u OK\n", nLux, nAir, nSoil);
}

// SELFTEST: the first thing to run on a new board, in air, nothing connected to the stake. One line per check,
// then "SELFTEST RESULT PASS|FAIL". A WARN does not fail the board: it says what to look at.
static bool stLine(const char *name, bool ok, const char *detail, bool warn) {
  Serial.printf("SELFTEST %-9s %s %s\n", name, ok ? (warn ? "WARN" : "PASS") : "FAIL", detail);
  return ok;
}
static void selfTest() {
  char d[120];
  int bad = 0;
  float vdd = readVDD();
  snprintf(d, sizeof d, "vdd=%.3f V (USB 3.0 to 3.4, coin cell 2.0 to 3.2)", vdd);
  bad += !stLine("supply", vdd > 1.9f && vdd < 3.7f, d, false);
  bad += !stLine("sht40", shtOk, shtOk ? "answers at 0x44" : "no answer at 0x44: U2, the 10k pull-ups R3/R4, or the 3.3 V rail", false);
  float t = 0, h = 0;
  bool ar = shtOk && sht4xRead(t, h);
  snprintf(d, sizeof d, "%.2f C %.1f %%RH", t, h);
  bad += !stLine("air", ar && t > -10.0f && t < 60.0f && h > 1.0f && h < 99.0f, ar ? d : "read failed or out of range", false);
  bad += !stLine("veml6030", vemlOk, vemlOk ? "answers at 0x10" : "no answer at 0x10: U3, ADDR to ground, or the 3.3 V rail", false);
  float lx = 0;
  bool lr = vemlOk && vdd >= LIGHT_MIN_VDD && readLight(lx);
  snprintf(d, sizeof d, "%.1f lux", lx);
  bad += !stLine("light", lr && lx < 200000.0f, lr ? d : "no reading (supply below 2.55 V, or the part is not answering)", false);
  uint16_t e = readElectrode();
  snprintf(d, sizeof d, "count %u in air (expected %u to %u)", e, CAL_AIR_MIN, CAL_AIR_MAX);
  bad += !stLine("electrode", e >= CAL_AIR_MIN && e <= CAL_AIR_MAX, d, false);
  float ohms = readSoilOhms();
  if (ohms < 0)        stLine("ec pads", true, "open in air: no leakage", false);
  else if (ohms < 200) { snprintf(d, sizeof d, "%.0f ohm in air: pads shorted or the sense node is", ohms); bad += !stLine("ec pads", false, d, false); }
  else                 { snprintf(d, sizeof d, "%.0f ohm in air: stake wet or dirty? dry and repeat", ohms); stLine("ec pads", true, d, true); }
  float st = 0;
  bool so = readSoilTemp(st);
  snprintf(d, sizeof d, "%.1f C", st);
  bad += !stLine("soil ntc", so && st > -10.0f && st < 50.0f, so ? d : "open or shorted (NTC, R5, the D8 power pin)", false);
  bad += !stLine("button", digitalRead(PIN_BUTTON) == HIGH, digitalRead(PIN_BUTTON) == HIGH ? "reads high (not pressed)" : "reads low: pressed, stuck or shorted", false);
  Serial.printf("SELFTEST RESULT %s fails=%d fw=%s mask=%02lx\n", bad ? "FAIL" : "PASS", bad, fwText, (unsigned long)calMask());
}
#endif

// ---------------- factory calibration ----------------
static uint16_t calCheck(const CalData &c) { return (uint16_t)(c.air ^ c.water ^ c.version ^ 0xA5A5u); }

static void loadCal() {
  calOk = false;
  CalData c;
  if (storeRead(CAL_FILE, &c, sizeof c) && c.magic == CAL_MAGIC && c.check == calCheck(c) && c.air > c.water) { cal = c; calOk = true; }
}

static bool saveCal(uint16_t air, uint16_t water) {
  CalData c = {CAL_MAGIC, air, water, 1, 0};
  c.check = calCheck(c);
  bool ok = storeWrite(CAL_FILE, &c, sizeof c);
  loadCal();
  return ok && calOk && cal.air == air && cal.water == water;
}

// Probe scale: 0% = the unit's own air reading, 100% = its own water reading, as hundredths.
static uint16_t probeScaleX100(uint16_t raw) {
  long span = (long)cal.air - (long)cal.water;
  long v = ((long)cal.air - (long)raw) * 10000L / span;
  return (uint16_t)(v < 0 ? 0 : v > 10000 ? 10000 : v);
}

// Returns a reason string if the pair fails, or nullptr if it passes.
static const char *calReject(uint16_t air, uint16_t water) {
  if (air < CAL_AIR_MIN || air > CAL_AIR_MAX) return "air_out_of_range";
  if (water < CAL_WATER_MIN || water > CAL_WATER_MAX) return "water_out_of_range";
  if (air < water + CAL_SPAN_MIN) return "span_too_small";
  return nullptr;
}

static uint16_t readCapacitive();
static bool measurePoint(const char *label, uint16_t &out) {
  uint16_t v[CAL_SAMPLES];                           // two passes in double: one-pass float variance
  double sum = 0, ss = 0;                            // loses about 1 count of precision at 3000
  for (uint8_t i = 0; i < CAL_SAMPLES; i++) {
    v[i] = readCapacitive();
    sum += v[i];
    delay(CAL_GAP_MS > CAP_SETTLE_MS ? CAL_GAP_MS - CAP_SETTLE_MS : 0);
  }
  double mean = sum / CAL_SAMPLES;
  for (uint8_t i = 0; i < CAL_SAMPLES; i++) ss += (v[i] - mean) * (v[i] - mean);
  float sd = (float)sqrt(ss / CAL_SAMPLES);
  out = (uint16_t)lround(mean);
  bool steady = sd <= CAL_SD_MAX;
  Serial.printf("CAL %s mean=%.1f sd=%.1f n=%u %s\n", label, (float)mean, sd, CAL_SAMPLES, steady ? "OK" : "FAIL reason=unstable");
  return steady;
}

static void finishCal(uint16_t air, uint16_t water) {
  const char *why = calReject(air, water);
  if (why) { Serial.printf("CAL RESULT FAIL reason=%s air=%u water=%u\n", why, air, water); return; }
  if (!saveCal(air, water)) { Serial.println("CAL RESULT FAIL reason=flash_write"); return; }
  Serial.printf("CAL RESULT PASS air=%u water=%u span=%u saved\n", air, water, air - water);
}

static const char *lightName() {
#if LIGHT_SENSOR == LIGHT_I2C
#if GW_EVT1
  return vemlOk ? "veml6030" : "none";
#else
  return vemlOk ? "veml7700" : ltrOk ? "ltr390" : "none";
#endif
#else
  return "ldr";
#endif
}

#if GW_EVT1 && GW_NRF52
#include "private_link.h"                            // v0.21.0
#else
static const bool privNow = false;
#endif

// Bluetooth address as the hub shows it: "AA:BB:CC:DD:EE:FF".
static void addrText(char *out) {
#if GW_EVT1 && GW_NRF52
  if (privNow) { snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X", privMac[5], privMac[4], privMac[3], privMac[2], privMac[1], privMac[0]); return; }
#endif
#if GW_NRF52
  ble_gap_addr_t a = Bluefruit.getAddr();
  snprintf(out, 18, "%02X:%02X:%02X:%02X:%02X:%02X", a.addr[5], a.addr[4], a.addr[3], a.addr[2], a.addr[1], a.addr[0]);
#else
  strlcpy(out, BLEDevice::getAddress().toString().c_str(), 18);
  for (char *c = out; *c; c++) *c = (char)toupper((unsigned char)*c);
#endif
}

static void printInfo() {
  char mac[18];
  addrText(mac);
  Serial.printf("INFO fw=%s mac=%s interval_ms=%lu light=%s ", fwText, mac, (unsigned long)REPORT_MS, lightName());
#if GW_EVT1
  Serial.printf("board=evt1 eccal=%s k=%.4f mask=%02lx ", ecCalOk ? "yes" : "no", ecK, (unsigned long)calMask());
  if (lastEcOk) Serial.printf("ec_us=%u ", lastEcUs);
  if (lastSoilOk) Serial.printf("soil_c=%.1f ", lastSoilC);
#endif
#if LIGHT_SENSOR == LIGHT_I2C
  Serial.printf("air=%s uv=%s ", airSrc, ltrOk ? "ltr390" : "none");
#else
  Serial.printf("air=%s uv=none ", airSrc);
#endif
#if GW_EVT1 && GW_NRF52
  if (privNow) Serial.printf("radio=private sent=%lu answered=%lu missed=%lu busy=%lu stuck=%lu other=%lu ", (unsigned long)dSent, (unsigned long)privAnswered,
                             (unsigned long)privMissed, (unsigned long)dBusy, (unsigned long)dStuck, (unsigned long)dOther);
  else Serial.printf("radio=bluetooth private=%s ", PRIVATE_LINK ? "on" : "off");
#endif
  Serial.printf("link=%s set=%u%s ", keyOk ? "yes" : "no", setRec.ver, setRec.trial ? "t" : "");
  if (calOk) Serial.printf("cal=yes air=%u water=%u OK\n", cal.air, cal.water);
  else       Serial.println("cal=no OK");
}

// ---------------- settings over the air and over USB (v0.15.0) ----------------
// One record in flash (SET_FILE, setRec) holds the overrides in force, their version from the cloud, and while a change is
// on trial the overrides before it. A change from the hub that touches the radio (report_s, adv_ms, burst_s, tx_dbm) runs
// on trial: the hub must reach the node again, on a later connection, within SET_TRIAL_READINGS readings and
// SET_TRIAL_MS, or the node goes back to the values before. Calibration entries go to the calibration records.
static bool setCorrupt = false;                       // the record was there but failed its check: running on defaults
static char setErr[48] = "";                          // why the last change was refused (RAM only)
static uint8_t  setTrialReadings = 0;
static uint32_t setTrialAt = 0;
#if GW_NRF52
static GwsList setStage, setPend;                     // staged over the radio; checked and waiting for the main loop
static uint16_t setStageVer = 0, setPendVer = 0;
static volatile bool setStageOpen = false, setApplyDirty = false, setKeepDirty = false;
#endif

static const char *boardText() {
#if GW_EVT1
  return "evt1";                                      // names the list of settings (tools/settings_catalog.py): DVT1 has the same one
#elif GW_ESP32
  return "nano";
#elif LIGHT_SENSOR == LIGHT_I2C
  return "i2c";
#else
  return "ldr";
#endif
}

// The calibration in use, as the settings show it ("-" for none).
static void calShadow() {
  calAirSh = calOk ? (float)cal.air : NAN;
  calWaterSh = calOk ? (float)cal.water : NAN;
#if GW_EVT1
  ecKSh = ecCalOk ? ecK : NAN;
  luxSh = (cal2Mask & CM_LUX) ? luxScale : NAN;
  airTSh = (cal2Mask & CM_AIRT) ? airTOff : NAN;
  soilTSh = (cal2Mask & CM_SOILT) ? soilTOff : NAN;
#endif
}

// Rules between settings, and the calibration a list would write. nullptr if fine.
static const char *setCross(const GwsList &l) {
  auto val = [&](uint8_t id) -> float {             // the value the list asks for, or the default
    int k = gwsFind(l, id);
    const GwSet *s = gwsById(SETS, N_SETS, id);
    return k >= 0 ? l.v[k] : (s ? s->def : NAN);
  };
  float tx = val(6);
  if (!(tx == -8 || tx == -4 || tx == 0 || (tx >= 2 && tx <= 8))) return "6 tx_dbm must be -8, -4, 0 or 2 to 8";
  if (val(5) * 1000 < 4 * val(4)) return "4 adv_ms: a burst needs at least 4 copies (burst_s x 1000 >= 4 x adv_ms)";
  if (val(5) >= val(1)) return "5 burst_s must be shorter than report_s";
  if (val(2) > val(1)) return "2 fast_s can't be slower than report_s";
#if !GW_EVT1
  float ds = val(16);
  if (ds != 0 && ds < 2000) return "16 dht_second_ms must be 0 or 2000 and up (one real read per 2 s)";
#endif
  int ka = gwsFind(l, ID_CAL_AIR), kw = gwsFind(l, ID_CAL_WATER);
  if (ka >= 0 || kw >= 0) {
    float a = ka >= 0 ? l.v[ka] : calAirSh, w = kw >= 0 ? l.v[kw] : calWaterSh;
    bool clrA = ka >= 0 && isnan(l.v[ka]), clrW = kw >= 0 && isnan(l.v[kw]);
    if (clrA != clrW && (clrA || clrW)) return "40/41 clear cal_air and cal_water together";
    if (!clrA && (isnan(a) || isnan(w))) return "40/41 no moisture calibration yet: send both points";
    if (!clrA) { const char *why = calReject((uint16_t)lroundf(a), (uint16_t)lroundf(w)); if (why) return why; }
  }
  return nullptr;
}

// Write the calibration entries of a checked list to the calibration records.
static void setCalWrite(const GwsList &l) {
  int ka = gwsFind(l, ID_CAL_AIR), kw = gwsFind(l, ID_CAL_WATER);
  if (ka >= 0 || kw >= 0) {
    float a = ka >= 0 ? l.v[ka] : calAirSh, w = kw >= 0 ? l.v[kw] : calWaterSh;
    if (isnan(a)) { storeRemove(CAL_FILE); calOk = false; }
    else saveCal((uint16_t)lroundf(a), (uint16_t)lroundf(w));
  }
#if GW_EVT1
  int k = gwsFind(l, ID_EC_K);
  if (k >= 0) {
    if (isnan(l.v[k])) storeRemove(EC_FILE);
    else { EcCal c = {EC_MAGIC, l.v[k], 0}; c.check = ecCheck(c); storeWrite(EC_FILE, &c, sizeof c); }
    loadEcCal();
  }
  bool c2 = false;
  if ((k = gwsFind(l, ID_LUX_SCALE)) >= 0)  { c2 = true; if (isnan(l.v[k])) { cal2Mask &= ~CM_LUX;   luxScale = 1.0f; } else { cal2Mask |= CM_LUX;   luxScale = l.v[k]; } }
  if ((k = gwsFind(l, ID_AIRT_OFF)) >= 0)   { c2 = true; if (isnan(l.v[k])) { cal2Mask &= ~CM_AIRT;  airTOff = 0.0f; }  else { cal2Mask |= CM_AIRT;  airTOff = l.v[k]; } }
  if ((k = gwsFind(l, ID_SOILT_OFF)) >= 0)  { c2 = true; if (isnan(l.v[k])) { cal2Mask &= ~CM_SOILT; soilTOff = 0.0f; } else { cal2Mask |= CM_SOILT; soilTOff = l.v[k]; } }
  if (c2) saveCal2();
#endif
  calShadow();
}

static void setRadioApply() {                         // the radio settings that need a call to take effect
#if GW_NRF52
  if (privNow) return;                               // the private link reads TX_POWER_DBM for every copy
  Bluefruit.setTxPower(TX_POWER_DBM);
  Bluefruit.Advertising.setFastTimeout(ADV_BURST_S);
#endif
}

static void updateSetChar();                          // the Bluetooth readback, defined with the link services

static bool setSave() { gwsSeal(setRec); return storeWrite(SET_FILE, &setRec, sizeof setRec); }

static void loadSettings() {
  GwsRec r;
  bool there = storeRead(SET_FILE, &r, sizeof r);
  if (there && gwsValid(r)) setRec = r;
  else { setCorrupt = there; gwsBlank(setRec); }
  char why[48];
  if (!gwsValidate(SETS, N_SETS, setRec.cur, why, sizeof why) || setCross(setRec.cur)) {   // limits tightened in a newer firmware
    setCorrupt = true;
    gwsBlank(setRec);
  }
  gwsApply(SETS, N_SETS, setRec.cur);
  DFU_WINDOW_MS = (uint32_t)lroundf(windowSet) * 1000UL;   // window_s: only at a restart
  if (setRec.trial) { setTrialReadings = 0; setTrialAt = millis(); }
}

// Check a list, then make it the overrides in force. trial: it came over the radio. ver 0: a change typed over USB.
// Returns nullptr, or why it was refused (nothing changes then).
static const char *setCommit(GwsList l, uint16_t ver, bool trial) {
  static char why[48];
  if (!gwsValidate(SETS, N_SETS, l, why, sizeof why)) return why;
  const char *x = setCross(l);
  if (x) { strlcpy(why, x, sizeof why); return why; }
  setCalWrite(l);
  gwsNoCal(SETS, N_SETS, l);
  bool radio = gwsChanged(SETS, N_SETS, setRec.cur, l, GWS_RADIO);
  if (trial && radio) {
    if (!setRec.trial) { setRec.prev = setRec.cur; setRec.prevVer = setRec.ver; }   // a change on top of a trial keeps the first "before"
    setRec.trial = 1;
    setTrialReadings = 0; setTrialAt = millis();
  } else if (!setRec.trial) {
    setRec.prev = l; setRec.prevVer = ver;
  }
  setRec.cur = l;
  setRec.ver = ver;
  gwsApply(SETS, N_SETS, setRec.cur);
  setRadioApply();
  setSave();
  return nullptr;
}

static void setKeep() {                               // the hub reached the node with the values on trial: keep them
  if (!setRec.trial) return;
  setRec.trial = 0;
  setRec.prev = setRec.cur; setRec.prevVer = setRec.ver;
  setSave();
  Serial.printf("Settings v%u kept: the hub reached this node with them\n", setRec.ver);
}

static void setRevert(const char *why) {
  if (!setRec.trial) return;
  setRec.revVer = setRec.ver;
  setRec.cur = setRec.prev; setRec.ver = setRec.prevVer;
  setRec.trial = 0;
  gwsApply(SETS, N_SETS, setRec.cur);
  setRadioApply();
  setSave();
  Serial.printf("Settings v%u rolled back to v%u: %s\n", setRec.revVer, setRec.ver, why);
}

static void setAfterReading() {                       // once per reading: is a trial over?
  if (!setRec.trial) return;
  if (setTrialReadings < 255) setTrialReadings++;
  if (setTrialReadings >= SET_TRIAL_READINGS && millis() - setTrialAt >= SET_TRIAL_MS) setRevert("the hub didn't reach the node with them");
}

// The readback: "v=7;t=0;pv=6;rv=0;ev=0;e=;b=evt1;x=0;c=1:60,2:5,...". The hub passes it to the cloud as it is.
static size_t setText(char *out, size_t cap) {
  int k = snprintf(out, cap, "v=%u;t=%u;pv=%u;rv=%u;ev=%u;e=%s;b=%s;x=%d;c=", setRec.ver, setRec.trial, setRec.prevVer, setRec.revVer,
                   setRec.errVer, setErr, boardText(), setCorrupt ? 1 : 0);
  if (k < 0 || (size_t)k >= cap) return 0;
  return k + gwsDump(SETS, N_SETS, out + k, cap - k);
}

// CFG over USB. Changes made here are version 0: a node the cloud manages gets the cloud's values back at its next
// check (the cloud is where a linked node's settings live). The trial doesn't apply: you are standing next to it.
static void cfgCommand(char *arg) {
  while (*arg == ' ') arg++;
  if (!*arg || !strcmp(arg, "SHOW")) {
    Serial.printf("CFG version=%u trial=%u previous=%u rolled_back=%u refused=%u board=%s%s\n", setRec.ver, setRec.trial, setRec.prevVer,
                  setRec.revVer, setRec.errVer, boardText(), setCorrupt ? " (record was damaged: defaults)" : "");
    for (int i = 0; i < N_SETS; i++) {
      const GwSet &s = SETS[i];
      char v[16], d[16], lo[16], hi[16];
      gwsFmt(v, sizeof v, gwsGet(s)); gwsFmt(d, sizeof d, s.def); gwsFmt(lo, sizeof lo, s.min); gwsFmt(hi, sizeof hi, s.max);
      bool over = gwsFind(setRec.cur, s.id) >= 0;
      Serial.printf("CFG %-16s id=%-3u value=%-8s default=%-8s min=%s max=%s%s%s%s%s\n", s.key, s.id, v, d, lo, hi, over ? " changed" : "",
                    (s.flags & GWS_RADIO) ? " radio" : "", (s.flags & GWS_BOOT) ? " at-restart" : "", (s.flags & GWS_CAL) ? " calibration" : "");
    }
    Serial.println("CFG OK");
    return;
  }
  GwsList l = setRec.cur;
  if (!strcmp(arg, "DEFAULTS")) l.n = 0;
  else if (!strcmp(arg, "KEEP")) { setKeep(); updateSetChar(); Serial.println("CFG KEPT OK"); return; }
  else {
    char key[24] = "", val[20] = "";
    bool def = sscanf(arg, "DEFAULT %23s", key) == 1;
    if (!def && sscanf(arg, "SET %23s %19s", key, val) != 2) { Serial.println("CFG FAIL reason=usage: CFG | CFG SET <key> <value> | CFG DEFAULT <key> | CFG DEFAULTS | CFG KEEP"); return; }
    const GwSet *s = gwsByKey(SETS, N_SETS, key);
    if (!s && atoi(key) > 0) s = gwsById(SETS, N_SETS, (uint8_t)atoi(key));
    if (!s) { Serial.printf("CFG FAIL reason=unknown setting %s\n", key); return; }
    if (def) {
      if (s->flags & GWS_CAL) { Serial.println("CFG FAIL reason=a calibration has no default: CFG SET <key> - clears it"); return; }
      gwsDelIn(l, s->id);
    } else {
      char *e;
      float v = (val[0] == '-' && !val[1]) ? NAN : strtof(val, &e);
      if (!isnan(v) && *e) { Serial.printf("CFG FAIL reason=not a number: %s\n", val); return; }
      gwsSetIn(l, s->id, v);
    }
  }
  const char *why = setCommit(l, 0, false);
  if (why) { Serial.printf("CFG FAIL reason=%s\n", why); return; }
  if (setRec.trial) setKeep();                        // a USB change ends any trial: the values in force are the ones you set
  updateSetChar();
  Serial.println("CFG SAVED OK");
}

static void handleCommand(char *line) {
  for (char *c = line; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;   // case-insensitive
  unsigned a = 0, w = 0;
#if GW_EVT1
  float fv = 0;
#endif
  if (!strcmp(line, "INFO")) printInfo();
  else if (!strcmp(line, "CAL AIR"))   { if (measurePoint("AIR", pendAir))     { if (pendWater) finishCal(pendAir, pendWater); } else pendAir = 0; }
  else if (!strcmp(line, "CAL WATER")) { if (measurePoint("WATER", pendWater)) { if (pendAir) finishCal(pendAir, pendWater); } else pendWater = 0; }
  else if (sscanf(line, "CAL SET %u %u", &a, &w) == 2) finishCal((uint16_t)a, (uint16_t)w);
  else if (!strcmp(line, "CAL CLEAR")) { storeRemove(CAL_FILE); calOk = false; pendAir = pendWater = 0; Serial.println("CAL CLEARED OK"); }
#if GW_EVT1
  else if (!strcmp(line, "CAL EC CLEAR")) { storeRemove(EC_FILE); loadEcCal(); Serial.printf("CAL EC CLEARED k=%.4f OK\n", ecK); }
  else if (sscanf(line, "CAL EC %u", &a) == 1) calEc(a);
  else if (!strcmp(line, "CAL LUX CLEAR"))   calClearExtra(CM_LUX, "LUX");
  else if (!strcmp(line, "CAL AIRT CLEAR"))  calClearExtra(CM_AIRT, "AIRT");
  else if (!strcmp(line, "CAL SOILT CLEAR")) calClearExtra(CM_SOILT, "SOILT");
  else if (!strcmp(line, "CAL CLEAR ALL")) {
    storeRemove(CAL_FILE); calOk = false; pendAir = pendWater = 0;
    storeRemove(EC_FILE); loadEcCal();
    cal2Mask = 0; luxScale = 1.0f; airTOff = 0.0f; soilTOff = 0.0f; storeRemove(CAL2_FILE);
    Serial.println("CAL CLEARED ALL OK");
  }
  else if (!strcmp(line, "CAL SHOW")) calShow();
  else if (sscanf(line, "CAL LUX %f", &fv) == 1)   calLux(fv);
  else if (sscanf(line, "CAL AIRT %f", &fv) == 1)  calTemp(false, fv);
  else if (sscanf(line, "CAL SOILT %f", &fv) == 1) calTemp(true, fv);
  else if (!strcmp(line, "SELFTEST")) selfTest();
  else if (!strcmp(line, "READ") || sscanf(line, "READ %u", &a) == 1) { if (!strcmp(line, "READ")) a = 5; readCommand(a); }
#endif
#if GW_NRF52
  else if (!strcmp(line, "UNLINK"))    { storeRemove(KEY_FILE); keyOk = false; updateInfo(); Serial.println("UNLINKED OK"); }
#else
  else if (!strcmp(line, "UNLINK"))    Serial.println("UNLINKED OK (this test node never links to a hub)");
#endif
  else if (!strcmp(line, "CFG") || !strncmp(line, "CFG ", 4)) cfgCommand(line + 3);
  else if (!strcmp(line, "SETTLE"))    settleTest();
  else if (!strcmp(line, "FAST"))      { fastUntil = millis() + FAST_FOR_MS; fastKick = true; Serial.printf("FAST interval_ms=%lu for_s=%lu OK\n", (unsigned long)FAST_REPORT_MS, (unsigned long)(FAST_FOR_MS / 1000)); }
  else if (line[0]) Serial.printf("ERR unknown command: %s\n", line);
}

static void serviceSerial() {
  static char buf[48];
  static uint8_t n = 0;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r' || c == '\n') { buf[n] = 0; if (n) handleCommand(buf); n = 0; }
    else if (n < sizeof buf - 1) buf[n++] = c;
  }
}

// ---------------- BTHome v2 packet ----------------
// Service data layout (all little-endian), objects in ascending ID order:
//   D2 FC | 40 | 00 pid | [02 temp*100 (s16) | 03 RH*100 (u16)] | [05 lux*100 (u24)]
//         | 0C mV (u16) | [14 moisture*100 (u16), calibrated capacitive] | [3D cap raw (u16), uncalibrated]
//         | [46 UV index*10 (u8)]
// v0.12: no rod probe count (it was a second 3D object after the capacitive probe).
// capPct is the probe scale x100 (0..10000) when calibrated, or -1 to send the raw capacitive count instead.
// Battery % (0x01) is no longer sent (v0.9): the supply voltage carries the same information, and the
// two bytes make room for the UV index inside the 31-byte legacy advert.
static uint8_t buildBTHome(uint8_t *b, uint8_t pid, bool airOk, float tempC, float rh,
                           bool luxOk, float lux, float vdd, int32_t capPct, uint16_t cap,
                           bool uvOk, float uvi) {
  uint8_t n = 0;
  uint16_t mv = (uint16_t)lroundf(vdd * 1000.0f);
  b[n++] = 0xD2; b[n++] = 0xFC;                      // UUID 0xFCD2
  b[n++] = 0x40;                                     // BTHome v2, unencrypted, regular interval
  b[n++] = 0x00; b[n++] = pid;
  if (airOk) {
    int16_t t   = (int16_t)lroundf(tempC * 100.0f);
    uint16_t h  = (uint16_t)lroundf(rh * 100.0f);
    b[n++] = 0x02; b[n++] = (uint8_t)(t & 0xFF); b[n++] = (uint8_t)((uint16_t)t >> 8);
    b[n++] = 0x03; b[n++] = (uint8_t)(h & 0xFF); b[n++] = (uint8_t)(h >> 8);
  }
  if (luxOk) {
    float lx = lux * 100.0f;
    uint32_t l = lx >= 16777215.0f ? 0xFFFFFFu : (uint32_t)lroundf(lx);   // u24 tops out at 167,772 lux
    b[n++] = 0x05; b[n++] = (uint8_t)(l & 0xFF); b[n++] = (uint8_t)(l >> 8); b[n++] = (uint8_t)(l >> 16);
  }
  b[n++] = 0x0C; b[n++] = (uint8_t)(mv & 0xFF);  b[n++] = (uint8_t)(mv >> 8);
  if (capPct >= 0) {
    uint16_t m = (uint16_t)capPct;
    b[n++] = 0x14; b[n++] = (uint8_t)(m & 0xFF); b[n++] = (uint8_t)(m >> 8);
  } else {
    b[n++] = 0x3D; b[n++] = (uint8_t)(cap & 0xFF); b[n++] = (uint8_t)(cap >> 8);
  }
  if (uvOk) {
    float u = uvi * 10.0f;
    b[n++] = 0x46; b[n++] = (uint8_t)(u <= 0 ? 0 : u >= 255.0f ? 255 : lroundf(u));
  }
  return n;                                          // 23 bytes with air + light + UV (the legacy advert allows 26), 11 with none
}
// EVT1 soil block (v0.13), added after buildBTHome's objects so the IDs still ascend:
//         | [56 conductivity uS/cm (u16)] | [58 soil temperature (s8, 0.35 C steps)]
// The conductivity is the bulk soil reading at the soil's own temperature: the cloud corrects it to 25 C and for
// moisture. It goes out with every reading.
__attribute__((unused)) static uint8_t appendSoil(uint8_t *b, uint8_t n, bool ecOk, uint16_t ecUs, bool soilOk, float soilC) {
  if (ecOk) { b[n++] = 0x56; b[n++] = (uint8_t)(ecUs & 0xFF); b[n++] = (uint8_t)(ecUs >> 8); }
  if (soilOk) {
    long t = lroundf(soilC / 0.35f);
    b[n++] = 0x58; b[n++] = (uint8_t)(int8_t)(t < -128 ? -128 : t > 127 ? 127 : t);
  }
  return n;
}
// ---- end BTHome packet (host-tested: tools/bthome_roundtrip_test.cpp) ----

#if GW_NRF52
BLEDis bledis;                                       // device information: shows the firmware version in nRF Connect

static bool dfuWindowOpen() { return DFU_WINDOW_MS && millis() < DFU_WINDOW_MS; }

// ---------------- link to the hub (v0.10) ----------------
// GROUNDWELL service 6a1c0001-5f2b-4c1e-9d55-67726f756e64 ("ground"), characteristics ...02 to ...05.
#define GW_UUID(n) {0x64, 0x6e, 0x75, 0x6f, 0x72, 0x67, 0x55, 0x9d, 0x1e, 0x4c, 0x2b, 0x5f, n, 0x00, 0x1c, 0x6a}
static const uint8_t UUID_GW_SVC[16] = GW_UUID(0x01), UUID_GW_INFO[16] = GW_UUID(0x02), UUID_GW_NONCE[16] = GW_UUID(0x03),
                     UUID_GW_AUTH[16] = GW_UUID(0x04), UUID_GW_KEY[16] = GW_UUID(0x05);
BLEService gwSvc(UUID_GW_SVC);
BLECharacteristic gwInfo(UUID_GW_INFO);              // read: "0.10.0;l=1;w=0;v=3.29" (firmware; linked; window open; volts)
BLECharacteristic gwNonce(UUID_GW_NONCE);            // read: 16 random bytes, new for every connection and attempt
BLECharacteristic gwAuth(UUID_GW_AUTH);              // write: first 16 bytes of HMAC-SHA256(link key, nonce)
BLECharacteristic gwKey(UUID_GW_KEY);                // write: a new 16-byte link key (in the window, or once authenticated)
static const uint8_t UUID_GW_DIAG[16] = GW_UUID(0x06);
BLECharacteristic gwDiag(UUID_GW_DIAG);              // read: "up=..;rst=..;n=..;..." node health for the hub's diagnostics page
static const uint8_t UUID_GW_SET[16] = GW_UUID(0x07);
BLECharacteristic gwSet(UUID_GW_SET);                // read: the settings readback (setText); write: settings steps, linked hub only (v0.15.0)


static uint32_t keyCheck(const KeyData &k) {
  uint32_t h = 2166136261u;
  const uint8_t *p = (const uint8_t *)&k;
  for (size_t i = 0; i < offsetof(KeyData, check); i++) { h ^= p[i]; h *= 16777619u; }
  return h;
}

static void loadKey() {
  keyOk = false;
  KeyData k;
  if (storeRead(KEY_FILE, &k, sizeof k) && k.magic == KEY_MAGIC && k.check == keyCheck(k)) { memcpy(linkKey, k.key, 16); keyOk = true; }
}

static bool saveKey() {
  KeyData k = {KEY_MAGIC, {0}, 0};
  memcpy(k.key, linkKey, 16);
  k.check = keyCheck(k);
  return storeWrite(KEY_FILE, &k, sizeof k);
}

static void newNonce() {
  if (sd_rand_application_vector_get(nonce, sizeof nonce) != NRF_SUCCESS) {
    // Random pool empty (rare): stretch the last nonce with the clock instead of reusing it.
    uint8_t seed[24], out[32];
    memcpy(seed, nonce, 16);
    uint32_t t[2] = {micros(), millis()};
    memcpy(seed + 16, t, 8);
    GwSha256 h; gw_sha256_init(&h); gw_sha256_update(&h, seed, sizeof seed); gw_sha256_final(&h, out);
    memcpy(nonce, out, 16);
  }
  gwNonce.write(nonce, sizeof nonce);
}

static const char *resetReasonText() {
  uint32_t r = readResetReason();                  // NRF_POWER->RESETREAS, saved by the core at startup
  if (r & 0x1) return "reset-pin";
  if (r & 0x2) return "watchdog";
  if (r & 0x4) return "software";                  // includes the restart after an update
  if (r & 0x8) return "lockup";
  if (r & 0x10000) return "wake-from-off";
  if (r & 0x100000) return "usb-power";
  return "power-on";
}

static void updateDiag() {
  char b[160];
  uint32_t winLeft = dfuWindowOpen() ? (DFU_WINDOW_MS - millis()) / 1000 : 0;
  bool fast = fastUntil && (int32_t)(fastUntil - millis()) > 0;
  snprintf(b, sizeof b, "up=%lu;rst=%s;n=%lu;air=%s;airfail=%lu;light=%s;cal=%d;link=%d;win=%lu;tx=%d;ivl=%lu;con=%lu;authfail=%lu;rwerr=%lu",
           (unsigned long)(millis() / 1000), resetReasonText(), (unsigned long)readings, airSrc, (unsigned long)airFails, lightName(),
           calOk ? 1 : 0, keyOk ? 1 : 0, (unsigned long)winLeft, (int)TX_POWER_DBM,
           (unsigned long)((fast ? FAST_REPORT_MS : REPORT_MS) / 1000), (unsigned long)connects, (unsigned long)authFails,
           (unsigned long)replyErrs);
#if GW_EVT1
  { size_t used = strlen(b); snprintf(b + used, sizeof b - used, ";brd=" GW_BOARD_NAME ";ecc=%d;cm=%lx", ecCalOk ? 1 : 0, (unsigned long)calMask()); }
#endif
  gwDiag.write(b);
}

static void updateInfo() {
  char b[40];
  snprintf(b, sizeof b, "%s;l=%d;w=%d;v=%.2f", fwText, keyOk ? 1 : 0, dfuWindowOpen() ? 1 : 0, lastVdd);
  gwInfo.write(b);
}

static bool plainWrite(ble_gatts_evt_write_t *r) {
  return r->op != BLE_GATTS_OP_PREP_WRITE_REQ && r->op != BLE_GATTS_OP_EXEC_WRITE_REQ_NOW && r->op != BLE_GATTS_OP_EXEC_WRITE_REQ_CANCEL;
}

// Answer a write that waits for our authorization. An accepted write must hand its data back with update set:
// the SoftDevice API says the bit "must always be set" for writes, and without it the call fails and no reply
// goes out at all (v0.13.1; before, every accepted key write and key proof left the hub waiting 30 s).
static void replyWrite(uint16_t conn, bool ok, const ble_gatts_evt_write_t *r) {
  ble_gatts_rw_authorize_reply_params_t reply = {.type = BLE_GATTS_AUTHORIZE_TYPE_WRITE};
  reply.params.write.gatt_status = ok ? BLE_GATT_STATUS_SUCCESS : BLE_GATT_STATUS_ATTERR_INSUF_AUTHORIZATION;
  if (ok) {
    reply.params.write.update = 1;
    reply.params.write.offset = r->offset;
    reply.params.write.len    = r->len;
    reply.params.write.p_data = r->data;
  }
  if (sd_ble_gatts_rw_authorize_reply(conn, &reply) != NRF_SUCCESS) replyErrs++;
}

static void authWriteCb(uint16_t conn, BLECharacteristic *, ble_gatts_evt_write_t *r) {
  bool ok = false;
  if (plainWrite(r) && keyOk && r->len == 16) {
    uint8_t mac[32];
    gw_hmac_sha256(linkKey, 16, nonce, 16, mac);
    ok = gw_equal(mac, r->data, 16);
  }
  replyWrite(conn, ok, r);
  if (ok) authed = true; else authFails++;
  newNonce();                                        // one guess per nonce
}

// A new key needs proof of the one held (its hub, or a hand-over's one-time key). Without proof, only a node that holds
// no key takes one, in the window after a reset (v0.14.2). Before, any hub in range could overwrite the key of a node
// that had just restarted, so a neighbour's hub could take it over. A node is freed by its factory reset (SW1 held 10 s).
static void keyWriteCb(uint16_t conn, BLECharacteristic *, ble_gatts_evt_write_t *r) {
  bool ok = plainWrite(r) && r->len == 16 && (authed || (!keyOk && dfuWindowOpen()));
  bool none = ok;
  for (int i = 0; none && i < 16; i++) if (r->data[i]) none = false;
  if (none) {                                        // v0.18.0: no key at all. Only the hub that proved ours may say so
    ok = authed;
    if (ok) { keyFree = true; xSemaphoreGive(wakeSem); }
  } else if (ok) {
    memcpy(linkKey, r->data, 16);
    keyOk = true;
    keyDirty = true;                                 // saved to flash by the main loop, woken right away
    xSemaphoreGive(wakeSem);
  }
  replyWrite(conn, ok, r);
  updateInfo();
}

// Settings over the radio (v0.15.0): only a connection that proved the link key. Each write is one step (gw_settings.h).
// A commit is checked here, so the hub's write gets a refusal right away; the main loop applies and saves it.
static void setWriteCb(uint16_t conn, BLECharacteristic *, ble_gatts_evt_write_t *r) {
  bool ok = plainWrite(r) && authed && r->len >= 1;
  if (ok) {
    const uint8_t *d = r->data;
    switch (d[0]) {
      case GWS_OP_BEGIN: ok = r->len == 3; if (ok) { setStage.n = 0; setStageVer = (uint16_t)(d[1] | d[2] << 8); setStageOpen = true; } break;
      case GWS_OP_SET:   { float v; ok = r->len == 6 && setStageOpen; if (ok) { memcpy(&v, d + 2, 4); ok = isfinite(v) && gwsSetIn(setStage, d[1], v); } break; }
      case GWS_OP_CLEAR: ok = r->len == 2 && setStageOpen && gwsSetIn(setStage, d[1], NAN); break;
      case GWS_OP_COMMIT: {
        ok = r->len == 1 && setStageOpen && !setApplyDirty;
        if (!ok) break;
        setStageOpen = false;
        char why[48];
        const char *x = nullptr;
        if (!gwsValidate(SETS, N_SETS, setStage, why, sizeof why)) x = why;
        else x = setCross(setStage);
        if (x) {                                   // refused: nothing changes; the readback says why
          strlcpy(setErr, x, sizeof setErr);
          setRec.errVer = setStageVer;
          ok = false;
        } else {
          setPend = setStage; setPendVer = setStageVer; setErr[0] = 0;
        }
        setApplyDirty = true;                      // either way the main loop saves and updates the readback
        xSemaphoreGive(wakeSem);
        break;
      }
      case GWS_OP_KEEP: ok = r->len == 1; if (ok) { setKeepDirty = true; xSemaphoreGive(wakeSem); } break;
      default: ok = false;
    }
  }
  replyWrite(conn, ok, r);
}

static void updateSetChar() { char b[400]; setText(b, sizeof b); gwSet.write(b); }

static uint16_t connHdl = 0;
static volatile uint32_t connAt = 0;                 // when the connection open now began (0 = none)
static volatile uint32_t hubInAt = 0;                // when a hub last proved the link key
static void connectCb(uint16_t h) { authed = false; connects++; connHdl = h; connAt = millis() | 1; newNonce(); updateInfo(); updateDiag(); }
static void disconnectCb(uint16_t, uint8_t) { if (authed) hubInAt = millis() | 1; authed = false; connAt = 0; newNonce(); }

static void serviceLink() {
  // v0.17.0: a connection costs far more than sleep. Without the link key: 15 s, with it: a minute.
  if (keyOk && connAt && millis() - connAt > (authed ? 60000UL : 15000UL)) { connAt = 0; Bluefruit.disconnect(connHdl); }
  if (setApplyDirty) {                               // a commit from the hub (v0.15.0)
    if (setErr[0]) { setSave(); Serial.printf("Settings v%u from the hub refused: %s\n", setRec.errVer, setErr); }
    else {
      const char *why = setCommit(setPend, setPendVer, true);
      if (why) { strlcpy(setErr, why, sizeof setErr); setRec.errVer = setPendVer; setSave(); Serial.printf("Settings v%u refused: %s\n", setPendVer, why); }
      else Serial.printf("Settings v%u from the hub in force%s\n", setRec.ver, setRec.trial ? " (on trial until the hub reaches this node again)" : "");
    }
    setApplyDirty = false;
    updateSetChar();
  }
  if (setKeepDirty) { setKeepDirty = false; setKeep(); updateSetChar(); }
  if (keyFree) {                                     // v0.18.0: back to signup, asked for by its own hub
    delay(300);                                      // its answer goes out first
    storeRemove(KEY_FILE);
    storeRemove(SET_FILE);
    Serial.println("Factory reset from the hub: hub link and settings forgotten, calibration kept. Restarting.");
    Serial.flush();
    delay(100);
    leaveUsb();
    NVIC_SystemReset();
  }
  if (!keyDirty) return;
  keyDirty = false;
  bool saved = saveKey();
  Serial.println(saved ? "Linked to a hub (link key saved)" : "Link key couldn't be saved");
#if GW_EVT1
  if (saved) blink(LED_GREEN, 3);                    // v0.16.0: paired
#endif
}

// Same service and behavior as Bluefruit's BLEDfu (legacy DFU, buttonless start), with one change: the start
// command is only accepted in the window after a reset, or from a connection that authenticated with the link key.
static const uint8_t UUID_DFU_SVC[16]  = {0x23, 0xD1, 0xBC, 0xEA, 0x5F, 0x78, 0x23, 0x15, 0xDE, 0xEF, 0x12, 0x12, 0x30, 0x15, 0x00, 0x00};
static const uint8_t UUID_DFU_CTRL[16] = {0x23, 0xD1, 0xBC, 0xEA, 0x5F, 0x78, 0x23, 0x15, 0xDE, 0xEF, 0x12, 0x12, 0x31, 0x15, 0x00, 0x00};
static const uint8_t UUID_DFU_PKT[16]  = {0x23, 0xD1, 0xBC, 0xEA, 0x5F, 0x78, 0x23, 0x15, 0xDE, 0xEF, 0x12, 0x12, 0x32, 0x15, 0x00, 0x00};
static const uint8_t UUID_DFU_REV[16]  = {0x23, 0xD1, 0xBC, 0xEA, 0x5F, 0x78, 0x23, 0x15, 0xDE, 0xEF, 0x12, 0x12, 0x34, 0x15, 0x00, 0x00};
extern "C" void bootloader_util_app_start(uint32_t start_addr);
BLEService dfuSvc(UUID_DFU_SVC);
BLECharacteristic dfuCtrl(UUID_DFU_CTRL);

static uint16_t dfuCrc16(const uint8_t *p, uint8_t n) {
  uint16_t crc = 0xFFFF;
  while (n--) { uint8_t x = crc >> 8 ^ *p++; x ^= x >> 4; crc = (crc << 8) ^ ((uint16_t)(x << 12)) ^ ((uint16_t)(x << 5)) ^ ((uint16_t)x); }
  return crc;
}

static void dfuCtrlCb(uint16_t conn_hdl, BLECharacteristic *chr, ble_gatts_evt_write_t *request) {
  if (request->handle != chr->handles().value_handle || !plainWrite(request)) return;
  BLEConnection *conn = Bluefruit.Connection(conn_hdl);
  ble_gatts_rw_authorize_reply_params_t reply = {.type = BLE_GATTS_AUTHORIZE_TYPE_WRITE};
  if (!(authed || (!keyOk && dfuWindowOpen()))) {   // v0.14.2: a paired node updates only from its hub (as keys, above)
    reply.params.write.gatt_status = BLE_GATT_STATUS_ATTERR_INSUF_AUTHORIZATION;
    sd_ble_gatts_rw_authorize_reply(conn_hdl, &reply);
    return;
  }
  if (!chr->notifyEnabled(conn_hdl)) {
    reply.params.write.gatt_status = BLE_GATT_STATUS_ATTERR_CPS_CCCD_CONFIG_ERROR;
    sd_ble_gatts_rw_authorize_reply(conn_hdl, &reply);
    return;
  }
  reply.params.write.gatt_status = BLE_GATT_STATUS_SUCCESS;
  reply.params.write.update = 1;                     // an accepted write must hand its data back (v0.13.1)
  reply.params.write.offset = request->offset;
  reply.params.write.len    = request->len;
  reply.params.write.p_data = request->data;
  if (sd_ble_gatts_rw_authorize_reply(conn_hdl, &reply) != NRF_SUCCESS) replyErrs++;
  if (request->data[0] != 1) return;                 // 1 = START DFU

  // Hand the connection data to the bootloader (at 0x20007F80) so it keeps the same address and the client
  // can reconnect. (The hub links and updates in separate connections, so a new link key is already saved.)
  typedef struct { ble_gap_addr_t addr; ble_gap_irk_t irk; ble_gap_enc_key_t enc_key; uint8_t sys_attr[8]; uint16_t crc16; } peer_data_t;
  static_assert(offsetof(peer_data_t, crc16) == 60, "bootloader peer data layout");
  peer_data_t *peer = (peer_data_t *)(0x20007F80UL);
  varclr(peer);
  uint16_t sysattr_len = sizeof(peer->sys_attr);
  sd_ble_gatts_sys_attr_get(conn_hdl, peer->sys_attr, &sysattr_len, BLE_GATTS_SYS_ATTR_FLAG_SYS_SRVCS);
  peer->addr = conn->getPeerAddr();
  if (conn->secured()) {
    bond_keys_t bkeys;
    if (conn->loadBondKey(&bkeys)) { peer->addr = bkeys.peer_id.id_addr_info; peer->irk = bkeys.peer_id.id_info; peer->enc_key = bkeys.own_enc; }
  }
  peer->crc16 = dfuCrc16((uint8_t *)peer, offsetof(peer_data_t, crc16));
  Bluefruit.Advertising.restartOnDisconnect(false);
  conn->disconnect();
  sd_power_gpregret_clr(0, 0xFF);
  if (sd_power_gpregret_set(0, 0xB1) != NRF_SUCCESS) return;   // 0xB1 = DFU over the air
  if (sd_softdevice_disable() != NRF_SUCCESS) return;
  NVIC->ICER[0] = 0xFFFFFFFF; NVIC->ICPR[0] = 0xFFFFFFFF;
#if defined(__NRF_NVIC_ISER_COUNT) && __NRF_NVIC_ISER_COUNT == 2
  NVIC->ICER[1] = 0xFFFFFFFF; NVIC->ICPR[1] = 0xFFFFFFFF;
#endif
  if (sd_softdevice_vector_table_base_set(NRF_UICR->NRFFW[0]) != NRF_SUCCESS) return;
  // Leave USB (v0.21.3): without this the computer didn't notice the update over the air, and kept a port that no
  // longer answered, also once the new firmware ran. No wait as in leaveUsb(): it stays off until the new firmware starts.
  // All of it off, as the USB driver does when the cable goes (v0.21.5): nothing resets the chip on the way to the new
  // firmware. With only the pull-up off, its driver skips switching USB on and waits for ever for it to be ready.
  if (NRF_USBD->ENABLE) {
    NRF_USBD->USBPULLUP = 0; __ISB(); __DSB();
    NRF_USBD->INTENCLR = NRF_USBD->INTEN;
    NRF_USBD->ENABLE = 0; __ISB(); __DSB();
  }
  __set_CONTROL(0);
  bootloader_util_app_start(NRF_UICR->NRFFW[0]);
}

static void beginLinkServices() {
  gwSvc.begin();
  gwInfo.setProperties(CHR_PROPS_READ);   gwInfo.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);  gwInfo.setMaxLen(40); gwInfo.begin();
  gwNonce.setProperties(CHR_PROPS_READ);  gwNonce.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS); gwNonce.setFixedLen(16); gwNonce.begin();
  gwAuth.setProperties(CHR_PROPS_WRITE);  gwAuth.setPermission(SECMODE_NO_ACCESS, SECMODE_OPEN);  gwAuth.setFixedLen(16);
  // false: run the callback on the event itself. Deferred (the default), Bluefruit copies the write only up to
  // its first data byte, and the key and proof are 16 bytes (v0.13.2).
  gwAuth.setWriteAuthorizeCallback(authWriteCb, false); gwAuth.begin();
  gwKey.setProperties(CHR_PROPS_WRITE);   gwKey.setPermission(SECMODE_NO_ACCESS, SECMODE_OPEN);   gwKey.setFixedLen(16);
  gwKey.setWriteAuthorizeCallback(keyWriteCb, false); gwKey.begin();
  gwDiag.setProperties(CHR_PROPS_READ);   gwDiag.setPermission(SECMODE_OPEN, SECMODE_NO_ACCESS);  gwDiag.setMaxLen(160); gwDiag.begin();
  gwSet.setProperties(CHR_PROPS_READ | CHR_PROPS_WRITE); gwSet.setPermission(SECMODE_OPEN, SECMODE_OPEN); gwSet.setMaxLen(400);
  gwSet.setWriteAuthorizeCallback(setWriteCb, false); gwSet.begin();   // on the event itself, with the full write (as the key)

  dfuSvc.begin();
  BLECharacteristic pkt(UUID_DFU_PKT);
  pkt.setTempMemory(); pkt.setProperties(CHR_PROPS_WRITE_WO_RESP); pkt.setMaxLen(20); pkt.begin();
  dfuCtrl.setProperties(CHR_PROPS_WRITE | CHR_PROPS_NOTIFY); dfuCtrl.setMaxLen(23);
  dfuCtrl.setWriteAuthorizeCallback(dfuCtrlCb); dfuCtrl.begin();
  BLECharacteristic rev(UUID_DFU_REV);
  rev.setTempMemory(); rev.setProperties(CHR_PROPS_READ); rev.setFixedLen(2); rev.begin(); rev.write16(0x0001);   // "application mode"

  Bluefruit.Periph.setConnectCallback(connectCb);
  Bluefruit.Periph.setDisconnectCallback(disconnectCb);
  newNonce();
  updateInfo();
  updateDiag();
  updateSetChar();
}

// ---- link door (host-tested: tools/link_door_test.cpp) ----
// Does this burst take a connection? Not linked, or within 10 minutes of a restart or of its hub being in: yes. On
// trial or FAST: yes. Else once every DOOR_MS (every burst, when readings are further apart than that).
static bool linkDoor(bool linked, bool window, bool busy, uint32_t sinceHub, uint32_t sinceDoor, uint32_t reportMs) {
  if (!linked || window || busy || sinceHub < DOOR_MS) return true;
  return sinceDoor >= DOOR_MS - (reportMs < DOOR_MS ? reportMs / 2 : DOOR_MS);
}
// ---- end link door ----

static void advertise(const uint8_t *svc, uint8_t len) {
  // A node no hub has linked: every burst takes a connection, and in the window after a reset it advertises
  // continuously, for a hub or a phone. A linked node (v0.17.0) opens a door now and then (linkDoor); what a
  // connection may do is decided by the link key. While connected, the reading goes out as a non-connectable burst.
  static uint32_t lastDoor = 0;
  uint32_t now = millis();
  bool fast = fastUntil && (int32_t)(fastUntil - now) > 0;
  bool door = linkDoor(keyOk, dfuWindowOpen(), setRec.trial || fast, hubInAt ? now - hubInAt : UINT32_MAX, lastDoor ? now - lastDoor : UINT32_MAX, REPORT_MS);
  bool connectable = Bluefruit.connected() == 0 && door;
  bool continuous = connectable && !keyOk && dfuWindowOpen();
  if (connectable) { lastDoor = now | 1; updateInfo(); updateDiag(); }   // what a connection reads
  Bluefruit.Advertising.stop();
  Bluefruit.Advertising.clearData();
  Bluefruit.ScanResponse.clearData();
  Bluefruit.Advertising.addFlags(BLE_GAP_ADV_FLAGS_LE_ONLY_GENERAL_DISC_MODE);
  Bluefruit.Advertising.addData(BLE_GAP_AD_TYPE_SERVICE_DATA, svc, len);
  Bluefruit.ScanResponse.addName();                     // "GW", also when it takes no connection (see below)

  Bluefruit.Advertising.setType(connectable ? BLE_GAP_ADV_TYPE_CONNECTABLE_SCANNABLE_UNDIRECTED
                                            : BLE_GAP_ADV_TYPE_NONCONNECTABLE_SCANNABLE_UNDIRECTED);
  // Scannable on purpose (v0.17.1): the library always attaches a scan response, and the radio refuses one on the
  // non-scannable type. In 0.17.0 start() failed for that, unseen, and nine readings in ten were never sent.
  Bluefruit.Advertising.setInterval(ADV_INTERVAL_MS * 1000 / 625, ADV_INTERVAL_MS * 1000 / 625);
  Bluefruit.Advertising.restartOnDisconnect(false);
  uint8_t secs = connectable && ADV_BURST_S < DOOR_S ? DOOR_S : ADV_BURST_S;
  Bluefruit.Advertising.setFastTimeout(secs);                   // else the slow phase adds to it (v0.13.5)
  if (!Bluefruit.Advertising.start(continuous ? 0 : secs)) {    // 0 = until the next reading replaces it
    Serial.println("Broadcast refused by the radio: sending it as a connectable one");
    Bluefruit.Advertising.setType(BLE_GAP_ADV_TYPE_CONNECTABLE_SCANNABLE_UNDIRECTED);
    Bluefruit.Advertising.start(secs);
  }
}

#else  // GW_ESP32: Arduino Nano ESP32 test node
// Broadcast only. The adverts are non-connectable, so the hub reads the packet but never connects:
// no link key, no Bluetooth updates (the hub only checks nodes whose adverts accept connections).
static BLEAdvertising *adv = nullptr;
static uint32_t burstEndsAt = 0;
static void updateSetChar() {}                       // no link, so no settings over the radio: CFG over USB only                     // millis() when the current burst stops (0 = radio quiet)

static void bleBegin() {
  BLEDevice::init("GW");
  BLEDevice::setPower(ESP_PWR_LVL_P3);               // +3 dBm, the nearest ESP32 step to the XIAO's +4
  adv = BLEDevice::getAdvertising();
  adv->setScanResponse(false);
#if defined(CONFIG_BLUEDROID_ENABLED)
  adv->setAdvertisementType(ADV_TYPE_NONCONN_IND);
#else
  adv->setAdvertisementType(BLE_GAP_CONN_MODE_NON);  // NimBLE build of the core's BLE library
#endif
  adv->setMinInterval(ADV_INTERVAL_MS * 1000 / 625);
  adv->setMaxInterval(ADV_INTERVAL_MS * 1000 / 625);
}

// Same advert as the XIAO's non-connectable burst: flags, then the BTHome service data.
static void advertise(const uint8_t *svc, uint8_t len) {
  uint8_t raw[31], n = 0;
  raw[n++] = 2;       raw[n++] = 0x01; raw[n++] = 0x06;          // flags: LE general discoverable, no BR/EDR
  raw[n++] = len + 1; raw[n++] = 0x16;                           // service data; svc starts with the 0xFCD2 UUID
  memcpy(raw + n, svc, len);
  n += len;
  BLEAdvertisementData d;
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  d.addData((char *)raw, n);                         // Espressif's "esp32" package 3.x
#else
  d.addData(std::string((char *)raw, n));            // Arduino's "Arduino ESP32 Boards" package (2.0.x)
#endif
  adv->stop();
  adv->setAdvertisementData(d);
  adv->start();
  burstEndsAt = (millis() + ADV_BURST_S * 1000UL) | 1;
}

// Called from the wait loop: ends the burst after ADV_BURST_S, like the XIAO's advertising timeout.
static void serviceBurst() {
  if (burstEndsAt && (int32_t)(millis() - burstEndsAt) >= 0) { adv->stop(); burstEndsAt = 0; }
}
#endif

void setup() {
  Serial.begin(115200);
  snprintf(fwText, sizeof fwText, "%s%s", FW_VERSION, GW_EVT1 ? "-" GW_BOARD_NAME : "");

  pinMode(LED_RED, OUTPUT);   digitalWrite(LED_RED, HIGH);    // LEDs are active-low: off
  pinMode(LED_GREEN, OUTPUT); digitalWrite(LED_GREEN, HIGH);
  pinMode(LED_BLUE, OUTPUT);  digitalWrite(LED_BLUE, HIGH);

#if GW_NRF52 && !GW_DVT1                             // the Raytac module has no flash chip
  flashSleep();                                      // the unused QSPI flash chip: about 20 uA saved (v0.13)
#endif
  pinMode(PIN_CAP_POWER, OUTPUT_STRONG);             // the probe pulls a few mA (EVT1: the electrode drive, D3)
  digitalWrite(PIN_CAP_POWER, LOW);
#if GW_EVT1
  pinMode(PIN_EC_DRV_A, OUTPUT);  digitalWrite(PIN_EC_DRV_A, LOW);   // both low: no current through the pads
  pinMode(PIN_EC_DRV_B, OUTPUT);  digitalWrite(PIN_EC_DRV_B, LOW);
  pinMode(PIN_NTC_POWER, OUTPUT); digitalWrite(PIN_NTC_POWER, LOW);
  digitalWrite(PIN_OSC_EN, HIGH); pinMode(PIN_OSC_EN, OUTPUT);       // off: Q1 is a P-FET, so low would power it (v0.19.0)
  buttonBegin();                                    // SW1, with its SENSE latch
#if GW_NRF52
  modeRead();                                        // v0.21.0: how this start came about
#endif
#else
  pinMode(PIN_DHT_POWER, OUTPUT_STRONG);             // DHT11 VCC on D3 (v0.13): up to 2.5 mA while measuring
  dht.begin();
  dhtPowerOff();                                     // off until the first reading
#endif
  storeBegin();
  loadCal();
#if GW_EVT1
  loadEcCal();
  loadCal2();
#endif
  calShadow();
  loadSettings();                                    // v0.15.0: overrides from the hub or CFG (before the radio starts)
#if LIGHT_SENSOR == LIGHT_I2C
  Wire.begin();
  shtOk  = sht4xBegin();
  ahtOk  = !shtOk && aht20Begin();
  vemlOk = veml.begin();
  if (vemlOk) veml.enable(false);                    // shut down until the first reading
#if GW_EVT1
  ltrOk  = false;                                    // no UV sensor on EVT1: leave 0x53 alone
  airSrc = shtOk ? "sht4x" : ahtOk ? "aht20" : "none";
#else
  ltrOk  = ltr390Begin();
  airSrc = shtOk ? "sht4x" : ahtOk ? "aht20" : "dht11";
#endif
  Serial.printf("I2C sensors on %s: air %s, light %s, UV %s\n", I2C_PINS, airSrc, lightName(), ltrOk ? "ltr390" : "none");
#else
  pinMode(PIN_LDR_POWER, OUTPUT_STRONG);
  digitalWrite(PIN_LDR_POWER, LOW);
#endif

#if GW_NRF52
  analogReference(AR_VDD4);                          // full scale = VDD -> ratiometric readings
  analogReadResolution(12);
  loadKey();
#if GW_EVT1
  privNow = gwmHow == GWM_PRIVATE && privWanted();   // v0.21.0: this start runs the private link, and Bluetooth stays off
#endif
  if (privNow) {
    wakeSem = xSemaphoreCreateBinary();
#if GW_EVT1
    privBegin();
#endif
  } else {
  Bluefruit.begin();
  Bluefruit.autoConnLed(false);
  Bluefruit.setTxPower(TX_POWER_DBM);
  Bluefruit.Advertising.setFastTimeout(ADV_BURST_S);  // v0.13.5: else the fast phase (30 s) runs before any stop time
  Bluefruit.setName("GW");
  wakeSem = xSemaphoreCreateBinary();
  beginLinkServices();
  bledis.setManufacturer("GROUNDWELL");
  bledis.setModel("Sensor node");
  bledis.setSoftwareRev(fwText);                 // firmware revision stays the bootloader's (update apps read it)
  bledis.begin();
  }
#else
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);                    // widest input range, about 0 to 3.1 V
  wakeSem = xSemaphoreCreateBinary();
  bleBegin();
#endif

  char mac[18];
  addrText(mac);
  Serial.printf("GROUNDWELL node fw %s  address %s\n", fwText, mac);
#if GW_EVT1
  if (!privNow && gwmHow == GWM_BT) sayStarted();    // green: 1 blink started, 6 on a new firmware (v0.16.0)
#endif
#if GW_NRF52
  if (privNow) Serial.println("Radio: private link");
  Serial.printf("Hub link: %s\n", keyOk ? "linked" : "not linked yet (a hub links it within 10 minutes of a reset)");
  if (DFU_WINDOW_MS && !privNow) Serial.printf("Bluetooth updates open for %lu min: nRF Connect > \"GW\" > DFU\n", (unsigned long)(DFU_WINDOW_MS / 60000));
#else
  Serial.println("Arduino Nano ESP32 test node: broadcast only. The hub reads it but won't link or update it; flash it over USB.");
#endif
  Serial.printf("Settings v%u%s%s: %u changed from the defaults (CFG lists them)\n", setRec.ver, setRec.trial ? " on trial" : "",
                setCorrupt ? ", record was damaged so defaults are in force" : "", setRec.cur.n);
  if (calOk) Serial.printf("Factory calibration: air %u, water %u (sending moisture %%)\n", cal.air, cal.water);
  else       Serial.println("No factory calibration yet (sending the raw capacitive count). Send CAL AIR, then CAL WATER.");
#if GW_EVT1
  if (ecCalOk) Serial.printf("EVT1 board: EC cell constant %.4f /cm (from CAL EC)\n", ecK);
  else         Serial.printf("EVT1 board: EC not calibrated, using %.2f /cm. Stake in 1413 uS/cm standard, then CAL EC 1413.\n", ecK);
  Serial.printf("EVT1 board: calibration mask %02lx (1 moisture, 2 EC, 4 light, 8 air T, 10 soil T). First power-up: send SELFTEST.\n", (unsigned long)calMask());
#endif
}

void loop() {
  static uint32_t nextAt = 0;
#if GW_EVT1
  static BtnState btn = {};
#endif
  if (nextAt == 0) {
    nextAt = millis();
#if GW_EVT1 && GW_NRF52
    if (privNow && privKeepWait > 1500) nextAt += privKeepWait - 1000;   // keep the place in the schedule: a restart takes about a second
    while (privNow && (int32_t)(nextAt - millis()) > 0) {   // up to a whole interval: the button and USB work meanwhile
      guardKick();
      serviceSerial();
      if (fastKick || leftMs(fastUntil)) modeRestart(GWM_DOOR, 0);
      if (!privWanted()) modeRestart(GWM_BT, 0);
      waitingLight(btn.held);
      BtnEvent e = btn.step(digitalRead(PIN_BUTTON) == LOW, buttonLatched(), millis());
      if (e == BTN_MARK_HOLD) blink(LED_GREEN, 1);
      else if (e == BTN_MARK_LONG) blink(LED_GREEN, 2);
      else if (e == BTN_CLICK) buttonRestart(false);
      else if (e == BTN_LONG) buttonRestart(true);
      else if (e == BTN_DOUBLE) { identUntil = (millis() + IDENT_MS) | 1; glow(); modeRestart(GWM_DOOR, 0); }
      else if (e == BTN_HOLD) { fastUntil = millis() + FAST_FOR_MS; modeRestart(GWM_DOOR, 0); }
      uint32_t left = nextAt - millis(), nap = btn.held || btn.pend ? 20 : Serial ? 50 : BUTTON_POLL_MS;
      if ((int32_t)left > 0) delay(left < nap ? left : nap);
    }
#endif
  }
  const uint32_t beatAt = nextAt;                    // v0.21.0: this reading's moment

  // v0.13: the DHT11 powers up first; soil, supply, light and UV are read during its 1.2 s warm-up.
  bool dhtNow   = dhtInUse();
  if (dhtNow) dhtPowerOn();
  uint16_t cap  = readCapacitive();
  float vdd     = readVDD();
  lastVdd       = vdd;
  float lux = 0;
#if GW_EVT1
  bool luxOk    = vdd >= LIGHT_MIN_VDD && readLight(lux);   // below 2.5 V the VEML6030 is out of spec: send no light
  if (luxOk) lux *= luxScale;                                // CAL LUX: the scale through the light pipe
#else
  bool luxOk    = readLight(lux);
#endif
  uint8_t pid   = ++packetId;
  float uvi = 0;
  bool uvOk     = readUV(uvi);
  float tempC = 0, rh = 0;
  bool airRead  = readAirCycle(tempC, rh);
#if GW_EVT1
  if (airRead) tempC += airTOff;                     // CAL AIRT
#endif
  readings++;
  if (!airRead) airFails++;
  static AirFilter airF = {false, false, 0, 0, 0, 0};
  bool airOk    = airRead && airFilter(airF, tempC, rh);
  int32_t capPct = calOk ? (int32_t)probeScaleX100(cap) : -1;

  uint8_t svc[31];
  // send (v0.15.0): what the packet carries besides moisture and supply. Read either way, so the serial line and
  // the air filter don't change; only the packet does.
  bool airTx = airOk && (SEND_MASK & 1), luxTx = luxOk && (SEND_MASK & 2), uvTx = uvOk && (SEND_MASK & 4);
  uint8_t len = buildBTHome(svc, pid, airTx, tempC, rh, luxTx, lux, vdd, capPct, cap, uvTx, uvi);
#if GW_EVT1
  {                                                  // soil EC and temperature ride on every reading (no UV block to share with)
    float ohms = readSoilOhms(), soilC = 0;
    bool soilOk = readSoilTemp(soilC);
    if (soilOk) soilC += soilTOff;                   // CAL SOILT
    lastEcUs = ecMicroSiemens(ohms, ecK);
    lastEcOk = true;                                 // an open circuit reads 0 uS/cm: dry soil, or the stake is out
    lastSoilOk = soilOk;
    if (soilOk) lastSoilC = soilC;
    len = appendSoil(svc, len, (SEND_MASK & 8) != 0, ecWire(lastEcUs, ecCalOk), soilOk && (SEND_MASK & 16), soilC);   // top bit: not calibrated yet
  }
#endif
  // v0.20.0: "it's me". BTHome's device-info byte has a flag for a packet sent because something happened (bit 2,
  // "trigger based"). Hubs before 0.23.0 ignore it; newer ones tell the app which plant this sensor is in.
  bool ident = identUntil && (int32_t)(identUntil - millis()) > 0;
  if (ident) svc[2] |= 0x04;
  else identUntil = 0;
#if GW_EVT1 && GW_NRF52
  guardKick();
  if (privNow) {
    // On the beat, it goes out GWL_SEND_AT_MS after its moment, however long the sensors took: the hub knows when to listen.
    bool beat = !identNow && !(fastUntil && (int32_t)(fastUntil - millis()) > 0) && REPORT_MS >= 20000;
    while (beat && (int32_t)(beatAt + GWL_SEND_AT_MS - millis()) > 0) delay(5);
    privStart(svc, len, beat ? beatAt + GWL_SEND_AT_MS : millis(), beat);
  } else
#endif
  advertise(svc, len);
  setAfterReading();                                 // v0.15.0: a change on trial goes back if the hub hasn't reached the node
  uint32_t now = millis(), dt = lastSentAt ? now - lastSentAt : 0;
  lastSentAt = now;

  if (vdd < 1.6f) Serial.println("WARNING: VDD reading is impossible (the chip needs 1.7 V); please report this line.");
  char airTxt[48], luxTxt[48], capTxt[32], dht1Txt[32] = "";
  if (airOk)        snprintf(airTxt, sizeof airTxt, "air %.1f C %.0f%%RH", tempC, rh);
  else if (airRead) snprintf(airTxt, sizeof airTxt, "air: %.1f C %.0f%%RH held (jump)", tempC, rh);
  else              snprintf(airTxt, sizeof airTxt, "air: %s read failed", airSrc);
  if (dhtNow && DHT_SECOND_MS) {                     // the first read after power-up, to compare (see DHT_SECOND_MS)
    if (dht1Ok) snprintf(dht1Txt, sizeof dht1Txt, " (1st %.1f C %.0f%%)", dht1T, dht1H);
    else        snprintf(dht1Txt, sizeof dht1Txt, " (1st failed)");
  }
#if LIGHT_SENSOR == LIGHT_I2C
  if (luxOk) snprintf(luxTxt, sizeof luxTxt, uvOk ? "light %.0f lux uv %.1f" : "light %.0f lux", lux, uvi);
  else       snprintf(luxTxt, sizeof luxTxt, "light: none");
#else
  snprintf(luxTxt, sizeof luxTxt, "light %.0f lux (adc %u)", lux, ldrAdc);
#endif
  if (capPct >= 0) snprintf(capTxt, sizeof capTxt, "capacitive %4u = %5.1f%%", cap, capPct / 100.0f);
  else             snprintf(capTxt, sizeof capTxt, "capacitive %4u (uncal)", cap);
#if GW_EVT1
  char soilTxt[48] = "";
  snprintf(soilTxt, sizeof soilTxt, lastSoilOk ? "  soil %u uS/cm %.1f C" : "  soil %u uS/cm", lastEcUs, lastSoilC);
  Serial.printf("#%u dt=%lums  %s  %s  %s  VDD %.2f V%s\n", packetId, (unsigned long)dt, capTxt, airTxt, luxTxt, vdd, soilTxt);
#else
  Serial.printf("#%u dt=%lums  %s  %s%s  %s  VDD %.2f V\n", packetId, (unsigned long)dt, capTxt, airTxt, dht1Txt, luxTxt, vdd);
#endif

  // Absolute schedule: the next reading is due REPORT_MS after the last one was due, however long this
  // one took. The wait is a loop on the clock, so it can't end early, and it answers serial commands.
  uint32_t every = (fastUntil && (int32_t)(fastUntil - millis()) > 0) ? FAST_REPORT_MS : REPORT_MS;
  if (identNow) identNow = false;                    // the extra "it's me" reading: the schedule stays where it was,
  else nextAt += every;                              // so the hub still finds the next reading at its usual moment
#if GW_EVT1 && GW_NRF52
  if (every == FAST_REPORT_MS && fastUntil) flash(1);   // fast readings: a flash after each (v0.19.0), once the light is read
#endif
  if ((int32_t)(millis() - nextAt) >= 0) nextAt = millis() + every;       // fell behind (a 10 s calibration, say)
  while ((int32_t)(nextAt - millis()) > 0) {
#if GW_EVT1 && GW_NRF52
    guardKick();
    if (px.on) {                                     // v0.21.0: the copies that are due, and what came of them
      uint8_t got = privService();
      if (got == LT_ANSWER || got == LT_GO_BACK) Serial.printf("Private link: #%u answered on try %u\n", px.svc[4], px.copy);
      if (got == 0xFF) Serial.printf("Private link: #%u got no answer in %u tries (%u in a row)\n", px.svc[4], px.copy, privMissRun);
      if (got == LT_GO_BACK) modeRestart(GWM_DOOR, 0);
      if (got == 0xFF && privMissRun >= GWM_MISSES && !privCompare()) { if (gwmFalls < 15) gwmFalls++; modeRestart(GWM_FALL, 0); }
    }
    if (privNow && !px.on && !privWanted()) modeRestart(GWM_BT, 0);      // turned off over USB, or unlinked
    if (privNow && !px.on && privCompare() && millis() > privCompare()) modeRestart(GWM_DOOR, 0);   // comparing: Bluetooth's turn
#endif
    serviceSerial();
#if GW_EVT1 && GW_NRF52
    if (privNow && (fastKick || leftMs(fastUntil))) modeRestart(GWM_DOOR, 0);   // FAST: over Bluetooth, where the hub looks for it
#endif
    if (fastKick) {                                  // FAST (v0.13): next reading within 5 s, not up to a minute
      fastKick = false;
      uint32_t soon = millis() + FAST_REPORT_MS;
      if ((int32_t)(nextAt - soon) > 0) nextAt = soon;
    }
#if GW_EVT1
    {                                                // SW1 (v0.14.2): click, hold 3 s, hold 10 s (see BtnState)
#if GW_NRF52
      waitingLight(btn.held);
#endif
      BtnEvent e = btn.step(digitalRead(PIN_BUTTON) == LOW, buttonLatched(), millis());
      if (e == BTN_MARK_HOLD) blink(LED_GREEN, 1);   // 3 s: let go now for fast readings
      else if (e == BTN_MARK_LONG) blink(LED_GREEN, 2);// 10 s: let go now for a factory reset
      else if (e == BTN_CLICK) buttonRestart(false);
      else if (e == BTN_LONG) buttonRestart(true);
      else if (e == BTN_DOUBLE) {                    // v0.20.0: "it's me" for 2 minutes, a reading now, a long glow
        identUntil = (millis() + IDENT_MS) | 1;
        identNow = true;
        Serial.println("Button: double click, it's me (2 minutes)");
        glow();
#if GW_NRF52
        if (privNow) modeRestart(GWM_DOOR, 0);       // the hub listens for private readings at their moment only
#endif
        break;
      }
      else if (e == BTN_HOLD) {
        fastUntil = millis() + FAST_FOR_MS;
        Serial.println("Button: FAST readings for 5 minutes");
#if GW_NRF52
        if (privNow) modeRestart(GWM_DOOR, 0);
#endif
        nextAt = millis();                           // read now, then every 5 s
        break;
      }
    }
#endif
#if GW_NRF52
    if (!privNow) serviceLink();
#if GW_EVT1
    if (!privNow) {                                  // v0.21.0: time to go private? Not within 2 s of the next reading: it keeps its place
      bool busy = Bluefruit.connected() || btn.held || btn.pend || ident || keyDirty || setApplyDirty || setKeepDirty || (fastUntil && (int32_t)(fastUntil - millis()) > 0);
      uint32_t toNext = nextAt - millis(), up = millis();
      if (toNext > 2000 && toNext < nextAt - beatAt - 8000 &&
          gwmGoPrivate(privWanted(), keyOk, setRec.trial, busy, gwmHow, gwmFalls, up, hubInAt ? up - hubInAt : UINT32_MAX, privCompare())) modeRestart(GWM_PRIVATE, toNext);
    }
#endif
#else
    serviceBurst();
#endif
    uint32_t left = nextAt - millis();
    if ((int32_t)left <= 0) break;
#if GW_EVT1
    uint32_t pollMs = Serial ? 50 : BUTTON_POLL_MS;   // the button is polled, so the CPU wakes four times a second at most
    if (btn.held || btn.pend) pollMs = 20;            // ... but often while a click waits for a second one (v0.20.0)
    uint32_t wait = left > pollMs ? pollMs : left;
#if GW_NRF52
    if (px.on && privWaitMs() < wait) wait = privWaitMs();
#endif
#elif GW_NRF52
    uint32_t wait = Serial ? (left > 50 ? 50 : left) : left;
#else
    uint32_t wait = left > 50 ? 50 : left;           // also ends the 6 s burst on time
#endif
    xSemaphoreTake(wakeSem, pdMS_TO_TICKS(wait));    // the CPU sleeps here; a link-key write wakes it early
  }
}
