/*
  GROUNDWELL hub
  v0.24.1: says each reading of its nodes on USB: "Reading EC:9F #45 private try 1 -72 dBm 3010 mV" (tools/link_cases.py).
  v0.24.0: the private link, switched off, and readings lost per node.
    - Setting 19 "private" = 1: the hub hears its nodes (0.21.0, with their own "private" at 1) over IEEE 802.15.4 as well
      as Bluetooth, and answers each reading (private_hub.h, gw_link.h, docs/PRIVATE_LINK.md). At 0 nothing changes.
    - The upload carries "link": per node, which link, readings heard and lost in the last hour and day, tries per reading,
      and falls back to Bluetooth. Counted with the private link off too.
    - Looking round for a missing node no longer comes at even minutes. A node with a reading every 30 minutes could fall
      between the looks each time and never be found after the hub restarted.
    - Short words of its own for TLS errors (tls_text.cpp), which frees 16 KB for the above.
  v0.23.0: "it's me". Double click a node's button (node 0.20.0) or the hub's own, and the app shows which plant or hub
    it is, and can send a notification.
    - A node's readings carry BTHome's trigger flag for 2 minutes after a double click. The first one heard is one press
      (PRESS_GAP_MS): the hub uploads at once with "press":[[MAC, seconds ago]], and listens for 6 minutes.
    - The hub's own double click: a long glow and "hpress":seconds ago. Presses are sent until an upload is accepted.
    - The hub listens (not rests) while the upload reply says "live", so the app's "Which sensor is this?" hears a
      press within a second or two instead of at the node's next reading.
    - The button: a single click restarts 600 ms after it is let go, once no second click came (BtnState). Holds as before.
  v0.22.0: one release for EVT1 and DVT1 nodes.
    - The spare update slot keeps two node builds, one per board (nfws: EVT1 at 0, DVT1 at NFW_AT_1). Each node gets the
      build whose version ends like its own ("-evt1", "-dvt1"). The DVT1 one is fetched once a DVT1 node has been checked.
    - New reply fields "fwNode2" and "fwNode2Size" (file node2); the hub reports its second build as "node2".
  v0.21.0: a status light, dark in normal running, and the board's oscillator really off.
    - The light shows only when the hub wants something, is busy, or listens for a new sensor (ledPick, ledPattern).
      It is the XIAO's yellow LED and, on the hub's own board (rev 0.5), a green one on D10 under the clear tip.
    - D10 was held low to keep the 24 MHz oscillator off. On EVT1 rev 0.4 low turns it ON (Q1 is a P-FET): about
      6 mA all the time. It now rests high: oscillator off on rev 0.4, light off on rev 0.5.
    - A firmware download that stalls goes on where it stopped (cloudFetch). After a failure the hub tries again in 5 min,
      then 30, and at once when the release is asked for again on the admin site ("fwAt").
    - A button restart keeps USB up (see buttonRestart).
  v0.20.0: factory reset from the admin site.
    - "reset" in an upload reply: the hub says so in its next upload, then does what holding its button for 10 s does
      (forgets Wi-Fi and settings; identity, node links and calibration stay) and opens its setup hotspot.
    - "hand":"x|MAC|..." : at the node's next open burst the hub proves the link, tells the node to forget it
      (an all-zero key, node 0.18.0+), and drops the node and its saved name and points.
  v0.19.1: three repairs.
    - A Bluetooth connection that ended at the wrong moment left the library believing it was still connected. Every later
      check then failed at once ("no connection", 0 ms) until the hub restarted, so an updated node was never confirmed
      (GW-0001, 2026-12-31). The client is now checked before each use and replaced when stuck (clientReady).
    - Timers marked "now | 1" can lie 1 ms ahead, and the time since then wrapped round to 49 days. The hub restarted
      after its third failed upload instead of after 30 minutes, and the setup page gave up on a Wi-Fi at once.
    - Nothing gets through: after the one restart the hub tried nothing but reconnecting, for good. It now also turns
      Wi-Fi off and on, and restarts again every 6 hours (netStep).
  v0.19.0: runs cooler.
    - Bluetooth listening rests between readings. The hub knows when its nodes are due, so it listens hard for a second
      or two then, and turns the receiver off in between. It was on a quarter of the time, day and night, and was the
      hub's largest steady load. It listens normally while pairing is open, for 5 minutes after a start, while one of
      its nodes is missing, in FAST mode or due for a check, and looks round for 70 s every 10 minutes (listenWant).
      A hub without an identity listens all the time, as before.
    - The main loop rests 10 ms between rounds, not 2.
    - Reports the chip's temperature, on its page and in each upload.

  v0.18.0: keeps to its own nodes, listens when they speak, and one page that says how everything is.
    - A hub with an identity never connects to a node that isn't its own. Before, it asked every node it heard for a
      proof, after each start and once an hour, which cost the neighbour's node its battery. It connects to one only to
      pair it (pairing open, next to the hub, and holding no key), to take it over when the admin site moves it here,
      or when asked to check it. Another hub's nodes show as "nearby" only, with no readings kept.
    - It listens hard (three quarters of the time, not one quarter) for the few seconds around the moment one of its
      nodes is due, and an upload waits until that reading is in. So a node can send fewer copies (node 0.17.0).
    - A node of its own is dropped from the list only after two refused proofs, never after a lost connection.
    - A move that was already done by hand ("take" for a node that already proves this hub's key) ends at once. It used
      to hold back the node's settings for a day.
    - One page at http://gw-0001.local: Health, Sensors, Nodes, Log, Details, Settings. It replaces the dashboard and
      /diag (which still opens it). Settings of the hub can be changed there; risky ones run on trial, as from the cloud.

  v0.17.0: easier to find, easier to watch.
    - Each hub has its own name on the network: a hub with an identity is http://gw-0001.local (and gw-0001 in the
      router's list), so two hubs no longer both answer plants.local. Without an identity it is still plants.local.
    - Uploads keep their pace. One that came due during a node check or update used to be skipped for a whole period
      (up to 4 minutes of silence); now it goes out as soon as the radio is free. The first one goes out about 20 s
      after a start, not 2 minutes. A hub with nothing to send still checks in, so the app can always open its pairing.
    - Live: while someone watches the hub on the admin site, the upload reply carries "live":seconds, and each reading
      goes up within seconds of being heard.
    - The upload carries "health" (name, address, signal, memory, uploads) and "near" (every node it hears, linked or
      not, with its state), and takes "do":"id|restart", "id|check" or "id|blink" from the admin site, once each.
    - Node updates start about 30 s sooner: the hub tries the bootloader's own address first.
    - Out, to make room: Arduino IDE network uploads (ArduinoOTA; use /update or the admin site), and the breadboard
      sensors wired to the hub (DHT11, photoresistor; HUB_BREADBOARD=1 brings them back).

  v0.16.0: settings without a flash. The hub's tunable values (intervals, upload period, Wi-Fi and Bluetooth power
    settings, soil mapping, what the upload carries, its own sensors' timing) are in one table, SETS, with fixed ids
    and hard limits, and the admin site sets them: "set" in the upload reply ("h|ver|id=value,..."), applied at once,
    checked against the limits first. A change that could cut the hub off (upload period, scan, Wi-Fi sleep, CPU
    clock) runs on trial: it stays after two accepted uploads (and a node heard, if nodes were heard before), and goes
    back to the values before after 20 minutes without them, or after three restarts on trial. The admin site also
    sets each node's settings: the hub writes them at the node's next broadcast, after proving the link key, and
    confirms a radio change on a later connection (node 0.15.0+). Every upload carries the hub's settings readback
    ("hset") and each node's, read at its checks ("nset"), so the admin site shows what is really in force. A node
    that reports slower than STALE_MS allows counts as offline only after 3 of its own readings. CFG over USB, as on
    the node. Factory reset puts every setting back to its default.
    CI: the host tests now stop the build when one fails (a test that didn't compile used to pass), and the packet
    test stops before the CPU clock code it can't build.
  v0.15.6: power (the hub runs cooler, so the air sensor on the hub board reads less of the hub's own heat).
    Bluetooth listens 40 ms of every 160 ms (25%, was 50%): a node repeats each reading 24 times over 6 s, so a
    reading is still heard about 999 times in 1000 (the hub page's packet counts show it). Uploads every 120 s
    (was 60 s): half the TLS handshakes, still under the cloud's 180 s "late" mark (LATE_S). The CPU runs at
    80 MHz and steps up to 160 MHz only for an upload or a firmware download, so the Bluetooth pause during an
    upload stays as short as before. Wi-Fi sleeps between the router's beacons (max modem sleep, waking every
    third beacon, about 300 ms): the hub page answers a beat slower. Each one is a setting below (HUB_SCAN_*,
    UPLOAD_MS, HUB_CPU_MHZ, HUB_WIFI_PS); /diag shows the values in use.
  v0.15.6: quieter event records. Records below ACTIVITY_HI (link window, pairing closed, sensor config, transfer
    progress, the periodic HEALTH line) are compiled out (EVR_MIN_SEV in evr.h; -DEVR_MIN_SEV=0 brings them back),
    and the ring keeps 48 records instead of 90 (about 7 KB more free RAM for TLS).
  v0.15.6: the button (BOOT, or the EVT1 board's case button SW1) does three things by how long it is held, decided
    when it is let go: click to restart; hold 3 s (the yellow LED blinks once), let go, and the setup hotspot opens
    for 15 minutes, as before; hold 10 s (two blinks), let go, for a factory reset: Wi-Fi, cloud settings and the hub
    page's node settings are cleared, while the identity on the sticker, the node links and the board's calibration
    stay (three blinks, then it restarts into setup). Held over 30 s: taken as stuck, nothing happens. Restart and
    reset wait while a firmware update is being written. The hotspot used to open as soon as 3 s passed.
  v0.15.6: pairing. A node that holds a key is never written to: before, every hub in range wrote its key into every
    node that restarted, and the last one kept it, so a neighbour's hub could take your sensor. A new node (no key)
    pairs only while this hub's pairing is open and only if it is close (-65 dBm or stronger). Pairing opens from
    the app's "Add a sensor" ("pair":seconds in the upload reply; the upload says "pair" back while it is open) or
    the serial command PAIR [seconds] / PAIR STOP (the factory: tools/provision_hub.py --pair). A hub without its own
    identity keeps pairing open, as before. The window update (an update without proof in the node's window) is now
    only for unpaired nodes while pairing is open.
  v0.15.5: hand-over. Moving a pot to another hub on the admin site also moves its node's link, by radio, with no
    button press. The cloud makes a one-time key and sends it to both hubs ("hand" in the upload reply). The old hub,
    still linked, proves its own key at the node's next broadcast and writes the one-time key into it (a linked node
    takes a new key once proven), then stops sending it. The new hub proves the one-time key and writes its own.
    Neither hub's own key leaves it; the one-time key is useless once replaced. Each hub reports the result in its
    next upload ("hand"). The old hub must be in Bluetooth range of the node when it happens.
  v0.15.4: the groundwell hub board reads its own sensors, like a node: moisture electrode (2 MHz from the LEDC on D3),
    soil EC and temperature, SHT40 air, VEML6030 light (a small driver, no library). A hub that was never set up
    finds the board by itself (SHT40 and VEML6030 on the I2C bus) and turns them on; "This hub's own sensors" on the
    setup page does the same. The board's air sensor reads warm (the ESP32 next to it): its temperature takes an
    offset (setup page, or CAL AIRT <thermometer C> over USB) and its humidity is worked out again at the corrected
    temperature. Calibrate the electrode with CAL AIR / CAL WATER over USB (EVT1 limits); EC uses the
    default cell constant until calibrated. The hub page shows soil EC and temperature on the cards and an
    "All sensors" list of every node the hub hears, with whether it goes to the app.
  v0.15.3: the setup page lists the Wi-Fi networks the hub found as rows to tap (strongest first, signal bars, a
    lock when it needs a password); the password box appears for the one picked, with the cursor in it. "Other
    network..." for one not listed, "Search again" to scan again (the hotspot steps away for a few seconds).
  v0.15.2: the setup hotspot didn't go on the air on 0.15.0 and 0.15.1 (first hub tried, 2026-12-16), while the hub
    believed it was open. Those versions started a background Wi-Fi scan the moment the hotspot started, and again
    every minute. Now the hub scans once before it starts the hotspot and never while it is up, checks that the
    hotspot started (retries every 5 s, HOTSPOT_FAIL in the log), and IDENT adds a RADIO line with the radio's real
    state. Serial HOTSPOT restarts the hotspot.
  v0.15.1: open the box, plug in, scan. The sticker's QR joins the phone to the hub's hotspot (no password to type),
    the setup page opens by itself, and the hub tries the home Wi-Fi with its hotspot still up: the page says
    "Connected" or why not, on the spot. "Finish setup" closes the hotspot and opens the app with the sticker's code
    (PROVISION now stores it). If that page closes first, the app finds the hub by itself (cloud: nearby claim).
  v0.15.0: ready for a customer's first setup (docs/HUB_SETUP.md).
    - Its own identity: tools/provision_hub.py writes a hub ID and secret from the cloud (Admin > Accounts > Make
      hubs) at the factory. It uploads as itself, only to the GROUNDWELL cloud, and the customer claims it in the app
      with the sticker's code. A hub without one keeps the shared ingest key, under its own name: "home" if it was
      already uploading, else "hub-" and the end of its address (every hub used to upload as "home").
    - Only its own nodes go to the cloud (provisioned hubs): the ones linked to it. A neighbour's hub hears your nodes
      too, but no longer puts them in its garden. A new node links by itself in the 10 minutes after it powers up.
    - Setup page: Wi-Fi only for a provisioned hub (the rest under "More settings"), the update password is
      optional, the network list comes from a background scan (the page used to stall for a phone), and the
      page after Save says what to do next. The hotspot of a provisioned hub is named after its serial.
    - The EVT1 board's case button (SW1, D9) opens the hotspot like BOOT (hold 3 s). From v0.15.6: click, 3 s, 10 s.
    - EVT1 soil: EC and soil temperature go to the cloud ("soil" in each upload).
  v0.14.1: no functional change. A small test release for the cloud update path (the cloud admin site's rollout and Hub page install).
  Board: Seeed XIAO ESP32-C6, Arduino core "esp32 by Espressif Systems" 3.x (NOT 4.x: it replaced the BLE API),
         board "XIAO_ESP32C6", Tools > Partition Scheme: "Huge APP (3MB No OTA/1MB SPIFFS)".
         The menu only sets the IDE's size check: partitions.csv in this folder replaces the layout with two
         1.875 MB app slots for over-the-air updates. The real limit is 1,966,080 bytes; the GitHub build checks it.

  Updates over the air (v0.9.1)
    - http://plants.local/update : upload GroundwellHub.ino.bin (user "admin", the update password).
    - Arduino IDE: the hub shows up under Tools > Port as a network port; upload as usual.
    - A new firmware runs on trial. If it crashes 3 times before it proves itself (Wi-Fi up, a node heard,
      a cloud upload accepted, 10 minutes running), the hub goes back to the previous firmware on its own.
    - v0.11.1 fixes the /update file check, which refused every real upload up to v0.11.0. A hub on 0.11.0 or
      older takes this update from the Arduino IDE's network port or espota.py (docs/SETUP.md section 6).
  Updates from anywhere (v0.14.0)
    - On the cloud dashboard, Updates > Install asks this hub for a release. The hub learns it in its next upload
      reply, downloads it from the Worker, and installs only what the GROUNDWELL release key signed (fw_sign.h;
      the GitHub build signs each release and builds the key's public half in). A hub update runs on trial as above.
  Node updates (v0.10; v0.14.0: the node firmware comes from the cloud)
    - The node firmware is a signed bundle (node-fw.bin) the hub keeps in its spare update slot, fetched from the
      cloud with a release or uploaded on /update. After it arrives the hub checks every node, links new ones and
      updates old ones over Bluetooth, one at a time, only on a healthy battery. Status per node: /diag and /update.
    - Linking: a node learns this hub's link key in the 10 minutes after its power-up or reset. After that
      only this hub (proving the key) can update it. A node linked elsewhere: press its reset button once.
  Diagnostics (v0.11)
    - http://plants.local/diag (Admin > Diagnostics): what the hub is doing now, hub, Wi-Fi, Bluetooth and
      cloud state, every node's traffic, signal, battery, firmware and update status, what each node reports
      about itself, the probes, and an event log. "Download snapshot" saves it all as one file for debugging.
  Sensors wired to the hub (v0.12)
    - The hub can carry its own sensors, like a node: capacitive probe, DHT11, photoresistor and the I2C
      sensors (SHT4x, AHT20, LTR390). It reads them every 60 s (v0.12: 30 s) with the node's own code
      (local_sensors.h) and they show up as one more node, "wired to this hub". Wiring: local_sensors.h and
      docs/SETUP.md section 4b. Turn them on at /setup ("Sensors wired to this hub").
    - Factory calibration over USB with the node's commands (INFO, CAL AIR, CAL WATER, FAST) and tools/factory_cal.py.
  Health checks (v0.12)
    - /diag opens with a verdict for every link of the chain (nodes, Bluetooth, the hub's sensors, the hub, Wi-Fi,
      cloud) and a list of findings. Per node: readings received against expected over the last hour, dropped
      packets, timing against the expected interval, copies heard per reading, signal, battery, firmware against
      the version this hub carries, and how far behind the cloud is.
    - Fix: the packet id is one byte, so its 255 -> 0 wrap every 256 readings counted as a node restart (and made
      the hub check that node every 2 h). Restarts are now told apart from the wrap, and a node that has just
      been reset is spotted by its continuous advertising in its link window.
    - Rod probes are gone (node firmware 0.12). A probe a node stops sending is dropped from the cards and the
      upload at once, so the rod card of an updated node goes away by itself. v0.11 nodes still work.
  v0.12.1: crash fixes and crash reports
    - The Bluetooth library keeps a copy of every device it hears, with no limit, until the list is cleared, and
      the hub only cleared it at each cloud upload (never while Wi-Fi was down or uploads were off). In a busy
      room the list grew until an allocation on the Bluetooth task failed and the hub restarted (abort() on
      nimble_host). It is now cleared every 10 s, whatever else is going on.
    - More free memory: 180 live points per probe instead of 720 (the dashboard plots the last hour, about 120),
      and the sensor task only exists when sensors are wired to the hub (6 KB stack).
    - Crash reports: at start the hub reads the crash dump the ESP32 keeps in flash and records the reason, task,
      program counter and the code addresses on that task's stack: in the event log, on /diag, and in the
      /update note when a trial firmware is rolled back. Decode them against that build's .elf.
  Setup page (v0.9.1)
    - Wi-Fi, cloud URL, ingest key and the update password live in the hub's own memory, set on /setup.
    - No Wi-Fi saved, or none found within 3 minutes of power-up, or the BOOT button held for 3 s:
      the hub opens its own hotspot "groundwell-setup-XXXX" (password SETUP_AP_PASS) with the setup page.
    - secrets.h is optional: if present, it fills in an empty hub (or one whose secrets.h changed) on boot.

  What it does
    - Listens for BTHome v2 broadcasts from GROUNDWELL nodes (or any BTHome device with "count" objects).
    - Every probe becomes a sensor card. The page has User and Admin tabs at the top: the same
      dashboard, with the calibration panels only on Admin.
    - Factory-calibrated nodes (node firmware 0.6+) send moisture on their own probe scale
      (0 = air, 100 = water). The hub maps that to soil with SOIL_DRY_PS / SOIL_WET_PS below,
      so a new node works out of the box. Admin can still fine-tune each pot.
    - Air temperature and humidity from each node (SHT4x, AHT20 or DHT11) show on its cards and go to the cloud once a minute.
    - Light (lux) from each node's light sensor (photoresistor, VEML7700 or LTR390) does the same, and the UV
      index from an LTR390 (v0.9); nodes without them simply don't send them.
    - Live dashboard at http://<hub IP>/  (last hour at full rate, 24 h at 5-minute averages).
    - Uploads to the GROUNDWELL cloud service once a minute (v0.9; the cloud keeps one soil reading per probe
      per minute). Readings queue up in RAM if Wi-Fi or the internet drops and are sent when it comes back.
    - v0.9 nodes send a reading every 30 s in a short radio burst (battery profile); v0.6 nodes (every 5 s) still work.
    - v0.13 nodes send a reading every 60 s, and the hub expects that (NODE_INTERVAL_MS). Nodes on 0.12 or older
      still work (their extra readings are dropped, and /diag flags their interval) until the hub updates them.
    - Linking (v0.13, the v0.12.2 fix): in a node's window the hub writes its key first and then proves it. Before,
      it first tried to prove the key the node already held (another hub's), and the key write after that refused
      proof failed every time ("linking failed"). Each step is timed, and a failure says which step and how long.
    - A packet numbered a few readings behind the last one is an old copy heard late, not a new reading: it no
      longer counts as a reading, a gap or a timing sample.
    - Ages and online state are worked out with the node table locked, so a packet arriving meanwhile can't make a
      node look offline "for 50 days".
    - v0.13.1 carries node 0.13.1, which answers the writes it accepts (the real cause of "key write got no
      reply"). A link step that loses the connection now says so instead of "refused".
    - v0.13.2 carries node 0.13.2, which reads the whole key and proof (the cause of "proof was refused"). A node
      that can't complete a link but is in its window (just reset) and on older firmware is updated anyway, the
      way a phone would: the node allows that in its window. It links after it restarts on the new firmware.
    - v0.13.3, node transfers (from the first real over-the-air attempt, 2026-11-27): 20-byte packets from the
      start (the XIAO's bootloader gave no receipt for 244-byte ones). After a failed try the hub's restart
      command now reaches the bootloader: it went out as a write without response, which the bootloader's
      control point drops, so the bootloader stayed mid-update and refused every later start ("wrong state").
      A bootloader still in that state is restarted and the update begun again.
    - v0.13.4: the first full over-the-air update (2026-11-28, 137 KB in 227 s) was written and checked, but the
      XIAO's bootloader stayed in update mode instead of starting it; one press of reset brought the node up on
      the new firmware. So after a good transfer the hub looks for the bootloader a few seconds later and, if it
      still answers, sends it a restart.
    - v0.13.5: its own DHT11 is read with a bounded timing loop. The DHT library kept interrupts off for
      seconds when the sensor stumbled, and the interrupt watchdog restarted the hub (the "gwlocal" crashes).
      And "is in its link window" is no longer logged several times a burst: the stamp could be 1 ms ahead.
      It carries node 0.13.5, whose bursts really last 6 s (they lasted 30 s and looked like link windows).
      And each advert is read once: the BLE library keeps a device's earlier adverts in its service-data list
      until the 10 s clear, and the hub replayed them all on every new advert ("old packets", inflated copies).
    - Probe names and calibration set on the cloud dashboard (Admin > Calibrate) come back in the
      upload reply and are applied and saved here, as if set on this page (v0.6.2).

  First flash over USB. Optional: copy secrets.example.h to secrets.h and fill it in, so the hub joins
  your Wi-Fi straight away. Then open Serial Monitor at 115200 for the IP address.
*/

#include <WiFi.h>
#include <esp_wifi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>
#if defined(CONFIG_BLUEDROID_ENABLED)
  #include <esp_gattc_api.h>
#endif
#include <Update.h>
#include <DNSServer.h>
#include <esp_ota_ops.h>
#include <esp_task_wdt.h>
#include <esp_system.h>
#include <esp_core_dump.h>
#include <esp_app_desc.h>
#include <time.h>
#include <esp_mac.h>
#include <mbedtls/sha256.h>
#include <mbedtls/md.h>
#include "bthome.h"
#if __has_include("pages_gz.h")
  #include "pages_gz.h"                // page.h gzipped (tools/make_pages_gz.py; the GitHub build makes it)
#else
  #include "page.h"
  #define GW_PAGES_GZ 0
#endif
#include "gw_hmac.h"
#include "gw_settings.h"                // settings that change without a flash (v0.16.0, shared with the node)
#include "node_dfu.h"
#include "evr.h"                      // event records and operation traces (v0.13.6)
#include "ota_check.h"                // web update check: is the file a hub app image (host-tested)
#include "local_sensors.h"            // sensors wired to the hub (v0.12): the node's own measurement code
#if __has_include("node_fw.h")
  #include "node_fw.h"                 // node firmware built in (tools/make_node_fw_h.py): local builds only since v0.14.0
#endif
#include <esp_partition.h>
#include "fw_sign.h"                  // signed firmware: the release key's check (v0.14.0, host-tested)
#if __has_include("fw_pubkey.h")
  #include "fw_pubkey.h"               // the release key's public half (tools/fw_sign.py pubkey; the GitHub build makes it)
#endif
#ifndef GW_FW_KEY
  #define GW_FW_KEY 0                  // built without the release key: refuses updates from the cloud
  static const char FW_KEY_ID[] = "";
  static const uint8_t FW_PUBKEY[1] = {0};
#endif
static const size_t FW_PUBKEY_LEN = GW_FW_KEY ? sizeof FW_PUBKEY : 0;
#ifndef NODE_FW_BUNDLED
  #define NODE_FW_BUNDLED 0
  static const char NODE_FW_VERSION[] = "";
  static const uint8_t NODE_FW_BIN[4] = {0};
  static const uint32_t NODE_FW_LEN = 0;
  static const uint8_t NODE_FW_DAT[2] = {0};
  static const uint16_t NODE_FW_DAT_LEN = 0;
#endif

// The IDE checks the sketch size against the Partition Scheme menu, and the other choices on this board
// are too small (Default allows 1.25 MB). partitions.csv still sets the real layout.
#if !defined(ARDUINO_PARTITION_huge_app) && !defined(ARDUINO_PARTITION_no_ota)
  #error "Pick Tools > Partition Scheme > Huge APP (3MB No OTA/1MB SPIFFS). It only sets the size check; partitions.csv in this folder gives the hub its two update slots."
#endif

// ======================= settings =======================
#ifndef GW_CRASH_TEST
  #define GW_CRASH_TEST 0      // 1 = rollback test build: crashes 20 s after every boot (the GitHub build makes one)
#endif
#if GW_CRASH_TEST
  #define GW_FW_VERSION "0.24.1-crashtest"
#else
  #define GW_FW_VERSION "0.24.1"
#endif
static const char *FW_VERSION = GW_FW_VERSION;
// Optional secrets.h (git-ignored): WIFI_SSID, WIFI_PASS, CLOUD_URL, INGEST_KEY and optionally OTA_PASS.
// It only seeds the hub's memory; after that the setup page is where settings change.
#if __has_include("secrets.h")
  #include "secrets.h"
#endif
#ifndef WIFI_SSID
  #define WIFI_SSID ""
#endif
#ifndef WIFI_PASS
  #define WIFI_PASS ""
#endif
#ifndef CLOUD_URL
  #define CLOUD_URL ""
#endif
#ifndef INGEST_KEY
  #define INGEST_KEY ""
#endif
#ifndef OTA_PASS
  #define OTA_PASS ""
#endif
#define DEFAULT_CLOUD_URL "https://groundwell.groundwell.workers.dev/api/ingest"   // pre-filled on the setup page; a provisioned hub always uses it
#define APP_URL     "https://app.groundwellgrows.com"   // where a customer claims the hub (the sticker's QR opens APP_URL/claim)
#define SETUP_AP_PASS "groundwell"              // setup hotspot password of a hub without its own identity; a provisioned hub uses apPass()
#define HOSTNAME    "plants"                    // network name of a hub without its own identity; one with it uses its ID (hostName)
#define HUB_ID      "home"                      // cloud name of a hub that was already uploading before 0.15.0 (see hubId)
#define USE_EXTERNAL_ANTENNA 0                  // 1 if a U.FL antenna is plugged into the XIAO
#define ADMIN_PIN   ""                          // "" = Admin view open to anyone on your Wi-Fi; set digits to require a PIN
#ifndef HUB_SENSORS_DEFAULT
  #define HUB_SENSORS_DEFAULT 0                 // sensors wired to the hub until /setup says otherwise (LS_* bits in local_sensors.h; 0 = none)
#endif

// Soil mapping for factory-calibrated probes, on the probe scale (percent between the unit's air
// and water readings). Starting values from typical capacitive-probe data in potting mix; replace
// them with your own lab results (bone-dry mix and freshly drained mix, weighed on a scale).
static float SOIL_DRY_PS = 30.0f;          // bone-dry potting mix reads about this on the probe scale
static float SOIL_WET_PS = 75.0f;          // potting mix just watered and drained

static uint32_t NODE_INTERVAL_MS = 60000; // must match REPORT_MS on the nodes (v0.13: 60 s; v0.9 to v0.12: 30 s; v0.6: 5 s)
static uint32_t UPLOAD_MS        = 120000; // every 2 min (v0.15.6, was 60 s): half the TLS handshakes; must stay under the cloud's LATE_S (180 s)
static const uint32_t DAY_BUCKET_MS    = 5UL * 60 * 1000;
static uint32_t STALE_MS         = 300000; // card shows "no signal" after this (5 missed readings at 60 s)
static uint32_t CLIMATE_MS       = 60000; // air temp/humidity and light sent to the cloud once a minute per node
static uint32_t WIFI_RETRY_MS    = 30000; // Wi-Fi down this long: start the connection over (rescans, picks any mesh point)
static uint32_t WIFI_REBOOT_MS   = 30UL * 60 * 1000;   // still down after this: restart the hub, once per outage
static uint32_t NET_KICK_MS      = 10UL * 60 * 1000;   // Wi-Fi up but nothing gets through this long: reconnect (v0.13.7)
static uint32_t NET_REBOOT_MS    = 30UL * 60 * 1000;   // and still nothing: restart the hub, once until an upload works
static const uint32_t SETUP_AFTER_MS   = 3UL * 60 * 1000;    // no Wi-Fi this long after power-up: open the setup hotspot too
static const uint32_t SETUP_OPEN_MS    = 15UL * 60 * 1000;   // hotspot opened with the BOOT button stays this long
static const uint32_t TRIAL_MIN_MS     = 10UL * 60 * 1000;   // a new firmware must run this long (plus the checks) to be kept
static const uint8_t  TRIAL_CRASHES    = 3;                  // crashes on trial before going back to the previous firmware
static const uint32_t WATCHDOG_MS      = 60000;              // the main loop must come round within this, or the hub resets
static const uint32_t SCAN_CLEAR_MS    = 10000;              // empty the Bluetooth library's list of devices heard this often (v0.12.1)
static const int      SETUP_BTN_PIN    = BOOT_PIN;           // the BOOT button (GPIO 9 on the ESP32-C6)
// Power (v0.15.6). Revert any one by setting it back to the old value in brackets.
static uint16_t HUB_SCAN_INTERVAL_MS = 160;            // Bluetooth scan period (160)
static uint16_t HUB_SCAN_WINDOW_MS   = 40;             // listening time per period: 25% duty (80 = 50%)
static uint32_t HUB_CPU_MHZ          = 80;             // CPU clock between uploads; 0 = leave it at 160 (0)
static const uint32_t HUB_CPU_FAST_MHZ     = 160;            // during an upload or a firmware download
static uint8_t  HUB_WIFI_PS          = WIFI_PS_MAX_MODEM;   // Wi-Fi sleep between beacons (WIFI_PS_MIN_MODEM); a wifi_ps_type_t
static const int      SETUP_BTN2_PIN   = D9;                 // the case button (SW1) on the EVT1 board; free and pulled up on a bare XIAO
static uint32_t CHECK_EVERY_MS = 24UL * 3600 * 1000;         // routine check of each node: version, battery, settings
static float    UPDATE_MIN_V   = 2.7f;                       // a node update waits below this: a coin cell may sag mid-update
static uint8_t  PRIVATE_HUB    = 0;                          // v0.24.0: 1 = the private link is on (private_hub.h); its nodes need it on too
static uint8_t  UP_MASK        = 15;                         // v0.16.0: what the upload carries besides moisture: 1 air, 2 light, 4 soil EC, 8 UV
// ========================================================

// LIVE_LEN: the dashboard plots the last hour, 60 points at one reading per 60 s (120 at 30 s); 180 leaves room (v0.12.1, was 720).
static const int MAX_NODES = 8, MAX_SENSORS = 16, LIVE_LEN = 180, DAY_LEN = 288, QUEUE_LEN = 3000, CLIM_LEN = 600, LIGHT_LEN = 600, SOIL_LEN = 300;
static const int H_SLOTS = 12, DT_LEN = 16;               // health window: 12 x 5 min = the last hour; last 16 reading gaps
static const uint32_t H_SLOT_MS = 5UL * 60 * 1000;
static const char *KIND[] = {"Capacitive", "Rod", "Probe 3", "Probe 4"};
static const char *KIND_FC = "Capacitive FC";            // factory-calibrated capacitive probe
static const uint16_t DEF_DRY[] = {3400, 60, 3000, 3000};   // starting guesses until you calibrate
static const uint16_t DEF_WET[] = {1500, 2800, 1000, 1000};

struct Node {
  bool used;
  char mac[18];
  bool havePid;
  uint8_t lastPid;
  uint32_t lastSeen, rx, lost;
  int8_t rssi;
  float volt, tempC, rh, lux, uv;
  bool hasAir, hasLux, hasUV;
  uint32_t airAt, climQueuedAt, luxAt, lightQueuedAt, uvAt;
  uint16_t ec;                   // EVT1 boards (v0.13): bulk soil EC, uS/cm, and soil temperature
  float soilC;
  bool hasEC, hasSoilT;
  uint32_t ecAt, soilQueuedAt;
  uint8_t batt;
  uint32_t lastFreshAt, ivlMs;   // time between new packets (smoothed): should be NODE_INTERVAL_MS
  // node updates (v0.10)
  uint8_t addrType;              // Bluetooth address type from its adverts (random static for these nodes)
  bool connectable;              // its last advert accepted connections
  char fw[16];                   // firmware version it reported ("" = not checked yet)
  char st[88];                   // update status for the dashboard (v0.12.2: longer, for the link messages)
  uint8_t pct;                   // update progress, percent
  bool updating, smallPkts;      // smallPkts: its bootloader only takes 20-byte packets
  uint32_t nextCheckAt;          // millis() of the next check (0 = soon)
  uint8_t fails;                 // failed updates in a row (sets the backoff)
  uint32_t rescueAt;             // after a failed transfer: look for its bootloader if it doesn't come back
  // diagnostics (v0.11)
  uint32_t firstSeen, adv;       // when first heard; every advert heard, repeats included
  uint16_t restarts;             // restarts seen (packet id back to the start)
  int8_t rssiMin, rssiMax;
  bool online;                   // for the online/offline events
  uint32_t lastCheckAt;          // last completed check or update job
  uint16_t checks;
  char diag[160];                // what the node reported about itself at the last check
  uint32_t diagAt;
  // health (v0.12): the last hour in 5-minute slots (hSlot is the current one), and the last 16 reading gaps
  uint16_t hRx[H_SLOTS], hLost[H_SLOTS], hAdv[H_SLOTS];
  int32_t hRssi[H_SLOTS];        // sum of advert signal per slot; divided by hAdv it's the average
  uint16_t dts[DT_LEN];          // time between new readings, 10 ms units
  uint8_t dtHead, dtN;
  uint32_t cloudTs;              // time stamp (epoch) of this node's newest soil reading the cloud accepted
  uint32_t windowAt;             // when it was last seen advertising between bursts (its link window after a reset)
  uint16_t hStale[H_SLOTS];      // old packets (numbered behind the last reading) heard late, per slot (v0.12.2)
  uint32_t stale;                // the same, since the hub started
  uint32_t linkedAt;             // when this hub last wrote its key to the node (v0.12.2)
  uint8_t missed;                // checks in a row that couldn't connect (v0.13.6)
  bool asked;                    // the next check was requested from /diag: show its steps (v0.13.6)
  uint32_t updatedAt;            // when its last update was sent and installed: its restart then is expected (v0.13.7)
  bool local;                    // the hub's own sensors (v0.12)
  bool other;                    // it refused this hub's key: another hub's node, left alone until it restarts (v0.18.0)
  uint32_t fastAt;               // when it last sent faster than its interval: FAST mode, or just restarted (v0.19.0)
  uint8_t refused;               // proofs refused in a row by a node on this hub's list (v0.18.0)
  uint32_t pressAt, pressSeenAt; // v0.23.0: a double click ("it's me") began / a packet with the flag was last heard
  bool pressTold;                // ... and the cloud has it
};

struct Sensor {
  bool used;
  uint8_t node, ch;
  char name[25];
  uint16_t dry, wet;
  uint8_t thr;
  uint16_t raw;
  uint16_t live[LIVE_LEN];
  uint16_t liveHead, liveCount;
  uint16_t day[DAY_LEN];
  uint16_t dayHead, dayCount;
  uint32_t daySum;
  uint16_t dayN;
  bool fcal, modeSet;            // value is the node's factory-calibrated probe scale x100 (0..10000)
  uint32_t lastQAt;              // last reading kept for history and the cloud
};

struct Rec {             // one queued reading for the cloud
  uint32_t ts;
  uint8_t node, ch;
  uint16_t raw;
};

Node nodes[MAX_NODES];
Sensor sensors[MAX_SENSORS];
struct ClimRec {         // one queued air reading for the cloud
  uint32_t ts;
  uint8_t node;
  int16_t tempX100;
  uint16_t rhX100;
};

struct LightRec {        // one queued light reading for the cloud
  uint32_t ts;
  uint8_t node;
  float lux;
};

Rec queue_[QUEUE_LEN];
int qHead = 0, qCount = 0;
ClimRec climQ[CLIM_LEN];
int cHead = 0, cCount = 0;
LightRec lightQ[LIGHT_LEN];
int lHead = 0, lCount = 0;
struct Hand { bool used; char op; char mac[18]; uint8_t key[16]; uint32_t id; };   // a hand-over asked for by the cloud (v0.15.5)
struct NodeWant { bool used; char mac[18]; uint16_t ver; char items[320]; };   // settings the cloud wants on a node (v0.16.0)
struct NodeSetSt {                                // what the hub last read back from a node's settings (v0.16.0)
  char rb[400];                                   // the node's readback ("v=7;t=0;...;c=1:60,..."), as it sent it
  uint32_t rbAt;                                  // when (millis, 0 = never)
  char note[72];                                  // the hub's own word on it ("refused: ...", "no settings in 0.14.2")
  bool dirty;                                     // not reported to the cloud yet
  uint32_t sentAt;                                // rbAt of the readback in the upload in flight
  uint32_t repMs;                                 // its report_s from the readback (0 = not known): a slow node isn't "offline"
};
NodeSetSt nodeSet[MAX_NODES];                     // per node, kept out of Node (the packet tests copy Node)
NodeWant nodeWant[MAX_NODES];
struct HandDone { uint32_t id; char res; };      // its result, until an upload reports it
struct SoilRec {         // one queued soil EC reading for the cloud (EVT1 boards)
  uint32_t ts;
  uint8_t node;
  uint16_t ec;           // uS/cm, at the soil's own temperature
  int16_t soilX100;      // soil temperature x100, or INT16_MIN when the node didn't send one
};
SoilRec soilQ[SOIL_LEN];
int sHead = 0, sCount = 0;
uint32_t lastDayPush = 0, lastUpload = 0, lastUploadOk = 0;
int lastUploadCode = 0;
uint32_t uploadedTotal = 0;
volatile uint32_t advHeard = 0, advFresh = 0;   // Bluetooth packets since the last status line (all / new)
bool wasConnected = false, mdnsUp = false;
// Survives a software restart (not a power cut): set just before a Wi-Fi watchdog restart, cleared once Wi-Fi is back,
// so a long outage (router off for hours) costs at most one restart and the readings queued in RAM survive after that.
RTC_NOINIT_ATTR uint32_t wifiRebootMark;
static const uint32_t WIFI_REBOOT_MAGIC = 0x57494649;   // "WIFI"
RTC_NOINIT_ATTR uint32_t netRebootMark;
static const uint32_t NET_REBOOT_MAGIC = 0x4E455430;    // "NET0"

SemaphoreHandle_t lock;
WebServer server(80);
Preferences prefs;
BLEScan *scan;

// Settings in the hub's own memory (namespace "gwcfg"): set on /setup, or seeded from secrets.h.
struct Config { String ssid, pass, url, key, otapw; } cfg;
// Hub identity (v0.15.0). A factory-provisioned hub (tools/provision_hub.py) holds its own ID and secret from
// Admin > Accounts > Make hubs; it uploads as "Bearer <id>:<secret>", only to DEFAULT_CLOUD_URL, and only its own
// nodes (the ones linked to it). The customer claims it in the app with the code on its sticker. A hub without
// one uploads with the shared ingest key under hubId, as before.
struct Ident { bool ok; String hub, secret, claim; } ident;   // claim: the sticker's code, for the hand-off to the app (v0.15.1)
String hubId;                                  // the name this hub uploads under
static char hostNm[33] = HOSTNAME;              // its name on the network (hostNameSet)
Preferences idPrefs;                           // namespace "gwid": a settings change or reset never touches it
static String authToken();
// Cloud connections check the server's certificate against Mozilla's root list, built into the core (v0.15.0;
// esp32 core 3.3.12 or later, about 70 KB). Before, the hub took any certificate: someone who could intercept its
// traffic could have read the hub's secret. An older core still builds, without the check.
#if defined(ESP_ARDUINO_VERSION) && ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3, 3, 12)
  #define TLS_CHECKED 1
  static void tlsTrust(WiFiClientSecure &tls) { tls.useBuiltinCACertBundle(); }
#else
  #define TLS_CHECKED 0
  #warning "esp32 core older than 3.3.12: the hub won't check the cloud's certificate. Update the core (Boards Manager)."
  static void tlsTrust(WiFiClientSecure &tls) { tls.setInsecure(); }
#endif
static String macTail(bool upper);
Preferences cfgPrefs, otaPrefs;
DNSServer dns;
bool apOn = false, everConnected = false, otaBusy = false, staPaused = false;
uint32_t apCloseAt = 0, apIdleSince = 0;     // apCloseAt 0 = no BOOT-button window
volatile uint32_t advTotal = 0;              // BTHome packets heard since boot (one of the trial checks)
bool trialActive = false;                    // this firmware is new and hasn't passed its trial yet
uint8_t nodeKey[16];                         // this hub's link key for its nodes (random, made on first boot)
volatile bool jobBusy = false;               // a node check or update is running (Bluetooth scan paused)
uint32_t jobStartedAt = 0;

// ---------------- counters (v0.11); the event log is evr.h (v0.13.6) ----------------
volatile uint32_t btAll = 0;                 // every Bluetooth advert heard, any device
volatile uint32_t freshTotal = 0;            // new readings from GROUNDWELL nodes
uint32_t uploadsOk = 0, uploadsFail = 0, lastUploadAt = 0, lastUploadMs = 0, wifiUps = 0, wifiDownAt = 0;
char lastUploadErr[100] = "";
bool lastUploadGood = false;
uint16_t uploadFailStreak = 0;               // failed uploads in a row (v0.12)
uint32_t scanClears = 0;                     // times the Bluetooth device list was emptied (v0.12.1)
String crashText;                            // the crash dump in flash, summarised (v0.12.1); "" = none
bool crashIsMine = false;                    // that dump came from this firmware build
uint8_t hSlot = 0, hSlots = 1;               // health window: current slot, and how many slots hold data so far
uint32_t hSlotAt = 0;
char localMac[18] = "";                      // the hub's own sensors appear as a node with this address
volatile uint32_t localReadings = 0, localAirFails = 0, localLastAt = 0, localLastDt = 0;
volatile uint16_t localCap = 0;


static const char *espResetText(esp_reset_reason_t r) {
  switch (r) {
    case ESP_RST_POWERON: return "power-on"; case ESP_RST_EXT: return "reset pin"; case ESP_RST_SW: return "software restart";
    case ESP_RST_PANIC: return "crash"; case ESP_RST_INT_WDT: return "interrupt watchdog"; case ESP_RST_TASK_WDT: return "loop watchdog";
    case ESP_RST_WDT: return "watchdog"; case ESP_RST_DEEPSLEEP: return "deep sleep"; case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_USB: return "USB"; default: return "other";
  }
}

// ---------------- helpers ----------------
static int clampPct(long p) { return p < 0 ? 0 : (p > 100 ? 100 : (int)p); }
// Milliseconds since "at", never negative: "at" can be a moment later than a "now" taken just before (v0.12.2).
static uint32_t sinceMs(uint32_t now, uint32_t at) { int32_t d = (int32_t)(now - at); return d > 0 ? (uint32_t)d : 0; }

static int pctOf(const Sensor &s, uint16_t raw) {
  if (s.dry == s.wet) return 0;
  return clampPct(((long)s.dry - (long)raw) * 100L / ((long)s.dry - (long)s.wet));
}

static const char *kindOf(const Sensor &s) { return s.fcal ? KIND_FC : KIND[s.ch & 3]; }

static void keyFor(char *out, char prefix, const Sensor &s) {   // e.g. "nA1B2C3D4E5F60" (14 chars)
  const char *m = nodes[s.node].mac;
  int k = 0;
  out[k++] = prefix;
  for (int i = 0; m[i] && k < 13; i++) if (m[i] != ':') out[k++] = m[i];
  out[k++] = '0' + s.ch;
  out[k] = 0;
}

static void loadSensorPrefs(Sensor &s) {
  char k[16];
  keyFor(k, 'n', s);
  String n = prefs.getString(k, "");
  if (n.length()) strlcpy(s.name, n.c_str(), sizeof(s.name));
  else snprintf(s.name, sizeof(s.name), "%s %s", KIND[s.ch & 3], nodes[s.node].mac + 12);
  keyFor(k, 't', s); s.thr = prefs.getUChar(k, 30);
  // dry/wet are loaded by applyMode() once the first packet says which scale this probe uses.
}

// Raw-count probes keep their calibration under d/w, factory-calibrated ones under D/W (probe scale x100),
// so a node that gets factory-calibrated later starts from the soil defaults instead of stale raw numbers.
static void applyMode(Sensor &s, bool fc) {
  char k[16];
  s.fcal = fc;
  s.modeSet = true;
  keyFor(k, fc ? 'D' : 'd', s); s.dry = prefs.getUShort(k, fc ? (uint16_t)lroundf(SOIL_DRY_PS * 100) : DEF_DRY[s.ch & 3]);
  keyFor(k, fc ? 'W' : 'w', s); s.wet = prefs.getUShort(k, fc ? (uint16_t)lroundf(SOIL_WET_PS * 100) : DEF_WET[s.ch & 3]);
  s.liveHead = s.liveCount = s.dayHead = s.dayCount = 0;    // old points are on the other scale
  s.daySum = 0; s.dayN = 0;
}

// ---------------- whose nodes (v0.15.0) ----------------
// Any hub hears every node in range. A provisioned hub sends the cloud only the nodes linked to it (its key
// proved), so a neighbour's hub never puts your plants in their garden. A node links by itself in the 10 minutes
// after it is powered up or reset, near the hub. A hub without its own identity sends every node, as before.
// Kept as plain C so tools/hub_packet_test.cpp runs it; mineSet() below saves the list to flash.
static bool mineOnlyMode = false;                   // set at start: true for a provisioned hub
static char mineMacs[MAX_NODES][18];
static int mineN = 0;
static bool mineHas(const char *mac) { for (int i = 0; i < mineN; i++) if (!strcmp(mineMacs[i], mac)) return true; return false; }
static bool mineEdit(const char *mac, bool on) {    // true if the list changed; the oldest drops out when it is full
  int at = -1;
  for (int i = 0; i < mineN; i++) if (!strcmp(mineMacs[i], mac)) at = i;
  if (on == (at >= 0) || strlen(mac) != 17) return false;
  if (on) {
    if (mineN == MAX_NODES) { memmove(mineMacs[0], mineMacs[1], sizeof mineMacs[0] * (MAX_NODES - 1)); mineN--; }
    snprintf(mineMacs[mineN++], sizeof mineMacs[0], "%s", mac);
  } else {
    memmove(mineMacs[at], mineMacs[at + 1], sizeof mineMacs[0] * (mineN - at - 1));
    mineN--;
  }
  return true;
}
static void mineFromText(const char *t) {           // "MAC,MAC,..." as kept in flash
  mineN = 0;
  char m[18];
  while (*t && mineN < MAX_NODES) {
    size_t k = strcspn(t, ",");
    if (k == 17) { memcpy(m, t, 17); m[17] = 0; mineEdit(m, true); }
    t += k + (t[k] == ',');
  }
}
static void mineToText(char *out, size_t n) {
  out[0] = 0;
  for (int i = 0; i < mineN; i++) { size_t l = strlen(out); snprintf(out + l, n - l, "%s%s", i ? "," : "", mineMacs[i]); }
}
static bool nodeToCloud(const Node &n) { return n.local || !mineOnlyMode || mineHas(n.mac); }
// A neighbour's node may not take the last two places, so this hub can still hear (and link) a new node of its own.
static bool nodeMayTakeSlot(const char *mac) {
  if (!mineOnlyMode || mineHas(mac)) return true;
  int used = 0;
  for (int i = 0; i < MAX_NODES; i++) used += nodes[i].used;
  return used < MAX_NODES - 2;
}

// ---------------- listening when a reading is due (v0.18.0) ----------------
// since: ms since the last reading heard. True from early before to late after each moment a reading is due, for five
// periods; after that the node is simply away, and normal listening will do. Plain C, for tools/hub_packet_test.cpp.
static bool readingDue(uint32_t since, uint32_t period, uint32_t early, uint32_t late) {
  if (period < 20000 || since + early < period || since > 5 * period + late) return false;
  uint32_t ph = since % period;
  return ph + early >= period || ph <= late;
}
static bool nodePriv[MAX_NODES];                    // v0.24.0: its last reading came over the private link
static bool anyDue(uint32_t now, uint32_t early, uint32_t late, bool btOnly) {   // one of this hub's nodes (under the lock)
  for (int i = 0; i < MAX_NODES; i++) {
    const Node &n = nodes[i];
    if (n.used && !n.local && !n.updating && n.lastFreshAt && nodeToCloud(n) && !(btOnly && nodePriv[i]) &&
        readingDue(now - n.lastFreshAt, nodeSet[i].repMs ? nodeSet[i].repMs : NODE_INTERVAL_MS, early, late)) return true;
  }
  return false;
}

// ---------------- pairing window (v0.15.6) ----------------
// A provisioned hub links a node that holds no key only while pairing is open, and only if the node is close by
// (PAIR_RSSI_MIN). Pairing opens from the app's "Add a sensor" (the cloud sends "pair":seconds in the upload reply,
// and "pair":0 to close it) or the serial command PAIR (the factory, tools/provision_hub.py --pair). A node that
// already holds a key is never written to: its own hub proves it, a hand-over moves it, and a 10 s hold of its
// button (factory reset) frees it. A hub without its own identity (a bench hub) keeps pairing open all the time.
static int8_t   PAIR_RSSI_MIN  = -65;          // dBm: within about an arm's length of the hub
static const uint32_t PAIR_MAX_S     = 900;          // longest window anyone can open
static uint32_t pairUntil = 0;                       // millis(); 0 = closed
static bool pairFromCloud = false;                   // opened by the app: the app may also close it
static uint32_t pairLeftS() { return pairUntil && (int32_t)(pairUntil - millis()) > 0 ? (pairUntil - millis()) / 1000 : 0; }
// ---- net watch (host-tested: tools/hub_packet_test.cpp) ----
// Wi-Fi up, but uploads get no answer: what to do now (v0.19.1). restarted: a restart for this was already tried.
enum { NET_WAIT, NET_KICK, NET_RESTART };
static const uint32_t NET_AGAIN_MS = 6UL * 60 * 60 * 1000;
static uint8_t netStep(uint32_t now, bool good, bool bad, bool restarted, uint32_t kickMs, uint32_t rebootMs, uint32_t &since, uint32_t &kickAt) {
  if (good) { since = 0; return NET_WAIT; }
  if (!since) { if (bad) since = kickAt = now ? now : 1; return NET_WAIT; }
  if (now - since >= (restarted && rebootMs < NET_AGAIN_MS ? NET_AGAIN_MS : rebootMs)) return NET_RESTART;
  if (bad && now - kickAt >= kickMs) { kickAt = now; return NET_KICK; }
  return NET_WAIT;
}
// ---- end net watch ----
static bool pairOpen() { return !mineOnlyMode || pairLeftS() > 0; }
// What the Bluetooth receiver should do now (v0.19.0; under the lock). Rest, unless there is something to hear.
// contact: a hand-over is waiting. Plain C, for tools/hub_packet_test.cpp.
enum { LISTEN_REST, LISTEN_BASE, LISTEN_HARD };
static const uint32_t LISTEN_BOOT_MS = 300000, LISTEN_SEARCH_MS = 900000, LOOK_MS = 70000, LOOK_EVERY_MS = 607000, LOOK_GONE_MS = 187000;   // no even minutes: a node with a reading every 30 min would be at the same spot each time, and never be found
static uint32_t bleHardUntil = 0;                         // v0.24.0: a node was asked over from the private link: it is about to call
static uint32_t listenUntil = 0;                          // v0.23.0: "live" from the cloud: listen until then
static uint8_t listenWant(uint32_t now, bool contact) {
  if (anyDue(now, 1500, 4500, true) || (bleHardUntil && (int32_t)(bleHardUntil - now) > 0)) return LISTEN_HARD;
  if (listenUntil && (int32_t)(listenUntil - now) > 0) return LISTEN_BASE;   // someone is watching (the app's "which sensor is this?")
  if (!mineOnlyMode || now < LISTEN_BOOT_MS || pairLeftS() > 0 || contact) return LISTEN_BASE;
  int heard = 0;
  bool gone = false;
  for (int i = 0; i < MAX_NODES; i++) {
    const Node &n = nodes[i];
    if (!n.used || n.local || !nodeToCloud(n)) continue;
    heard++;
    if (n.updating) continue;
    uint32_t per = nodeSet[i].repMs ? nodeSet[i].repMs : NODE_INTERVAL_MS, since = now - n.lastFreshAt;
    if (n.fastAt && now - n.fastAt < 360000) return LISTEN_BASE;
    if (since > per + 4500) {                            // it missed its moment: look for it, later now and then
      if (since < per + LISTEN_SEARCH_MS) return LISTEN_BASE;
      gone = true;
    } else if (!nodePriv[i] && (!n.nextCheckAt || (int32_t)(now - n.nextCheckAt) >= 0)) return LISTEN_BASE;   // due for a check: a click of its button should be heard
  }
  if (heard < mineN) gone = true;                         // on the list, not heard since the start
  return now % (gone ? LOOK_GONE_MS : LOOK_EVERY_MS) < LOOK_MS ? LISTEN_BASE : LISTEN_REST;
}

// May this hub connect to that node (v0.18.0)? Its own, yes. Another one only to pair it, to take it over (take), or
// when someone asked for a check of it.
static bool mayConnect(const Node &n, bool take) {
  if (nodeToCloud(n) || n.asked || take) return true;
  return pairLeftS() > 0 && !n.other && n.rssi >= PAIR_RSSI_MIN;
}

static int findNode(const char *mac, bool create) {
  for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used && !strcmp(nodes[i].mac, mac)) return i;
  if (!create) return -1;
  for (int i = 0; i < MAX_NODES; i++) if (!nodes[i].used) {
    memset(&nodes[i], 0, sizeof(Node));
    nodePriv[i] = false;
    nodes[i].used = true;
    strlcpy(nodes[i].mac, mac, sizeof(nodes[i].mac));
    return i;
  }
  return -1;
}

static int findSensor(int node, int ch, bool create) {
  for (int i = 0; i < MAX_SENSORS; i++) if (sensors[i].used && sensors[i].node == node && sensors[i].ch == ch) return i;
  if (!create) return -1;
  for (int i = 0; i < MAX_SENSORS; i++) if (!sensors[i].used) {
    memset(&sensors[i], 0, sizeof(Sensor));
    sensors[i].used = true;
    sensors[i].node = node;
    sensors[i].ch = ch;
    loadSensorPrefs(sensors[i]);
    return i;
  }
  return -1;
}

static void enqueue(uint8_t node, uint8_t ch, uint16_t raw) {
  time_t now = time(nullptr);
  if (now < 1700000000) return;                       // clock not set yet (NTP pending)
  int idx = (qHead + qCount) % QUEUE_LEN;
  if (qCount == QUEUE_LEN) { qHead = (qHead + 1) % QUEUE_LEN; qCount--; }   // drop oldest
  queue_[idx] = {(uint32_t)now, node, ch, raw};
  qCount++;
}

// ---------------- "it's me" (v0.23.0) ----------------
// A double click of a node's button sets BTHome's trigger flag in its readings for 2 minutes (node 0.20.0). The first
// one heard after a gap of PRESS_GAP_MS is one press: the next upload goes out at once with "press":[[MAC, s ago]].
// A double click of the hub's own button is "hpress". The cloud tells the app, which opens that plant (or the hub).
static const uint32_t PRESS_GAP_MS = 150000;
static volatile bool pressPending = false;          // a press the cloud hasn't had yet: upload now
static uint32_t hubPressAt = 0, pressSnapAt = 0;    // the hub's own double click; the moment the last upload was built
static bool hubPressTold = true;

// ---------------- BLE ----------------
// local = a reading from the hub's own sensors (v0.12): same path, but it isn't Bluetooth traffic.
static void handlePacket(const char *mac, int rssi, uint8_t addrType, bool connectable, const BTHomePacket &p, bool local = false, bool priv = false) {
  if (p.nCounts == 0 && !p.hasMoist && !(local && p.hasTemp)) return;   // the hub board's air sensor sends no probe (v0.15.0)
  if (!local && !priv) { advHeard++; advTotal++; }
  bool say = false;                                       // one line on USB for each Bluetooth reading of its own nodes (v0.24.1); privFrame says the others
  xSemaphoreTake(lock, portMAX_DELAY);
  int ni = findNode(mac, local || nodeMayTakeSlot(mac));
  if (ni >= 0) {
    Node &n = nodes[ni];
    uint32_t nowMs = millis();
    nodePriv[ni] = priv;
    n.lastSeen = nowMs;
    n.rssi = (int8_t)rssi;
    n.addrType = addrType;
    n.connectable = connectable;
    n.rescueAt = 0;                                       // it's running its app again
    n.adv++;
    if (p.trigger && !local && nodeToCloud(n)) {          // v0.23.0: "it's me", a double click of its button
      if (!n.pressSeenAt || nowMs - n.pressSeenAt > PRESS_GAP_MS) {
        n.pressAt = nowMs | 1;
        n.pressTold = false;
        pressPending = true;
        n.fastAt = nowMs | 1;                             // listen for a while: its next readings come off the usual beat
        evr(M_NODE, S_ACT_LO, "NODE_ITS_ME", "Node %s: double click, it's me", mac);
      }
      n.pressSeenAt = nowMs | 1;
    }
    if (local && !n.local) {
      n.local = true;
      strlcpy(n.fw, FW_VERSION, sizeof n.fw);
      strlcpy(n.st, "wired to this hub", sizeof n.st);
    }
    if (!local) { n.hAdv[hSlot]++; n.hRssi[hSlot] += rssi; }
    if (!n.firstSeen) {
      n.firstSeen = nowMs | 1;
      n.rssiMin = n.rssiMax = (int8_t)rssi;
      if (local) evr(M_SENS, S_ACT_HI, "SENS_FIRST", "Sensors wired to this hub: first reading (as node %s)", mac);
      else evr(M_NODE, S_ACT_HI, "NODE_FIRST_HEARD", "Node %s first heard (%d dBm)", mac, rssi);
    }
    if (rssi < n.rssiMin) n.rssiMin = (int8_t)rssi;
    if (rssi > n.rssiMax) n.rssiMax = (int8_t)rssi;
    bool fresh = !p.hasPid || !n.havePid || p.pid != n.lastPid;
    // An old copy heard late (numbered 1 to 16 behind the last reading, within 20 s of it) is not a new reading:
    // counting it would add a reading, a gap and a sub-second timing sample (v0.12.2). A restart starts again at
    // 1 or 2, so those are left alone and still caught below; and a restart whose first readings were missed
    // comes a minute or more later, so the time limit keeps it a reading.
    if (fresh && p.hasPid && n.havePid && p.pid > 2 && n.lastFreshAt && nowMs - n.lastFreshAt < 20000) {
      uint8_t back = (uint8_t)(n.lastPid - p.pid);
      if (back >= 1 && back <= 16) { fresh = false; n.stale++; n.hStale[hSlot]++; }
    }
    if (!fresh && !local && connectable && n.lastFreshAt && nowMs - n.lastFreshAt > 8000 &&
        (!n.windowAt || (int32_t)(nowMs - n.windowAt) > 600000)) {   // signed: windowAt can be 1 ms ahead (v0.13.5)
      // Still advertising 8 s after its reading, when a burst lasts 6 s: the node is in its 10-minute link
      // window, so it was just reset or powered up. Check it now, while it can be linked.
      n.windowAt = nowMs | 1;
      n.other = false;                                    // it may have been freed: worth a look, if pairing is open
      if (!n.updating) n.nextCheckAt = 0;
      if (nodeToCloud(n)) evr(M_NODE, S_ACT_LO, "NODE_LINK_WINDOW", "Node %s is in its link window (just reset or powered up)", mac);
    }
    if (fresh) {
      if (!local) { advFresh++; freshTotal++; }
      n.hRx[hSlot]++;
      uint32_t per = nodeSet[ni].repMs ? nodeSet[ni].repMs : NODE_INTERVAL_MS, was = n.lastFreshAt ? nowMs - n.lastFreshAt : UINT32_MAX;
      if (was < per / 2) n.fastAt = nowMs | 1;
      if (p.hasPid && n.havePid) {
        uint8_t gap = (uint8_t)(p.pid - n.lastPid);
        // Several readings in the time of one: it is in FAST mode and the hub was resting. Listen, and nothing was lost.
        if (gap >= 3 && gap < 50 && was < per + per / 2) n.fastAt = nowMs | 1;
        else if (gap > 1 && gap < 50) { n.lost += gap - 1; n.hLost[hSlot] += gap - 1; }   // bigger jumps = node restarted
        // Restarted: the id went back to the start (the first packet after a reset is 1). The id is one byte,
        // so 255 -> 0 every 256 readings is the normal wrap, not a restart (v0.11 took it for one).
        if (p.pid <= 2 && gap >= 50 && !n.updating) {
          n.nextCheckAt = 0;
          n.other = false;
          n.windowAt = nowMs | 1;                  // a restart opens its link window: this record and check stand for it (v0.13.7)
          if (n.updatedAt && nowMs - n.updatedAt < 10UL * 60 * 1000) {   // the restart onto its new firmware (v0.13.7)
            n.updatedAt = 0;
            evr(M_NODE, S_ACT_LO, "NODE_ON_NEW_FW", "Node %s restarted on its new firmware", mac);
          } else {
            n.restarts++;
            if (nodeToCloud(n)) evr(M_NODE, S_WARN_LO, "NODE_RESTARTED", "Node %s restarted", mac);
          }
        }
      }
      if (p.hasPid) { n.lastPid = p.pid; n.havePid = true; }
      n.rx++;
      if (n.lastFreshAt) {
        uint32_t dt = nowMs - n.lastFreshAt;
        n.ivlMs = n.ivlMs ? (n.ivlMs * 7 + dt) / 8 : dt;
        n.dts[n.dtHead] = (uint16_t)(dt / 10 > 65535 ? 65535 : dt / 10);
        n.dtHead = (n.dtHead + 1) % DT_LEN;
        if (n.dtN < DT_LEN) n.dtN++;
      }
      n.lastFreshAt = nowMs;
      say = !local && !priv && p.hasPid && nodeToCloud(n);
      bool toCloud = nodeToCloud(n);                    // v0.15.0: a provisioned hub sends only its own nodes
      if (p.hasVolt) n.volt = p.volt;
      if (p.hasBatt) n.batt = p.batt;
      if (p.hasUV) { n.uv = p.uv; n.hasUV = true; n.uvAt = millis(); }
      if (p.hasSoilT) { n.soilC = p.soilC; n.hasSoilT = true; }
      if (p.hasEC) {
        n.ec = p.ec;
        n.hasEC = true;
        n.ecAt = millis();
        time_t now = time(nullptr);
        if (toCloud && now > 1700000000 && (n.soilQueuedAt == 0 || millis() - n.soilQueuedAt >= CLIMATE_MS)) {
          int idx = (sHead + sCount) % SOIL_LEN;
          if (sCount == SOIL_LEN) { sHead = (sHead + 1) % SOIL_LEN; sCount--; }
          soilQ[idx] = {(uint32_t)now, (uint8_t)ni, p.ec, p.hasSoilT ? (int16_t)lroundf(p.soilC * 100) : (int16_t)INT16_MIN};
          sCount++;
          n.soilQueuedAt = millis();
        }
      }
      if (p.hasTemp && p.hasHum) {
        n.tempC = p.tempC;
        n.rh = p.humidity;
        n.hasAir = true;
        n.airAt = millis();
        time_t now = time(nullptr);
        if (toCloud && now > 1700000000 && (n.climQueuedAt == 0 || millis() - n.climQueuedAt >= CLIMATE_MS)) {
          int idx = (cHead + cCount) % CLIM_LEN;
          if (cCount == CLIM_LEN) { cHead = (cHead + 1) % CLIM_LEN; cCount--; }
          climQ[idx] = {(uint32_t)now, (uint8_t)ni, (int16_t)lroundf(n.tempC * 100), (uint16_t)lroundf(n.rh * 100)};
          cCount++;
          n.climQueuedAt = millis();
        }
      }
      if (p.hasLux) {
        n.lux = p.lux;
        n.hasLux = true;
        n.luxAt = millis();
        time_t now = time(nullptr);
        if (toCloud && now > 1700000000 && (n.lightQueuedAt == 0 || millis() - n.lightQueuedAt >= CLIMATE_MS)) {
          int idx = (lHead + lCount) % LIGHT_LEN;
          if (lCount == LIGHT_LEN) { lHead = (lHead + 1) % LIGHT_LEN; lCount--; }
          lightQ[idx] = {(uint32_t)now, (uint8_t)ni, n.lux};
          lCount++;
          n.lightQueuedAt = millis();
        }
      }
      // Channel 0 is the capacitive probe: factory-calibrated moisture if the node sends it, else its raw count.
      // Another hub's node keeps no readings here (v0.18.0): nv stays 0, so a card it had goes away below.
      uint16_t vals[4]; bool fc[4]; int nv = 0;
      if (toCloud && p.hasMoist) { float m = p.moist < 0 ? 0 : p.moist > 100 ? 100 : p.moist; vals[nv] = (uint16_t)lroundf(m * 100); fc[nv++] = true; }
      for (int c = 0; toCloud && c < p.nCounts && nv < 4; c++) { vals[nv] = (uint16_t)(p.counts[c] > 65535 ? 65535 : p.counts[c]); fc[nv++] = false; }
      for (int c = 0; c < nv; c++) {
        int si = findSensor(ni, c, true);
        if (si < 0) continue;
        Sensor &s = sensors[si];
        if (!s.modeSet || s.fcal != fc[c]) applyMode(s, fc[c]);
        s.raw = vals[c];
        // Keep at most one reading per node interval for history and the cloud, whatever the node
        // sends: a misbehaving node can't flood the cloud's daily write limit.
        if (s.lastQAt && nowMs - s.lastQAt < NODE_INTERVAL_MS * 3 / 4) continue;
        s.lastQAt = nowMs;
        s.live[s.liveHead] = s.raw;
        s.liveHead = (s.liveHead + 1) % LIVE_LEN;
        if (s.liveCount < LIVE_LEN) s.liveCount++;
        s.daySum += s.raw;
        s.dayN++;
        if (toCloud) enqueue(ni, c, s.raw);
      }
      // A probe this node no longer sends (the rod probe, after a node update to 0.12): drop its card and
      // stop listing it in the upload. Its readings already queued still go to the cloud.
      for (int k = 0; k < MAX_SENSORS; k++) if (sensors[k].used && sensors[k].node == ni && sensors[k].ch >= nv) {
        if (toCloud) evr(M_NODE, S_WARN_LO, "NODE_PROBE_GONE", "Node %s no longer sends probe %u (%s): card removed", mac, sensors[k].ch, sensors[k].name);
        sensors[k].used = false;
      }
    }
  }
  xSemaphoreGive(lock);
  if (say) Serial.printf("Reading %s #%u bluetooth %d dBm %d mV\n", mac + 12, p.pid, rssi, p.hasVolt ? (int)(p.volt * 1000) : 0);
}

class ScanCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice dev) override {
    btAll++;
    // The BLE library appends each advert's service data to the device's list and only empties it when the scan
    // results are cleared (every 10 s), so the list also holds this device's earlier adverts, oldest first. Only
    // the newest BTHome entry is this advert (v0.13.5). Reading them all replayed every older packet on each new
    // advert: the "old packets" on /diag, and copy counts several times too high.
    for (int i = dev.getServiceDataCount() - 1; i >= 0; i--) {
      if (!dev.getServiceDataUUID(i).equals(BLEUUID((uint16_t)0xFCD2))) continue;
      auto sd = dev.getServiceData(i);                   // String (core 3.x) or std::string (2.x)
      BTHomePacket p;
      if (!parseBTHome((const uint8_t *)sd.c_str(), sd.length(), p)) continue;
      String mac = String(dev.getAddress().toString().c_str());
      mac.toUpperCase();
      handlePacket(mac.c_str(), dev.getRSSI(), dev.getAddressType(), dev.isConnectable(), p);
      break;                                         // the newest one only
    }
  }
};

// ---------------- history ----------------
static void pushDay() {
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < MAX_SENSORS; i++) {
    Sensor &s = sensors[i];
    if (!s.used) continue;
    s.day[s.dayHead] = s.dayN ? (uint16_t)(s.daySum / s.dayN) : s.raw;
    s.dayHead = (s.dayHead + 1) % DAY_LEN;
    if (s.dayCount < DAY_LEN) s.dayCount++;
    s.daySum = 0;
    s.dayN = 0;
  }
  xSemaphoreGive(lock);
  lastDayPush = millis();
}

// Readings heard and lost, by the hour for a day (v0.24.0). Counted from each node's own numbering, so it is what the node
// made against what arrived, over Bluetooth or the private link. A node that is away counts once it is heard again.
struct NodeDay { uint32_t rx0, lost0; uint16_t rx[24], lost[24]; uint8_t h; };
static NodeDay nodeDay[MAX_NODES];
static void dayHour(int i) {                        // an hour is over (under the lock)
  NodeDay &d = nodeDay[i]; const Node &n = nodes[i];
  if (n.rx < d.rx0) memset(&d, 0, sizeof d);         // the slot went to another node
  d.rx[d.h] = (uint16_t)(n.rx - d.rx0); d.lost[d.h] = (uint16_t)(n.lost - d.lost0);
  d.rx0 = n.rx; d.lost0 = n.lost; d.h = (d.h + 1) % 24;
}
static void daySum(int i, uint32_t &rx, uint32_t &lost) {
  const NodeDay &d = nodeDay[i]; const Node &n = nodes[i];
  bool same = n.rx >= d.rx0;
  rx = same ? n.rx - d.rx0 : n.rx; lost = same ? n.lost - d.lost0 : n.lost;
  for (int k = 0; same && k < 24; k++) { rx += d.rx[k]; lost += d.lost[k]; }
}

// Health window (v0.12): every 5 minutes start a new slot, dropping the one from an hour ago.
static void rotateHealthSlot() {
  xSemaphoreTake(lock, portMAX_DELAY);
  hSlot = (hSlot + 1) % H_SLOTS;
  for (int i = 0; i < MAX_NODES; i++) { Node &n = nodes[i]; n.hRx[hSlot] = n.hLost[hSlot] = n.hAdv[hSlot] = n.hStale[hSlot] = 0; n.hRssi[hSlot] = 0; }
  if (hSlots < H_SLOTS) hSlots++;
  if (hSlot == 0) for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used) dayHour(i);
  hSlotAt = millis();
  xSemaphoreGive(lock);
}

// ---------------- CPU clock (v0.15.6) ----------------
// The hub idles at HUB_CPU_MHZ and runs at HUB_CPU_FAST_MHZ while a CpuBoost is alive (TLS handshakes are CPU-bound,
// and Bluetooth is paused during an upload, so it must stay as short as before). Nesting is counted.
static volatile int cpuBoosts = 0;
static void cpuIdleClock() { if (HUB_CPU_MHZ && cpuBoosts == 0) setCpuFrequencyMhz(HUB_CPU_MHZ); }
struct CpuBoost {
  CpuBoost()  { if (HUB_CPU_MHZ && cpuBoosts++ == 0) setCpuFrequencyMhz(HUB_CPU_FAST_MHZ); }
  ~CpuBoost() { if (HUB_CPU_MHZ && --cpuBoosts == 0) setCpuFrequencyMhz(HUB_CPU_MHZ); }
};

// ---------------- cloud upload ----------------
// How long a node may stay quiet before it counts as offline: STALE_MS, or 3 of its own readings if it reports slower.
static uint32_t staleFor(int i) { uint32_t r = nodeSet[i].repMs; return r && 3 * r > STALE_MS ? 3 * r : STALE_MS; }
static void applyCloudCfg(const String &resp);
static void scanOn();
static bool uploadSoon = false;                     // v0.17.0: something the cloud should hear now
static uint32_t liveUntil = 0;                      // someone is watching this hub on the admin site until then ("live":seconds)
static uint8_t doReset = 0;                          // v0.20.0: 1 = asked for, 2 = the cloud knows: go
static uint32_t doId = 0, doRestartAt = 0;          // the last command from the admin site; saved, so a restart runs once
static bool doTold = true;                          // its result has reached the cloud
static bool liveNow() { return liveUntil && (int32_t)(liveUntil - millis()) > 0; }
// Due? Every UPLOAD_MS; at once after a link or an update; about 20 s after a start; and while watched, as soon as a
// reading is waiting (8 s apart at least, 30 s at most).
static bool uploadDue(uint32_t now, bool connected) {
  uint32_t since = now - lastUpload;
  if (since >= UPLOAD_MS) return true;
  if (!connected || since < 8000) return false;
  if (uploadSoon || pressPending) return true;
  if (!uploadsOk && uploadsFail < 3 && now > 20000 && since >= 20000 && time(nullptr) > 1700000000) return true;
  return liveNow() && (qCount > 0 || since >= 30000);
}
static void healthReport(String &body, uint32_t freeHeap);
static void linkReport(String &body);
static void applyCloudDo(const String &resp);
static void cloudFwParse(const String &r);          // v0.14.0: updates from the cloud
static void fwReport(String &b);

static void uploadBatch() {
  if (otaBusy || jobBusy || cfg.url.length() == 0 || WiFi.status() != WL_CONNECTED) return;

  // Snapshot up to 240 readings plus the sensor names/calibration, then release the lock.
  String body;
  int n, nc, nl, ns;
  xSemaphoreTake(lock, portMAX_DELAY);
  n = qCount < 240 ? qCount : 240;
  nc = cCount < 100 ? cCount : 100;
  nl = lCount < 100 ? lCount : 100;
  ns = sCount < 100 ? sCount : 100;
  // upload_mask (v0.16.0): a kind left out is dropped from its queue as if sent, so the queue never fills with it.
  int dropNc = (UP_MASK & 1) ? 0 : cCount, dropNl = (UP_MASK & 2) ? 0 : lCount, dropNs = (UP_MASK & 4) ? 0 : sCount;
  if (dropNc) nc = 0;
  if (dropNl) nl = 0;
  if (dropNs) ns = 0;
  if (dropNc || dropNl || dropNs) {
    cHead = (cHead + dropNc) % CLIM_LEN; cCount -= dropNc;
    lHead = (lHead + dropNl) % LIGHT_LEN; lCount -= dropNl;
    sHead = (sHead + dropNs) % SOIL_LEN; sCount -= dropNs;
  }
  int nSens = 0;
  for (int i = 0; i < MAX_SENSORS; i++) if (sensors[i].used) nSens++;
  body.reserve(1500 + nSens * 220 + n * 44 + nc * 48 + nl * 40 + ns * 44);   // 1500: settings readback, health and nodes heard (v0.17.0)
  body += "{\"hub\":\""; body += hubId; body += '"';
  fwReport(body);                                   // v0.14.0: versions and update state for the cloud dashboard
  handReport(body);                                 // v0.15.5: hand-over results
  healthReport(body, ESP.getFreeHeap());            // v0.17.0: how the hub is, and every node it hears
  linkReport(body);                                 // v0.24.0: readings heard and lost, per node
  setReport(body);                                  // v0.16.0: settings in force, the hub's and the nodes' read since the last report
  if (mineOnlyMode && pairLeftS()) { body += ",\"pair\":"; body += pairLeftS(); }   // v0.15.6: the app shows "your hub is listening"
  body += ",\"sensors\":[";
  bool first = true;
  for (int i = 0; i < MAX_SENSORS; i++) {
    Sensor &s = sensors[i];
    if (!s.used) continue;
    Node &nd = nodes[s.node];
    if (!nodeToCloud(nd)) continue;                  // a neighbour's node: not this hub's to report
    if (!first) body += ',';
    first = false;
    body += "{\"node\":\""; body += nd.mac;
    body += "\",\"ch\":"; body += s.ch;
    body += ",\"name\":\""; body += s.name;
    body += "\",\"kind\":\""; body += kindOf(s);
    body += "\",\"dry\":"; body += s.dry;
    body += ",\"wet\":"; body += s.wet;
    body += ",\"thr\":"; body += s.thr;
    body += ",\"volt\":"; body += String(nd.volt, 3);
    if (nd.hasAir && (UP_MASK & 1)) { body += ",\"temp\":"; body += String(nd.tempC, 1); body += ",\"rh\":"; body += String(nd.rh, 1); }
    if (nd.hasLux && (UP_MASK & 2)) { body += ",\"lux\":"; body += String(nd.lux, 1); }
    if (nd.hasUV && (UP_MASK & 8) && millis() - nd.uvAt < 5 * staleFor(s.node)) { body += ",\"uv\":"; body += String(nd.uv, 1); }
    body += ",\"rssi\":"; body += nd.rssi;
    body += '}';
  }
  body += "],\"readings\":[";
  for (int k = 0; k < n; k++) {
    const Rec &r = queue_[(qHead + k) % QUEUE_LEN];
    if (k) body += ',';
    body += '['; body += r.ts; body += ",\""; body += nodes[r.node].mac; body += "\",";
    body += r.ch; body += ','; body += r.raw; body += ']';
  }
  body += "],\"climate\":[";
  for (int k = 0; k < nc; k++) {
    const ClimRec &c = climQ[(cHead + k) % CLIM_LEN];
    if (k) body += ',';
    body += '['; body += c.ts; body += ",\""; body += nodes[c.node].mac; body += "\",";
    body += String(c.tempX100 / 100.0f, 2); body += ','; body += String(c.rhX100 / 100.0f, 2); body += ']';
  }
  body += "],\"light\":[";
  for (int k = 0; k < nl; k++) {
    const LightRec &l = lightQ[(lHead + k) % LIGHT_LEN];
    if (k) body += ',';
    body += '['; body += l.ts; body += ",\""; body += nodes[l.node].mac; body += "\",";
    body += String(l.lux, 1); body += ']';
  }
  body += "],\"soil\":[";
  for (int k = 0; k < ns; k++) {
    const SoilRec &r = soilQ[(sHead + k) % SOIL_LEN];
    if (k) body += ',';
    body += '['; body += r.ts; body += ",\""; body += nodes[r.node].mac; body += "\","; body += r.ec; body += ',';
    if (r.soilX100 == INT16_MIN) body += "null"; else body += String(r.soilX100 / 100.0f, 2);
    body += ']';
  }
  body += "]}";
  xSemaphoreGive(lock);

  // The C6 has one 2.4 GHz radio for Bluetooth and Wi-Fi. Pause listening while the TLS
  // upload runs so Wi-Fi gets the radio and the handshake gets the memory it needs.
  // Nodes repeat each packet for 5 s, so a 1 to 3 s pause loses nothing.
  scan->stop();
  delay(20);                                          // let a Bluetooth event already in progress finish first
  scan->clearResults();

  int code = -1;
  char tlsErr[100] = "";
  uint32_t uploadStart = millis();
  String reply;
  uint32_t freeHeap = ESP.getFreeHeap(), maxBlock = ESP.getMaxAllocHeap();
  if (freeHeap < 50000 || maxBlock < 20000) {
    code = -100;   // not enough memory for a TLS handshake (about 40 kB, largest piece about 17 kB): skip this round instead of crashing
  } else {
    CpuBoost fast;       // v0.15.6: full clock for the handshake, back to idle clock when this block ends
    WiFiClientSecure tls;
    tlsTrust(tls);       // the cloud's certificate is checked (TLS_CHECKED)
    tls.setHandshakeTimeout(15);
    HTTPClient http;
    http.setTimeout(10000);
    http.setConnectTimeout(10000);
    http.setReuse(false);
    if (http.begin(tls, cfg.url)) {
      http.addHeader("Content-Type", "application/json");
      http.addHeader("Authorization", authToken());
      code = http.POST(body);
      if (code < 0) tls.lastError(tlsErr, sizeof(tlsErr));
      else if (code == 200) reply = http.getString();   // may carry calibration from the cloud dashboard
      http.end();
    }
  }
  body = String();   // free the batch before Bluetooth restarts

  scanOn();
  lastUploadCode = code;
  lastUploadAt = millis();
  lastUploadMs = lastUploadAt - uploadStart;
  if (code == 200) {
    uploadsOk++;
    if (!lastUploadGood) evr(M_CLOUD, uploadsOk == 1 ? S_ACT_LO : S_ACT_HI, uploadsOk == 1 ? "CLOUD_OK" : "CLOUD_RECOVERED", uploadsOk == 1 ? "Cloud upload OK (%d readings)" : "Cloud upload OK again (%d readings)", n);
    lastUploadGood = true;
    lastUploadErr[0] = 0;
  } else {
    uploadsFail++;
    snprintf(lastUploadErr, sizeof lastUploadErr, "%s%s%s", code == -100 ? "too little free memory" : code < 0 ? HTTPClient::errorToString(code).c_str() : "HTTP error",
             tlsErr[0] ? " / TLS: " : "", tlsErr);
    if (lastUploadGood || uploadsFail == 1) evr(M_CLOUD, S_WARN_LO, "CLOUD_FAIL", "Cloud upload failed: HTTP %d %s", code, lastUploadErr);
    lastUploadGood = false;
  }
  if (code == 200) uploadFailStreak = 0; else uploadFailStreak++;
  if (code == 200) {
    xSemaphoreTake(lock, portMAX_DELAY);
    int drop = n < qCount ? n : qCount;                 // readings that arrived meanwhile stay queued
    for (int k = 0; k < drop; k++) {                    // newest reading of each node the cloud now holds
      const Rec &r = queue_[(qHead + k) % QUEUE_LEN];
      if (r.ts > nodes[r.node].cloudTs) nodes[r.node].cloudTs = r.ts;
    }
    qHead = (qHead + drop) % QUEUE_LEN;
    qCount -= drop;
    int dropC = nc < cCount ? nc : cCount;
    cHead = (cHead + dropC) % CLIM_LEN;
    cCount -= dropC;
    int dropL = nl < lCount ? nl : lCount;
    lHead = (lHead + dropL) % LIGHT_LEN;
    lCount -= dropL;
    int dropS = ns < sCount ? ns : sCount;
    sHead = (sHead + dropS) % SOIL_LEN;
    sCount -= dropS;
    xSemaphoreGive(lock);
    uploadedTotal += n;
    lastUploadOk = millis();
  }
  Serial.printf("Upload %d readings + %d air + %d light + %d soil EC -> HTTP %d (queued %d)  heap %u free, %u largest\n",
                n, nc, nl, ns, code, qCount, (unsigned)freeHeap, (unsigned)maxBlock);
  if (code == -100) Serial.println("  skipped: too little free memory for a secure connection");
  else if (code < 0) Serial.printf("  %s%s\n", HTTPClient::errorToString(code).c_str(), tlsErr[0] ? (String(" / TLS: ") + tlsErr).c_str() : "");
  if (reply.length()) applyCloudCfg(reply);
  if (code == 200) { handReported(); setReported(); applyCloudHand(reply); applyCloudPair(reply); applyCloudSet(reply); applyCloudDo(reply); }
  if (code == 200) cloudFwParse(reply);            // the release asked for on the dashboard, if any (v0.14.0)
}

// ---------------- web ----------------
// The dashboard and diagnostics pages: gzipped when the build made pages_gz.h (about 30 KB less flash).
static void sendAppPage() {
#if GW_PAGES_GZ
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, "text/html", (PGM_P)PAGE_GZ, PAGE_GZ_LEN);
#else
  server.send_P(200, "text/html", PAGE);
#endif
}

static void handleRoot() {
  if (!cfg.ssid.length()) { server.sendHeader("Location", "/setup"); server.send(302, "text/plain", ""); return; }
  sendAppPage();
}

static void handleLive() {
  String j;
  j.reserve(3000);
  xSemaphoreTake(lock, portMAX_DELAY);
  uint32_t now = millis();                          // after the lock: no packet can be newer than "now"
  j += "{\"uptime\":"; j += now / 1000;
  j += ",\"fw\":\""; j += FW_VERSION; j += '"';
  j += ",\"trial\":"; j += trialActive ? "true" : "false";
  j += ",\"pin\":"; j += strlen(ADMIN_PIN) ? "true" : "false";
  j += ",\"id\":\""; j += hubId; j += '"';
  j += ",\"lock\":"; j += cfg.otapw.length() ? "true" : "false";   // the page asks before it opens the password box (v0.18.0)
  j += ",\"rssi\":"; j += (int)WiFi.RSSI();
  j += ",\"ip\":\""; j += WiFi.localIP().toString();
  j += "\",\"cloud\":{\"enabled\":"; j += cfg.url.length() ? "true" : "false";
  j += ",\"code\":"; j += lastUploadCode;
  j += ",\"ageS\":"; j += lastUploadOk ? (long)((now - lastUploadOk) / 1000) : -1L;
  j += ",\"queued\":"; j += qCount;
  j += ",\"sent\":"; j += uploadedTotal;
  j += "},\"sensors\":[";
  bool first = true;
  for (int i = 0; i < MAX_SENSORS; i++) {
    Sensor &s = sensors[i];
    if (!s.used) continue;
    Node &nd = nodes[s.node];
    if (!first) j += ',';
    first = false;
    uint32_t tot = nd.rx + nd.lost;
    j += "{\"id\":"; j += i;
    j += ",\"name\":\""; j += s.name;
    j += "\",\"kind\":\""; j += kindOf(s);
    j += "\",\"fcal\":"; j += s.fcal ? "true" : "false";
    j += ",\"ivl\":"; j += String(nd.ivlMs / 1000.0f, 1);
    j += ",\"dft\":["; j += (int)lroundf(SOIL_DRY_PS * 100); j += ','; j += (int)lroundf(SOIL_WET_PS * 100); j += ']';
    j += ",\"node\":\""; j += nd.mac;
    j += "\",\"raw\":"; j += s.raw;
    j += ",\"pct\":"; j += pctOf(s, s.raw);
    j += ",\"dry\":"; j += s.dry;
    j += ",\"wet\":"; j += s.wet;
    j += ",\"thr\":"; j += s.thr;
    j += ",\"volt\":"; j += String(nd.volt, 2);
    j += ",\"air\":"; j += (nd.hasAir && now - nd.airAt < 5 * staleFor(s.node)) ? "true" : "false";
    j += ",\"temp\":"; j += String(nd.tempC, 1);
    j += ",\"rh\":"; j += String(nd.rh, 0);
    j += ",\"luxOk\":"; j += (nd.hasLux && now - nd.luxAt < 5 * staleFor(s.node)) ? "true" : "false";
    j += ",\"lux\":"; j += String(nd.lux, 0);
    j += ",\"uv\":"; j += (nd.hasUV && now - nd.uvAt < 5 * staleFor(s.node)) ? String(nd.uv, 1) : String("null");
    j += ",\"ec\":"; j += (nd.hasEC && now - nd.ecAt < 5 * staleFor(s.node)) ? String(nd.ec) : String("null");
    j += ",\"soilC\":"; j += (nd.hasSoilT && now - nd.ecAt < 5 * staleFor(s.node)) ? String(nd.soilC, 1) : String("null");
    j += ",\"brssi\":"; j += nd.rssi;
    j += ",\"ageS\":"; j += sinceMs(now, nd.lastSeen) / 1000;
    j += ",\"loss\":"; j += tot ? String(100.0f * nd.lost / tot, 1) : String("0");
    j += ",\"wired\":"; j += nd.local ? "true" : "false";
    j += ",\"nfw\":\""; j += nd.fw;
    j += "\",\"nst\":\""; j += nd.st;
    if (nd.updating) { j += " ("; j += nd.pct; j += "%)"; }
    j += '"';
    j += '}';
  }
  // Every node this hub hears, with or without a moisture probe (v0.15.4): the "All sensors" list on the page.
  j += "],\"nodes\":[";
  first = true;
  for (int i = 0; i < MAX_NODES; i++) {
    Node &nd = nodes[i];
    if (!nd.used) continue;
    if (!first) j += ',';
    first = false;
    String probes;
    for (int k = 0; k < MAX_SENSORS; k++) if (sensors[k].used && sensors[k].node == i) {
      if (probes.length()) probes += ", ";
      for (const char *c = sensors[k].name; *c; c++) if (*c != '"' && *c != '\\') probes += *c;
    }
    bool fresh = now - nd.lastSeen < 5 * staleFor(i);
    j += "{\"mac\":\""; j += nd.mac;
    j += "\",\"probes\":\""; j += probes;
    j += "\",\"local\":"; j += nd.local ? "true" : "false";
    j += ",\"cloud\":"; j += (cfg.url.length() && nodeToCloud(nd)) ? "true" : "false";
    j += ",\"mine\":"; j += (!mineOnlyMode || nd.local || mineHas(nd.mac)) ? "true" : "false";
    j += ",\"ageS\":"; j += sinceMs(now, nd.lastSeen) / 1000;
    j += ",\"rssi\":"; j += nd.rssi;
    j += ",\"volt\":"; j += nd.volt > 0 ? String(nd.volt, 2) : String("null");
    j += ",\"temp\":"; j += (fresh && nd.hasAir) ? String(nd.tempC, 1) : String("null");
    j += ",\"rh\":"; j += (fresh && nd.hasAir) ? String(nd.rh, 0) : String("null");
    j += ",\"lux\":"; j += (fresh && nd.hasLux) ? String(nd.lux, 0) : String("null");
    j += ",\"uv\":"; j += (fresh && nd.hasUV) ? String(nd.uv, 1) : String("null");
    j += ",\"ec\":"; j += (fresh && nd.hasEC) ? String(nd.ec) : String("null");
    j += ",\"soilC\":"; j += (fresh && nd.hasSoilT) ? String(nd.soilC, 1) : String("null");
    j += ",\"fw\":\""; j += nd.fw; j += "\"}";
  }
  j += "]}";
  xSemaphoreGive(lock);
  server.send(200, "application/json", j);
}

static void handleHistory() {
  bool live = server.arg("range") == "live";
  String j;
  xSemaphoreTake(lock, portMAX_DELAY);
  int nUsed = 0;
  for (int i = 0; i < MAX_SENSORS; i++) if (sensors[i].used) nUsed++;
  j.reserve(400 + nUsed * (live ? LIVE_LEN : DAY_LEN) * 5);
  j += "{\"intervalMs\":"; j += live ? NODE_INTERVAL_MS : DAY_BUCKET_MS;
  j += ",\"ageMs\":"; j += live ? 0UL : (unsigned long)(millis() - lastDayPush);
  j += ",\"series\":{";
  bool first = true;
  for (int i = 0; i < MAX_SENSORS; i++) {
    Sensor &s = sensors[i];
    if (!s.used) continue;
    if (!first) j += ',';
    first = false;
    j += '"'; j += i; j += "\":[";
    int len = live ? LIVE_LEN : DAY_LEN, head = live ? s.liveHead : s.dayHead, cnt = live ? s.liveCount : s.dayCount;
    const uint16_t *buf = live ? s.live : s.day;
    int start = (head - cnt + len) % len;
    for (int k = 0; k < cnt; k++) { if (k) j += ','; j += buf[(start + k) % len]; }
    j += ']';
  }
  j += "}}";
  xSemaphoreGive(lock);
  server.send(200, "application/json", j);
}

static String cleanName(const String &in) {
  String out;
  for (size_t k = 0; k < in.length() && out.length() < 24; k++) {
    char c = in[k];
    if (c >= 32 && c <= 126 && c != '"' && c != '\\' && c != '<' && c != '>') out += c;
  }
  out.trim();
  return out;
}

// Calibration set on the cloud dashboard arrives in the upload reply as
//   "cfg":"MAC|ch|dry|wet|name;MAC|ch|D||;..."   (dry "D" = back to the defaults)
// Apply and save each change exactly as the Admin panel on this page would.
static void applyCloudCfg(const String &resp) {
  int a = resp.indexOf("\"cfg\":\"");
  if (a < 0) return;
  a += 7;
  int b = resp.indexOf('"', a);
  if (b < 0) return;
  String all = resp.substring(a, b);
  int start = 0, applied = 0;
  xSemaphoreTake(lock, portMAX_DELAY);
  while (start < (int)all.length()) {
    int end = all.indexOf(';', start);
    if (end < 0) end = all.length();
    String item = all.substring(start, end), f[5];
    start = end + 1;
    int p = 0;
    for (int k = 0; k < 5; k++) {
      int q = item.indexOf('|', p);
      if (q < 0 || k == 4) { f[k] = item.substring(p); break; }
      f[k] = item.substring(p, q);
      p = q + 1;
    }
    f[0].toUpperCase();
    int ni = findNode(f[0].c_str(), false);
    if (ni < 0 || !f[1].length()) continue;
    int si = findSensor(ni, f[1].toInt(), false);
    if (si < 0) continue;
    Sensor &s = sensors[si];
    char key[16];
    const char D = s.fcal ? 'D' : 'd', W = s.fcal ? 'W' : 'w';
    if (f[2] == "D") {
      keyFor(key, D, s); prefs.remove(key); keyFor(key, W, s); prefs.remove(key);
      applyMode(s, s.fcal);
      applied++;
      continue;
    }
    long dry = f[2].toInt(), wet = f[3].toInt();
    if (f[2].length() && f[3].length() && dry >= 0 && dry <= 65535 && wet >= 0 && wet <= 65535 && dry != wet) {
      s.dry = dry; keyFor(key, D, s); prefs.putUShort(key, s.dry);
      s.wet = wet; keyFor(key, W, s); prefs.putUShort(key, s.wet);
    }
    String n = cleanName(f[4]);
    if (n.length() && strcmp(n.c_str(), s.name)) { strlcpy(s.name, n.c_str(), sizeof(s.name)); keyFor(key, 'n', s); prefs.putString(key, n); }
    applied++;
  }
  xSemaphoreGive(lock);
  if (applied) evr(M_OPS, S_CMD, "CAL_FROM_CLOUD", "Applied %d calibration change(s) from the cloud dashboard", applied);
}

static bool adminOk() { return strlen(ADMIN_PIN) == 0 || server.arg("pin") == ADMIN_PIN; }

// POST /api/admin  pin=...  -> 200 if the PIN is right (or none is set), 403 if not
static void handleAdmin() { server.send(adminOk() ? 200 : 403, "application/json", adminOk() ? "{\"ok\":true}" : "{\"ok\":false}"); }

// POST /api/config  id=<sensor> and any of: name, and (Admin) dry, wet, thr, action=dry|wet|defaults
static void handleConfig() {
  int i = server.hasArg("id") ? server.arg("id").toInt() : -1;
  if (i < 0 || i >= MAX_SENSORS || !sensors[i].used) { server.send(400, "text/plain", "bad id"); return; }
  bool admin = server.hasArg("action") || server.hasArg("dry") || server.hasArg("wet") || server.hasArg("thr");
  if (admin && !adminOk()) { server.send(403, "text/plain", "admin PIN required"); return; }
  xSemaphoreTake(lock, portMAX_DELAY);
  Sensor &s = sensors[i];
  char k[16];
  const char D = s.fcal ? 'D' : 'd', W = s.fcal ? 'W' : 'w';
  if (server.hasArg("action")) {
    String a = server.arg("action");
    if (a == "dry") { s.dry = s.raw; keyFor(k, D, s); prefs.putUShort(k, s.dry); }
    if (a == "wet") { s.wet = s.raw; keyFor(k, W, s); prefs.putUShort(k, s.wet); }
    if (a == "defaults") { keyFor(k, D, s); prefs.remove(k); keyFor(k, W, s); prefs.remove(k); applyMode(s, s.fcal); }
  }
  if (server.hasArg("name")) {
    String n = cleanName(server.arg("name"));
    if (n.length()) { strlcpy(s.name, n.c_str(), sizeof(s.name)); keyFor(k, 'n', s); prefs.putString(k, n); }
  }
  if (server.hasArg("dry")) { long v = server.arg("dry").toInt(); if (v >= 0 && v <= 65535) { s.dry = v; keyFor(k, D, s); prefs.putUShort(k, s.dry); } }
  if (server.hasArg("wet")) { long v = server.arg("wet").toInt(); if (v >= 0 && v <= 65535) { s.wet = v; keyFor(k, W, s); prefs.putUShort(k, s.wet); } }
  if (server.hasArg("thr")) { long v = server.arg("thr").toInt(); if (v >= 0 && v <= 100) { s.thr = v; keyFor(k, 't', s); prefs.putUChar(k, s.thr); } }
  xSemaphoreGive(lock);
  server.send(200, "application/json", "{\"ok\":true}");
}

// ---------------- settings in the hub's memory ----------------
// Remember (or forget) a node as this hub's own, in flash ("mine" in gwcfg).
static void mineSet(const char *mac, bool on) {
  char save[MAX_NODES * 18 + 1];
  xSemaphoreTake(lock, portMAX_DELAY);
  bool changed = mineEdit(mac, on);
  mineToText(save, sizeof save);
  xSemaphoreGive(lock);
  if (!changed) return;
  cfgPrefs.putString("mine", save);
  if (on) evr(M_NODE, S_ACT_LO, "NODE_MINE", "Node %s is linked to this hub: its readings go to the cloud", mac);
  else    evr(M_NODE, S_ACT_LO, "NODE_NOT_MINE", "Node %s belongs to another hub: shown here, not sent to the cloud", mac);
}

// ---------------- hand-over between hubs (v0.15.5) ----------------
// What the cloud asked for (in RAM: the cloud sends it again with every reply until this hub reports a result).
// op 'g': give (this hub holds the node: write the one-time key into it); 't': take (prove the one-time key, then
// write this hub's own key). Results wait here for the next upload: 'g' given, 't' taken, 'f' failed for good.
static Hand hands[4];
static HandDone handDone[8];
static int handDoneN = 0, handDoneSent = 0;
static Hand *handFor(const char *mac, char op) {
  for (Hand &h : hands) if (h.used && h.op == op && !strcmp(h.mac, mac)) return &h;
  return nullptr;
}
static void handFinish(Hand *h, char res) {        // under no lock: the node job and the upload both call this
  xSemaphoreTake(lock, portMAX_DELAY);
  if (handDoneN < 8) handDone[handDoneN++] = {h->id, res};
  h->used = false;
  xSemaphoreGive(lock);
  evr(M_NODE, res == 'f' ? S_WARN_HI : S_ACT_HI, res == 'g' ? "HAND_GIVEN" : res == 't' ? "HAND_TAKEN" : res == 'x' ? "NODE_FREED" : "HAND_FAILED",
      res == 'g' ? "Node %s handed to another hub" : res == 't' ? "Node %s taken over from another hub: linked here" : res == 'x' ? "Node %s reset: it forgot this hub" :
      "Node %s: what the cloud asked for failed", h->mac);
}
static bool hexKey(const String &t, uint8_t *k) {
  if (t.length() != 32) return false;
  for (int i = 0; i < 16; i++) {
    char b[3] = {t[2 * i], t[2 * i + 1], 0}, *e;
    long v = strtol(b, &e, 16);
    if (*e) return false;
    k[i] = (uint8_t)v;
  }
  return true;
}
// Open or close the pairing window. Opening checks again, now, every unlinked node seen in its link window in the
// last 10 minutes, so a sensor powered up just before "Add a sensor" still links.
static void pairSet(uint32_t seconds, bool fromCloud, const char *why) {
  if (seconds > PAIR_MAX_S) seconds = PAIR_MAX_S;
  bool wasOpen = pairLeftS() > 0;
  if (!seconds) {
    if (!wasOpen) return;
    pairUntil = 0; pairFromCloud = false;
    evr(M_NODE, S_ACT_LO, "PAIR_CLOSED", "Pairing closed (%s)", why);
    return;
  }
  pairUntil = (millis() + seconds * 1000UL) | 1;
  pairFromCloud = fromCloud;
  uint32_t now = millis();
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < MAX_NODES; i++) {
    Node &n = nodes[i];
    if (n.used && !n.local && !n.updating && !mineHas(n.mac)) n.nextCheckAt = 0;   // mayConnect() picks the near ones (v0.18.0)
  }
  xSemaphoreGive(lock);
  if (!wasOpen) evr(M_NODE, S_ACT_HI, "PAIR_OPEN", "Pairing open for %lu s (%s): new sensors next to the hub link now", (unsigned long)seconds, why);
}
// "pair":N in the upload reply: the app's "Add a sensor" asked for N more seconds (0: stop). No "pair": nothing asked.
static void applyCloudPair(const String &resp) {
  int a = resp.indexOf("\"pair\":");
  if (a < 0) return;
  long v = resp.substring(a + 7).toInt();
  if (v > 0) pairSet((uint32_t)v, true, "Add a sensor in the app");
  else if (pairFromCloud) pairSet(0, true, "stopped in the app");
}

// "hand":"g|MAC|KEYHEX|ID;t|MAC|KEYHEX|ID" in the upload reply. x (v0.20.0): the node is to forget its link.
static void applyCloudHand(const String &resp) {
  int a = resp.indexOf("\"hand\":\"");
  if (a < 0) return;
  a += 8;
  int b = resp.indexOf('"', a);
  if (b < 0) return;
  String all = resp.substring(a, b);
  int start = 0;
  while (start < (int)all.length()) {
    int end = all.indexOf(';', start);
    if (end < 0) end = all.length();
    String it = all.substring(start, end);
    start = end + 1;
    int p1 = it.indexOf('|'), p2 = it.indexOf('|', p1 + 1), p3 = it.indexOf('|', p2 + 1);
    if (p1 != 1 || p2 < 0 || p3 < 0 || (it[0] != 'g' && it[0] != 't' && it[0] != 'x')) continue;
    String mac = it.substring(2, p2), key = it.substring(p2 + 1, p3);
    uint32_t id = strtoul(it.substring(p3 + 1).c_str(), nullptr, 10);
    mac.toUpperCase();
    Hand h = {true, it[0], "", {0}, id};
    if (mac.length() != 17 || !id || !hexKey(key, h.key)) continue;
    strlcpy(h.mac, mac.c_str(), sizeof h.mac);
    xSemaphoreTake(lock, portMAX_DELAY);
    bool known = false;
    for (int k = 0; k < handDoneN; k++) if (handDone[k].id == id) known = true;   // done, waiting to be reported
    for (Hand &x : hands) if (x.used && x.id == id) known = true;
    if (!known) for (Hand &x : hands) if (!x.used) {
      x = h;
      int ni = findNode(h.mac, false);
      if (ni >= 0) nodes[ni].nextCheckAt = 0;                                     // at its next broadcast
      evr(M_NODE, S_CMD, "HAND_ASKED", h.op == 'x' ? "Cloud: factory reset of node %s%s%s" : "Cloud: %s node %s %s another hub", h.op == 'x' ? h.mac : h.op == 'g' ? "give" : "take",
          h.op == 'x' ? "" : h.mac, h.op == 'x' ? "" : h.op == 'g' ? "to" : "from");
      break;
    }
    xSemaphoreGive(lock);
  }
}
static void handReport(String &body) {             // under the lock (the upload snapshot)
  handDoneSent = handDoneN;
  if (!handDoneN) return;
  body += ",\"hand\":[";
  for (int k = 0; k < handDoneN; k++) { if (k) body += ','; body += '['; body += handDone[k].id; body += ",\""; body += handDone[k].res; body += "\"]"; }
  body += ']';
}
static void handReported() {                       // the upload with them was accepted
  xSemaphoreTake(lock, portMAX_DELAY);
  int k = handDoneSent < handDoneN ? handDoneSent : handDoneN;
  memmove(handDone, handDone + k, sizeof(HandDone) * (handDoneN - k));
  handDoneN -= k;
  handDoneSent = 0;
  xSemaphoreGive(lock);
}

// ---------------- settings without a flash (v0.16.0) ----------------
// The hub's own tunable values (gw_settings.h), and the pipe for the nodes' ones. The cloud's admin site keeps what each
// device should have, as a version and a list of overrides, and sends it in the upload reply until the device reports
// that version in force:
//   "set":"h|12|2=180,7=200;AA:BB:CC:DD:EE:FF|7|1=300,6=8"   h: this hub; a MAC: that node (written at its next broadcast)
//   "setq":"AA:BB:CC:DD:EE:FF,h"                             read these back now (the admin site's "Read back")
// The upload says what is in force: "hset":"<readback>" for the hub, "nset":[["MAC","<readback>",ageS,"note"],...]
// for each node read since the last report. Readback text, the same on both: "v=7;t=0;pv=6;rv=0;ev=0;e=;b=evt1;x=0;c=1:60,...".
// A hub change that could cut it off from the cloud runs on trial: two accepted uploads (and a node heard, if it heard
// nodes before) within SET_TRIAL_MS, or it goes back to the values before. Three restarts on trial also send it back.
static const GwSet SETS[] = {
  // id key                type     variable               scale    min     max     default  flags
  {1,  "node_ivl_s",       GWS_U32, &NODE_INTERVAL_MS,     1000,    5,      3600,   60,      GWS_INT},
  {2,  "upload_s",         GWS_U32, &UPLOAD_MS,            1000,    30,     900,    120,     GWS_RADIO | GWS_INT},
  {3,  "stale_s",          GWS_U32, &STALE_MS,             1000,    60,     7200,   300,     GWS_INT},
  {4,  "climate_s",        GWS_U32, &CLIMATE_MS,           1000,    10,     3600,   60,      GWS_INT},
  {5,  "soil_dry_ps",      GWS_F32, &SOIL_DRY_PS,          1,       0,      100,    30,      0},
  {6,  "soil_wet_ps",      GWS_F32, &SOIL_WET_PS,          1,       0,      100,    75,      0},
  {7,  "scan_ivl_ms",      GWS_U16, &HUB_SCAN_INTERVAL_MS, 1,       20,     1000,   160,     GWS_RADIO | GWS_INT},
  {8,  "scan_win_ms",      GWS_U16, &HUB_SCAN_WINDOW_MS,   1,       10,     1000,   40,      GWS_RADIO | GWS_INT},
  {9,  "cpu_mhz",          GWS_U32, &HUB_CPU_MHZ,          1,       0,      160,    80,      GWS_RADIO | GWS_INT},
  {10, "wifi_ps",          GWS_U8,  &HUB_WIFI_PS,          1,       0,      2,      2,       GWS_RADIO | GWS_INT},
  {11, "wifi_retry_s",     GWS_U32, &WIFI_RETRY_MS,        1000,    10,     600,    30,      GWS_INT},
  {12, "wifi_reboot_min",  GWS_U32, &WIFI_REBOOT_MS,       60000,   5,      240,    30,      GWS_INT},
  {13, "net_kick_min",     GWS_U32, &NET_KICK_MS,          60000,   2,      120,    10,      GWS_INT},
  {14, "net_reboot_min",   GWS_U32, &NET_REBOOT_MS,        60000,   5,      240,    30,      GWS_INT},
  {15, "check_h",          GWS_U32, &CHECK_EVERY_MS,       3600000, 1,      168,    24,      GWS_INT},
  {16, "update_min_v",     GWS_F32, &UPDATE_MIN_V,         1,       2.4f,   3.2f,   2.7f,    0},
  {17, "pair_rssi",        GWS_I8,  &PAIR_RSSI_MIN,        1,       -90,    -30,    -65,     GWS_INT},
  {18, "upload_mask",      GWS_U8,  &UP_MASK,              1,       0,      15,     15,      GWS_INT},
  {19, "private",          GWS_U8,  &PRIVATE_HUB,          1,       0,      1,      0,       GWS_RADIO | GWS_INT},
  // The hub's own sensors (local_sensors.h, a hub board or wired probes)
  {30, "own_report_s",     GWS_U32, &REPORT_MS,            1000,    5,      3600,   60,      GWS_INT},
  {31, "own_cap_settle_ms",GWS_U16, &CAP_SETTLE_MS,        1,       20,     1000,   150,     GWS_RECAL | GWS_INT},
  {32, "own_oversample",   GWS_U8,  &OVERSAMPLE,           1,       1,      64,     64,      GWS_INT},
  {33, "own_air_jump_c",   GWS_F32, &AIR_JUMP_C,           1,       0.5f,   20,     3.0f,    0},
  {34, "own_air_jump_rh",  GWS_F32, &AIR_JUMP_RH,          1,       2,      50,     15.0f,   0},
  {35, "own_air_confirm_c",GWS_F32, &AIR_CONFIRM_C,        1,       0.2f,   10,     1.5f,    0},
  {36, "own_air_confirm_rh",GWS_F32,&AIR_CONFIRM_RH,       1,       1,      30,     6.0f,    0},
  {37, "own_ldr_r10_ohm",  GWS_F32, &LDR_R10_OHMS,         1,       10000,  300000, 75000,   GWS_RECAL},
  {38, "own_ldr_gamma",    GWS_F32, &LDR_GAMMA,            1,       0.4f,   1.2f,   0.8f,    GWS_RECAL},
  {39, "own_ec_flips",     GWS_U8,  &EC_FLIPS,             1,       2,      128,    32,      GWS_RECAL | GWS_INT},
  {40, "own_ec_settle_us", GWS_U16, &EC_SETTLE_US,         1,       5,      1000,   20,      GWS_RECAL | GWS_INT},
};
static const int N_SETS = sizeof SETS / sizeof SETS[0];
static const uint32_t SET_TRIAL_MS = 20UL * 60 * 1000;
static const uint8_t  SET_TRIAL_BOOTS = 3;
Preferences setPrefs;                               // namespace "gwset": the record ("rec") and restarts on trial ("tb")
static GwsRec setRec;
static bool setCorrupt = false, hubSetDirty = true;
static char setErr[48] = "";
static uint32_t setTrialAt = 0, setTrialOk0 = 0, setTrialFresh0 = 0;
static bool setTrialNodes = false;                  // nodes were heard before the change: one must be heard after it too
static int nwSent = 0;                              // node readbacks in the upload in flight
static uint32_t nsetFullAt = 0;                     // last time every node's readback went up (every 30 min)

static const char *setCross(const GwsList &l) {
  auto val = [&](uint8_t id) -> float { int k = gwsFind(l, id); const GwSet *s = gwsById(SETS, N_SETS, id); return k >= 0 ? l.v[k] : (s ? s->def : NAN); };
  if (val(8) > val(7)) return "8 scan_win_ms can't be longer than scan_ivl_ms";
  float c = val(9);
  if (c != 0 && c != 80 && c != 160) return "9 cpu_mhz must be 0, 80 or 160";
  if (val(5) >= val(6)) return "5 soil_dry_ps must be below soil_wet_ps";
  if (val(13) >= val(14)) return "13 net_kick_min must be shorter than net_reboot_min";
  if (val(3) < 2 * val(1)) return "3 stale_s should be at least 2 x node_ivl_s";
  return nullptr;
}

static uint8_t listenMode = LISTEN_BASE;            // LISTEN_HARD: three quarters of the time (v0.18.0); LISTEN_REST: off (v0.19.0)
static uint32_t listenHardN = 0, listenSince = 0;
static uint64_t listenOnMs = 0;                     // receiver time so far, for the share shown on the page
static uint16_t scanWindow() { uint16_t hard = HUB_SCAN_INTERVAL_MS / 4 * 3; return listenMode == LISTEN_HARD && hard > HUB_SCAN_WINDOW_MS ? hard : HUB_SCAN_WINDOW_MS; }

static void scanOn() { if (listenMode != LISTEN_REST) scan->start(0, nullptr, false); }   // after a pause: back to what listenMode says
static uint32_t listenedMs(uint32_t now) { return listenMode == LISTEN_REST ? 0 : (uint32_t)((uint64_t)(now - listenSince) * scanWindow() / HUB_SCAN_INTERVAL_MS); }
static float chipC = NAN;                           // the chip's own sensor, smoothed over a few minutes (v0.19.0)

static void setLiveApply() {                        // the settings that need a call to take effect now
  if (cpuBoosts == 0) setCpuFrequencyMhz(HUB_CPU_MHZ ? HUB_CPU_MHZ : HUB_CPU_FAST_MHZ);
  if (WiFi.getMode() & WIFI_STA) WiFi.setSleep((wifi_ps_type_t)HUB_WIFI_PS);
  if (scan) { scan->setInterval(HUB_SCAN_INTERVAL_MS); scan->setWindow(scanWindow()); }   // in force at the scan's next start (within 10 s)
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < MAX_SENSORS; i++) if (sensors[i].used && sensors[i].fcal) applyMode(sensors[i], true);   // soil mapping defaults
  xSemaphoreGive(lock);
}

static bool setSave() { gwsSeal(setRec); return setPrefs.putBytes("rec", &setRec, sizeof setRec) == sizeof setRec; }

static void setLoad() {                             // at start, before Wi-Fi and the scan (setup)
  setPrefs.begin("gwset", false);
  GwsRec r;
  bool there = setPrefs.isKey("rec") && setPrefs.getBytesLength("rec") == sizeof r && setPrefs.getBytes("rec", &r, sizeof r) == sizeof r;
  if (there && gwsValid(r)) setRec = r; else { setCorrupt = there; gwsBlank(setRec); }
  char why[48];
  if (!gwsValidate(SETS, N_SETS, setRec.cur, why, sizeof why) || setCross(setRec.cur)) { setCorrupt = true; gwsBlank(setRec); }
  if (setRec.trial) {                               // restarted on trial: three of those and the change goes back
    uint8_t tb = setPrefs.getUChar("tb", 0) + 1;
    setPrefs.putUChar("tb", tb);
    if (tb >= SET_TRIAL_BOOTS) {
      setRec.revVer = setRec.ver; setRec.cur = setRec.prev; setRec.ver = setRec.prevVer; setRec.trial = 0;
      setSave(); setPrefs.putUChar("tb", 0);
      evr(M_HUB, S_WARN_HI, "SET_REVERT", "Settings v%u rolled back to v%u: %u restarts on trial", setRec.revVer, setRec.ver, tb);
    }
  }
  gwsApply(SETS, N_SETS, setRec.cur);
  if (setRec.trial) { setTrialAt = millis(); setTrialOk0 = uploadsOk; setTrialFresh0 = freshTotal; setTrialNodes = false; }
  if (setCorrupt) evr(M_HUB, S_WARN_HI, "SET_DAMAGED", "Settings record failed its check: running on defaults");
}

// Make l the overrides in force. trial: from the cloud. ver 0: typed over USB. nullptr, or why it was refused.
static const char *setCommit(GwsList l, uint16_t ver, bool trial) {
  static char why[48];
  if (!gwsValidate(SETS, N_SETS, l, why, sizeof why)) return why;
  const char *x = setCross(l);
  if (x) { strlcpy(why, x, sizeof why); return why; }
  bool radio = gwsChanged(SETS, N_SETS, setRec.cur, l, GWS_RADIO);
  if (trial && radio) {
    if (!setRec.trial) { setRec.prev = setRec.cur; setRec.prevVer = setRec.ver; }
    setRec.trial = 1;
    uint32_t now = millis();
    bool heard = false;
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used && !nodes[i].local && sinceMs(now, nodes[i].lastSeen) < 600000) heard = true;
    xSemaphoreGive(lock);
    setTrialAt = now; setTrialOk0 = uploadsOk; setTrialFresh0 = freshTotal; setTrialNodes = heard;
    setPrefs.putUChar("tb", 0);
  } else if (!setRec.trial) { setRec.prev = l; setRec.prevVer = ver; }
  setRec.cur = l; setRec.ver = ver;
  gwsApply(SETS, N_SETS, setRec.cur);
  setLiveApply();
  setSave();
  hubSetDirty = true;
  return nullptr;
}

static void setTrialLoop() {                        // from loop(): keep or roll back a change on trial
  if (!setRec.trial) return;
  bool ups = uploadsOk - setTrialOk0 >= 2, heard = !setTrialNodes || freshTotal != setTrialFresh0;
  if (ups && heard) {
    setRec.trial = 0; setRec.prev = setRec.cur; setRec.prevVer = setRec.ver;
    setSave(); setPrefs.putUChar("tb", 0); hubSetDirty = true;
    evr(M_HUB, S_ACT_HI, "SET_KEPT", "Settings v%u kept: uploads%s still get through", setRec.ver, setTrialNodes ? " and nodes" : "");
  } else if (millis() - setTrialAt >= SET_TRIAL_MS) {
    setRec.revVer = setRec.ver; setRec.cur = setRec.prev; setRec.ver = setRec.prevVer; setRec.trial = 0;
    gwsApply(SETS, N_SETS, setRec.cur); setLiveApply();
    setSave(); setPrefs.putUChar("tb", 0); hubSetDirty = true;
    evr(M_HUB, S_WARN_HI, "SET_REVERT", "Settings v%u rolled back to v%u: %s in 20 min", setRec.revVer, setRec.ver, ups ? "no node heard" : "fewer than 2 uploads got through");
  }
}

static size_t setText(char *out, size_t cap) {
  int k = snprintf(out, cap, "v=%u;t=%u;pv=%u;rv=%u;ev=%u;e=%s;b=hub;x=%d;c=", setRec.ver, setRec.trial, setRec.prevVer, setRec.revVer,
                   setRec.errVer, setErr, setCorrupt ? 1 : 0);
  if (k < 0 || (size_t)k >= cap) return 0;
  return k + gwsDump(SETS, N_SETS, out + k, cap - k);
}

// A number after "key=" in a readback ("v=7;t=0;..."), or -1.
static long rbNum(const char *rb, const char *key) {
  size_t n = strlen(key);
  for (const char *p = rb; p && *p; p = strchr(p, ';') ? strchr(p, ';') + 1 : nullptr)
    if (!strncmp(p, key, n) && p[n] == '=') return atol(p + n + 1);
  return -1;
}

static NodeWant *wantFor(const char *mac) { for (NodeWant &w : nodeWant) if (w.used && !strcmp(w.mac, mac)) return &w; return nullptr; }

// "set" and "setq" in the upload reply.
static void applyCloudSet(const String &resp) {
  int a = resp.indexOf("\"set\":\"");
  bool seen[MAX_NODES] = {false};
  bool any = a >= 0;
  if (any) {
    a += 7;
    int b = resp.indexOf('"', a);
    String all = b > a ? resp.substring(a, b) : String();
    int start = 0;
    while (start < (int)all.length()) {
      int end = all.indexOf(';', start);
      if (end < 0) end = all.length();
      String it = all.substring(start, end);
      start = end + 1;
      int p1 = it.indexOf('|'), p2 = it.indexOf('|', p1 + 1);
      if (p1 < 1 || p2 < 0) continue;
      String who = it.substring(0, p1), items = it.substring(p2 + 1);
      long ver = it.substring(p1 + 1, p2).toInt();
      if (ver < 1 || ver > 65535) continue;
      if (who == "h") {
        if (ver == setRec.ver || ver == setRec.revVer || ver == setRec.errVer) continue;   // in force, or tried and refused
        GwsList l;
        const char *why = gwsParse(items.c_str(), l) ? setCommit(l, (uint16_t)ver, true) : "the list didn't parse";
        if (why) {
          strlcpy(setErr, why, sizeof setErr); setRec.errVer = (uint16_t)ver; setSave(); hubSetDirty = true;
          evr(M_HUB, S_WARN_HI, "SET_REFUSED", "Settings v%ld from the cloud refused: %s", ver, why);
        } else {
          setErr[0] = 0;
          evr(M_HUB, S_CMD, "SET_APPLIED", "Settings v%ld from the cloud in force%s", ver, setRec.trial ? " (on trial)" : "");
        }
        continue;
      }
      who.toUpperCase();
      if (who.length() != 17 || items.length() >= sizeof nodeWant[0].items) continue;
      xSemaphoreTake(lock, portMAX_DELAY);
      int ni = findNode(who.c_str(), false);
      NodeWant *w = wantFor(who.c_str());
      if (!w) for (NodeWant &x : nodeWant) if (!x.used) { w = &x; break; }
      if (w) {
        bool changed = !w->used || w->ver != ver || strcmp(w->items, items.c_str());
        w->used = true; strlcpy(w->mac, who.c_str(), sizeof w->mac); w->ver = (uint16_t)ver; strlcpy(w->items, items.c_str(), sizeof w->items);
        if (ni >= 0) { seen[ni] = true; if (changed) nodes[ni].nextCheckAt = 0; }   // at its next broadcast
        if (changed) evr(M_NODE, S_CMD, "SET_ASKED", "Cloud: settings v%ld for node %s", ver, w->mac);
      }
      xSemaphoreGive(lock);
    }
  }
  // A node the cloud no longer lists has what the cloud wants: forget the request.
  xSemaphoreTake(lock, portMAX_DELAY);
  for (NodeWant &w : nodeWant) if (w.used) {
    int ni = findNode(w.mac, false);
    if (ni < 0 || !seen[ni]) w.used = false;
  }
  xSemaphoreGive(lock);
  int q = resp.indexOf("\"setq\":\"");
  if (q >= 0) {
    q += 8;
    int e = resp.indexOf('"', q);
    String list = e > q ? resp.substring(q, e) : String();
    list.toUpperCase();
    if (list.indexOf('H') == 0 || list.indexOf(",H") >= 0) hubSetDirty = true;
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used && !nodes[i].local && list.indexOf(nodes[i].mac) >= 0) { nodes[i].nextCheckAt = 0; nodes[i].asked = true; }
    xSemaphoreGive(lock);
  }
}

// ---------------- for the admin site (v0.17.0) ----------------
static void addText(String &b, const char *t) { for (; *t; t++) if (*t != '"' && *t != '\\' && (uint8_t)*t >= 32) b += *t; }
static void healthReport(String &b, uint32_t freeHeap) {   // under the lock (the upload snapshot)
  char t[340];
  uint32_t now = millis();
  int on = 0, all = 0;
  for (Node &n : nodes) if (n.used && !n.local) { all++; if (n.online) on++; }
  snprintf(t, sizeof t, ",\"health\":{\"up\":%lu,\"heap\":%lu,\"heapMin\":%lu,\"rssi\":%d,\"wifiUps\":%lu,\"ok\":%lu,\"fail\":%lu,\"nodesOn\":%d,\"nodes\":%d,\"q\":%d,\"upS\":%lu,\"ip\":\"%s\",\"host\":\"%s\",\"reset\":\"",
           (unsigned long)(now / 1000), (unsigned long)freeHeap, (unsigned long)ESP.getMinFreeHeap(), (int)WiFi.RSSI(), (unsigned long)wifiUps,
           (unsigned long)uploadsOk, (unsigned long)uploadsFail, on, all, qCount, (unsigned long)(UPLOAD_MS / 1000), WiFi.localIP().toString().c_str(), hostNm);
  b += t; addText(b, espResetText(esp_reset_reason())); b += '"';
  if (!isnan(chipC)) { b += ",\"chipC\":"; b += String(chipC, 1); }
  b += '}';
  if (doId && !doTold) { b += ",\"did\":"; b += doId; }
  pressSnapAt = now | 1;                             // v0.23.0: presses not yet told, with how long ago they began
  if (hubPressAt && !hubPressTold) { b += ",\"hpress\":"; b += (unsigned long)(sinceMs(now, hubPressAt) / 1000); }
  bool anyPress = false;
  for (Node &n : nodes) {
    if (!n.used || n.local || !n.pressAt || n.pressTold) continue;
    b += anyPress ? ",[\"" : ",\"press\":[[\""; anyPress = true;
    b += n.mac; b += "\","; b += (unsigned long)(sinceMs(now, n.pressAt) / 1000); b += ']';
  }
  if (anyPress) b += ']';
  b += ",\"near\":[";                                // [MAC, dBm, firmware, seconds since heard, linked here, state]
  bool first = true;
  for (Node &n : nodes) {
    if (!n.used || n.local) continue;
    if (!first) b += ',';
    first = false;
    b += "[\""; b += n.mac; b += "\","; b += n.rssi; b += ",\""; b += n.fw; b += "\","; b += (unsigned long)(sinceMs(now, n.lastSeen) / 1000);
    b += nodeToCloud(n) ? ",1,\"" : ",0,\""; addText(b, n.st); b += "\"]";
  }
  b += ']';
}
// "live":seconds and "do":"id|command" in the upload reply. A command runs once: its number is saved before it runs, so
// a restart asked for once can't repeat, and the next upload says it was done ("did").
static void applyCloudDo(const String &resp) {
  if (doReset == 1 && !doTold) { doReset = 2; return; }   // it carried "did": the cloud knows, so reset now (loop)
  doTold = true;                                     // this upload was accepted: a "did" in it has arrived
  if (pressSnapAt) {                                 // v0.23.0: the presses it carried have arrived
    bool left = false;
    xSemaphoreTake(lock, portMAX_DELAY);
    for (Node &n : nodes) if (n.used && n.pressAt && !n.pressTold) {
      if ((int32_t)(pressSnapAt - n.pressAt) >= 0) n.pressTold = true; else left = true;
    }
    xSemaphoreGive(lock);
    if (hubPressAt && !hubPressTold) { if ((int32_t)(pressSnapAt - hubPressAt) >= 0) hubPressTold = true; else left = true; }
    pressPending = left;
  }
  int a = resp.indexOf("\"live\":");
  if (a >= 0) { long v = resp.substring(a + 7).toInt(); if (v > 0 && v <= 900) listenUntil = liveUntil = (millis() + v * 1000UL) | 1; }
  a = resp.indexOf("\"do\":\"");
  if (a < 0) return;
  a += 6;
  int bar = resp.indexOf('|', a), end = resp.indexOf('"', a);
  if (bar < 0 || end < bar) return;
  uint32_t id = strtoul(resp.substring(a, bar).c_str(), nullptr, 10);
  String cmd = resp.substring(bar + 1, end);
  if (!id) return;
  doTold = false;
  uploadSoon = true;
  if (cmd == "reset") { doReset = 1; cfgPrefs.putBool("dorst", true); }   // also after a restart in between: it is done only once the cloud knows
  if (id == doId) return;                            // done already: only say so again
  doId = id;
  cfgPrefs.putUInt("doid", id);
  evr(M_HUB, S_CMD, "CMD_CLOUD", "Admin site: %s", cmd.c_str());
  if (cmd == "restart") doRestartAt = (millis() + 1500) | 1;
  else if (cmd == "blink") ledBlink(20);
  else if (cmd == "check") {
    xSemaphoreTake(lock, portMAX_DELAY);
    for (Node &n : nodes) if (n.used && !n.local && nodeToCloud(n)) { n.nextCheckAt = 0; n.asked = true; }   // its own (v0.18.0)
    xSemaphoreGive(lock);
  }
}

static void setReport(String &body) {               // under the lock (the upload snapshot)
  char b[420];
  setText(b, sizeof b);
  body += ",\"hset\":\""; body += b; body += '"';
  uint32_t now = millis();
  bool full = !nsetFullAt || sinceMs(now, nsetFullAt) > 30UL * 60 * 1000;
  int n = 0;
  for (int i = 0; i < MAX_NODES; i++) {
    NodeSetSt &st = nodeSet[i];
    st.sentAt = 0;
    if (!nodes[i].used || nodes[i].local || !(st.rbAt || st.note[0]) || !(st.dirty || full) || !nodeToCloud(nodes[i])) continue;
    body += n++ ? "," : ",\"nset\":[";
    body += "[\""; body += nodes[i].mac; body += "\",\""; body += st.rb; body += "\",";
    body += st.rbAt ? (long)(sinceMs(now, st.rbAt) / 1000) : -1L; body += ",\""; body += st.note; body += "\"]";
    st.sentAt = st.rbAt | 1;
  }
  if (n) body += ']';
  if (full) nsetFullAt = now | 1;
  nwSent = n;
}
static void setReported() {                         // the upload with them was accepted
  xSemaphoreTake(lock, portMAX_DELAY);
  for (NodeSetSt &st : nodeSet) if (st.sentAt && st.sentAt == (st.rbAt | 1)) st.dirty = false;
  xSemaphoreGive(lock);
  hubSetDirty = false;
}

// CFG over USB, as on the node. Version 0: a hub the cloud manages gets the cloud's values back at the next upload.
static void cfgCommand(const char *arg) {
  while (*arg == ' ') arg++;
  if (!*arg || !strcasecmp(arg, "SHOW")) {
    Serial.printf("CFG version=%u trial=%u previous=%u rolled_back=%u refused=%u%s\n", setRec.ver, setRec.trial, setRec.prevVer, setRec.revVer,
                  setRec.errVer, setCorrupt ? " (record was damaged: defaults)" : "");
    for (int i = 0; i < N_SETS; i++) {
      const GwSet &s = SETS[i];
      char v[16], d[16], lo[16], hi[16];
      gwsFmt(v, sizeof v, gwsGet(s)); gwsFmt(d, sizeof d, s.def); gwsFmt(lo, sizeof lo, s.min); gwsFmt(hi, sizeof hi, s.max);
      Serial.printf("CFG %-18s id=%-3u value=%-8s default=%-8s min=%s max=%s%s%s\n", s.key, s.id, v, d, lo, hi,
                    gwsFind(setRec.cur, s.id) >= 0 ? " changed" : "", (s.flags & GWS_RADIO) ? " trial" : "");
    }
    for (NodeWant &w : nodeWant) if (w.used) Serial.printf("CFG node %s wants v%u: %s\n", w.mac, w.ver, w.items[0] ? w.items : "(all defaults)");
    Serial.println("CFG OK");
    return;
  }
  GwsList l = setRec.cur;
  char key[24] = "", val[20] = "";
  if (!strcasecmp(arg, "DEFAULTS")) l.n = 0;
  else {
    bool def = sscanf(arg, "DEFAULT %23s", key) == 1 || sscanf(arg, "default %23s", key) == 1;
    if (!def && sscanf(arg, "%*s %23s %19s", key, val) != 2) { Serial.println("CFG FAIL reason=usage: CFG | CFG SET <key> <value> | CFG DEFAULT <key> | CFG DEFAULTS"); return; }
    const GwSet *s = gwsByKey(SETS, N_SETS, key);
    if (!s && atoi(key) > 0) s = gwsById(SETS, N_SETS, (uint8_t)atoi(key));
    if (!s) { Serial.printf("CFG FAIL reason=unknown setting %s\n", key); return; }
    if (def) gwsDelIn(l, s->id);
    else { char *e; float v = strtof(val, &e); if (*e) { Serial.printf("CFG FAIL reason=not a number: %s\n", val); return; } gwsSetIn(l, s->id, v); }
  }
  const char *why = setCommit(l, 0, false);
  if (why) { Serial.printf("CFG FAIL reason=%s\n", why); return; }
  if (setRec.trial) { setRec.trial = 0; setRec.prev = setRec.cur; setRec.prevVer = 0; setSave(); }
  Serial.println("CFG SAVED OK");
}

// The last 4 hex digits of the Wi-Fi address ("4B64"): the hotspot name and a new hub's default cloud name.
static String macTail(bool upper) {
  uint8_t m[6] = {0};
  esp_read_mac(m, ESP_MAC_WIFI_STA);
  char t[5];
  snprintf(t, sizeof t, upper ? "%02X%02X" : "%02x%02x", m[4], m[5]);
  return String(t);
}
static String authToken() { return String("Bearer ") + (ident.ok ? ident.hub + ":" + ident.secret : cfg.key); }

static uint32_t fnv1a(const char *s, uint32_t h) { while (*s) { h ^= (uint8_t)*s++; h *= 16777619u; } return h; }

static void loadConfig() {
  cfgPrefs.begin("gwcfg", false);
  // secrets.h fills in an empty hub, and replaces the saved values only when secrets.h itself changed,
  // so settings changed on /setup stick until you edit secrets.h and flash again.
  if (strlen(WIFI_SSID)) {
    const char *f[] = {WIFI_SSID, WIFI_PASS, CLOUD_URL, INGEST_KEY, OTA_PASS};
    uint32_t h = 2166136261u;
    for (const char *s : f) { h = fnv1a(s, h); h = fnv1a("\x1f", h); }
    if (cfgPrefs.getULong("seed", 0) != h) {
      cfgPrefs.putString("ssid", WIFI_SSID);
      cfgPrefs.putString("pass", WIFI_PASS);
      cfgPrefs.putString("url", CLOUD_URL);
      cfgPrefs.putString("key", INGEST_KEY);
      if (strlen(OTA_PASS) >= 8) cfgPrefs.putString("otapw", OTA_PASS);
      cfgPrefs.putULong("seed", h);
      Serial.println("Settings filled in from secrets.h");
    }
  }
  cfg.ssid  = cfgPrefs.getString("ssid", "");
  cfg.pass  = cfgPrefs.getString("pass", "");
  cfg.url   = cfgPrefs.getString("url", "");
  cfg.key   = cfgPrefs.getString("key", "");
  cfg.otapw = cfgPrefs.getString("otapw", "");
  idPrefs.begin("gwid", false);
  ident.hub = idPrefs.getString("hub", "");
  ident.secret = idPrefs.getString("secret", "");
  ident.claim = idPrefs.getString("claim", "");
  ident.ok = ident.hub.length() > 0 && ident.secret.length() >= 20;
  if (ident.ok) {
    hubId = ident.hub;
    cfg.url = DEFAULT_CLOUD_URL;                    // its secret only ever goes to the GROUNDWELL cloud
  } else {
    hubId = cfgPrefs.getString("hubid", "");
    if (!hubId.length()) {
      // First start on 0.15.0. A hub that was already uploading keeps the old built-in name, so its cloud history
      // carries on. A new one gets a name from its address, so two hubs never upload as one.
      hubId = cfg.url.length() ? String(HUB_ID) : "hub-" + macTail(false);
      cfgPrefs.putString("hubid", hubId);
    }
  }
  mineOnlyMode = ident.ok;
  doId = cfgPrefs.getUInt("doid", 0);
  doReset = cfgPrefs.getBool("dorst", false);       // v0.20.0: restarted between the command and telling the cloud
  doTold = !doId;                                    // say again after a restart that it was done (v0.17.0)
  mineFromText(cfgPrefs.getString("mine", "").c_str());
  if (cfgPrefs.getBytesLength("nodekey") != sizeof nodeKey) {
    esp_fill_random(nodeKey, sizeof nodeKey);
    cfgPrefs.putBytes("nodekey", nodeKey, sizeof nodeKey);
  }
  cfgPrefs.getBytes("nodekey", nodeKey, sizeof nodeKey);
}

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

// ---------------- status light (v0.21.0) ----------------
// Dark in normal running. One colour, so the rhythm says what it is.
// ---- status light (host-tested: tools/led_test.cpp) ----
enum : uint8_t { LED_DARK, LED_BUSY, LED_WAIT, LED_LISTEN, LED_HELP };
static const uint32_t LED_HELP_MS = 10UL * 60 * 1000;    // cut off this long before the light asks for help
// installing: a firmware update, its own or a node's. joining: on its way onto Wi-Fi. asking: the setup hotspot is open
// and waits for a person. pairing: "Add a sensor" is open. cutOffMs: how long Wi-Fi or the internet has been gone.
static uint8_t ledPick(bool installing, bool joining, bool asking, bool pairing, uint32_t cutOffMs) {
  if (installing || joining) return LED_BUSY;
  if (asking) return LED_WAIT;
  if (pairing) return LED_LISTEN;
  return cutOffMs >= LED_HELP_MS ? LED_HELP : LED_DARK;
}
// Is the light on, t ms into this state?
static bool ledPattern(uint8_t show, uint32_t t) {
  switch (show) {
    case LED_BUSY:   return t % 400 < 200;                                       // fast: working, wait for it
    case LED_WAIT:   return t % 2000 < 1000;                                     // slow: your turn (setup hotspot open)
    case LED_LISTEN: t %= 2000; return t < 120 || (t >= 300 && t < 420);         // double blink: listening for a new sensor
    case LED_HELP:   return t % 10000 < 1000;                                    // one long blink every 10 s: cut off
    default:         return false;
  }
}
static const uint32_t LED_DONE_MS = 1000;
static bool ledDone(uint32_t t) { return t < 720 && t % 240 < 120; }               // three quick blinks: it worked
// ---- end status light ----
// Both lights are active-low. D10 rests high: see v0.21.0 above.
static volatile uint8_t ledShow = LED_DARK;
static volatile bool ledOwn = false;                 // ledBlink() has the light
static volatile uint32_t ledDoneAt = 0;
static void ledWrite(bool on) {
#ifdef LED_BUILTIN
  digitalWrite(LED_BUILTIN, on ? LOW : HIGH);
#endif
  digitalWrite(PIN_B_LIGHT, on ? LOW : HIGH);
}
static void ledWorked() { ledDoneAt = millis() | 1; }
static void ledTick(void *) {                        // every 40 ms, also while an upload or a download holds the loop
  static uint8_t cur = LED_DARK;
  static uint32_t at = 0;
  static bool is = false;
  uint32_t now = millis();
  uint8_t want = otaBusy ? LED_BUSY : ledShow;
  if (want != cur) { cur = want; at = now; }
  if (ledOwn) { is = false; return; }
  uint32_t d = ledDoneAt;
  if (d && sinceMs(now, d) >= LED_DONE_MS) ledDoneAt = d = 0;
  bool on = !ledMute && (d ? ledDone(sinceMs(now, d)) : ledPattern(cur, now - at));
  if (on != is) { is = on; ledWrite(on); }
}
static void ledBegin() {
  gpio_set_level((gpio_num_t)PIN_B_LIGHT, 1);        // high before it is an output: never a low pulse on D10 (GPIO18)
  pinMode(PIN_B_LIGHT, OUTPUT);
#ifdef LED_BUILTIN
  pinMode(LED_BUILTIN, OUTPUT);
#endif
  ledWrite(false);
  static esp_timer_handle_t h = nullptr;
  esp_timer_create_args_t a = {};
  a.callback = ledTick;
  a.name = "gwled";
  if (esp_timer_create(&a, &h) == ESP_OK) esp_timer_start_periodic(h, 40000);
}

// Restart and factory reset from the button (v0.15.6). Factory reset puts the hub back the way it left the factory:
// it forgets the Wi-Fi, an unprovisioned hub's cloud settings and name, the own-sensors choice and every node setting
// made on the hub page (names, dry/wet points, thresholds). It keeps what the factory put there: the identity on the
// sticker (gwid), its node link key and linked nodes (a kit's nodes stay paired), the board's calibration (gwlocal)
// and the update state (gwota). The setup hotspot opens on the next start, as on a new hub.
static void ledGlow() {                              // v0.23.0: "it's me", one long glow (0.7 s), unlike any other pattern
  ledOwn = true; ledWrite(true); delay(700); ledWrite(false); ledOwn = false;
}
static void ledBlink(int n) {                        // blocks: button feedback and "Blink"
  ledOwn = true;
  for (int i = 0; i < n; i++) { ledWrite(true); delay(120); ledWrite(false); if (i + 1 < n) delay(120); }
  ledOwn = false;
}
static void factoryReset() {
  static const char *keys[] = {"ssid", "pass", "url", "key", "otapw", "hubid", "hubsens", "dorst"};
  for (const char *k : keys) if (cfgPrefs.isKey(k)) cfgPrefs.remove(k);
  prefs.clear();                                   // namespace "groundwell": the hub page's node settings
  setPrefs.clear();                                // namespace "gwset": settings from the admin site back to their defaults (v0.16.0)
}
// A plain restart, on purpose: this chip's USB port stays up through it, and a serial window keeps running. 0.19.2 and
// 0.20.0 dropped USB for 600 ms first, to look like the XIAO's reset button. On Bao's Windows PC the port then came back
// dead (SetCommState: error 31) until the cable was pulled (GW-0002, 2027-01-01). Don't bring that back.
static void buttonRestart(bool wipe) {
  if (otaBusy || jobBusy) {                        // never cut a firmware write short; try again when it's done
    evr(M_HUB, S_WARN_LO, "BTN_BUSY", "Button: %s skipped, an update is running", wipe ? "factory reset" : "restart");
    return;
  }
  if (wipe) {
    factoryReset();
    evr(M_HUB, S_ACT_HI, "FACTORY_RESET", "Button held 10 s: factory reset (Wi-Fi and settings cleared; identity, node links and calibration kept)");
    ledBlink(3);
  } else {
    evr(M_HUB, S_ACT_HI, "BTN_RESTART", "Button: restart");
  }
  delay(300);
  Serial.flush();
  ESP.restart();
}

// ---------------- setup hotspot ----------------
// A provisioned hub's hotspot password: 10 characters from its secret (HMAC-SHA256 with "groundwell-hotspot", in the
// claim codes' alphabet). The sticker shows it (the cloud's tools/labels.mjs and tools/provision_hub.py work it out the
// same way from the CSV), so each hub's hotspot has its own password and the secret itself is never printed.
// ---- hotspot password (host-tested: tools/hotspot_pw_test.cpp) ----
static void hotspotPass(const char *secret, char out[11]) {
  static const char ALPHA[] = "0123456789ABCDEFGHJKMNPQRSTVWXYZ";
  static const char MSG[] = "groundwell-hotspot";
  uint8_t h[32];
  mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), (const uint8_t *)secret, strlen(secret), (const uint8_t *)MSG, strlen(MSG), h);
  for (int k = 0; k < 10; k++) out[k] = ALPHA[h[k] & 31];
  out[10] = 0;
}
// ---- end hotspot password ----
static String apPass() {
  if (!ident.ok) return SETUP_AP_PASS;
  char pw[11];
  hotspotPass(ident.secret.c_str(), pw);
  return String(pw);
}

// The hub's name on the network (v0.17.0): gw-0001 for a hub with an identity, so http://gw-0001.local opens this one.
static void hostNameSet() {
  if (!ident.ok) return;
  size_t n = 0;
  for (const char *c = ident.hub.c_str(); *c && n < sizeof hostNm - 1; c++) if (isalnum((uint8_t)*c) || *c == '-') hostNm[n++] = tolower((uint8_t)*c);
  hostNm[n] = 0;
  if (!n) strlcpy(hostNm, HOSTNAME, sizeof hostNm);
}
static String apName() {                          // the sticker shows the serial, so a provisioned hub's hotspot does too
  if (ident.ok) { String id = ident.hub; id.toUpperCase(); return "groundwell-" + id; }
  return "groundwell-setup-" + macTail(true);
}

// Why the last Wi-Fi join failed (v0.15.0), from the station's disconnect event: the setup page says it in words,
// and a refused password opens the hotspot after 3 tries instead of after 3 minutes.
static volatile uint8_t wifiFailReason = 0;
static volatile uint16_t wifiAuthFails = 0, wifiJoinFails = 0;
static bool wifiReasonIsAuth(uint8_t r) { return r == 2 || r == 14 || r == 15 || r == 202 || r == 204; }   // auth expired, MIC, 4-way/handshake timeout, auth failed
static bool wifiReasonIsMissing(uint8_t r) { return r == 201 || (r >= 210 && r <= 212); }               // no access point (or none we may use)
static const char *wifiFailText(uint8_t r) {
  if (wifiReasonIsAuth(r)) return "the password was refused (or the signal is very weak). Check the password and try again.";
  if (wifiReasonIsMissing(r)) return "the network wasn't found. Check the name, that it is a 2.4 GHz network (the hub can't use 5 GHz), and that the hub is in range of the router.";
  if (r == 203 || r == 205) return "the router didn't let it connect. Try again, or restart the router.";
  return "the connection failed. Try again; if it keeps failing, restart the router.";
}
static void onWifiDisconnect(arduino_event_id_t, arduino_event_info_t info) {
  uint8_t r = info.wifi_sta_disconnected.reason;
  wifiFailReason = r;
  wifiJoinFails = wifiJoinFails + 1;
  if (wifiReasonIsAuth(r)) wifiAuthFails = wifiAuthFails + 1;
}

// Wi-Fi networks for the setup page (v0.15.2). Scanned once, just before the hotspot starts, with the radio to
// itself (about 2 s), and never while the hotspot is up. 0.15.0 and 0.15.1 scanned in the background from the moment
// the hotspot started, and on the first hub that tried it (2026-12-16) the hotspot never went on the air.
static String htmlEsc(const String &s);
static String scanOpts;
static String scanSsid[20];                         // with their channels: the hotspot moves to the home network's channel
static uint8_t scanChan[20];
static int8_t scanRssi[20];                         // for the signal bars on the network list (v0.15.3)
static bool scanLock[20];                           // needs a password
static int scanN = 0;
static uint32_t scanAt = 0;
static void scanNow() {
  int n = WiFi.scanNetworks(false, false, false, 150);
  if (n >= 0) {
    String o;
    int kept = 0;
    for (int i = 0; i < n && kept < 20; i++) {    // strongest first: the scan sorts by signal
      String id = WiFi.SSID(i);
      if (!id.length()) continue;
      String opt = "<option value=\"" + htmlEsc(id) + "\">";
      if (o.indexOf(opt) >= 0) continue;          // the same network from two access points
      o += opt;
      scanSsid[kept] = id;
      scanChan[kept] = (uint8_t)WiFi.channel(i);
      scanRssi[kept] = (int8_t)WiFi.RSSI(i);
      scanLock[kept] = WiFi.encryptionType(i) != WIFI_AUTH_OPEN;
      kept++;
    }
    scanOpts = o;
    scanN = kept;
    scanAt = millis() | 1;
  }
  WiFi.scanDelete();
}

// Joining the home Wi-Fi from the setup page (v0.15.1): the hub tries it with its hotspot still up and the page shows
// the result, so a wrong password is fixed on the spot instead of after a restart and a 3-minute wait. The radio can
// only be on one channel, so the hotspot first moves to the home network's channel (the phone drops off for a few
// seconds and rejoins by itself). "Finish setup" then closes the hotspot and the page opens the app with the
// sticker's code, once the phone is back on its own Wi-Fi.
enum : uint8_t { SETUP_IDLE, SETUP_TESTING, SETUP_OK, SETUP_FAIL };
static uint8_t setupSt = SETUP_IDLE;
static uint32_t setupStAt = 0, setupBeginAt = 0, setupFinishAt = 0, apRetryAt = 0;
static uint16_t apStarts = 0, apFails = 0;
static bool setupNeedRestart = false;
static uint8_t apChan = 1;
static const uint32_t SETUP_TEST_MS = 30000;

static void openSetup(uint32_t forMs, const char *why) {
  if (!apOn) {
    scanNow();                                     // the network list first, while the radio is free (v0.15.2)
    if (!WiFi.softAP(apName().c_str(), apPass().c_str(), apChan)) {
      apFails++;
      apRetryAt = (millis() + 5000) | 1;
      evr(M_WIFI, S_WARN_HI, "HOTSPOT_FAIL", "The setup hotspot didn't start (%s): trying again in 5 s", why);
      return;
    }
    apRetryAt = 0;
    apStarts++;
    dns.start(53, "*", WiFi.softAPIP());          // every name points at the hub, so phones show the setup page
    apOn = true;
    evr(M_WIFI, S_WARN_LO, "HOTSPOT_OPEN", "Setup hotspot open (%s): join \"%s\", then open http://%s/setup", why, apName().c_str(), WiFi.softAPIP().toString().c_str());
    Serial.printf("  hotspot password: \"%s\"%s\n", apPass().c_str(), ident.ok ? " (on the hub's sticker)" : "");
  }
  apIdleSince = 0;
  if (forMs) apCloseAt = (millis() + forMs) | 1;
}

static void closeSetup() {
  if (!apOn) return;
  dns.stop();
  WiFi.softAPdisconnect(true);
  apOn = false;
  apCloseAt = 0;
  evr(M_WIFI, S_ACT_LO, "HOTSPOT_CLOSED", "Setup hotspot closed");
}

static bool fromHotspot() { return apOn && server.client().localIP() == WiFi.softAPIP(); }

static void setupTestStart() {
  int ch = 0;
  for (int i = 0; i < scanN; i++) if (scanSsid[i] == cfg.ssid) { ch = scanChan[i]; break; }
  if (apOn && ch >= 1 && ch <= 13 && ch != apChan) {
    apChan = (uint8_t)ch;
    WiFi.softAP(apName().c_str(), apPass().c_str(), apChan);
  }
  staPaused = false;
  wifiAuthFails = wifiJoinFails = 0;
  wifiFailReason = 0;
  WiFi.setAutoReconnect(true);
  WiFi.disconnect(false);
  WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  setupStAt = millis() | 1;
  evr(M_WIFI, S_ACT_LO, "SETUP_WIFI_TRY", "Setup page: trying %s (channel %d) with the hotspot up", cfg.ssid.c_str(), ch);
}

// ---------------- crash reports (v0.12.1) ----------------
// The ESP32 writes a crash dump to the "coredump" partition on every crash (core setting). At start, summarise
// it in one line: reason, task, program counter, return address and the code addresses on that task's stack,
// newest first. Decode them with the .elf of the build that crashed (riscv32-esp-elf-addr2line -pfiaC -e ...).
// A new dump is logged once; the summary stays on /diag (and goes into the rollback note) until the next crash.
static void readCrashDump() {
  if (esp_core_dump_image_check() != ESP_OK) return;          // no dump in flash
  esp_core_dump_summary_t *sum = (esp_core_dump_summary_t *)calloc(1, sizeof(esp_core_dump_summary_t));
  if (!sum) return;
  if (esp_core_dump_get_summary(sum) == ESP_OK) {
    char reason[96] = "";
    if (esp_core_dump_get_panic_reason(reason, sizeof reason) != ESP_OK) reason[0] = 0;
    char task[17], sha[10], mine[10];
    memcpy(task, sum->exc_task, 16); task[16] = 0;
    memcpy(sha, sum->app_elf_sha256, 9); sha[9] = 0;
    esp_app_get_elf_sha256(mine, sizeof mine);
    crashIsMine = !strncmp(sha, mine, 9);
    char b[420];
    int k = snprintf(b, sizeof b, "%s; task %s, pc %08lx, ra %08lx, mcause %lx, mtval %lx; build %s; stack", reason[0] ? reason : "crash",
                     task, (unsigned long)sum->exc_pc, (unsigned long)sum->ex_info.ra, (unsigned long)sum->ex_info.mcause,
                     (unsigned long)sum->ex_info.mtval, sha);
    int found = 0;
    for (uint32_t off = 0; off + 4 <= sum->exc_bt_info.dump_size && found < 16 && k < (int)sizeof b - 10; off += 4) {
      uint32_t v;
      memcpy(&v, sum->exc_bt_info.stackdump + off, 4);
      if ((v >= 0x42000000 && v < 0x42800000) || (v >= 0x40800000 && v < 0x40880000)) {   // flash or RAM code
        k += snprintf(b + k, sizeof b - k, " %08lx", (unsigned long)v);
        found++;
      }
    }
    crashText = b;
    String id = String(sha) + String(sum->exc_pc, HEX) + String(sum->ex_info.ra, HEX);
    if (otaPrefs.getString("crashid", "") != id) {           // a new crash
      otaPrefs.putString("crashid", id);
      evr(M_HUB, crashIsMine ? S_WARN_HI : S_DIAG, "CRASH_ON_RECORD", "Crash on record (%s): %s", crashIsMine ? "this firmware" : "another build", b);
    }
  }
  free(sum);
}

// ---------------- firmware trial and rollback ----------------
// A new firmware runs on trial. Each crash (panic or watchdog) on trial counts; after TRIAL_CRASHES the hub
// switches back to the other slot, which still holds the previous firmware. Power cuts, brownouts and the
// hub's own restarts don't count. The trial ends once the new firmware has proven itself (trialMaybeConfirm).
static const char *slotName() { const esp_partition_t *p = esp_ota_get_running_partition(); return p ? p->label : "?"; }

static void trialStart() {   // called after a new firmware is written, just before restarting into it
  otaPrefs.putBool("trial", true);
  otaPrefs.putUChar("crashes", 0);
  otaPrefs.putString("prev", slotName());
  otaPrefs.putString("prevVer", FW_VERSION);
}

static void trialCheckAtBoot() {   // otaPrefs is open (setup)
  if (!otaPrefs.getBool("trial", false)) return;
  if (otaPrefs.getString("prev", "") == slotName()) {   // the new firmware never started; the old one is still running
    otaPrefs.putBool("trial", false);
    otaPrefs.putString("note", String("The last update didn't start, so the hub kept ") + FW_VERSION + ".");
    return;
  }
  esp_reset_reason_t r = esp_reset_reason();
  bool crash = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
  uint8_t crashes = otaPrefs.getUChar("crashes", 0) + (crash ? 1 : 0);
  otaPrefs.putUChar("crashes", crashes);
  if (crash) evr(M_HUB, S_WARN_HI, "TRIAL_CRASH", "Firmware %s on trial: crash %u of %u (%s)", FW_VERSION, crashes, TRIAL_CRASHES, espResetText(r));
  if (crashes >= TRIAL_CRASHES) {
    String back = otaPrefs.getString("prevVer", "the previous firmware");
    otaPrefs.putBool("trial", false);
    if (Update.rollBack()) {
      otaPrefs.putString("note", String("Firmware ") + FW_VERSION + " crashed " + crashes + " times on trial, so the hub went back to " + back + "." +
                                 (crashIsMine && crashText.length() ? String(" Last crash: ") + crashText : String("")));
      evr(M_HUB, S_WARN_HI, "TRIAL_ROLLBACK", "Going back to firmware %s", back.c_str());
      delay(200);
      ESP.restart();
    }
    otaPrefs.putString("note", String("Firmware ") + FW_VERSION + " crashed on trial, and the previous firmware couldn't be restored." +
                               (crashIsMine && crashText.length() ? String(" Last crash: ") + crashText : String("")));
    return;
  }
  trialActive = true;
}

static void trialMaybeConfirm() {   // proven: 10 minutes up, on Wi-Fi, a node heard, and a cloud upload accepted (if the cloud is on)
  if (!trialActive || millis() < TRIAL_MIN_MS) return;
  // A node heard over Bluetooth; or, for a hub with only its own sensors, a reading from them and proof that
  // the Bluetooth scanner works (it hears some device, a phone say).
  if (WiFi.status() != WL_CONNECTED || !(advTotal > 0 || (localReadings > 0 && btAll > 0))) return;
  if (cfg.url.length() && !lastUploadOk) return;
  trialActive = false;
  otaPrefs.putBool("trial", false);
  otaPrefs.putString("note", String("Firmware ") + FW_VERSION + " passed its trial.");
  evr(M_HUB, S_ACT_HI, "TRIAL_PASSED", "Firmware %s passed its trial", FW_VERSION);
}

// ---------------- the node firmware this hub hands out (v0.14.0) ----------------
// A signed node bundle (tools/fw_sign.py) kept in the hub's spare update slot, from the cloud or /update; else one
// built into this hub (node_fw.h, local builds). The spare slot is free except while a new hub firmware is on
// trial (it then holds the old one, to go back to), so the bundle is only written outside a trial, and dropped
// before a hub update writes the slot. Payload from 4 KB, header in sector 0, written last: a bundle cut short
// never looks complete. Mapped into memory, so the Bluetooth transfer reads it like the built-in one.
// v0.22.0: one build per board, each a bundle of its own: [0] EVT1 (and the breadboard) at the slot's start, [1] DVT1 at
// NFW_AT_1. The biggest bundle the header allows (4 KB + 800.5 KB) ends before it, and two fit in the slot.
static NodeFw nfws[2] = {{false, "", nullptr, nullptr, 0, 0, "none"}, {false, "", nullptr, nullptr, 0, 0, "none"}};
static NodeFw &nfw = nfws[0];
static const uint32_t NFW_AT_1 = 0xF0000;
static esp_partition_mmap_handle_t nfwMap[2];
static bool nfwMapped[2] = {false, false};
static const NodeFw &nfwFor(const char *nodeVer) { return nfws[dfuBoardSlot(nodeVer)]; }   // the build for that node's board

static void nfwDrop(int k) {                       // before anything writes its place (no node job may be running)
  if (nfwMapped[k]) { esp_partition_munmap(nfwMap[k]); nfwMapped[k] = false; }
  nfws[k] = {false, "", nullptr, nullptr, 0, 0, "none"};
  if (NODE_FW_BUNDLED && k == dfuBoardSlot(NODE_FW_VERSION)) {
    nfws[k] = {true, "", NODE_FW_BIN, NODE_FW_DAT, NODE_FW_LEN, NODE_FW_DAT_LEN, "built in"};
    strlcpy(nfws[k].ver, NODE_FW_VERSION, sizeof nfws[k].ver);
  }
}
static void nfwDropAll() { nfwDrop(0); nfwDrop(1); }   // before a hub image is written over the whole slot

// The kept bundle, if there is a good one: its hash and the release key's signature are checked again.
static bool nfwLoad(int k, char *why, size_t n) {
  nfwDrop(k);
  const uint32_t at = k ? NFW_AT_1 : 0;
  const esp_partition_t *p = esp_ota_get_next_update_partition(NULL);
  uint8_t hb[NFW_HDR_LEN];
  NodeFwHdr h;
  if (!p || esp_partition_read(p, at, hb, sizeof hb) || !nfwParseHdr(hb, h) || dfuBoardSlot(h.ver) != k) { snprintf(why, n, "none kept"); return false; }
  uint32_t len = h.datLen + h.binLen;
  const void *ptr = nullptr;
  if (at + NFW_PAYLOAD_AT + len > p->size || esp_partition_mmap(p, at + NFW_PAYLOAD_AT, len, ESP_PARTITION_MMAP_DATA, &ptr, &nfwMap[k])) {
    snprintf(why, n, "kept %s, but it can't be read", h.ver);
    return false;
  }
  nfwMapped[k] = true;
  const uint8_t *b = (const uint8_t *)ptr;
  uint8_t sha[32];
  char msg[128];
  FwSha sh;
  sh.begin(); sh.add(b, len);
  fwNodeMsg(msg, sizeof msg, h);
  if (!sh.end(sha) || memcmp(sha, h.sha, 32) || !fwSigOk(FW_PUBKEY, FW_PUBKEY_LEN, msg, h.sig, h.sigLen)) {
    nfwDrop(k);
    snprintf(why, n, "kept %s, but it failed its check", h.ver);
    return false;
  }
  if (nfws[k].ok && dfuVersionCompare(NODE_FW_VERSION, h.ver) > 0) { nfwDrop(k); snprintf(why, n, "the built-in one is newer"); return true; }
  nfws[k] = {true, "", b + h.datLen, b, h.binLen, (uint16_t)h.datLen, "kept"};
  strlcpy(nfws[k].ver, h.ver, sizeof nfws[k].ver);
  snprintf(why, n, "kept, signature checked");
  return true;
}
static void nfwLoadAll() { char why[48]; nfwLoad(0, why, sizeof why); nfwLoad(1, why, sizeof why); }

// A node bundle coming in (cloud download or /update upload), written to the spare slot as it arrives.
struct NfwWriter {
  const esp_partition_t *p = nullptr;
  uint8_t hb[NFW_HDR_LEN];
  NodeFwHdr h;
  uint32_t got = 0, at = 0;                        // at: where this board's build goes
  int k = 0;                                       // which one it is (nfws), from its version
  FwSha sha;
  char err[96] = "";
  bool begin() {
    if (sha.ok) { uint8_t x[32]; sha.end(x); }     // a last upload that stopped halfway
    got = 0; err[0] = 0;
    if (trialActive) { strlcpy(err, "this hub's own new firmware is on trial; its spare slot holds the old one until it passes", sizeof err); return false; }
    p = esp_ota_get_next_update_partition(NULL);
    if (!p) { strlcpy(err, "this hub has a single app slot", sizeof err); return false; }
    return true;
  }
  bool feed(const uint8_t *d, size_t n) {
    if (got < NFW_HDR_LEN) {                       // the header first, then the payload
      size_t m = n < NFW_HDR_LEN - got ? n : NFW_HDR_LEN - got;
      memcpy(hb + got, d, m);
      got += m; d += m; n -= m;
      if (got == NFW_HDR_LEN && !headerIn()) return false;
    }
    if (!n) return true;
    uint32_t off = got - NFW_HDR_LEN;
    if (off + n > h.datLen + h.binLen) { strlcpy(err, "longer than its header says", sizeof err); return false; }
    if (esp_partition_write(p, at + NFW_PAYLOAD_AT + off, d, n)) { strlcpy(err, "flash write failed", sizeof err); return false; }
    sha.add(d, n);
    got += n;
    return true;
  }
  bool headerIn() {                                // the header is in: check its shape, clear the slot
    if (!nfwParseHdr(hb, h)) { strlcpy(err, "not a GROUNDWELL node bundle (node-fw.bin)", sizeof err); return false; }
    k = dfuBoardSlot(h.ver);
    at = k ? NFW_AT_1 : 0;
    uint32_t end = (NFW_PAYLOAD_AT + h.datLen + h.binLen + 4095) & ~4095u;
    if (at + end > p->size) { strlcpy(err, "too big for the spare slot", sizeof err); return false; }
    nfwDrop(k);                                    // only this board's: the other one stays
    esp_task_wdt_reset();
    if (esp_partition_erase_range(p, at, end)) { strlcpy(err, "flash erase failed", sizeof err); return false; }
    esp_task_wdt_reset();
    sha.begin();
    return true;
  }
  bool complete() {                                // all of it arrived, and its hash matches the header
    uint8_t s[32];
    bool all = sha.ok && got == NFW_HDR_LEN + h.datLen + h.binLen;
    bool hashed = sha.ok && sha.end(s);
    if (!all) { snprintf(err, sizeof err, "cut short: %lu of %lu bytes", (unsigned long)got, (unsigned long)(NFW_HDR_LEN + h.datLen + h.binLen)); return false; }
    if (!hashed || memcmp(s, h.sha, 32)) { strlcpy(err, "its contents don't match its hash", sizeof err); return false; }
    return true;
  }
  bool signedOk() {
    char msg[128];
    fwNodeMsg(msg, sizeof msg, h);
    if (fwSigOk(FW_PUBKEY, FW_PUBKEY_LEN, msg, h.sig, h.sigLen)) return true;
    strlcpy(err, GW_FW_KEY ? "not signed by the GROUNDWELL release key" : "this hub was built without the release key", sizeof err);
    return false;
  }
  bool keep() {                                    // header last: only now does the bundle count
    if (esp_partition_write(p, at, hb, NFW_HDR_LEN)) { strlcpy(err, "flash write failed", sizeof err); return false; }
    char why[48];
    if (!nfwLoad(k, why, sizeof why)) { snprintf(err, sizeof err, "written, but %s", why); return false; }
    return true;
  }
};

static void nodesDueNow() {                        // new node firmware: check every node at its next broadcast
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used && !nodes[i].local) { nodes[i].nextCheckAt = 0; nodes[i].fails = 0; }
  xSemaphoreGive(lock);
}

static void startWatchdog() {   // a hang counts as a crash: the loop must come round within WATCHDOG_MS
  esp_task_wdt_config_t c = {.timeout_ms = WATCHDOG_MS, .idle_core_mask = 0, .trigger_panic = true};
  if (esp_task_wdt_reconfigure(&c) != ESP_OK) esp_task_wdt_init(&c);
  enableLoopWDT();
}

// ---------------- pages: /setup and /update ----------------
static const char PAGE_HEAD[] PROGMEM =
  "<!doctype html><html><head><meta charset=utf-8><meta name=viewport content='width=device-width,initial-scale=1'>"
  "<title>groundwell hub</title><style>body{font-family:system-ui,sans-serif;background:#fdf6ee;color:#5a4636;"
  "max-width:30rem;margin:1.5rem auto;padding:0 1rem}h1{font-size:1.35rem;color:#6f8f5e;font-weight:600}"
  "label{display:block;margin:.9rem 0 .25rem;font-weight:600}input{width:100%;box-sizing:border-box;padding:.55rem;"
  "border:1px solid #d9c7b5;border-radius:3px;font-size:1rem;background:#fff}button{margin-top:1.2rem;padding:.6rem 1.2rem;"
  "background:#6f8f5e;color:#fff;border:0;border-radius:3px;font-size:1rem}.note{font-size:.85rem;color:#8a7461}"
  ".msg{padding:.6rem .8rem;background:#f3e3d3;border-radius:3px}.err{background:#f6d6cc}a{color:#6f8f5e}"
  "table{border-collapse:collapse}td{padding:.15rem .8rem .15rem 0}.c{font-weight:400;display:flex;gap:.5rem;align-items:flex-start;margin:.35rem 0}"
  ".c input{width:auto;margin-top:.2rem}.nets{border:1px solid #d9c7b5;border-radius:3px;background:#fff;margin-bottom:.5rem}.net{display:flex;align-items:center;gap:.6rem;margin:0;padding:.7rem;border-top:1px solid #f0e4d8;font-weight:400;cursor:pointer}.net:first-child{border-top:0}.net input{width:auto;margin:0}.nm{flex:1;overflow-wrap:anywhere}.sg{display:inline-flex;gap:2px;align-items:flex-end;height:14px}.sg i{display:block;width:4px;background:#e3d5c7}.sg i:nth-child(1){height:4px}.sg i:nth-child(2){height:7px}.sg i:nth-child(3){height:10px}.sg i:nth-child(4){height:14px}.sg i.on{background:#6f8f5e}.lk{width:1.1rem;font-size:.85rem}#oth{margin-bottom:.4rem}[hidden]{display:none!important}.lnk{background:none;color:#6f8f5e;padding:.3rem 0;text-decoration:underline}</style></head><body><h1>groundwell hub</h1>";

static String htmlEsc(const String &s) {
  String o;
  o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    if (c == '&') o += "&amp;"; else if (c == '<') o += "&lt;"; else if (c == '>') o += "&gt;"; else if (c == '"') o += "&quot;"; else o += c;
  }
  return o;
}

static void sendPage(int code, const String &body) {
  String h = FPSTR(PAGE_HEAD);
  h += body;
  h += "<p class=note>Firmware "; h += FW_VERSION; h += " · <a href=/>Hub page</a> · <a href=/update>Firmware</a> · <a href=/setup>Wi-Fi and password</a></p></body></html>";
  server.send(code, "text/html", h);
}

// On the setup hotspot you're next to the hub: no password. On your Wi-Fi: the update password, once one is set.
static bool setupAuthOk() {
  if (fromHotspot() || cfg.otapw.length() == 0) return true;
  if (server.authenticate("admin", cfg.otapw.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "groundwell hub", "Update password needed (user admin)");
  return false;
}

// ---- network list (host-tested: tools/setup_picker_test.mjs) ----
// The networks the hub found as tappable rows (v0.15.3): strongest first, signal bars, a lock when it needs a password,
// then "Other network..." for one that isn't listed. Plain C so the test can build the same rows.
static size_t netListHtml(char *out, size_t cap, const char *const *ssid, const int8_t *rssi, const bool *lock, int n, const char *sel) {
  size_t o = 0;
  auto put = [&](const char *t) { while (*t && o + 1 < cap) out[o++] = *t++; };
  auto putEsc = [&](const char *t) {
    for (; *t; t++) {
      const char *r = *t == '&' ? "&amp;" : *t == '<' ? "&lt;" : *t == '>' ? "&gt;" : *t == '"' ? "&quot;" : *t == '\'' ? "&#39;" : nullptr;
      if (r) put(r); else if (o + 1 < cap) out[o++] = *t;
    }
  };
  bool any = false;
  for (int i = 0; i < n; i++) {
    int bars = rssi[i] >= -55 ? 4 : rssi[i] >= -67 ? 3 : rssi[i] >= -75 ? 2 : 1;
    bool on = sel && sel[0] && !strcmp(sel, ssid[i]);
    any = any || on;
    put("<label class=net><input type=radio name=ssid required value=\""); putEsc(ssid[i]);
    put(lock[i] ? "\" data-lock=1" : "\" data-lock=0"); if (on) put(" checked");
    put("><span class=nm>"); putEsc(ssid[i]); put("</span><span class=sg>");
    for (int k = 0; k < 4; k++) put(k < bars ? "<i class=on></i>" : "<i></i>");
    put("</span>"); put(lock[i] ? "<span class=lk>&#128274;</span>" : "<span class=lk></span>"); put("</label>");
  }
  put("<label class=net><input type=radio name=ssid required value=\"\" data-lock=1");
  if (!any && sel && sel[0]) put(" checked");
  put("><span class=nm>Other network&hellip;</span></label>");
  out[o] = 0;
  return o;
}
// The rest of the Wi-Fi part of the form: the name box for "Other", the password for the network picked, and the
// script that shows the password only when the network needs one and puts the cursor in it.
static const char NETPICK_HTML[] PROGMEM = R"HTML(<div id=pw><label>Password for <b id=pwn>your network</b></label><input name=pass id=pass type=password maxlength=63 autocomplete=off><label class=c><input type=checkbox id=show> Show password</label></div>
<script>(function(){var f=document.getElementById('wf'),o=document.getElementById('oth'),p=document.getElementById('pw'),pw=document.getElementById('pass'),sv=f.getAttribute('data-saved');
function cur(){return f.querySelector('input[name=ssid]:checked')}
function upd(focus){var r=cur();if(!r){p.hidden=true;o.hidden=true;return}var other=r.value=='',lock=r.getAttribute('data-lock')=='1',kept=!other&&sv&&r.value==sv;
o.hidden=!other;p.hidden=!lock;pw.required=lock&&!kept;pw.placeholder=kept?'saved (leave blank to keep)':'';
document.getElementById('pwn').textContent=other?'your network':r.value;if(focus){(other?f.ssid_o:pw).focus()}}
f.addEventListener('change',function(e){if(e.target.name=='ssid')upd(true)});
document.getElementById('show').onchange=function(){pw.type=this.checked?'text':'password'};upd(false)})()</script>)HTML";
// ---- end network list ----

static void handleSetupPage(const String &msg, bool isErr) {
  String b;
  if (!msg.length() && cfg.ssid.length() && WiFi.status() != WL_CONNECTED && wifiJoinFails) {
    b += "<p class='msg err'>The hub couldn't join <b>"; b += htmlEsc(cfg.ssid); b += "</b>: "; b += wifiFailText(wifiFailReason); b += "</p>";
  }
  if (msg.length()) { b += "<p class='msg"; b += isErr ? " err" : ""; b += "'>"; b += msg; b += "</p>"; }
  b += "<form method=post action=/setup id=wf data-saved=\""; if (cfg.pass.length()) b += htmlEsc(cfg.ssid); b += "\">";
  b += "<label>Your Wi-Fi network</label><div class=nets>";
  {
    const char *names[20];
    for (int i = 0; i < scanN; i++) names[i] = scanSsid[i].c_str();
    static char rows[20 * 420 + 200];                // one row is at most about 400 bytes (32-character name, escaped twice)
    netListHtml(rows, sizeof rows, names, scanRssi, scanLock, scanN, cfg.ssid.c_str());
    b += rows;
  }
  b += "</div>";
  bool listed = false;
  for (int i = 0; i < scanN; i++) if (scanSsid[i] == cfg.ssid) listed = true;
  b += "<div id=oth><input name=ssid_o maxlength=32 placeholder=\"Network name\" value=\""; if (!listed) b += htmlEsc(cfg.ssid); b += "\"></div>";
  b += "<div class=note>2.4 GHz networks only. Not in the list? Move the hub closer to the router, then Search again below.</div>";
  b += FPSTR(NETPICK_HTML);
  String idUp = hubId; idUp.toUpperCase();
  if (ident.ok) {
    b += "<p class=note>This hub is <b>"; b += htmlEsc(idUp); b += "</b>. It connects to the groundwell app by itself once it is on your Wi-Fi.</p>";
  }
  b += "<details><summary>More settings</summary>";
  if (!ident.ok) {
    b += "<label>Cloud upload URL</label><input name=url value=\""; b += htmlEsc(cfg.url.length() || cfg.ssid.length() ? cfg.url : String(DEFAULT_CLOUD_URL)); b += "\">";
    b += "<div class=note>Leave empty to turn cloud upload off.</div>";
    b += "<label>Ingest key</label><input name=key type=password placeholder=\""; b += cfg.key.length() ? "saved (leave blank to keep)" : "the INGEST_KEY you gave Cloudflare"; b += "\">";
    b += "<label>Hub name in the cloud</label><input name=hubid maxlength=32 pattern=\"[A-Za-z0-9_.\\-]{1,32}\" value=\""; b += htmlEsc(hubId); b += "\">";
    b += "<div class=note>Each hub needs its own. Changing it starts a new hub in the cloud (the old name keeps its history).</div>";
  }
  b += "<label>Update password (optional)</label><input name=otapw type=password minlength=8 placeholder=\""; b += cfg.otapw.length() ? "saved (leave blank to keep)" : "8+ characters"; b += "\">";
  b += "<div class=note>Protects this page and updates from your own computer, user name admin. Updates from the app work without it.</div>";
  uint8_t m = cfgPrefs.getUChar("hubsens", HUB_SENSORS_DEFAULT);
  auto chk = [&](const char *name, uint8_t bit, const char *text) {
    b += "<label class=c><input type=checkbox name="; b += name; b += (m & bit) ? " checked" : ""; b += "> "; b += text; b += "</label>";
  };
#if HUB_BREADBOARD
  b += "<label>Sensors wired to this hub</label>";
  b += "<div class=note>For a hub built on a breadboard. On a groundwell hub board leave these unticked (its pins are wired differently) and use the box below.</div>";
  chk("s_on", LS_ON, "Capacitive probe on D0, powered from D1 (turns the hub's own sensors on)");
  chk("s_dht", LS_DHT, "DHT11 on D6");
  chk("s_ldr", LS_LDR, "Photoresistor from D7 to D2 (1 kOhm from D2 to GND)");
#endif
#if HUB_I2C_SENSORS
#if HUB_BREADBOARD
  chk("s_i2c", LS_I2C, "I2C sensors on D4/D5 (SHT40 or AHT20, LTR390; found automatically)");
#endif
  b += "<label>This hub's own sensors</label>";
  chk("s_air", LS_BOARD, "This hub's own sensors: soil moisture, soil EC and temperature, air, light (found by itself on a groundwell hub board)");
  b += "<label>This hub's air sensor reads warm by (&deg;F)</label><input name=toff_f type=number step=0.1 min=-9 max=36 value=\"";
  b += String(-airTOff * 1.8f, 1);
  b += "\"><div class=note>The hub warms its own air sensor. Put a thermometer next to it for 30 minutes and enter how much warmer the hub reads. Humidity is corrected with it.</div>";
#endif
  b += "<div class=note>The hub reads these like a node, every 60 s, and shows them as one more pot.</div>";
  b += "</details>";
  b += "<button>Connect</button></form>";
  b += "<form method=post action=/setup/rescan><button class=lnk>Search again for networks</button></form>";
  sendPage(isErr ? 400 : 200, b);
}

static void handleSetupGet() { if (setupAuthOk()) handleSetupPage("", false); }

// The page after Save on the hotspot: waits for the Wi-Fi test, then "Finish setup" closes the hotspot and, once the
// phone is back on the internet (an icon from the app loads), opens the app with the sticker's code.
static const char SETUP_JS[] PROGMEM = R"JS(<script>
var A=")JS" APP_URL R"JS(",W=document.getElementById('w'),S=W.getAttribute('data-s');
function e(t){var d=document.createElement('div');d.textContent=t;return d.innerHTML}
function poll(){fetch('/setup/status',{cache:'no-store'}).then(function(r){return r.json()}).then(function(j){
if(j.st=='ok')ok();else if(j.st=='fail')bad(j);else setTimeout(poll,1500)}).catch(function(){setTimeout(poll,2000)})}
function ok(){W.innerHTML="<p class=msg>Connected to <b>"+e(S)+"</b>.</p><button id=f>Finish setup</button><p class=note>The hub closes this hotspot and your phone goes back to your own Wi-Fi.</p>";document.getElementById('f').onclick=fin}
function bad(j){W.innerHTML="<p class='msg err'>Couldn't join <b>"+e(S)+"</b>: "+e(j.msg)+"</p><p><a href=/setup>Try again</a></p>"}
function fin(){document.getElementById('f').disabled=true;fetch('/setup/finish',{method:'POST'}).then(function(r){return r.json()}).then(function(j){
W.innerHTML="<p class=msg>Done. Your phone is going back to your own Wi-Fi.</p><p class=note>If this page closes, open "+e(A.replace('https://',''))+": it finds your hub. Or enter the code on the sticker.</p>";
var t=0;(function wait(){t++;var i=new Image();i.onload=function(){location.href=j.next};i.onerror=function(){if(t<60)setTimeout(wait,1500)};i.src=A+'/art/brand/icon-192.png?t='+Date.now()})()})}
poll();
</script>)JS";

static void handleSetupSave() {
  if (!setupAuthOk()) return;
  String ssid = server.arg("ssid"), pass = server.arg("pass"), url = server.arg("url"), key = server.arg("key"), otapw = server.arg("otapw");
  String hid = server.arg("hubid");
  if (!ssid.length()) ssid = server.arg("ssid_o");   // "Other network..." on the list (v0.15.3)
  ssid.trim(); url.trim(); key.trim(); hid.trim();
  if (!ssid.length() || ssid.length() > 32) return handleSetupPage("Enter the Wi-Fi network name (up to 32 characters).", true);
  if (pass.length() && (pass.length() < 8 || pass.length() > 63)) return handleSetupPage("Wi-Fi passwords are 8 to 63 characters.", true);
  if (url.length() && !url.startsWith("https://")) return handleSetupPage("The cloud URL must start with https://", true);
  if (otapw.length() && otapw.length() < 8) return handleSetupPage("The update password needs at least 8 characters.", true);
  bool hidOk = hid.length() > 0 && hid.length() <= 32;
  for (size_t k = 0; k < hid.length(); k++) { char c = hid[k]; if (!isalnum((unsigned char)c) && c != '_' && c != '.' && c != '-') hidOk = false; }
  if (!ident.ok && server.hasArg("hubid") && !hidOk) return handleSetupPage("The hub name is 1 to 32 letters, digits, dots, dashes or underscores.", true);
  bool restartFor = false;                           // settings only read at start
  cfgPrefs.putString("ssid", ssid);
  if (pass.length() || ssid != cfg.ssid) { cfgPrefs.putString("pass", pass); cfg.pass = pass; }   // a new network with a blank password = open network
  cfg.ssid = ssid;
  if (!ident.ok) {                                   // a provisioned hub's cloud settings are fixed (see Ident)
    if (server.hasArg("url") && url != cfg.url) { cfgPrefs.putString("url", url); restartFor = true; }
    if (key.length()) { cfgPrefs.putString("key", key); restartFor = true; }
    if (server.hasArg("hubid") && hid != hubId) { cfgPrefs.putString("hubid", hid); restartFor = true; }
  }
  if (otapw.length()) cfgPrefs.putString("otapw", otapw);
  uint8_t sens = 0;
  if (server.hasArg("s_air")) sens = LS_ON | LS_I2C | LS_BOARD;   // the hub board's own sensors
  if (server.hasArg("toff_f")) {
    float c = -server.arg("toff_f").toFloat() / 1.8f;
    if (c >= -20.0f && c <= 5.0f && fabsf(c - airTOff) > 0.01f) { airTOff = c; lsPrefs.putFloat("toff", c); }
  }
  else if (server.hasArg("s_on")) {
    sens = LS_ON | (server.hasArg("s_dht") ? LS_DHT : 0) | (server.hasArg("s_ldr") ? LS_LDR : 0) | (server.hasArg("s_i2c") ? LS_I2C : 0);
  }
  if (sens != cfgPrefs.getUChar("hubsens", HUB_SENSORS_DEFAULT)) restartFor = true;
  cfgPrefs.putUChar("hubsens", sens);
  if (fromHotspot()) {                               // v0.15.1: try the network now, with the hotspot up, and show the result
    evr(M_OPS, S_CMD, "SETUP_SAVED", "Settings saved on /setup: trying %s", ssid.c_str());
    setupNeedRestart = restartFor;
    setupSt = SETUP_TESTING;
    setupStAt = 0;
    setupBeginAt = (millis() + 800) | 1;             // after this page is on its way: moving the hotspot drops the phone
    String b = "<div id=w data-s=\""; b += htmlEsc(ssid); b += "\"><p class=msg>Connecting to <b>"; b += htmlEsc(ssid);
    b += "</b>. This takes up to 30 seconds. Your phone may drop off this hotspot for a moment; it comes back by itself.</p></div>";
    b += FPSTR(SETUP_JS);
    sendPage(200, b);
    return;
  }
  evr(M_OPS, S_CMD, "SETUP_SAVED", "Settings saved on /setup: restarting to join %s", ssid.c_str());
  if (ident.ok) {
    sendPage(200, "<p class=msg>Saved. The hub is restarting and will join <b>" + htmlEsc(ssid) + "</b>. This hotspot closes now.</p>"
                  "<p><b>Next</b></p><ol><li>Put your phone back on your own Wi-Fi.</li>"
                  "<li>Scan the QR code on the hub's sticker, or open <a href=" APP_URL ">" APP_URL "</a> and enter the code on the sticker.</li>"
                  "<li>Power up each sensor next to the hub. It links to this hub by itself within a few minutes.</li></ol>"
                  "<p class=note>If the hub can't join that network, its hotspot comes back within 3 minutes. Join it again and the page says what went wrong.</p>");
  } else {
    sendPage(200, "<p class=msg>Saved. The hub is restarting and will join <b>" + htmlEsc(ssid) +
                  "</b>. On that network the dashboard is at <a href=http://" + hostNm + ".local/>http://" + hostNm + ".local/</a>.</p>"
                  "<p class=note>If the hub can't join that network, its hotspot comes back within 3 minutes. Join it again and the page says what went wrong.</p>");
  }
  delay(1500);
  ESP.restart();
}

// "Search again": the hub closes its hotspot, scans with the radio to itself, and opens it again (about 5 s). The phone
// rejoins by itself (it knows the network), and the page reloads with the new list.
static uint32_t rescanAt = 0;
static void handleSetupRescan() {
  if (!fromHotspot() && !setupAuthOk()) return;
  rescanAt = (millis() + 800) | 1;
  sendPage(200, "<p class=msg>Searching for Wi-Fi networks. This hotspot goes away for a few seconds and your phone joins it again by itself.</p>"
                "<p class=note>If this page doesn't come back, reopen <a href=/setup>http://192.168.4.1/setup</a>.</p>"
                "<script>setTimeout(function(){location.href='/setup'},9000)</script>");
}

static void handleSetupStatus() {
  if (!fromHotspot() && !setupAuthOk()) return;
  String j = "{\"st\":\"";
  j += setupSt == SETUP_TESTING ? "testing" : setupSt == SETUP_OK ? "ok" : setupSt == SETUP_FAIL ? "fail" : "idle";
  j += "\",\"ssid\":\""; for (size_t k = 0; k < cfg.ssid.length(); k++) { char c = cfg.ssid[k]; if (c != '"' && c != '\\' && (uint8_t)c >= 32) j += c; }
  j += "\",\"ip\":\""; j += WiFi.isConnected() ? WiFi.localIP().toString() : String();
  j += "\",\"msg\":\""; j += setupSt == SETUP_FAIL ? (wifiJoinFails ? wifiFailText(wifiFailReason) : "the network didn't answer. Check the name, and that the hub is in range of the router.") : "";
  j += "\"}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

static void handleSetupFinish() {
  if (!fromHotspot() && !setupAuthOk()) return;
  if (setupSt != SETUP_OK) { server.send(409, "application/json", "{\"ok\":false}"); return; }
  String next;
  if (ident.ok) next = ident.claim.length() == 10 ? String(APP_URL "/claim?c=") + ident.claim : String(APP_URL "/");
  else next = "http://" + WiFi.localIP().toString() + "/";
  setupFinishAt = (millis() + 2500) | 1;             // after this answer is out
  evr(M_OPS, S_CMD, "SETUP_FINISHED", "Setup finished from the hotspot%s", setupNeedRestart ? ": restarting for the new settings" : ": hotspot closing");
  server.send(200, "application/json", "{\"ok\":true,\"next\":\"" + next + "\"}");
}

static bool updateAuthOk() {
  if (server.authenticate("admin", cfg.otapw.c_str())) return true;
  server.requestAuthentication(BASIC_AUTH, "groundwell hub", "Update password needed (user admin)");
  return false;
}

static void handleUpdatePage() {
  if (!cfg.otapw.length()) { sendPage(200, "<p class=msg>Choose an update password on the <a href=/setup>settings page</a> first.</p>"); return; }
  if (!updateAuthOk()) return;
  const esp_partition_t *run = esp_ota_get_running_partition(), *next = esp_ota_get_next_update_partition(NULL);
  String b = "<table><tr><td>Firmware</td><td><b>"; b += FW_VERSION; b += "</b>"; b += trialActive ? " (on trial)" : ""; b += "</td></tr>";
  b += "<tr><td>Slot</td><td>"; b += run ? run->label : "?"; b += ", "; b += ESP.getSketchSize() / 1024; b += " of "; b += run ? run->size / 1024 : 0; b += " KB</td></tr></table>";
  String note = otaPrefs.getString("note", "");
  if (note.length()) { b += "<p class=msg>"; b += htmlEsc(note); b += "</p>"; }
  if (!next) {
    b += "<p class='msg err'>This hub has a single app slot. Flash it over USB once with this firmware's partition table.</p>";
  } else {
    b += "<label>New firmware: GroundwellHub.ino.bin</label><input type=file id=f accept=.bin>";
    b += "<button onclick=go()>Upload and restart</button><p id=s class=note></p>";
    b += "<script>function go(){const f=document.getElementById('f').files[0],s=document.getElementById('s');if(!f)return;"
         "const x=new XMLHttpRequest();x.open('POST','/update');"
         "x.upload.onprogress=e=>{if(e.lengthComputable)s.textContent='Uploading '+Math.round(e.loaded*100/e.total)+'%'};"
         "x.onload=()=>{s.textContent=x.responseText;if(x.status==200)setTimeout(()=>location.href='/update',25000)};"
         "x.onerror=()=>{s.textContent='Upload failed: the connection dropped. Nothing was changed.'};"
         "const d=new FormData();d.append('firmware',f);x.send(d)}</script>";
    b += "<p class=note>The new firmware runs on trial. If it crashes 3 times before it proves itself, the hub goes back to this one.</p>";
  }
  b += "<h1>Nodes</h1><p class=note>";
  if (nfw.ok) {                                   // v0.13.7: hub and node numbers move separately; say so
    b += "Node firmware <b>"; b += nfw.ver; if (nfws[1].ok) { b += ", "; b += nfws[1].ver; } b += "</b> ("; b += nfw.from;
    b += "): the hub updates its nodes to it over Bluetooth. Hub and node firmware are numbered separately: a hub-only release leaves the nodes as they are.";
  } else b += "No node firmware yet, so the hub checks its nodes but doesn't update them. Install a release from the cloud dashboard, or upload node-fw.bin below.";
  b += "</p>";
  if (next) {                                     // v0.14.0: a signed node bundle, from a GitHub release
    b += "<label>Node firmware: node-fw.bin (EVT1) or node-fw-dvt1.bin</label><input type=file id=nf accept=.bin>";
    b += "<button onclick=goN()>Upload</button><p id=ns class=note></p>";
    b += "<script>function goN(){const f=document.getElementById('nf').files[0],s=document.getElementById('ns');if(!f)return;"
         "const x=new XMLHttpRequest();x.open('POST','/update/node');"
         "x.upload.onprogress=e=>{if(e.lengthComputable)s.textContent='Uploading '+Math.round(e.loaded*100/e.total)+'%'};"
         "x.onload=()=>{s.textContent=x.responseText};x.onerror=()=>{s.textContent='Upload failed: the connection dropped.'};"
         "const d=new FormData();d.append('nodefw',f);x.send(d)}</script>";
  }
  b += "<table>";
  xSemaphoreTake(lock, portMAX_DELAY);
  int shown = 0;
  for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used) {
    shown++;
    b += "<tr><td>"; b += nodes[i].mac + 9; b += "</td><td>"; b += nodes[i].fw[0] ? nodes[i].fw : "?"; b += "</td><td>";
    if (nodes[i].local) b += "the hub's own sensors: part of the hub firmware";
    else b += htmlEsc(nodes[i].st[0] ? String(nodes[i].st) : String("not checked yet"));
    if (nodes[i].updating) { b += " ("; b += nodes[i].pct; b += "%)"; }
    b += "</td></tr>";
  }
  xSemaphoreGive(lock);
  if (!shown) b += "<tr><td>No nodes heard yet.</td></tr>";
  b += "</table>";
  sendPage(200, b);
}

static bool upAuthed = false;
static bool upOwnsOta = false;                   // this upload set otaBusy, so it clears it (not a cloud download's)
static String upErr;
static GwImgCheck upChk;                            // decides from the file's first 36 bytes, however they arrive
#ifdef CONFIG_IDF_FIRMWARE_CHIP_ID
static const uint16_t HUB_CHIP_ID = CONFIG_IDF_FIRMWARE_CHIP_ID;
#else
static const uint16_t HUB_CHIP_ID = GW_IMG_ANY_CHIP;
#endif
static const char *NOT_HUB_FILE = "That isn't a hub firmware file. Pick GroundwellHub.ino.bin (not the merged file, not a node file).";

static void handleUpdateUpload() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    upErr = "";
    gwImgReset(upChk);
    upAuthed = cfg.otapw.length() && server.authenticate("admin", cfg.otapw.c_str());
    if (!upAuthed) { upErr = "Update password needed."; return; }
    const esp_partition_t *run = esp_ota_get_running_partition();
    if (!esp_ota_get_next_update_partition(NULL)) { upErr = "This hub has a single app slot: flash it over USB once."; return; }
    if (run && ESP.getSketchSize() > run->size) { upErr = "The running firmware is bigger than its slot: flash over USB."; return; }
    if (jobBusy) { upErr = "The hub is updating a node right now. Try again in a few minutes."; return; }
    if (otaBusy) { upErr = "The hub is installing an update right now. Try again in a few minutes."; return; }
    nfwDropAll();                                   // the upload writes the spare slot, where the node firmware is kept
    otaBusy = upOwnsOta = true;
    evr(M_OPS, S_CMD, "HUB_UPD_START", "Web update started: receiving %s", up.filename.c_str());
    scan->stop();                                   // give Wi-Fi the radio while the file comes in
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) upErr = String("Couldn't start: ") + Update.errorString();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    esp_task_wdt_reset();
    if (!upAuthed || upErr.length()) return;
    // Not "Update.progress() == 0": progress only moves once Update has a full 4 KB sector, and the web server
    // hands the file over in 1436-byte pieces (v0.11.0 checked the second piece and refused every upload).
    if (gwImgFeed(upChk, up.buf, up.currentSize, HUB_CHIP_ID) == GW_IMG_BAD) { upErr = NOT_HUB_FILE; Update.abort(); return; }
    if (Update.write(up.buf, up.currentSize) != up.currentSize) { upErr = String("Write failed: ") + Update.errorString(); Update.abort(); }
  } else if (up.status == UPLOAD_FILE_END) {
    if (upAuthed && !upErr.length() && !gwImgAccepted(upChk)) { upErr = NOT_HUB_FILE; Update.abort(); }   // shorter than a header
    if (upAuthed && !upErr.length() && !Update.end(true)) upErr = String("The file didn't check out: ") + Update.errorString();
  } else if (up.status == UPLOAD_FILE_ABORTED) {      // the browser went away: the done handler won't run
    if (Update.isRunning()) Update.abort();
    upErr = "Upload interrupted. Nothing was changed.";
    if (upOwnsOta) { upOwnsOta = false; otaBusy = false; scanOn(); }
    nfwLoadAll();         // whatever is still intact in the spare slot
    evr(M_OPS, S_WARN_LO, "HUB_UPD_ABORTED", "Web update interrupted: nothing changed");
  }
}

static void handleUpdateDone() {
  if (!upAuthed) { server.requestAuthentication(BASIC_AUTH, "groundwell hub", "Update password needed (user admin)"); return; }
  if (upErr.length() || !Update.isFinished()) {
    if (!upErr.length()) upErr = "The upload was incomplete. Nothing was changed.";
    if (Update.isRunning()) Update.abort();
    if (upOwnsOta) { upOwnsOta = false; otaBusy = false; scanOn(); }
    server.send(400, "text/plain", upErr + " The hub keeps running " + FW_VERSION + ".");
    evr(M_OPS, S_WARN_HI, "HUB_UPD_FAILED", "Web update failed: %s", upErr.c_str());
    nfwLoadAll();
    return;
  }
  trialStart();
  server.send(200, "text/plain", "Done. The hub is restarting into the new firmware; this page reloads in about 25 s.");
  evr(M_OPS, S_ACT_HI, "HUB_UPD_WRITTEN", "Web update written: restarting into the new firmware");
  delay(800);
  ESP.restart();
}

// A node bundle uploaded on /update (v0.14.0): kept only if the release key signed it.
static NfwWriter upNode;
static void handleNodeFwUpload() {
  HTTPUpload &up = server.upload();
  if (up.status == UPLOAD_FILE_START) {
    upErr = "";
    upAuthed = cfg.otapw.length() && server.authenticate("admin", cfg.otapw.c_str());
    if (!upAuthed) { upErr = "Update password needed."; return; }
    if (jobBusy) { upErr = "The hub is updating a node right now. Try again in a few minutes."; return; }
    if (otaBusy) { upErr = "The hub is installing an update right now. Try again in a few minutes."; return; }
    if (!upNode.begin()) { upErr = upNode.err; return; }
    otaBusy = upOwnsOta = true;
    scan->stop();
  } else if (up.status == UPLOAD_FILE_WRITE) {
    esp_task_wdt_reset();
    if (upAuthed && !upErr.length() && !upNode.feed(up.buf, up.currentSize)) upErr = upNode.err;
  } else if (up.status == UPLOAD_FILE_END) {
    if (upAuthed && !upErr.length() && !(upNode.complete() && upNode.signedOk() && upNode.keep())) upErr = upNode.err;
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    upErr = "Upload interrupted.";
  }
}

static void handleNodeFwDone() {
  if (!upAuthed) { server.requestAuthentication(BASIC_AUTH, "groundwell hub", "Update password needed (user admin)"); return; }
  if (upOwnsOta) { upOwnsOta = false; otaBusy = false; scanOn(); }
  if (upErr.length()) {
    nfwLoadAll();
    server.send(400, "text/plain", "Not kept: " + upErr + ".");
    evr(M_OPS, S_WARN_HI, "NODE_FW_REFUSED", "Node firmware upload on /update not kept: %s", upErr.c_str());
    return;
  }
  nodesDueNow();
  server.send(200, "text/plain", String("Node firmware ") + upNode.h.ver + " kept: the release key's signature checks out. Each node updates at its next check.");
  evr(M_OPS, S_CMD, "NODE_FW_UPLOADED", "Node firmware %s uploaded on /update, signature checked: nodes update at their next check", upNode.h.ver);
}

// ---------------- updates from the cloud (v0.14.0) ----------------
// Install on the cloud dashboard sets the release this hub should run. Each upload reply then carries it (fwTag,
// fwHub, fwHubSize, fwHubSha, fwHubSig, fwNode, fwNodeSize), and the hub fetches what is newer than it has from
// the Worker (/api/fw/file), which serves the GitHub release. The connection isn't what's trusted: the release
// key's signature is. A hub image goes into the spare slot and runs on trial; node firmware waits for the trial
// to pass (the spare slot holds the old hub until then), then is kept there and the nodes update from it.
struct CloudFw { uint32_t at; bool set; char tag[40], hub[16], hubSha[65], hubSig[161], node[2][16]; uint32_t hubSize, nodeSize[2]; };   // node: by board, as in nfws
static CloudFw cfw;
static char cfwSt[72] = "no release asked for", cfwErr[96] = "", cfwFailTag[40] = "";
static uint8_t cfwFails = 0;
static uint32_t cfwRetryAt = 0;

static bool replyStr(const String &r, const char *key, char *out, size_t n) {
  String k = String("\"") + key + "\":\"";
  int a = r.indexOf(k);
  if (a < 0) return false;
  a += k.length();
  int b = r.indexOf('"', a);
  if (b < 0 || (size_t)(b - a) >= n) return false;
  strlcpy(out, r.c_str() + a, b - a + 1);
  return true;
}
static uint32_t replyNum(const String &r, const char *key) {
  String k = String("\"") + key + "\":";
  int a = r.indexOf(k);
  return a < 0 ? 0 : (uint32_t)strtoul(r.c_str() + a + k.length(), nullptr, 10);
}
static bool hexOk(const char *h, size_t minLen, size_t maxLen) {
  size_t n = strlen(h);
  if (n < minLen || n > maxLen || n % 2) return false;
  for (size_t k = 0; k < n; k++) if (!isxdigit((unsigned char)h[k])) return false;
  return true;
}

// The release asked for, from an upload reply. No fwTag: nothing asked for (or Install cancelled).
static void cloudFwParse(const String &r) {
  CloudFw c = {};
  bool tagged = replyStr(r, "fwTag", c.tag, sizeof c.tag);
  if (!tagged) { if (cfw.set) strlcpy(cfwSt, "no release asked for", sizeof cfwSt); cfw.set = false; return; }
  for (const char *t = c.tag; *t; t++) if (!isalnum((unsigned char)*t) && *t != '.' && *t != '-') { cfw.set = false; return; }
  if (replyStr(r, "fwHub", c.hub, sizeof c.hub) && fwVerOk(c.hub)) {
    c.hubSize = replyNum(r, "fwHubSize");
    if (!replyStr(r, "fwHubSha", c.hubSha, sizeof c.hubSha) || !hexOk(c.hubSha, 64, 64) ||
        !replyStr(r, "fwHubSig", c.hubSig, sizeof c.hubSig) || !hexOk(c.hubSig, 16, 160) || c.hubSize < 65536) c.hub[0] = 0;
  } else c.hub[0] = 0;
  for (int k = 0; k < 2; k++) {                      // v0.22.0: a build for each board
    if (replyStr(r, k ? "fwNode2" : "fwNode", c.node[k], sizeof c.node[k]) && fwVerOk(c.node[k]) && dfuBoardSlot(c.node[k]) == k)
      c.nodeSize[k] = replyNum(r, k ? "fwNode2Size" : "fwNodeSize");
    if (c.nodeSize[k] < NFW_HDR_LEN + 1024 || c.nodeSize[k] > NFW_HDR_LEN + 801u * 1024) c.node[k][0] = 0;
  }
  c.set = true;
  c.at = replyNum(r, "fwAt");                        // v0.21.0: when it was asked for. Asked again: start afresh, now
  if (cfw.set && c.at != cfw.at) { cfwFails = 0; cfwRetryAt = 0; cfwFailTag[0] = 0; }
  cfw = c;
}

// ---- cloud fetch (host-tested: tools/fetch_test.cpp) ----
// One release file from the Worker into sink (FwSink: fw_sign.h). False, with err set, on any problem.
// v0.21.0: a connection that fails or goes quiet is opened again and the file goes on where it stopped ("from"; a cloud
// that doesn't know it sends the whole file, and the part we have is skipped). It gives up after FETCH_TRIES in a row
// that brought nothing, or FETCH_MAX_MS in all: the hub hears no nodes meanwhile. GW-0001 lost half a file this way.
static const int FETCH_TRIES = 5;
static const uint32_t FETCH_MAX_MS = 8UL * 60 * 1000, FETCH_QUIET_MS = 20000;
static bool cloudFetch(const char *f, uint32_t size, FwSink sink, void *ctx, char *err, size_t en) {
  int at = cfg.url.indexOf("/api/ingest");
  if (at < 0) { snprintf(err, en, "the cloud URL doesn't end in /api/ingest"); return false; }
  String url = cfg.url.substring(0, at) + "/api/fw/file?tag=" + cfw.tag + "&f=" + f;
  CpuBoost fast;                                   // v0.15.6: full clock for the download and its checks
  static uint8_t buf[2048];
  uint32_t got = 0, began = millis();
  for (int dry = 0;;) {                            // dry: connections in a row that brought nothing
    uint32_t had = got;
    {
      esp_task_wdt_reset();
      WiFiClientSecure tls;
      tlsTrust(tls);                               // checked like uploads: this request carries the hub's secret too
      tls.setHandshakeTimeout(15);
      HTTPClient http;
      http.setTimeout(15000);
      http.setConnectTimeout(10000);
      http.setReuse(false);
      if (!http.begin(tls, got ? url + "&from=" + String((unsigned long)got) : url)) { snprintf(err, en, "couldn't start the download"); return false; }
      http.addHeader("Authorization", authToken());
      int code = http.GET();
      if (code > 0 && code != 200) { snprintf(err, en, "the cloud answered HTTP %d", code); http.end(); if (code < 500) return false; }
      else if (code < 0) { snprintf(err, en, "download failed: %s", HTTPClient::errorToString(code).c_str()); http.end(); }
      else {
        uint32_t len = http.getSize(), skip = 0;
        if (len == size) skip = got;
        else if (len != size - got) { snprintf(err, en, "the cloud sent %ld bytes; the release says %lu", (long)len, (unsigned long)size); http.end(); return false; }
        auto *s = http.getStreamPtr();
        uint32_t last = millis(), served = millis();
        while (got < size) {
          if (millis() - served > 250) { served = millis(); server.handleClient(); }   // /diag stays live: watch it download
          size_t av = s->available();
          if (!av) {
            if (!http.connected() || millis() - last > FETCH_QUIET_MS) break;
            esp_task_wdt_reset();
            delay(2);
            continue;
          }
          int r = s->read(buf, av < sizeof buf ? av : sizeof buf);
          if (r <= 0) continue;
          last = millis();
          esp_task_wdt_reset();
          uint32_t old = skip < (uint32_t)r ? skip : (uint32_t)r;   // bytes we have already
          skip -= old;
          if ((uint32_t)r == old) continue;
          if ((uint32_t)r - old > size - got) { snprintf(err, en, "the cloud sent more than %lu bytes", (unsigned long)size); http.end(); return false; }
          if (!sink(buf + old, r - old, ctx)) { http.end(); return false; }
          got += r - old;
          opProgress(got, size);
        }
        http.end();
        if (got == size) { err[0] = 0; return true; }
        snprintf(err, en, "the download stopped at %lu of %lu bytes", (unsigned long)got, (unsigned long)size);
      }
    }
    dry = got > had ? 0 : dry + 1;
    if (dry >= FETCH_TRIES || millis() - began > FETCH_MAX_MS) return false;
    evr(M_UPDATE, S_ACT_LO, "FETCH_AGAIN", "%s: connecting again", err);
    for (uint32_t t = millis(), w = 3000UL * (dry + 1); millis() - t < w;) { server.handleClient(); esp_task_wdt_reset(); delay(5); }
  }
}
// ---- end cloud fetch ----

struct HubSink { FwSha sha; char *err; size_t en; };
static bool hubSink(const uint8_t *d, size_t n, void *ctx) {
  HubSink &h = *(HubSink *)ctx;
  if (gwImgFeed(upChk, d, n, HUB_CHIP_ID) == GW_IMG_BAD) { snprintf(h.err, h.en, "not a hub firmware for this board"); return false; }
  if (Update.write((uint8_t *)d, n) != n) { snprintf(h.err, h.en, "writing it failed: %s", Update.errorString()); return false; }
  h.sha.add(d, n);
  return true;
}
static bool nodeSink(const uint8_t *d, size_t n, void *ctx) {
  NfwWriter &w = *(NfwWriter *)ctx;
  return w.feed(d, n);
}

static void cloudFwFailed() {                      // after the running step failed: retry in 5, then 30 min, 3 tries per release
  if (strcmp(cfwFailTag, cfw.tag)) { strlcpy(cfwFailTag, cfw.tag, sizeof cfwFailTag); cfwFails = 0; }
  cfwFails++;
  int mins = cfwFails == 1 ? 5 : 30;
  cfwRetryAt = (millis() + mins * 60UL * 1000) | 1;
  if (cfwFails >= 3) {
    snprintf(cfwSt, sizeof cfwSt, "failed 3 times; gave up on %s", cfw.tag);
    opEnd(false, S_WARN_HI, "%s (gave up on this release after 3 tries)", cfwErr);
  } else {
    snprintf(cfwSt, sizeof cfwSt, "failed on %s; trying again in %d min", cfw.tag, mins);
    opEnd(false, S_WARN_HI, "%s (trying again in %d min)", cfwErr, mins);
  }
  if (otaBusy) { otaBusy = false; scanOn(); }
}

static void cloudHubUpdate() {
  char what[40];
  snprintf(what, sizeof what, "Hub update to %s", cfw.hub);
  opBegin("hub", what, false, true);
  snprintf(cfwSt, sizeof cfwSt, "downloading hub %s", cfw.hub);
  cfwErr[0] = 0;
  opStep("Download it from the cloud");
  uint8_t want[32], sig[80], got[32];
  size_t wn = 0, sn = 0;
  fwUnhex(cfw.hubSha, want, sizeof want, wn);
  fwUnhex(cfw.hubSig, sig, sizeof sig, sn);
  nfwDropAll();                                    // the spare slot is about to be written
  otaBusy = true;
  scan->stop();
  gwImgReset(upChk);
  HubSink hs;
  hs.err = cfwErr; hs.en = sizeof cfwErr;
  hs.sha.begin();
  uint32_t t0 = millis();
  bool ok = Update.begin(cfw.hubSize, U_FLASH);
  if (!ok) snprintf(cfwErr, sizeof cfwErr, "couldn't start: %s", Update.errorString());
  ok = ok && cloudFetch("hub", cfw.hubSize, hubSink, &hs, cfwErr, sizeof cfwErr);
  bool hashed = hs.sha.end(got);
  if (ok && (!hashed || memcmp(got, want, 32))) { ok = false; strlcpy(cfwErr, "what arrived doesn't match the release's hash", sizeof cfwErr); }
  if (!ok) { Update.abort(); opFail(S_WARN_HI, "%s", cfwErr); cloudFwFailed(); nfwLoadAll(); return; }
  opDone("%lu bytes in %.1f s; hash matches the release", (unsigned long)cfw.hubSize, (millis() - t0) / 1000.0f);
  opStep("Check its signature");
  char msg[160];
  fwHubMsg(msg, sizeof msg, cfw.hub, cfw.hubSize, got);
  if (!fwSigOk(FW_PUBKEY, FW_PUBKEY_LEN, msg, sig, sn)) {
    strlcpy(cfwErr, GW_FW_KEY ? "not signed by the GROUNDWELL release key" : "this hub was built without the release key", sizeof cfwErr);
    Update.abort(); opFail(S_WARN_HI, "%s", cfwErr); cloudFwFailed(); return;
  }
  opDone("signed by release key %s", FW_KEY_ID);
  opStep("Install it in the spare slot");
  if (!gwImgAccepted(upChk) || !Update.end(true)) {
    snprintf(cfwErr, sizeof cfwErr, "the image didn't check out: %s", Update.errorString());
    Update.abort(); opFail(S_WARN_HI, "%s", cfwErr); cloudFwFailed(); return;
  }
  opDone("the image checks out");
  opStep("Restart into it");
  trialStart();
  otaPrefs.putString("note", String("Firmware ") + cfw.hub + " installed from the cloud (release " + cfw.tag + "), on trial.");
  snprintf(cfwSt, sizeof cfwSt, "hub %s installed; restarting onto it", cfw.hub);
  opDone("on trial after the restart: 3 crashes and it goes back to %s", FW_VERSION);
  opEnd(true, S_ACT_HI, "%s from release %s installed; restarting onto it", cfw.hub, cfw.tag);
  delay(500);
  ESP.restart();
}

static void cloudNodeFetch(int k) {
  char what[40];
  snprintf(what, sizeof what, "Node firmware %s from the cloud", cfw.node[k]);
  opBegin("hub", what, false, true);
  snprintf(cfwSt, sizeof cfwSt, "downloading node firmware %s", cfw.node[k]);
  cfwErr[0] = 0;
  opStep("Download it from the cloud");
  static NfwWriter w;
  otaBusy = true;
  scan->stop();
  uint32_t t0 = millis();
  bool ok = w.begin() && cloudFetch(k ? "node2" : "node", cfw.nodeSize[k], nodeSink, &w, cfwErr, sizeof cfwErr) && w.complete();
  if (!ok) {
    if (!cfwErr[0] || w.err[0]) strlcpy(cfwErr, w.err[0] ? w.err : "download failed", sizeof cfwErr);
    opFail(S_WARN_HI, "%s", cfwErr); cloudFwFailed(); nfwLoadAll(); return;
  }
  opDone("%lu bytes in %.1f s; hash matches its header", (unsigned long)cfw.nodeSize[k], (millis() - t0) / 1000.0f);
  opStep("Check its signature");
  if (!w.signedOk()) { strlcpy(cfwErr, w.err, sizeof cfwErr); opFail(S_WARN_HI, "%s", cfwErr); cloudFwFailed(); return; }
  opDone("signed by release key %s", FW_KEY_ID);
  opStep("Keep it for the node updates");
  if (!w.keep()) { strlcpy(cfwErr, w.err, sizeof cfwErr); opFail(S_WARN_HI, "%s", cfwErr); cloudFwFailed(); return; }
  opDone("%s kept in the spare slot (%lu KB)", nfws[k].ver, (unsigned long)(nfws[k].binLen / 1024));
  otaBusy = false;
  scanOn();
  nodesDueNow();
  snprintf(cfwSt, sizeof cfwSt, "node firmware %s ready; nodes update at their next check", nfws[k].ver);
  opEnd(true, S_ACT_HI, "node firmware %s kept; each node updates at its next check", nfws[k].ver);
}

// From loop(): fetch what the release asked for is newer than what this hub has. One thing at a time.
static bool nodeFwDue(int k) {
  if (!cfw.node[k][0] || (nfws[k].ok && dfuVersionCompare(cfw.node[k], nfws[k].ver) <= 0)) return false;
  if (!k) return true;
  for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used && !nodes[i].local && dfuBoardSlot(nodes[i].fw) == k) return true;
  return false;                                    // no DVT1 node here: 180 KB, and a minute off Bluetooth, saved
}
static void cloudFwLoop() {
  if (!cfw.set || otaBusy || jobBusy || WiFi.status() != WL_CONNECTED || millis() < 90000) return;
  if (cfwRetryAt && (int32_t)(millis() - cfwRetryAt) < 0) return;
  if (cfwFails >= 3 && !strcmp(cfwFailTag, cfw.tag)) return;
  bool hubNew = cfw.hub[0] && dfuVersionCompare(cfw.hub, FW_VERSION) > 0;
  int due = nodeFwDue(0) ? 0 : nodeFwDue(1) ? 1 : -1;
  if (!hubNew && due < 0) { snprintf(cfwSt, sizeof cfwSt, "up to date with %s", cfw.tag); return; }
  if (trialActive) { strlcpy(cfwSt, "waiting: this hub's own new firmware is on trial", sizeof cfwSt); return; }
  if (ESP.getFreeHeap() < 50000 || ESP.getMaxAllocHeap() < 20000) { strlcpy(cfwSt, "waiting: too little free memory for a download", sizeof cfwSt); return; }
  if (hubNew) cloudHubUpdate();
  else cloudNodeFetch(due);
}

// What the cloud dashboard shows about updates: in each upload.
static void fwReport(String &b) {
  b += ",\"fw\":{\"hub\":\""; b += FW_VERSION;
  b += "\",\"node\":\""; b += nfw.ok ? nfw.ver : "";
  if (nfws[1].ok) { b += "\",\"node2\":\""; b += nfws[1].ver; }
  b += "\",\"nodeFrom\":\""; b += nfw.from;
  b += "\",\"key\":\""; b += FW_KEY_ID;
  b += "\",\"trial\":"; b += trialActive ? "true" : "false";
  b += ",\"tag\":\""; b += cfw.set ? cfw.tag : "";
  b += "\",\"st\":\""; for (const char *c = cfwSt; *c; c++) if (*c != '"' && *c != '\\') b += *c;
  b += "\",\"err\":\""; for (const char *c = cfwErr; *c; c++) if (*c != '"' && *c != '\\') b += *c;
  b += "\",\"nodes\":\"";                         // "MAC=version;..." for the nodes the hub can update
  bool first = true;
  for (int i = 0; i < MAX_NODES; i++) {
    const Node &n = nodes[i];
    if (!n.used || n.local || !nodeToCloud(n) || !(n.connectable || n.fw[0])) continue;   // most bursts take no connection (node 0.17.0)
    if (!first) b += ';';
    first = false;
    b += n.mac; b += '='; b += n.fw[0] ? n.fw : "?";
  }
  b += "\"}";
}

// ---------------- node checks, linking and updates over Bluetooth (v0.10) ----------------
// One job at a time, in its own task, with the Bluetooth scan paused. A job connects to a node during one
// of its bursts, reads its firmware version, links it (window after its reset) or proves the link key,
// and if the bundled node firmware is newer, hands it to the node's bootloader (node_dfu.h).
static const char *GW_SVC   = "6a1c0001-5f2b-4c1e-9d55-67726f756e64";
static const char *GW_INFO  = "6a1c0002-5f2b-4c1e-9d55-67726f756e64";
static const char *GW_NONCE = "6a1c0003-5f2b-4c1e-9d55-67726f756e64";
static const char *GW_AUTH  = "6a1c0004-5f2b-4c1e-9d55-67726f756e64";
static const char *GW_KEY   = "6a1c0005-5f2b-4c1e-9d55-67726f756e64";
static const char *GW_DIAG  = "6a1c0006-5f2b-4c1e-9d55-67726f756e64";
static const char *GW_SET   = "6a1c0007-5f2b-4c1e-9d55-67726f756e64";   // node 0.15.0+: settings (gw_settings.h)
static const char *DFU_SVC  = "00001530-1212-efde-1523-785feabcd123";
static const char *DFU_CTRL = "00001531-1212-efde-1523-785feabcd123";
static const char *DFU_PKT  = "00001532-1212-efde-1523-785feabcd123";
// CHECK_EVERY_MS and UPDATE_MIN_V are with the settings at the top (v0.16.0: the admin site can change them).
static const uint32_t JOB_MAX_MS     = 8UL * 60 * 1000;
static const uint8_t  ADV_BURST_COPIES = 24;     // a node repeats each reading every 250 ms for 6 s (node sketch: ADV_INTERVAL_MS, ADV_BURST_S)

static BLEClient *nodeClient = nullptr;            // one client for the hub's lifetime (the library keeps a pointer to it)
static QueueHandle_t notifQ;
struct Notif { uint8_t n; uint8_t d[20]; };
static int jobNode = -1;
static bool jobRescue = false;

static void onDfuNotify(BLERemoteCharacteristic *, uint8_t *data, size_t len, bool) {
  Notif m;
  m.n = len > sizeof m.d ? sizeof m.d : len;
  memcpy(m.d, data, m.n);
  xQueueSend(notifQ, &m, 0);
}

struct BleDfuLink : DfuLink {
  BLERemoteCharacteristic *ctrl = nullptr, *pkt = nullptr;
  int node = 0;
  bool writeCtrl(const uint8_t *d, size_t n) override { return ctrl->writeValue((uint8_t *)d, n, true); }
  bool writePkt(const uint8_t *d, size_t n) override {   // without response: retry while the stack's buffers are full
    for (int tries = 0; tries < 400; tries++) {
      if (pkt->writeValue((uint8_t *)d, n, false)) return true;
      if (!nodeClient->isConnected()) return false;
      delay(2);
    }
    return false;
  }
  bool waitNotify(uint8_t *out, size_t &n, uint32_t ms) override {
    Notif m;
    if (xQueueReceive(notifQ, &m, pdMS_TO_TICKS(ms)) != pdTRUE) return false;
    memcpy(out, m.d, m.n); n = m.n;
    return true;
  }
  void drain() override { xQueueReset(notifQ); }
  void progress(uint32_t done, uint32_t total) override { nodes[node].pct = (uint8_t)(done * 100ULL / total); opProgress(done, total); }
  void stage(const char *name) override { opStep(name); }                 // each part of the transfer is a step (v0.13.6)
  void staged(const char *d) override { opDone("%s", d); }
  void stagedWarn(const char *d) override { opWarn("%s", d); }
  const char *mac = nullptr;
  uint8_t type = 0;
  const char *why = nullptr;                     // why restart() failed, for the operator
  bool restart() override;                       // defined after nodeConnect()
};

static void nodeStatus(int i, const char *fmt, ...) {   // the node's status line; the records come from the operation trace
  char b[sizeof nodes[0].st];
  va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  xSemaphoreTake(lock, portMAX_DELAY);
  strlcpy(nodes[i].st, b, sizeof nodes[i].st);
  xSemaphoreGive(lock);
}

static void btStuckRestart() {
  evr(M_HUB, S_FATAL, "BT_STUCK", "Bluetooth can't connect any more: restarting the hub");
  delay(200);
  ESP.restart();
}

static void nodeDisconnect() {
  if (nodeClient->isConnected()) nodeClient->disconnect();
  for (uint32_t t = millis(); nodeClient->isConnected() && millis() - t < 3000;) delay(20);
}

// Is the client free (v0.19.1)? If a connection ends in the instant connect() is finishing, the library misses the end:
// it then says "connected" for good and refuses every new connection. Replace the client; if the radio still holds the
// connection after a polite goodbye, only a restart of the hub clears it.
static bool clientReady() {
  nodeDisconnect();
#if defined(CONFIG_NIMBLE_ENABLED)
  uint16_t h = nodeClient->getConnId();
  if (h != BLE_HS_CONN_HANDLE_NONE) {
    ble_gap_terminate(h, BLE_ERR_REM_USER_CONN_TERM);
    for (uint32_t t = millis(); nodeClient->getConnId() != BLE_HS_CONN_HANDLE_NONE && millis() - t < 6000;) delay(20);
  }
  if (nodeClient->getConnId() == BLE_HS_CONN_HANDLE_NONE) {
    if (!nodeClient->isConnected()) return true;
    delete nodeClient;                             // the radio has no connection, so nothing calls back into it
    nodeClient = BLEDevice::createClient();
    if (nodeClient) { evr(M_BLE, S_WARN_LO, "BT_CLIENT_NEW", "Bluetooth link stuck after a lost connection: replaced"); return true; }
  }
  btStuckRestart();
  return false;
#else
  return !nodeClient->isConnected();
#endif
}

static bool nodeConnect(const char *mac, uint8_t type, bool plusOne, uint32_t ms) {
  char m[18];
  strlcpy(m, mac, sizeof m);
  if (plusOne) {                                   // the bootloader's address when it starts without handover data:
    unsigned last = strtoul(m + 15, nullptr, 16);  // lowest byte + 1, the last pair in "AA:BB:CC:DD:EE:FF"
    snprintf(m + 15, 3, "%02X", (last + 1) & 0xFF);
  }
  BLEAddress a{String(m), type};                   // (byte order differs between Bluetooth stacks; the text doesn't)
#if defined(CONFIG_BLUEDROID_ENABLED)
  esp_ble_gattc_cache_refresh(a.getNative());     // same address, different services once it's the bootloader
#endif
  if (!clientReady() || !nodeClient->connect(a, type, ms)) return false;
  nodeClient->getServices();                       // fresh lookup: the client would otherwise reuse the last list
  return true;
}

// Restart a bootloader stuck mid-update and connect to it again (v0.13.3). The restart command must be a write
// with response: the control point drops writes without one. The bootloader restarts at once, so no reply comes.
// If the node's own firmware is still valid it comes back instead of the bootloader: hand it back to nodeCheck.
bool BleDfuLink::restart() {
  uint8_t r = DFU_OP_RESET;
  if (nodeClient->isConnected() && ctrl) ctrl->writeValue(&r, 1, true);
  nodeDisconnect();
  delay(3000);
  bool up = false;
  for (int a = 0; a < 6 && !up; a++) up = nodeConnect(mac, type, a & 1, 4000);
  if (!up) { why = "no answer after the restart"; return false; }
  if (nodeClient->getService(BLEUUID(GW_SVC))) { nodeDisconnect(); why = "its own firmware answered instead"; return false; }
  BLERemoteService *dfu = nodeClient->getService(BLEUUID(DFU_SVC));
  ctrl = dfu ? dfu->getCharacteristic(BLEUUID(DFU_CTRL)) : nullptr;
  pkt  = dfu ? dfu->getCharacteristic(BLEUUID(DFU_PKT)) : nullptr;
  if (!ctrl || !pkt) { why = "no update service after the restart"; return false; }
  xQueueReset(notifQ);
  ctrl->registerForNotify(onDfuNotify);
  return true;
}

// After a good transfer the XIAO's bootloader can stay in update mode instead of starting the new firmware
// (2026-11-28: the node came up on it only after a press of reset). If the bootloader still answers a few seconds
// later, restart it: a plain restart starts the new firmware (v0.13.4). False if the node's firmware answered
// instead (it started on its own) or nothing answered (the normal checks see it come back).
enum { KICK_NONE, KICK_FW, KICK_BL };              // nothing answered; its firmware answered; restarted its bootloader
static int nodeKickBootloader(const char *mac, uint8_t type) {
  delay(8000);                                    // activation copies the new firmware into place first
  bool up = false;
  for (int a = 0; a < 4 && !up; a++) up = nodeConnect(mac, type, a & 1, 4000);
  if (!up) return KICK_NONE;
  if (nodeClient->getService(BLEUUID(GW_SVC))) { nodeDisconnect(); return KICK_FW; }   // the new firmware is running
  BLERemoteService *dfu = nodeClient->getService(BLEUUID(DFU_SVC));
  BLERemoteCharacteristic *ctrl = dfu ? dfu->getCharacteristic(BLEUUID(DFU_CTRL)) : nullptr;
  if (!ctrl) { nodeDisconnect(); return KICK_NONE; }
  uint8_t r = DFU_OP_RESET;
  ctrl->writeValue(&r, 1, true);                  // with response, or the control point drops it; it restarts at once
  nodeDisconnect();
  return KICK_BL;
}

static uint32_t nodeFailed(int i, const char *why) {
  uint8_t f = ++nodes[i].fails;
  uint32_t mins = f >= 6 ? 360 : 10u << (f - 1);   // 10, 20, 40, 80, 160 min, then 6 h
  nodeStatus(i, "update failed (%s); retry in %lu min", why, (unsigned long)mins);
  opEnd(false, S_WARN_HI, "failed: %s; retry %u in %lu min", why, f + 1, (unsigned long)mins);
  return mins * 60000UL;
}

static char authWhy[48] = "";                     // why the last proof failed (v0.12.2), for the status and log
static bool authRefused = false;                     // ... and that it was the node saying no, not a lost connection (v0.18.0)
static bool nodeAuthWith(BLERemoteService *gw, const uint8_t *key);
static bool nodeAuth(BLERemoteService *gw) { return nodeAuthWith(gw, nodeKey); }
static bool nodeAuthWith(BLERemoteService *gw, const uint8_t *key) {   // prove a key: HMAC over the node's fresh nonce
  BLERemoteCharacteristic *cn = gw->getCharacteristic(BLEUUID(GW_NONCE)), *ca = gw->getCharacteristic(BLEUUID(GW_AUTH));
  authRefused = false;
  if (!cn || !ca) { strlcpy(authWhy, "failed: no link service", sizeof authWhy); return false; }
  String n = cn->readValue();
  const uint8_t *raw = cn->readRawData();
  if (n.length() != 16 || !raw) { strlcpy(authWhy, "failed: couldn't read its nonce", sizeof authWhy); return false; }
  uint8_t tag[32];
  gw_hmac_sha256(key, 16, raw, 16, tag);
  uint32_t t0 = millis();
  bool ok = ca->writeValue(tag, 16, true);
  uint32_t dt = millis() - t0;
  authRefused = !ok && nodeClient->isConnected() && dt <= 20000;
  if (!ok) snprintf(authWhy, sizeof authWhy, !nodeClient->isConnected() ? "lost the connection after %.1f s"
                                            : dt > 20000 ? "got no reply in %.0f s" : "was refused in %.1f s", dt / 1000.0f);
  return ok;
}

// The bootloader is running (just handed over, or stuck after a failed try): send it the firmware.
static uint32_t nodeTransfer(int i, const char *mac, uint8_t type, bool small) {
  const NodeFw &nf = nfwFor(nodes[i].fw);          // v0.22.0: the build for its board
  opStep("Connect to its bootloader");
  bool up = false;
  int a = 0;
  for (; a < 6 && !up; a++) up = nodeConnect(mac, type, !(a & 1), 4000);   // its own address (+1) first (v0.17.0: the same one never answered, 30 s lost)
  if (!up) {
    nodes[i].rescueAt = (millis() + 90000) | 1;
    opFail(S_WARN_HI, "no answer in 6 tries (+1 address, then the same)");
    return nodeFailed(i, "its bootloader didn't answer");
  }
  BLERemoteService *dfu = nodeClient->getService(BLEUUID(DFU_SVC));
  BleDfuLink link;
  link.node = i;
  link.mac = mac;
  link.type = type;
  link.ctrl = dfu ? dfu->getCharacteristic(BLEUUID(DFU_CTRL)) : nullptr;
  link.pkt  = dfu ? dfu->getCharacteristic(BLEUUID(DFU_PKT)) : nullptr;
  if (!link.ctrl || !link.pkt) {
    nodeDisconnect();
    nodes[i].rescueAt = (millis() + 90000) | 1;
    opFail(S_WARN_HI, "connected, but it has no update service");
    return nodeFailed(i, "no update service in its bootloader");
  }
  xQueueReset(notifQ);
  link.ctrl->registerForNotify(onDfuNotify);
  uint16_t mtu = nodeClient->getMTU();
  opDone("connected on try %d (%s address), MTU %u", a, (a - 1) & 1 ? "same" : "next", mtu);
  // 20-byte packets (v0.13.3): the XIAO's bootloader gave no receipt at all for 244-byte packets, and a failed
  // first try costs the node its window. Larger packets stay possible for a bootloader known to take them.
  (void)small;
  uint16_t pkt = 20;
  uint32_t t0 = millis();
  char err[96];
  const char *e = dfuTransfer(link, nf.bin, nf.binLen, nf.dat, nf.datLen, pkt, 8, err, sizeof err);
  if (e) {
    opFail(S_WARN_HI, "%s", link.why ? link.why : e);   // the step that was running when it stopped
    uint8_t r = DFU_OP_RESET;                     // with response (v0.13.3): the control point drops writes without one
    if (nodeClient->isConnected() && link.ctrl) link.ctrl->writeValue(&r, 1, true);   // restarts: old firmware if still valid
    nodeDisconnect();
    nodes[i].smallPkts = true;
    nodes[i].rescueAt = (millis() + 90000) | 1;
    return nodeFailed(i, e);
  }
  nodeDisconnect();
  nodes[i].fails = 0;
  nodes[i].rescueAt = 0;
  nodes[i].updatedAt = millis() | 1;
  unsigned long took = (unsigned long)((millis() - t0) / 1000);
  opStep("Check that the new firmware started");
  int kick = nodeKickBootloader(mac, type);
  if (kick == KICK_FW) opDone("its new firmware answered");
  else if (kick == KICK_BL) opWarn("its bootloader stayed in update mode: restarted it");
  else opDone("no answer yet: normal, it starts between broadcasts");
  if (kick == KICK_BL) nodeStatus(i, "updated to %s in %lu s; restarted its bootloader to start it", nf.ver, took);
  else nodeStatus(i, "updated to %s in %lu s", nf.ver, took);
  opEnd(true, S_ACT_HI, "%s sent and installed in %lu s; its next check confirms it", nf.ver, took);
  opAwait(nf.ver);
  return 45000;                                    // check its new version (and link it) on a later burst
}

// ---------------- node settings over Bluetooth (v0.16.0) ----------------
static void setNote(int i, const char *fmt, ...) {
  char b[sizeof nodeSet[0].note];
  va_list ap; va_start(ap, fmt); vsnprintf(b, sizeof b, fmt, ap); va_end(ap);
  xSemaphoreTake(lock, portMAX_DELAY);
  if (strcmp(nodeSet[i].note, b)) { strlcpy(nodeSet[i].note, b, sizeof nodeSet[i].note); nodeSet[i].dirty = true; }
  xSemaphoreGive(lock);
}
static bool setReadBack(int i, BLERemoteCharacteristic *cs) {   // read the node's settings into nodeSet[i]
  String rb = cs->readValue();
  if (rb.length() < 4 || !rb.startsWith("v=")) return false;
  xSemaphoreTake(lock, portMAX_DELAY);
  NodeSetSt &st = nodeSet[i];
  size_t k = 0;
  for (size_t c = 0; c < rb.length() && k < sizeof st.rb - 1; c++) { char ch = rb[c]; if (ch >= 32 && ch < 127 && ch != '"' && ch != '\\') st.rb[k++] = ch; }
  st.rb[k] = 0;
  st.rbAt = millis() | 1;
  st.dirty = true;
  const char *c = strstr(st.rb, ";c=");             // report_s is setting 1: "c=1:60,..."
  st.repMs = (c && !strncmp(c + 3, "1:", 2)) ? (uint32_t)atol(c + 5) * 1000UL : 0;
  xSemaphoreGive(lock);
  return true;
}
// After the link proof, with the connection still open: read the node's settings; keep a change on trial (this is a
// later connection, so the hub still reaches it); write what the cloud wants if the node doesn't have it yet.
// Returns how soon to come back (0: the routine check is enough).
static uint32_t nodeSettingsStep(int i, BLERemoteService *gw, const char *mac) {
  BLERemoteCharacteristic *cs = gw->getCharacteristic(BLEUUID(GW_SET));
  xSemaphoreTake(lock, portMAX_DELAY);
  NodeWant *w = wantFor(mac);
  NodeWant want = w ? *w : NodeWant{};
  xSemaphoreGive(lock);
  if (!cs) {
    if (want.used) setNote(i, "no settings in its firmware (%s): update it first", nodes[i].fw);
    return 0;
  }
  opStep("Read its settings");
  if (!setReadBack(i, cs)) { opFail(S_WARN_LO, "no readback"); setNote(i, "couldn't read its settings"); return 120000; }
  const char *rb = nodeSet[i].rb;
  long v = rbNum(rb, "v"), t = rbNum(rb, "t"), rv = rbNum(rb, "rv"), ev = rbNum(rb, "ev");
  opDone("v%ld%s", v, t == 1 ? ", on trial" : "");
  if (t == 1) {
    opStep("Keep the settings on trial");
    uint8_t k = GWS_OP_KEEP;
    if (cs->writeValue(&k, 1, true)) { opDone("kept: this connection proves the hub still reaches it"); delay(300); setReadBack(i, cs); t = rbNum(nodeSet[i].rb, "t"); }
    else { opFail(S_WARN_LO, "refused or dropped"); return 30000; }
  }
  if (!want.used || want.ver == v || want.ver == rv || want.ver == ev) {
    if (want.used && want.ver == rv) setNote(i, "v%u rolled back on the node: the hub lost it with those values", want.ver);
    else if (want.used && want.ver == ev) setNote(i, "v%u refused by the node", want.ver);
    else setNote(i, "%s", "");
    return t == 1 ? 30000 : 0;
  }
  GwsList l;
  if (!gwsParse(want.items, l)) { setNote(i, "v%u: the list from the cloud didn't parse", want.ver); return 0; }
  char what[40];
  snprintf(what, sizeof what, "Write settings v%u (%u values)", want.ver, l.n);
  opStep(what);
  uint8_t b[8];
  bool ok = cs->writeValue(b, gwsOpBegin(b, want.ver), true);
  for (int k = 0; ok && k < l.n; k++) {
    if (isnan(l.v[k])) { b[0] = GWS_OP_CLEAR; b[1] = l.id[k]; ok = cs->writeValue(b, 2, true); }
    else ok = cs->writeValue(b, gwsOpSet(b, l.id[k], l.v[k]), true);
  }
  bool staged = ok;
  if (ok) { b[0] = GWS_OP_COMMIT; ok = cs->writeValue(b, 1, true); }
  delay(400);                                       // the node applies and saves from its main loop
  if (nodeClient->isConnected()) setReadBack(i, cs);
  rb = nodeSet[i].rb;
  long nv = rbNum(rb, "v"), nt = rbNum(rb, "t"), nev = rbNum(rb, "ev");
  if (ok && nv == want.ver) {
    opDone(nt == 1 ? "in force, on trial: the next connection keeps it" : "in force");
    setNote(i, "%s", "");
    evr(M_NODE, S_ACT_HI, "SET_NODE", "Node %s: settings v%u in force%s", mac + 9, want.ver, nt == 1 ? " (on trial)" : "");
    return nt == 1 ? 20000 : 0;                     // its next burst: keep it
  }
  if (!staged) { opFail(S_WARN_HI, "a write was refused or dropped"); setNote(i, "v%u: write failed, trying again", want.ver); return 120000; }
  if (nev == want.ver) {
    const char *e = strstr(rb, ";e=");
    char why[48] = "";
    if (e) { e += 3; size_t n = strcspn(e, ";"); if (n >= sizeof why) n = sizeof why - 1; memcpy(why, e, n); why[n] = 0; }
    opFail(S_WARN_HI, "refused: %s", why);
    setNote(i, "v%u refused by the node: %s", want.ver, why);
    evr(M_NODE, S_WARN_HI, "SET_NODE_REFUSED", "Node %s: settings v%u refused: %s", mac + 9, want.ver, why);
    return 0;
  }
  opFail(S_WARN_LO, "not confirmed yet (v%ld)", nv);
  return 30000;
}

// A node went back to signup (v0.20.0): off this hub's list, with its card, saved name and dry/wet points.
static const char *FREE_NODE_MIN = "0.18.0";
static void nodeForget(int i, const char *mac, Hand *h) {
  mineSet(mac, false);
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int k = 0; k < MAX_SENSORS; k++) if (sensors[k].used && sensors[k].node == i) {
    char key[16];
    for (char c : {'n', 'd', 'w', 'D', 'W', 't'}) { keyFor(key, c, sensors[k]); if (prefs.isKey(key)) prefs.remove(key); }
    sensors[k].used = false;
  }
  xSemaphoreGive(lock);
  nodeStatus(i, "reset: not linked");
  handFinish(h, 'x');
}

static uint32_t nodeCheck(int i, const char *mac, uint8_t type, float volt, bool small) {
  opStep("Connect during its broadcast");
  static uint8_t atOnce = 0;                       // refused by this hub's own Bluetooth, not missed: three in a row
  uint32_t t0 = millis();
  if (!nodeConnect(mac, type, false, 5000)) {     // missed its burst: try again shortly, not a failure
    uint32_t took = millis() - t0;
    atOnce = took < 100 ? atOnce + 1 : 0;
    if (atOnce >= 3) btStuckRestart();
    uint8_t m = nodes[i].missed < 255 ? ++nodes[i].missed : 255;
    opFail(op.loud ? S_WARN_LO : S_DIAG, "no connection in %.1f s; trying again in 2 min", took / 1000.0);
    if (m == 5) opEnd(false, S_WARN_LO, "couldn't connect 5 times in a row: is it too far from the hub?");
    else opEnd(false, op.loud ? S_WARN_LO : S_DIAG, "missed its broadcast (%u in a row)", m);
    return 120000;
  }
  nodes[i].missed = atOnce = 0;
  opDone("connected (its signal %d dBm)", (int)nodes[i].rssi);
  opStep("Read its version and state");
  String ver, info;
  bool linked = false, window = false;
  float v = volt;
  BLERemoteService *gw = nodeClient->getService(BLEUUID(GW_SVC));
  if (gw) {
    BLERemoteCharacteristic *ci = gw->getCharacteristic(BLEUUID(GW_INFO));
    if (ci) info = ci->readValue();                // "0.10.0;l=1;w=0;v=3.29"
    int semi = info.indexOf(';');
    ver = semi >= 0 ? info.substring(0, semi) : info;
    linked = info.indexOf(";l=1") >= 0;
    window = info.indexOf(";w=1") >= 0;
    int vi = info.indexOf(";v=");
    if (vi >= 0) v = info.substring(vi + 3).toFloat();
    BLERemoteCharacteristic *cd = gw->getCharacteristic(BLEUUID(GW_DIAG));   // node 0.11+: its own health report
    if (cd) {
      String d = cd->readValue();
      xSemaphoreTake(lock, portMAX_DELAY);
      size_t k = 0;
      for (size_t c = 0; c < d.length() && k < sizeof nodes[i].diag - 1; c++) { char ch = d[c]; if (ch >= 32 && ch < 127 && ch != '"' && ch != '\\') nodes[i].diag[k++] = ch; }
      nodes[i].diag[k] = 0;
      nodes[i].diagAt = millis() | 1;
      xSemaphoreGive(lock);
    }
  } else {                                         // before v0.10: version from Device Information
    BLERemoteService *dis = nodeClient->getService(BLEUUID((uint16_t)0x180A));
    BLERemoteCharacteristic *cs = dis ? dis->getCharacteristic(BLEUUID((uint16_t)0x2A28)) : nullptr;
    if (cs) ver = cs->readValue();
  }
  ver.trim();
  String clean;                                    // keep it to a plain version string (it goes into the page and JSON)
  for (size_t k = 0; k < ver.length() && clean.length() < 15; k++) { char ch = ver[k]; if (isalnum((unsigned char)ch) || ch == '.' || ch == '-') clean += ch; }
  ver = clean;
  const NodeFw &nf = nfwFor(ver.c_str());          // v0.22.0: the build for its board
  xSemaphoreTake(lock, portMAX_DELAY);
  strlcpy(nodes[i].fw, ver.length() ? ver.c_str() : "?", sizeof nodes[i].fw);
  xSemaphoreGive(lock);
  char vb[16] = "not reported";
  if (v > 0.5f) snprintf(vb, sizeof vb, "%.2f V", v);
  opDone("%s, %s%s, battery %s", ver.length() ? ver.c_str() : "version unknown", !gw ? "before 0.10" : linked ? "linked" : "not linked",
         window ? ", in its link window" : "", vb);
  opConfirm(mac, ver.c_str());                     // the check after an update: is the new version running?
  uint32_t setSoon = 0;                            // v0.16.0: settings on trial or just written: come back at its next burst

  if (gw) {
    // Pairing (v0.15.6): only a node that holds no key, in its link window (10 min after a reset), while pairing is
    // open, and close by. A node that holds a key, this hub's or another's, is never written to: before 0.15.6 every
    // hub in range wrote its key into every node that restarted, and the last one kept it.
    bool wrote = false;
    Hand *give = handFor(mac, 'g'), *take = handFor(mac, 't'), *fre = handFor(mac, 'x');
    int8_t sig = nodes[i].rssi;
    bool near = sig >= PAIR_RSSI_MIN;
    if (fre && !linked) {                          // v0.20.0: it holds no key any more (its button did it)
      nodeDisconnect();
      nodeForget(i, mac, fre);
      opEnd(true, S_ACT_HI, "already reset: it holds no key");
      return 3600000;
    }
    if (!linked && window && pairOpen() && near && !give && !(nodes[i].linkedAt && millis() - nodes[i].linkedAt < 15UL * 60 * 1000)) {
      opBecome("Link it to this hub");
      opStep("Write this hub's link key");
      BLERemoteCharacteristic *ck = gw->getCharacteristic(BLEUUID(GW_KEY));
      uint32_t t0 = millis();
      wrote = ck && ck->writeValue(nodeKey, sizeof nodeKey, true);
      uint32_t dt = millis() - t0;
      if (!wrote) {
        bool still = nodeClient->isConnected();
        nodeDisconnect();
        if (!ck) { nodeStatus(i, "linking failed: no key characteristic"); opFail(S_WARN_HI, "it has no key characteristic"); }
        else if (!still) {
          nodeStatus(i, "linking failed: connection dropped during the key write (%.1f s): move it closer", dt / 1000.0f);
          opFail(S_WARN_HI, "the connection dropped after %.1f s: move it closer", dt / 1000.0f);
        } else {
          nodeStatus(i, dt > 20000 ? "linking failed: key write got no reply in %.0f s" : "linking failed: key write refused (%.1f s)", dt / 1000.0f);
          opFail(S_WARN_HI, dt > 20000 ? "no reply in %.0f s" : "refused after %.1f s", dt / 1000.0f);
        }
        opEnd(false, S_WARN_HI, "not linked; trying again in 2 min, while its link window lasts");
        return 120000;
      }
      opDone("accepted in %.1f s", dt / 1000.0f);
    }
    bool proven = false;
    if (linked || wrote) {
      opStep("Prove the link key");
      proven = nodeAuth(gw);
      if (proven) { opDone("its proof checks out: it holds this hub's key"); if (!give) mineSet(mac, true); }
    }
    if (proven && fre) {                           // v0.20.0: back to signup, asked for on the admin site
      opBecome("Factory reset");
      opStep("Tell it to forget this hub");
      if (dfuVersionCompare(ver.c_str(), FREE_NODE_MIN) < 0) {   // an older one would take the zeros for a key
        nodeDisconnect();
        handFinish(fre, 'f');
        opFail(S_WARN_HI, "node %s is too old for this", ver.c_str());
        opEnd(false, S_WARN_HI, "not reset: update the node, or hold its button for 10 s");
        nodeStatus(i, "can't be reset from here: hold its button for 10 s");
        return CHECK_EVERY_MS;
      }
      uint8_t none[16] = {0};
      BLERemoteCharacteristic *ck = gw->getCharacteristic(BLEUUID(GW_KEY));
      bool ok = ck && ck->writeValue(none, sizeof none, true);
      nodeDisconnect();
      if (!ok) { opFail(S_WARN_HI, "refused or the connection dropped"); opEnd(false, S_WARN_HI, "reset failed; trying again in 2 min"); nodeStatus(i, "factory reset: no answer, trying again"); return 120000; }
      opDone("accepted: it restarts as a new node");
      nodeForget(i, mac, fre);
      opEnd(true, S_ACT_HI, "reset: it is a new node now (Add a sensor links it again)");
      return 60000;
    }
    if (proven && give) {                          // v0.15.5: hand it to the other hub (the one-time key from the cloud)
      opBecome("Hand it to another hub");
      opStep("Write the hand-over key");
      BLERemoteCharacteristic *ck = gw->getCharacteristic(BLEUUID(GW_KEY));
      bool ok = ck && ck->writeValue(give->key, 16, true);
      nodeDisconnect();
      if (!ok) { opFail(S_WARN_HI, "refused or the connection dropped"); opEnd(false, S_WARN_HI, "hand-over failed; trying again in 2 min"); nodeStatus(i, "hand-over: key write failed, trying again"); return 120000; }
      opDone("written: the other hub links it at its next broadcast");
      mineSet(mac, false);
      handFinish(give, 'g');
      nodeStatus(i, "handed to another hub");
      opEnd(true, S_ACT_HI, "handed to another hub; this hub no longer sends it");
      return CHECK_EVERY_MS;
    }
    if (!proven && linked && take) {               // v0.15.5: the other hub gave it a one-time key: prove it, then ours
      opBecome("Take it over from another hub");
      opStep("Prove the hand-over key");
      bool tk = nodeAuthWith(gw, take->key);
      if (tk) {
        opDone("accepted");
        opStep("Write this hub's link key");
        BLERemoteCharacteristic *ck = gw->getCharacteristic(BLEUUID(GW_KEY));
        bool ok = ck && ck->writeValue(nodeKey, sizeof nodeKey, true);
        if (ok) { opDone("accepted"); opStep("Prove the link key"); ok = nodeAuth(gw); }
        nodeDisconnect();
        if (ok) {
          opDone("its proof checks out: it holds this hub's key");
          mineSet(mac, true);
          handFinish(take, 't');
          nodes[i].linkedAt = millis() | 1;
          nodeStatus(i, "taken over: linked to this hub");
          opEnd(true, S_ACT_HI, "taken over from another hub: linked here");
          return 40000;
        }
        opFail(S_WARN_HI, "its proof %s", authWhy);
        opEnd(false, S_WARN_HI, "hand-over not finished; trying again in 2 min");
        return 120000;
      }
      opFail(S_DIAG, "not yet: the other hub hasn't passed it on (%s)", authWhy);
      nodeDisconnect();
      nodeStatus(i, "hand-over: waiting for the other hub");
      opEnd(false, S_DIAG, "waiting for the other hub to pass it on; trying again in 2 min");
      return 120000;
    }
    // In its window the node accepts an update without a proof, as from a phone. So a node whose firmware can't
    // finish a link (before 0.13.2 its key and proof arrived cut short) is still brought up to date, and links
    // on a later check, after it restarts on the new firmware (v0.13.2).
    bool windowUpdate = !proven && !linked && window && pairOpen() && nf.ok && dfuVersionCompare(nf.ver, ver.c_str()) > 0;
    if (!proven && (linked || wrote)) {
      if (windowUpdate) opWarn("its proof %s; it can still update in its link window", authWhy);
      else opFail(wrote ? S_WARN_HI : S_WARN_LO, "its proof %s", authWhy);
    }
    if (!proven && !windowUpdate) {
      nodeDisconnect();
      if (wrote) {
        nodeStatus(i, "linking failed: key written, but its proof %s", authWhy);
        opEnd(false, S_WARN_HI, "not linked: key written, but its proof %s; trying again in 2 min", authWhy);
      } else if (linked && (!authRefused || (mineHas(mac) && ++nodes[i].refused < 2))) {
        // A lost connection proves nothing, and one refusal could be a radio error: ask its own node again (v0.18.0).
        nodeStatus(i, "couldn't prove the link (%s): trying again", authWhy);
        opEnd(false, S_WARN_LO, "its proof %s; trying again in 2 min", authWhy);
        return 120000;
      } else if (linked) {
        mineSet(mac, false);
        nodes[i].other = true;
        nodes[i].refused = 0;
        nodeStatus(i, "linked to another hub: left alone (to bring it here: Move on the admin site)");
        opEnd(false, S_WARN_LO, "linked to another hub (proof %s): this hub leaves it alone from now on", authWhy);
      } else if (window && pairOpen() && !near) {
        nodeStatus(i, "too far to pair (%d dBm): bring it next to the hub", (int)sig);
        opEnd(false, S_WARN_LO, "not linked: too far to pair (%d dBm, needs %d)", (int)sig, (int)PAIR_RSSI_MIN);
        return 30000;                                // look again soon, while its window and pairing last
      } else {
        nodeStatus(i, window ? "not linked: Add a sensor in the app to pair it" : "not linked: Add a sensor in the app, then click its button");
        opEnd(false, S_WARN_LO, "not linked: pairing is closed");
      }
      return wrote ? 120000 : (window && !linked) ? 120000 : 3600000;
    }
    if (proven && take) { handFinish(take, 't'); take = nullptr; }   // moved here by hand already: tell the cloud (v0.18.0)
    if (proven) nodes[i].refused = 0;
    if (proven && !give) setSoon = nodeSettingsStep(i, gw, mac);   // v0.16.0
    if (proven && wrote) {                         // linked: update on a later connection, once the node has saved the key
      ledWorked();                                 // three blinks here, and three on the node
      nodes[i].linkedAt = millis() | 1;
      nodeDisconnect();
      nodeStatus(i, "linked to this hub");
      if (op.loud) opEnd(true, S_ACT_HI, "linked to this hub; an update, if one is due, follows at the next check");
      else opEnd(true, S_ACT_LO, "this hub's link key renewed in its link window (%s)", ver.length() ? ver.c_str() : "?");
      return 40000;
    }
  }
  if (nf.ok && !dfuSameBoard(nf.ver, ver.c_str())) {   // v0.13: an EVT1 node keeps its own build
    nodeDisconnect();
    nodes[i].fails = 0;
    nodeStatus(i, "%s is built for another board: update it over USB", ver.c_str());
    return setSoon ? setSoon : CHECK_EVERY_MS;
  }
  if (!nf.ok || dfuVersionCompare(nf.ver, ver.c_str()) <= 0) {
    nodeDisconnect();
    nodes[i].fails = 0;
    nodeStatus(i, "up to date (%s)", ver.length() ? ver.c_str() : "?");
    opEnd(true, S_ACT_LO, "up to date (%s)", ver.length() ? ver.c_str() : "?");
    return setSoon ? setSoon : CHECK_EVERY_MS;
  }
  char what[40];
  snprintf(what, sizeof what, "Update %s to %s", ver.length() ? ver.c_str() : "?", nf.ver);
  opBecome(what);
  opStep("Check its battery");
  if (v > 0.5f && v < UPDATE_MIN_V) {
    nodeDisconnect();
    nodeStatus(i, "battery %.2f V: update to %s waits", v, nf.ver);
    opFail(S_WARN_LO, "%.2f V, below %.1f V: a coin cell may sag mid-update", v, UPDATE_MIN_V);
    opEnd(false, S_WARN_LO, "waits for a fresh battery; it tries again in 6 h");
    return 6UL * 3600 * 1000;
  }
  if (v > 0.5f) opDone("%.2f V, enough (%.1f V needed)", v, UPDATE_MIN_V);
  else opDone("not reported: going ahead");
  opStep("Ask it to start its bootloader");
  BLERemoteService *dfu = nodeClient->getService(BLEUUID(DFU_SVC));
  BLERemoteCharacteristic *ctrl = dfu ? dfu->getCharacteristic(BLEUUID(DFU_CTRL)) : nullptr;
  if (!ctrl) {
    nodeDisconnect();
    nodeStatus(i, "%s has no update service: flash it over USB", ver.c_str());
    opFail(S_WARN_HI, "its firmware has no update service");
    opEnd(false, S_WARN_HI, "can't be updated over the air: flash it over USB");
    return CHECK_EVERY_MS;
  }
  ctrl->registerForNotify(onDfuNotify);            // the node only hands over with notifications on
  nodes[i].updating = true;
  nodes[i].pct = 0;
  nodeStatus(i, "updating %s to %s", ver.c_str(), nf.ver);
  uint8_t go[2] = {DFU_OP_START, DFU_IMAGE_APP};
  bool ok = ctrl->writeValue(go, 2, true);
  if (!ok && nodeClient->isConnected()) {          // refused (an old node outside its window): it's still running
    nodeDisconnect();
    nodes[i].updating = false;
    nodeStatus(i, "%s refused the update: press its reset button", ver.c_str());
    opFail(S_WARN_HI, "refused: it only takes this in its link window");
    opEnd(false, S_WARN_HI, "refused: press its reset button; it updates in the 10 minutes after");
    return 3600000;
  }
  nodeDisconnect();                                // the node is restarting into its bootloader
  opDone(ok ? "accepted: it restarts into its bootloader" : "it dropped the connection to restart: expected");
  delay(1500);
  uint32_t next = nodeTransfer(i, mac, type, small);
  nodes[i].updating = false;
  return next;
}

static void nodeJobTask(void *) {
  int i = jobNode;
  char mac[18];
  xSemaphoreTake(lock, portMAX_DELAY);
  strlcpy(mac, nodes[i].mac, sizeof mac);
  uint8_t type = nodes[i].addrType;
  float volt = nodes[i].volt;
  bool small = nodes[i].smallPkts;
  xSemaphoreGive(lock);
  uint32_t next;
  if (jobRescue) {
    opBegin(mac, "Recover an interrupted update", false, true);
    nodes[i].updating = true;
    nodeStatus(i, "didn't come back: looking for its bootloader");
    next = nodeTransfer(i, mac, type, true);
    nodes[i].updating = false;
  } else {
    bool asked = nodes[i].asked;
    nodes[i].asked = false;
    opBegin(mac, asked ? "Check asked for on this page" : "Routine check", true, asked);
    next = nodeCheck(i, mac, type, volt, small);
  }
  if (op.active) opEnd(false, S_WARN_LO, "ended without a result (%s)", nodes[i].st);   // every path above should close it
  nodes[i].nextCheckAt = (millis() + next) | 1;
  nodes[i].lastCheckAt = millis() | 1;
  nodes[i].checks++;
  if (op.loud) uploadSoon = true;                    // linked, updated or failed: the cloud hears it now (v0.17.0)
  scanOn();
  jobBusy = false;
  vTaskDelete(NULL);
}

// Called from loop(): start a job for a node that is advertising right now and is due, or rescue one
// whose update failed and that hasn't come back.
static void nodeUpdaterLoop() {
  uint32_t now = millis();
  if (jobBusy) {
    if (now - jobStartedAt > JOB_MAX_MS) {
      char at[56] = "";
      if (op.active && op.n) snprintf(at, sizeof at, " at step %u, %s", op.n, op.s[op.n - 1].name);
      evr(M_HUB, S_FATAL, "JOB_STUCK", "Node %s job stuck for 8 min%s: restarting the hub", opNode(), at);
      delay(200);
      ESP.restart();
    }
    return;
  }
  if (otaBusy || now < 60000 || !nodeClient) return;   // let the hub settle after boot
  int pick = -1, stuck = -1;
  bool rescue = false;
  xSemaphoreTake(lock, portMAX_DELAY);
  for (int i = 0; i < MAX_NODES && pick < 0; i++) {
    Node &n = nodes[i];
    if (!n.used) continue;
    if (n.rescueAt && (int32_t)(now - n.rescueAt) >= 0 && sinceMs(now, n.lastSeen) > 60000) {
      if (n.fails >= 4) { n.rescueAt = 0; strlcpy(n.st, "stuck in its bootloader: flash it over USB", sizeof n.st); stuck = i; continue; }
      pick = i; rescue = true;
    } else if (n.connectable && sinceMs(now, n.lastSeen) < 2500 && (!n.nextCheckAt || (int32_t)(now - n.nextCheckAt) >= 0)) {
      if (!mayConnect(n, handFor(n.mac, 't') != nullptr)) {
        if (pairLeftS() && !n.other && n.windowAt && sinceMs(now, n.windowAt) < 600000) snprintf(n.st, sizeof n.st, "too far to pair (%d dBm): bring it next to the hub", (int)n.rssi);
        continue;
      }
      pick = i;
    }
  }
  if (pick >= 0) nodes[pick].rescueAt = 0;
  xSemaphoreGive(lock);
  if (stuck >= 0) evr(M_UPDATE, S_WARN_HI, "NODE_STUCK_BL", "Node %s: 4 updates failed and it stays in its bootloader: flash it over USB", nodes[stuck].mac + 9);
  if (pick < 0) return;
  jobBusy = true;
  jobStartedAt = now;
  jobNode = pick;
  jobRescue = rescue;
  scan->stop();
  delay(20);                                          // a Bluetooth event in progress finishes first (v0.24.0): clearing under it crashed the link trial
  scan->clearResults();
  if (xTaskCreate(nodeJobTask, "gwnode", 8192, nullptr, 1, nullptr) != pdPASS) { jobBusy = false; scanOn(); }
}

// ---------------- diagnostics page (v0.11) ----------------
static void jsonStr(String &j, const char *s) {    // a JSON string, escaped
  j += '"';
  for (; *s; s++) {
    char c = *s;
    if (c == '"' || c == '\\') { j += '\\'; j += c; }
    else if ((uint8_t)c < 32) j += ' ';
    else j += c;
  }
  j += '"';
}
static void jsonKV(String &j, const char *k, const char *v) { j += '"'; j += k; j += "\":"; jsonStr(j, v); j += ','; }
static void jsonKV(String &j, const char *k, long v) { j += '"'; j += k; j += "\":"; j += v; j += ','; }
static void jsonKB(String &j, const char *k, bool v) { j += '"'; j += k; j += "\":"; j += v ? "true" : "false"; j += ','; }
static void jsonEnd(String &j, char close) { if (j.endsWith(",")) j.remove(j.length() - 1); j += close; }
static long ageS(uint32_t now, uint32_t at) { return at ? (long)(sinceMs(now, at) / 1000) : -1L; }

// An operation trace for /api/diag (v0.13.6). Copied under the lock first: the job task changes it as it runs.
static void jsonOp(String &j, const char *key, const OpTrace &src) {
  static OpTrace o;                                // only the web server calls this: one copy, off the stack
  evrLockTake(); o = src; evrLockGive();
  uint32_t now = millis();                         // after the copy: no step can be newer than "now"
  j += '"'; j += key; j += "\":";
  if (!o.t0) { j += "null,"; return; }
  j += '{';
  jsonKV(j, "node", o.mac);
  jsonKV(j, "what", o.what);
  jsonKB(j, "active", o.active); jsonKB(j, "ok", o.ok); jsonKB(j, "loud", o.loud);
  jsonKV(j, "result", o.result);
  jsonKV(j, "startS", ageS(now, o.t0));
  jsonKV(j, "endS", o.active ? -1L : ageS(now, o.t1));
  jsonKV(j, "bytes", (long)o.bytes); jsonKV(j, "total", (long)o.total);
  jsonKV(j, "xferMs", o.xferT0 ? (long)(now - o.xferT0) : 0L);
  j += "\"steps\":[";
  for (int k = 0; k < o.n && k < OP_STEPS; k++) {
    const OpStep &t = o.s[k];
    j += '{';
    jsonKV(j, "n", t.name); jsonKV(j, "st", (long)t.st); jsonKV(j, "d", t.detail);
    jsonKV(j, "ms", (long)(t.st == ST_RUN ? now - t.t0 : t.st == ST_WAIT ? 0 : t.t1 - t.t0));
    jsonEnd(j, '}'); j += ',';
  }
  jsonEnd(j, ']');
  jsonEnd(j, '}'); j += ',';
}

static String activityNow() {
  if (otaBusy) return "Receiving a hub firmware update";
  if (jobBusy && jobNode >= 0) {
    Node &n = nodes[jobNode];
    String step = op.active && op.n ? String(", step ") + op.n + ": " + op.s[op.n - 1].name : String("");
    if (n.updating) return String("Updating node ") + n.mac + ": " + n.pct + "%" + step;
    return String(jobRescue ? "Looking for the bootloader of node " : "Checking node ") + n.mac + step;
  }
  if (apOn && WiFi.softAPgetStationNum()) return "Setup page in use on the hotspot";
  if (WiFi.status() != WL_CONNECTED) return cfg.ssid.length() ? "Waiting for Wi-Fi" : "Waiting for setup (hotspot open)";
  return listenMode == LISTEN_REST ? "Resting until the next reading" : "Listening for nodes";
}

static void handleDiagPage() { server.sendHeader("Location", "/"); server.send(302, "text/plain", ""); }   // part of the one page since v0.18.0

static void handleDiagCheck() {                    // POST i=<node>: check that node at its next burst
  if (!setupAuthOk()) return;
  int i = server.arg("i").toInt();
  if (i < 0 || i >= MAX_NODES || !nodes[i].used) { server.send(400, "text/plain", "bad node"); return; }
  nodes[i].nextCheckAt = 0;
  nodes[i].asked = true;
  evr(M_OPS, S_CMD, "CMD_NODE_CHECK", "Node %s: check asked for on the diagnostics page", nodes[i].mac + 9);
  server.send(200, "application/json", "{\"ok\":true}");
}

// The page's buttons and settings (v0.18.0). The X-GW header keeps another web page from pressing them: a browser won't
// send it across sites without asking this hub first, and the hub doesn't answer that.
static bool pagePost() {
  if (!setupAuthOk()) return false;
  if (server.header("X-GW").length()) return true;
  server.send(400, "text/plain", "Use the buttons on the hub's page.");
  return false;
}
static void handleDo() {                           // POST a=upload|check|blink|pair|unpair|restart
  if (!pagePost()) return;
  String a = server.arg("a");
  if (a == "upload") uploadSoon = true;
  else if (a == "check") {
    xSemaphoreTake(lock, portMAX_DELAY);
    for (Node &n : nodes) if (n.used && !n.local && nodeToCloud(n)) { n.nextCheckAt = 0; n.asked = true; }
    xSemaphoreGive(lock);
  }
  else if (a == "pair") pairSet(PAIR_MAX_S / 3 * 2, false, "the hub's page");
  else if (a == "unpair") pairSet(0, false, "the hub's page");
  else if (a == "restart") doRestartAt = (millis() + 1200) | 1;
  else if (a != "blink") { server.send(400, "text/plain", "Unknown action."); return; }
  evr(M_OPS, S_CMD, "CMD_PAGE", "Hub page: %s", a.c_str());
  server.send(200, "application/json", "{\"ok\":true}");
  if (a == "blink") ledBlink(20);                  // after the answer: it takes 5 s
}
// GET: every setting of the hub. POST c="id=value,id=,...": change those (no value: back to the default), on trial when
// a change could cut the hub off. Refused while the admin site manages them: it would put its own back.
static void handleSettingsApi() {
  if (server.method() == HTTP_POST) {
    if (!pagePost()) return;
    if (setRec.ver) { server.send(409, "text/plain", "These are managed on the admin site (version " + String(setRec.ver) + "). Change them there."); return; }
    GwsList l = setRec.cur;
    String c = server.arg("c");
    for (int p = 0; p < (int)c.length();) {
      int e = c.indexOf(',', p), q = c.indexOf('=', p);
      if (e < 0) e = c.length();
      if (q < p || q >= e) { server.send(400, "text/plain", "That list didn't parse."); return; }
      const GwSet *st = gwsById(SETS, N_SETS, (uint8_t)c.substring(p, q).toInt());
      String v = c.substring(q + 1, e);
      if (!st) { server.send(400, "text/plain", "Unknown setting."); return; }
      if (v.length()) gwsSetIn(l, st->id, v.toFloat()); else gwsDelIn(l, st->id);
      p = e + 1;
    }
    const char *why = setCommit(l, 0, true);
    if (why) { server.send(400, "text/plain", why); return; }
    evr(M_OPS, S_CMD, "SET_PAGE", "Hub page: settings changed (%s)%s", c.c_str(), setRec.trial ? ", on trial" : "");
  } else if (!setupAuthOk()) return;
  String j = "{";
  jsonKV(j, "ver", (long)setRec.ver); jsonKB(j, "trial", setRec.trial); jsonKV(j, "trialS", setRec.trial ? (long)((SET_TRIAL_MS - (millis() - setTrialAt)) / 1000) : 0L);
  j += "\"s\":[";                                  // [id, key, value, default, least, most, could cut it off]
  for (int i = 0; i < N_SETS; i++) {
    const GwSet &x = SETS[i];
    char v[16], d[16], lo[16], hi[16];
    gwsFmt(v, sizeof v, gwsGet(x)); gwsFmt(d, sizeof d, x.def); gwsFmt(lo, sizeof lo, x.min); gwsFmt(hi, sizeof hi, x.max);
    char row[140];
    snprintf(row, sizeof row, "%s[%u,\"%s\",%s,%s,%s,%s,%d]", i ? "," : "", x.id, x.key, v, d, lo, hi, (x.flags & GWS_RADIO) ? 1 : 0);
    j += row;
  }
  j += "]}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", j);
}

static void handleDiagApi() {
  if (!setupAuthOk()) return;
  uint32_t now = millis();
  time_t epoch = time(nullptr);
  const esp_partition_t *run = esp_ota_get_running_partition();
  String j;
  j.reserve(18000);
  j += '{';
  jsonKV(j, "now", activityNow().c_str());
  jsonKV(j, "uptimeS", (long)(now / 1000));
  jsonKV(j, "epoch", epoch > 1700000000 ? (long)epoch : 0L);
  // What a healthy system looks like (v0.12): the page's health checks compare against these.
  j += "\"expect\":{";
  jsonKV(j, "nodeIvlS", (long)(NODE_INTERVAL_MS / 1000));
  jsonKV(j, "uploadS", (long)(UPLOAD_MS / 1000));
  jsonKV(j, "staleS", (long)(STALE_MS / 1000));
  jsonKV(j, "minMv", (long)lroundf(UPDATE_MIN_V * 1000));
  jsonKV(j, "nodeFw", nfw.ok ? nfw.ver : "");
  jsonKV(j, "nodeFw2", nfws[1].ver);                // v0.22.0: the DVT1 build
  jsonKB(j, "bundled", nfw.ok);
  jsonKV(j, "checkS", (long)(CHECK_EVERY_MS / 1000));
  jsonKV(j, "hourS", (long)((hSlots - 1) * (H_SLOT_MS / 1000) + (now - hSlotAt) / 1000));   // how much of the last hour the counts cover
  jsonKV(j, "copies", (long)(ADV_BURST_COPIES));
  jsonEnd(j, '}'); j += ',';
  j += "\"hub\":{";
  jsonKV(j, "fw", FW_VERSION);
  jsonKV(j, "id", hubId.c_str());
  jsonKB(j, "ident", ident.ok);
  { char mt[MAX_NODES * 18 + 1]; mineToText(mt, sizeof mt); jsonKV(j, "mine", mineOnlyMode ? mt : "all"); }
  jsonKV(j, "slot", run ? run->label : "?");
  jsonKB(j, "trial", trialActive);
  { char sb[420]; setText(sb, sizeof sb); jsonKV(j, "set", sb); }   // v0.16.0: its settings readback
  jsonKV(j, "reset", espResetText(esp_reset_reason()));
  jsonKV(j, "heap", (long)ESP.getFreeHeap());
  jsonKV(j, "chipX10", isnan(chipC) ? -999L : lroundf(chipC * 10));
  jsonKV(j, "cpuMhz", (long)getCpuFrequencyMhz());   // v0.15.6: 80 between uploads
  { wifi_ps_type_t ps = WIFI_PS_NONE; esp_wifi_get_ps(&ps); jsonKV(j, "wifiPs", ps == WIFI_PS_MAX_MODEM ? "max" : ps == WIFI_PS_MIN_MODEM ? "min" : "none"); }
  jsonKV(j, "heapMin", (long)ESP.getMinFreeHeap());
  jsonKV(j, "heapBlock", (long)ESP.getMaxAllocHeap());
  jsonKV(j, "sketch", (long)ESP.getSketchSize());
  jsonKV(j, "slotSize", run ? (long)run->size : 0L);
  jsonKV(j, "nodeFw", nfw.ok ? nfw.ver : "");
  jsonKV(j, "nodeFwLen", (long)nfw.binLen);
  jsonKV(j, "nodeFwFrom", nfw.from);                // v0.14.0: kept (cloud or /update), built in, or none
  jsonKV(j, "fwKey", FW_KEY_ID);                    // the release key built in ("" = none: no cloud updates)
  j += "\"cfw\":{";                                 // the release asked for on the cloud dashboard
  jsonKB(j, "set", cfw.set); jsonKV(j, "tag", cfw.set ? cfw.tag : ""); jsonKV(j, "hub", cfw.set ? cfw.hub : ""); jsonKV(j, "node", cfw.set ? cfw.node[0] : "");
  jsonKV(j, "st", cfwSt); jsonKV(j, "err", cfwErr); jsonKV(j, "fails", (long)cfwFails);
  jsonEnd(j, '}'); j += ',';
  jsonKV(j, "note", otaPrefs.getString("note", "").c_str());
  jsonKV(j, "crash", crashText.c_str());           // v0.12.1: the crash dump in flash, summarised
  jsonKB(j, "crashMine", crashIsMine);
  j += "\"sens\":{";                                // sensors wired to the hub (v0.12)
  jsonKB(j, "on", lsMask & LS_ON);
  jsonKB(j, "board", lsMask & LS_BOARD);
  jsonKV(j, "airTOff", String(airTOff, 2).c_str());
  jsonKB(j, "dht", lsMask & LS_DHT); jsonKB(j, "ldr", lsMask & LS_LDR); jsonKB(j, "i2c", lsMask & LS_I2C);
  jsonKV(j, "mac", localMac);
  jsonKV(j, "air", airSrc);
  jsonKV(j, "light", lightName());
  jsonKB(j, "uv", ltrOk);
  jsonKB(j, "i2cFound", shtOk || ahtOk || ltrOk);
  jsonKB(j, "cal", calOk);
  jsonKV(j, "calAir", calOk ? (long)cal.air : 0L); jsonKV(j, "calWater", calOk ? (long)cal.water : 0L);
  jsonKV(j, "n", (long)localReadings);
  jsonKV(j, "airFail", (long)localAirFails);
  jsonKV(j, "lastS", ageS(now, localLastAt));
  jsonKV(j, "dtMs", (long)localLastDt);
  jsonKB(j, "fast", localFast());
  jsonKV(j, "cap", (long)localCap); jsonKV(j, "ldrAdc", (long)ldrAdc);
  jsonEnd(j, '}'); j += ',';
  jsonEnd(j, '}'); j += ',';
  bool wup = WiFi.status() == WL_CONNECTED;
  j += "\"wifi\":{";
  jsonKB(j, "up", wup);
  jsonKV(j, "ssid", cfg.ssid.c_str());
  jsonKV(j, "ip", wup ? WiFi.localIP().toString().c_str() : "");
  jsonKV(j, "rssi", wup ? (long)WiFi.RSSI() : 0L);
  jsonKV(j, "ch", wup ? (long)WiFi.channel() : 0L);
  jsonKV(j, "bssid", wup ? WiFi.BSSIDstr().c_str() : "");
  jsonKV(j, "mac", WiFi.macAddress().c_str());
  jsonKV(j, "host", (String(hostNm) + ".local").c_str());
  jsonKB(j, "mdns", mdnsUp);
  jsonKV(j, "ups", (long)wifiUps);
  jsonKV(j, "downS", ageS(now, wifiDownAt));
  jsonKB(j, "hotspot", apOn);
  jsonKV(j, "hsName", apOn ? apName().c_str() : "");
  jsonKV(j, "fail", (!WiFi.isConnected() && wifiJoinFails) ? wifiFailText(wifiFailReason) : "");
  jsonKV(j, "failCode", (long)wifiFailReason);  jsonKV(j, "hsClients", apOn ? (long)WiFi.softAPgetStationNum() : 0L);
  jsonKB(j, "updatePw", cfg.otapw.length() > 0);
  jsonEnd(j, '}'); j += ',';
  j += "\"ble\":{";
  jsonKB(j, "scanning", scan && scan->isScanning());
  jsonKV(j, "all", (long)btAll);
  jsonKV(j, "gw", (long)advTotal);
  jsonKV(j, "fresh", (long)freshTotal);
  jsonKV(j, "intervalMs", (long)HUB_SCAN_INTERVAL_MS);   // v0.15.6: the real values (before, 100 and 50 were shown for 160 and 80)
  jsonKV(j, "windowMs", (long)scanWindow());
  jsonKB(j, "hard", listenMode == LISTEN_HARD); jsonKB(j, "rest", listenMode == LISTEN_REST); jsonKV(j, "hardN", (long)listenHardN);
  jsonKV(j, "dutyX10", (long)((listenOnMs + listenedMs(now)) * 1000 / (now ? now : 1)));
  jsonKV(j, "pairS", (long)pairLeftS());
  jsonKV(j, "clears", (long)scanClears);
  jsonKB(j, "job", jobBusy);
  jsonKV(j, "jobNode", jobBusy && jobNode >= 0 ? nodes[jobNode].mac : "");
  jsonKV(j, "jobS", jobBusy ? ageS(now, jobStartedAt) : -1L);
  jsonEnd(j, '}'); j += ',';
  j += "\"cloud\":{";
  jsonKB(j, "on", cfg.url.length() > 0);
  jsonKB(j, "tlsCheck", TLS_CHECKED);
  jsonKV(j, "url", cfg.url.c_str());
  jsonKB(j, "clock", epoch > 1700000000);
  jsonKV(j, "code", (long)lastUploadCode);
  jsonKV(j, "lastS", ageS(now, lastUploadAt));
  jsonKV(j, "okS", ageS(now, lastUploadOk));
  jsonKV(j, "ms", (long)lastUploadMs);
  jsonKV(j, "ok", (long)uploadsOk);
  jsonKV(j, "fail", (long)uploadsFail);
  jsonKV(j, "err", lastUploadErr);
  jsonKV(j, "sent", (long)uploadedTotal);
  jsonKV(j, "q", (long)qCount); jsonKV(j, "qMax", (long)QUEUE_LEN);
  jsonKV(j, "c", (long)cCount); jsonKV(j, "cMax", (long)CLIM_LEN);
  jsonKV(j, "l", (long)lCount); jsonKV(j, "lMax", (long)LIGHT_LEN);
  jsonKV(j, "s", (long)sCount); jsonKV(j, "sMax", (long)SOIL_LEN);
  jsonKV(j, "streak", (long)uploadFailStreak);
  // How far behind the cloud is: age of the oldest reading still waiting to be sent.
  jsonKV(j, "oldestS", (qCount && epoch > 1700000000) ? (long)(epoch - queue_[qHead].ts) : (qCount ? -2L : -1L));
  jsonEnd(j, '}'); j += ',';
  xSemaphoreTake(lock, portMAX_DELAY);
  now = millis();                                   // after the lock: no packet can be newer than "now" (v0.12.2)
  j += "\"nodes\":[";
  for (int i = 0; i < MAX_NODES; i++) {
    Node &n = nodes[i];
    if (!n.used) continue;
    uint32_t tot = n.rx + n.lost;
    String probes;
    for (int k = 0; k < MAX_SENSORS; k++) if (sensors[k].used && sensors[k].node == i) { if (probes.length()) probes += ", "; probes += sensors[k].name; }
    j += '{';
    jsonKV(j, "i", (long)i);
    jsonKV(j, "mac", n.mac);
    jsonKV(j, "type", n.local ? "wired to this hub" : n.addrType == 1 ? "random" : n.addrType == 0 ? "public" : "other");
    jsonKV(j, "probes", probes.c_str());
    jsonKB(j, "online", sinceMs(now, n.lastSeen) < staleFor(i));
    jsonKV(j, "seenS", ageS(now, n.lastSeen));
    jsonKV(j, "freshS", ageS(now, n.lastFreshAt));
    jsonKV(j, "firstS", ageS(now, n.firstSeen));
    jsonKV(j, "adv", (long)n.adv);
    jsonKV(j, "rx", (long)n.rx);
    jsonKV(j, "lost", (long)n.lost);
    jsonKV(j, "lossX10", tot ? (long)(1000ULL * n.lost / tot) : 0L);
    jsonKV(j, "ivlMs", (long)n.ivlMs);
    jsonKV(j, "rssi", (long)n.rssi); jsonKV(j, "rssiMin", (long)n.rssiMin); jsonKV(j, "rssiMax", (long)n.rssiMax);
    jsonKV(j, "mv", (long)lroundf(n.volt * 1000));
    jsonKV(j, "pid", n.havePid ? (long)n.lastPid : -1L);
    jsonKV(j, "restarts", (long)n.restarts);
    jsonKB(j, "conn", n.connectable);
    jsonKB(j, "air", n.hasAir); jsonKB(j, "lux", n.hasLux); jsonKB(j, "uvOk", n.hasUV);
    jsonKV(j, "fw", n.fw);
    jsonKV(j, "st", n.st);
    jsonKB(j, "upd", n.updating);
    jsonKV(j, "pct", (long)n.pct);
    jsonKV(j, "fails", (long)n.fails);
    jsonKB(j, "small", n.smallPkts);
    jsonKV(j, "nextS", n.nextCheckAt ? (long)((int32_t)(n.nextCheckAt - now) / 1000) : 0L);
    jsonKV(j, "checks", (long)n.checks);
    jsonKV(j, "checkS", ageS(now, n.lastCheckAt));
    jsonKV(j, "diag", n.diag);
    jsonKV(j, "diagS", ageS(now, n.diagAt));
    { int ni = i;                                   // settings (v0.16.0): its readback, the hub's note, what the cloud wants
      jsonKV(j, "set", nodeSet[ni].rb); jsonKV(j, "setS", ageS(now, nodeSet[ni].rbAt)); jsonKV(j, "setNote", nodeSet[ni].note);
      NodeWant *w = wantFor(n.mac);
      jsonKV(j, "setWant", w ? (long)w->ver : 0L); }
    // health (v0.12): the last hour, the last 16 gaps between readings, and the cloud
    long hrx = 0, hlost = 0, hadv = 0, hrssi = 0;
    for (int k = 0; k < H_SLOTS; k++) { hrx += n.hRx[k]; hlost += n.hLost[k]; hadv += n.hAdv[k]; hrssi += n.hRssi[k]; }
    jsonKB(j, "local", n.local); jsonKB(j, "mine", nodeToCloud(n)); jsonKB(j, "other", n.other);
    jsonKV(j, "hRx", hrx); jsonKV(j, "hLost", hlost); jsonKV(j, "hAdv", hadv);
    jsonKV(j, "hRssi", hadv ? lroundf((float)hrssi / hadv) : 0L);
    uint16_t g[DT_LEN];
    uint8_t ng = n.dtN;
    for (int k = 0; k < ng; k++) g[k] = n.dts[(n.dtHead - 1 - k + DT_LEN) % DT_LEN];
    long gLast = ng ? (long)g[0] * 10 : 0;
    for (int a = 1; a < ng; a++) { uint16_t v = g[a]; int b = a - 1; while (b >= 0 && g[b] > v) { g[b + 1] = g[b]; b--; } g[b + 1] = v; }
    jsonKV(j, "dtN", (long)ng);
    jsonKV(j, "dtMed", ng ? (long)g[ng / 2] * 10 : 0L);       // ms
    jsonKV(j, "dtMin", ng ? (long)g[0] * 10 : 0L);
    jsonKV(j, "dtMax", ng ? (long)g[ng - 1] * 10 : 0L);
    jsonKV(j, "dtLast", gLast);
    jsonKV(j, "cloudS", (n.cloudTs && epoch > 1700000000) ? (long)(epoch - n.cloudTs) : -1L);
    jsonKV(j, "airS", n.hasAir ? ageS(now, n.airAt) : -1L);
    jsonKV(j, "luxS", n.hasLux ? ageS(now, n.luxAt) : -1L);
    jsonKV(j, "windowS", ageS(now, n.windowAt));
    long hst = 0;
    for (int k = 0; k < H_SLOTS; k++) hst += n.hStale[k];
    jsonKV(j, "hStale", hst); jsonKV(j, "stale", (long)n.stale);
    jsonKV(j, "linkS", ageS(now, n.linkedAt));
    jsonEnd(j, '}'); j += ',';
  }
  jsonEnd(j, ']'); j += ',';
  j += "\"probes\":[";
  for (int k = 0; k < MAX_SENSORS; k++) {
    Sensor &p = sensors[k];
    if (!p.used) continue;
    j += '{';
    jsonKV(j, "name", p.name);
    jsonKV(j, "node", nodes[p.node].mac);
    jsonKV(j, "kind", kindOf(p));
    jsonKV(j, "raw", (long)p.raw);
    jsonKV(j, "pct", (long)pctOf(p, p.raw));
    jsonKV(j, "dry", (long)p.dry); jsonKV(j, "wet", (long)p.wet);
    jsonKB(j, "fcal", p.fcal);
    jsonKV(j, "qS", ageS(now, p.lastQAt));
    jsonEnd(j, '}'); j += ',';
  }
  jsonEnd(j, ']'); j += ',';
  xSemaphoreGive(lock);
  // Operations and event records (v0.13.6). ?since=<seq>: only the records after it (the page keeps the rest).
  jsonOp(j, "op", op);
  jsonOp(j, "opUpd", opUpd);
  jsonOp(j, "opChk", opChk);
  uint32_t since = server.hasArg("since") ? strtoul(server.arg("since").c_str(), nullptr, 10) : 0;
  evrLockTake();
  uint32_t seq = evrs.seq;
  uint16_t cnt = evrs.count, head = evrs.head, boot = evrs.boot;
  evrLockGive();
  bool all = since == 0 || since > seq || seq - since >= cnt;   // first load, or records the page missed
  jsonKV(j, "evrBoot", (long)boot); jsonKV(j, "evrSeq", (long)seq); jsonKV(j, "evrKept", (long)evrKept);
  jsonKB(j, "evrAll", all);
  j += "\"evrCount\":{";
  for (int m = 0; m < M_COUNT; m++) {
    j += '"'; j += EVR_SRC[m]; j += "\":[";
    for (int v = 0; v < S_COUNT; v++) { j += evrCount[m][v]; j += ','; }
    jsonEnd(j, ']'); j += ',';
  }
  jsonEnd(j, '}'); j += ',';
  j += "\"evr\":[";
  server.sendHeader("Cache-Control", "no-store");
  server.chunkResponseBegin("application/json");     // in pieces: the records alone can be 20 KB
  server.chunkWrite(j.c_str(), j.length());
  j = "";
  bool first = true;
  static Evr e;
  for (int k = 0; k < cnt; k++) {                     // newest first
    evrLockTake();
    e = evrs.e[(head - 1 - k + EVR_LEN) % EVR_LEN];   // the ring may move on meanwhile: seq tells
    evrLockGive();
    if (e.seq > seq) continue;                       // written after this response started: the next poll has it
    if (!all && e.seq <= since) break;
    if (!first) j += ',';
    first = false;
    j += '{';
    jsonKV(j, "q", (long)e.seq); jsonKV(j, "b", (long)e.boot); jsonKV(j, "ms", (long)e.ms); jsonKV(j, "e", (long)e.epoch);
    jsonKV(j, "m", EVR_SRC[e.src < M_COUNT ? e.src : 0]); jsonKV(j, "s", EVR_SEV[e.sev < S_COUNT ? e.sev : 0]);
    jsonKV(j, "n", e.name); jsonKV(j, "t", e.t);
    jsonEnd(j, '}');
    if (j.length() > 2500) { server.chunkWrite(j.c_str(), j.length()); j = ""; }
  }
  j += "]}";
  server.chunkWrite(j.c_str(), j.length());
  server.chunkResponseEnd();
}

// ---------------- sensors wired to the hub (v0.12) ----------------
// Read on the node's schedule in a task of their own, so a slow cloud upload never delays a reading (and the
// factory fixture's 5 s timing check passes). Each reading becomes the node's packet and goes through
// handlePacket(), exactly like one heard over Bluetooth. The same task answers the node's serial commands.
static void localInfo() {
  Serial.printf("INFO fw=%s mac=%s board=hub interval_ms=%lu light=%s air=%s uv=%s ", FW_VERSION, localMac,
                (unsigned long)REPORT_MS, lightName(), airSrc, ltrOk ? "ltr390" : "none");
  if (calOk) Serial.printf("cal=yes air=%u water=%u OK\n", cal.air, cal.water);
  else       Serial.println("cal=no OK");
}

// Factory provisioning over USB (tools/provision_hub.py), before the case-folding below: the secret is case-sensitive.
//   PROVISION <hub> <secret>   store this hub's identity from Admin > Accounts > Make hubs, then restart
//   PROVISION CLEAR            forget it (back to the shared key and hubId)
//   IDENT                      hub ID, whether provisioned, the secret's fingerprint (never the secret), its nodes
//   PAIR [seconds] / PAIR STOP open or close pairing (v0.15.6; default 600 s, up to 900)
static bool identCommand(const char *line) {
  if (!strncasecmp(line, "IDENT", 5) && !line[5]) {
    char fp[17] = "none";
    if (ident.ok) {
      uint8_t h[32];
      mbedtls_sha256((const uint8_t *)ident.secret.c_str(), ident.secret.length(), h, 0);
      for (int k = 0; k < 8; k++) snprintf(fp + 2 * k, 3, "%02x", h[k]);
    }
    char mt[MAX_NODES * 18 + 1];
    mineToText(mt, sizeof mt);
    Serial.printf("IDENT hub=%s provisioned=%d secret_sha=%s ap=%s appw=%s claim=%d fw=%s mine=%s OK\n", hubId.c_str(), ident.ok ? 1 : 0, fp,
                  apName().c_str(), apPass().c_str(), ident.claim.length() == 10 ? 1 : 0, FW_VERSION, mineOnlyMode ? (mt[0] ? mt : "-") : "all");
    wifi_mode_t wm = WIFI_MODE_NULL;
    esp_wifi_get_mode(&wm);
    wifi_config_t ac;
    memset(&ac, 0, sizeof ac);
    bool apCfg = esp_wifi_get_config(WIFI_IF_AP, &ac) == ESP_OK;
    Serial.printf("RADIO mode=%s hotspot=%s radio_ssid=%s channel=%u clients=%d starts=%u fails=%u networks=%d wifi=%s\n",
                  wm == WIFI_MODE_APSTA ? "ap+sta" : wm == WIFI_MODE_AP ? "ap" : wm == WIFI_MODE_STA ? "sta" : "off", apOn ? "on" : "off",
                  apCfg ? (const char *)ac.ap.ssid : "?", apCfg ? ac.ap.channel : 0, apOn ? WiFi.softAPgetStationNum() : 0, apStarts, apFails, scanN,
                  WiFi.isConnected() ? WiFi.SSID().c_str() : "down");
    return true;
  }
  if (!strcasecmp(line, "HOTSPOT")) {               // close and reopen the setup hotspot (scans first), for testing
    closeSetup();
    openSetup(SETUP_OPEN_MS, "HOTSPOT command");
    Serial.printf("HOTSPOT %s ap=%s OK\n", apOn ? "on" : "failed", apName().c_str());
    return true;
  }
  if (!strncasecmp(line, "PAIR", 4) && (!line[4] || line[4] == ' ')) {   // PAIR [seconds] | PAIR STOP (v0.15.6)
    const char *a = line + 4;
    while (*a == ' ') a++;
    if (!strcasecmp(a, "STOP")) { pairSet(0, false, "PAIR STOP"); Serial.println("PAIR closed OK"); return true; }
    long sec = *a ? atol(a) : 600;
    if (sec < 1 || sec > (long)PAIR_MAX_S) { Serial.printf("PAIR FAIL reason=usage (PAIR [1..%lu] or PAIR STOP)\n", (unsigned long)PAIR_MAX_S); return true; }
    pairSet((uint32_t)sec, false, "PAIR command");
    char mt[MAX_NODES * 18 + 1]; mineToText(mt, sizeof mt);
    Serial.printf("PAIR open s=%lu rssi_min=%d mine=%s OK\n", (unsigned long)pairLeftS(), (int)PAIR_RSSI_MIN, mt[0] ? mt : "-");
    return true;
  }
  if (strncasecmp(line, "PROVISION ", 10)) return false;
  const char *a = line + 10;
  if (!strcasecmp(a, "CLEAR")) {
    idPrefs.clear();
    cfgPrefs.remove("mine");
    Serial.println("PROVISION CLEARED OK: restarting");
    delay(300);
    ESP.restart();
  }
  char hub[40] = "", secret[112] = "", claim[24] = "";
  if (sscanf(a, "%39s %111s %23s", hub, secret, claim) < 2) { Serial.println("PROVISION FAIL reason=usage (PROVISION <hub> <secret> [claim code])"); return true; }
  String cl;                                        // "K7M2Q-9XH4T" -> "K7M2Q9XH4T", as the cloud cleans it
  for (char *c = claim; *c; c++) if (isalnum((unsigned char)*c)) cl += (char)toupper((unsigned char)*c);
  cl.replace("O", "0"); cl.replace("I", "1"); cl.replace("L", "1");
  size_t hl = strlen(hub), sl = strlen(secret);
  bool ok = hl >= 1 && hl <= 32 && sl >= 20 && sl <= 100;
  for (char *c = hub; *c; c++) { if (!isalnum((unsigned char)*c) && *c != '_' && *c != '.' && *c != '-') ok = false; *c = tolower((unsigned char)*c); }
  for (const char *c = secret; *c; c++) if (!isalnum((unsigned char)*c) && *c != '_' && *c != '-') ok = false;
  if (claim[0] && cl.length() != 10) ok = false;
  if (!ok) { Serial.println("PROVISION FAIL reason=bad_format (hub: 1-32 of A-Z 0-9 . _ -; secret: 20-100 base64url; claim code: 10 characters)"); return true; }
  idPrefs.putString("hub", hub);
  idPrefs.putString("secret", secret);
  if (cl.length()) idPrefs.putString("claim", cl); else idPrefs.remove("claim");
  cfgPrefs.remove("mine");                          // a new identity starts with no nodes of its own
  bool saved = idPrefs.getString("hub", "") == hub && idPrefs.getString("secret", "") == secret;
  Serial.printf(saved ? "PROVISION OK hub=%s: restarting\n" : "PROVISION FAIL reason=flash_write hub=%s\n", hub);
  if (saved) { delay(300); ESP.restart(); }
  return true;
}

static void localCommand(char *line) {
  if (identCommand(line)) return;
  for (char *c = line; *c; c++) if (*c >= 'a' && *c <= 'z') *c -= 32;   // case-insensitive
  if (!line[0]) return;
  if (!strcmp(line, "CFG") || !strncmp(line, "CFG ", 4)) { cfgCommand(line + 3); return; }   // v0.16.0: settings (works without hub sensors)
  if (!(lsMask & LS_ON)) { Serial.println("ERR hub sensors are off: tick \"Sensors wired to this hub\" on the hub's /setup page"); return; }
  unsigned a = 0, w = 0;
  if (!strcmp(line, "INFO")) localInfo();
  else if (!strncmp(line, "CAL AIRT", 8)) {           // the hub board's air: CAL AIRT <thermometer C> | CAL AIRT CLEAR
    const char *a = line + 8;
    while (*a == ' ') a++;
    if (!strcmp(a, "CLEAR")) { airTOff = 0; lsPrefs.putFloat("toff", 0); Serial.println("CAL AIRT CLEARED OK"); }
    else {
      float ref = atof(a), sum = 0, t, h;
      int n = 0;
      for (int k = 0; k < 5; k++) { if (readAir(t, h)) { sum += t; n++; } delay(1000); }
      float off = n ? ref - sum / n : 0;
      if (!*a || ref < -10 || ref > 50) Serial.println("CAL AIRT FAIL reason=usage (CAL AIRT <reference C> or CAL AIRT CLEAR)");
      else if (!n) Serial.println("CAL AIRT FAIL reason=no_air_reading");
      else if (off < -20 || off > 5) Serial.printf("CAL AIRT FAIL reason=out_of_range offset=%+.2f measured=%.2f ref=%.2f\n", off, sum / n, ref);
      else { airTOff = off; lsPrefs.putFloat("toff", off); Serial.printf("CAL AIRT PASS offset=%+.2f measured=%.2f ref=%.2f saved\n", off, sum / n, ref); }
    }
  }
  else if (!strcmp(line, "CAL AIR"))   { if (measurePoint("AIR", pendAir))     { if (pendWater) finishCal(pendAir, pendWater); } else pendAir = 0; }
  else if (!strcmp(line, "CAL WATER")) { if (measurePoint("WATER", pendWater)) { if (pendAir) finishCal(pendAir, pendWater); } else pendWater = 0; }
  else if (sscanf(line, "CAL SET %u %u", &a, &w) == 2) finishCal((uint16_t)a, (uint16_t)w);
  else if (!strcmp(line, "CAL CLEAR")) { storeRemove(CAL_FILE); calOk = false; pendAir = pendWater = 0; Serial.println("CAL CLEARED OK"); }
  else if (!strcmp(line, "FAST"))      { fastUntil = millis() + FAST_FOR_MS; Serial.printf("FAST interval_ms=%lu for_s=%lu OK\n", (unsigned long)FAST_REPORT_MS, (unsigned long)(FAST_FOR_MS / 1000)); }
  else Serial.printf("ERR unknown command: %s\n", line);
}

static void serviceLocalSerial() {
  static char buf[160];                              // PROVISION carries a 43-character secret
  static uint8_t n = 0;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r' || c == '\n') { buf[n] = 0; if (n) localCommand(buf); n = 0; }
    else if (n < sizeof buf - 1) buf[n++] = c;
  }
}

// A reading with no moisture object: the hub board when its electrode isn't fitted (or reads at a rail).
static uint8_t buildAirPacket(uint8_t *b, uint8_t pid, bool airOk, float tempC, float rh, bool luxOk, float lux) {
  uint8_t n = 0;
  b[n++] = 0xD2; b[n++] = 0xFC; b[n++] = 0x40; b[n++] = 0x00; b[n++] = pid;
  if (airOk) {
    int16_t t = (int16_t)lroundf(tempC * 100.0f);
    uint16_t h = (uint16_t)lroundf(rh * 100.0f);
    b[n++] = 0x02; b[n++] = (uint8_t)(t & 0xFF); b[n++] = (uint8_t)((uint16_t)t >> 8);
    b[n++] = 0x03; b[n++] = (uint8_t)(h & 0xFF); b[n++] = (uint8_t)(h >> 8);
  }
  if (luxOk) {
    float lx = lux * 100.0f;
    uint32_t l = lx >= 16777215.0f ? 0xFFFFFFu : (uint32_t)lroundf(lx);
    b[n++] = 0x05; b[n++] = (uint8_t)(l & 0xFF); b[n++] = (uint8_t)(l >> 8); b[n++] = (uint8_t)(l >> 16);
  }
  b[n++] = 0x0C; b[n++] = (uint8_t)(ESP_VDD_MV & 0xFF); b[n++] = (uint8_t)(ESP_VDD_MV >> 8);
  return n;
}
static uint16_t localProbe() { return hubProbe(); }

static void localReading() {
  static uint8_t pid = 0;
  static AirFilter airF = {false, false, 0, 0, 0, 0};
  bool board = lsMask & LS_BOARD;
  uint16_t cap  = localProbe();
  bool probeOk = !board || (cap > 50 && cap < 4050);   // an electrode that isn't fitted reads at a rail
  float tempC = 0, rh = 0;
  bool airRead = false, airOk = false;
  if (hasAirSensor()) {
    airRead = readAir(tempC, rh);
    if (!airRead) localAirFails = localAirFails + 1;
    airOk = airRead && airFilter(airF, tempC, rh);
    if (airOk && board) airCorrect(tempC, rh);      // the hub warms its own air sensor (v0.15.4)
  }
  float lux = 0;
  ledMute = true;                                  // the light sits beside the light sensor: dark while it reads (v0.21.0)
  delay(50);                                       // longer than one tick of the light
  bool luxOk = board ? (vemlOk && vemlLux(lux)) : readLight(lux);
  ledMute = false;
  float uvi = 0;
  bool uvOk = !board && readUV(uvi);
  float soilC = 0, ohms = -1;
  bool soilOk = board && boardSoilTemp(soilC);
  if (board) ohms = boardSoilOhms();
  uint16_t ecUs = ecMicroSiemens(ohms, EC_K_DEFAULT);
  int32_t capPct = calOk ? (int32_t)probeScaleX100(cap) : -1;

  // The node's own packet, decoded by the hub's own parser: identical numbers to a Bluetooth node.
  uint8_t svc[31];
  uint8_t len = probeOk ? buildBTHome(svc, ++pid, airOk, tempC, rh, luxOk, lux, ESP_VDD_MV / 1000.0f, capPct, cap, uvOk, uvi)
                        : buildAirPacket(svc, ++pid, airOk, tempC, rh, luxOk, lux);
  // EC 0 = open: dry soil or out of the pot. The top bit says "not calibrated" (the hub board has no CAL EC yet), as
  // node 0.14.1 does until CAL EC, so the cloud shows the feed level as needing setup instead of reading a guess.
  if (board) len = appendSoil(svc, len, true, ecWire(ecUs, false), soilOk, soilC);
  BTHomePacket p;
  if (parseBTHome(svc + 2, len - 2, p)) handlePacket(localMac, 0, 0, false, p, true);
  uint32_t now = millis();
  localLastDt = localLastAt ? now - localLastAt : 0;
  localLastAt = now;
  localReadings = localReadings + 1;
  localCap = cap;

  // What the "node" reports about itself, in the node's diagnostics format (Diagnostics > Details).
  char dg[160];
  snprintf(dg, sizeof dg, "up=%lu;rst=%s;n=%lu;air=%s;airfail=%lu;light=%s;cal=%d;ivl=%lu", (unsigned long)(now / 1000),
           espResetText(esp_reset_reason()), (unsigned long)localReadings, airSrc, (unsigned long)localAirFails, lightName(),
           calOk ? 1 : 0, (unsigned long)((localFast() ? FAST_REPORT_MS : REPORT_MS) / 1000));
  xSemaphoreTake(lock, portMAX_DELAY);
  int ni = findNode(localMac, false);
  if (ni >= 0) { strlcpy(nodes[ni].diag, dg, sizeof nodes[ni].diag); nodes[ni].diagAt = now | 1; }
  xSemaphoreGive(lock);

  // Same line as a node prints, so tools/factory_cal.py reads the hub the same way.
  char airTxt[48], luxTxt[48], capTxt[32], soilTxt[48] = "";
  if (board) snprintf(soilTxt, sizeof soilTxt, soilOk ? "  soil %.1f C ec %u uS/cm" : "  soil: no temp, ec %u uS/cm", soilOk ? soilC : (float)ecUs, ecUs);
  if (airOk)        snprintf(airTxt, sizeof airTxt, "air %.1f C %.0f%%RH", tempC, rh);
  else if (airRead) snprintf(airTxt, sizeof airTxt, "air: %.1f C %.0f%%RH held (jump)", tempC, rh);
  else              snprintf(airTxt, sizeof airTxt, hasAirSensor() ? "air: %s read failed" : "air: none", airSrc);
  if (board) snprintf(luxTxt, sizeof luxTxt, luxOk ? "light %.0f lux" : "light: none", lux);
  else if (ltrOk) snprintf(luxTxt, sizeof luxTxt, uvOk ? "light %.0f lux uv %.1f" : "light %.0f lux", lux, uvi);
  else if (lsMask & LS_LDR) snprintf(luxTxt, sizeof luxTxt, "light %.0f lux (adc %u)", lux, ldrAdc);
  else snprintf(luxTxt, sizeof luxTxt, "light: none");
  if (!probeOk)         snprintf(capTxt, sizeof capTxt, "electrode: none (%u)", cap);
  else if (capPct >= 0) snprintf(capTxt, sizeof capTxt, "capacitive %4u = %5.1f%%", cap, capPct / 100.0f);
  else                  snprintf(capTxt, sizeof capTxt, "capacitive %4u (uncal)", cap);
  Serial.printf("#%u dt=%lums  %s  %s  %s%s  VDD %.2f V\n", pid, (unsigned long)localLastDt, capTxt, airTxt, luxTxt, soilTxt, ESP_VDD_MV / 1000.0f);
}

static void localTask(void *) {
  uint32_t nextAt = millis() + 5000;                 // first reading 5 s after start
  for (;;) {
    while ((int32_t)(nextAt - millis()) > 0) { serviceLocalSerial(); vTaskDelay(pdMS_TO_TICKS(50)); }
    if (lsMask & LS_ON) localReading();
    // Absolute schedule, like the node: due REPORT_MS after the last one was due, however long this one took.
    uint32_t every = localFast() ? FAST_REPORT_MS : REPORT_MS;
    nextAt += every;
    if ((int32_t)(millis() - nextAt) >= 0) nextAt = millis() + every;   // fell behind (a 10 s calibration, say)
  }
}

static void localStart() {
  // A hub that was never set up looks for the groundwell hub board (v0.15.4): its sensors are on by themselves.
  bool fresh = !cfgPrefs.isKey("hubsens");
  uint8_t mask = fresh ? lsDetectBoard() : cfgPrefs.getUChar("hubsens", HUB_SENSORS_DEFAULT);
  if (fresh && mask) cfgPrefs.putUChar("hubsens", mask);
  lsBegin(mask);
  String a = BLEDevice::getAddress().toString().c_str();
  a.toUpperCase();
  strlcpy(localMac, a.c_str(), sizeof localMac);
  if (mask & LS_ON) {
    if (mask & LS_BOARD) evr(M_SENS, S_ACT_LO, "SENS_CONFIG", "Sensors on this hub's board%s: electrode, soil EC and temperature, air %s, light %s; calibration %s",
                             fresh ? " (found by itself)" : "", airSrc, vemlOk ? "veml6030" : "none", calOk ? "yes" : "no (CAL AIR / CAL WATER)");
    else evr(M_SENS, S_ACT_LO, "SENS_CONFIG", "Sensors wired to this hub: capacitive probe%s%s; air %s, light %s%s; factory calibration %s",
             (mask & LS_DHT) ? ", DHT11" : "", (mask & LS_I2C) ? ", I2C bus" : "",
             airSrc, lightName(), ltrOk ? ", UV ltr390" : "", calOk ? "yes" : "no (run tools/factory_cal.py)");
    if ((mask & LS_I2C) && !shtOk && !ahtOk && !ltrOk) evr(M_SENS, S_WARN_LO, "SENS_NO_I2C", "Sensors wired to this hub: no I2C sensor answered on %s", I2C_PINS);
  }
  // Only when sensors are wired: a hub without them keeps the memory (loop() answers serial commands instead).
  if ((mask & LS_ON) && xTaskCreate(localTask, "gwlocal", 6144, nullptr, 1, nullptr) != pdPASS)
    evr(M_SENS, S_WARN_HI, "SENS_TASK_FAIL", "Sensors wired to this hub: couldn't start their task (out of memory)");
}

// ---------------- setup / loop ----------------
#include "private_hub.h"                           // the private link (v0.24.0)

// Each node's link, for the admin site (v0.24.0): [MAC, 1 private or 0 Bluetooth, heard and lost in the last hour, heard and
// lost in the last day, tries per reading x10, falls back to Bluetooth].
static void linkReport(String &b) {                  // under the lock (the upload snapshot)
  char t[110];
  bool first = true;
  b += ",\"link\":[";
  for (int i = 0; i < MAX_NODES; i++) {
    const Node &n = nodes[i];
    if (!n.used || n.local || !nodeToCloud(n)) continue;
    uint32_t hr = 0, hl = 0, dr = 0, dl = 0;
    for (int k = 0; k < H_SLOTS; k++) { hr += n.hRx[k]; hl += n.hLost[k]; }
    daySum(i, dr, dl);
    const PrivPeer *p = privPeer(n.mac, false);
    snprintf(t, sizeof t, "%s[\"%s\",%d,%lu,%lu,%lu,%lu,%d,%d]", first ? "" : ",", n.mac, nodePriv[i], (unsigned long)hr, (unsigned long)hl, (unsigned long)dr, (unsigned long)dl,
             p && nodePriv[i] ? (int)lroundf(p->tries * 10) : 0, p ? p->falls : 0);
    b += t; first = false;
  }
  b += ']';
}

void setup() {
  Serial.begin(115200);
  delay(300);
  evrInit();                                       // event records, kept across a crash or watchdog reset (v0.13.6)
  {
    esp_reset_reason_t rr = esp_reset_reason();
    bool bad = rr == ESP_RST_PANIC || rr == ESP_RST_INT_WDT || rr == ESP_RST_TASK_WDT || rr == ESP_RST_WDT || rr == ESP_RST_BROWNOUT;
    evr(M_HUB, bad ? S_WARN_HI : S_ACT_HI, "HUB_BOOT", "Hub %s started from slot %s (last reset: %s), boot %u",
        FW_VERSION, slotName(), espResetText(rr), (unsigned)evrs.boot);
    if (evrKept) evr(M_HUB, S_ACT_LO, "EVR_KEPT", "%u records from before this restart are kept below", (unsigned)evrKept);
  }
  lock = xSemaphoreCreateMutex();
  prefs.begin("groundwell", false);
  otaPrefs.begin("gwota", false);
  readCrashDump();                                 // summarise the last crash, if any (v0.12.1)
  trialCheckAtBoot();                              // may switch back to the previous firmware and restart
  loadConfig();
  setLoad();                                       // v0.16.0: settings from the admin site, before Wi-Fi, Bluetooth and the sensors use them
  pinMode(SETUP_BTN_PIN, INPUT_PULLUP);
  pinMode(SETUP_BTN2_PIN, INPUT_PULLUP);
  ledBegin();                                      // the status light (v0.21.0), and D10 high: oscillator off on rev 0.4

#if USE_EXTERNAL_ANTENNA
  pinMode(3, OUTPUT); digitalWrite(3, LOW);    // enable the RF switch
  delay(100);
  pinMode(14, OUTPUT); digitalWrite(14, HIGH); // select the U.FL connector
#endif

  WiFi.mode(WIFI_STA);
  WiFi.setSleep((wifi_ps_type_t)HUB_WIFI_PS);                     // v0.15.6: kept across reconnects; listen interval 0 = every 3rd beacon
  WiFi.onEvent(onWifiDisconnect, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
  hostNameSet();
  WiFi.setHostname(hostNm);
  WiFi.setAutoReconnect(true);
  // Join the strongest access point of the network, every time (v0.13.7). The default fast scan takes the first
  // one it finds: after the mesh's 3 AM restart the hub came back on a far one at -70 dBm instead of -24 dBm.
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN);
  WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  if (cfg.ssid.length()) WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  else openSetup(0, "no Wi-Fi saved yet");
  configTime(0, 0, "pool.ntp.org", "time.google.com");   // UTC timestamps for the cloud

  BLEDevice::init("");
  BLEDevice::setMTU(247);                                           // node updates: bigger packets if the bootloader allows
  notifQ = xQueueCreate(16, sizeof(Notif));
  nodeClient = BLEDevice::createClient();
  scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new ScanCallbacks(), true);   // true = report every advert
  scan->setActiveScan(false);                                       // passive: listen only
  scan->setInterval(HUB_SCAN_INTERVAL_MS);                          // milliseconds (the library converts to 0.625 ms units)
  scan->setWindow(HUB_SCAN_WINDOW_MS);                              // 25% duty (v0.15.6, was 50%): cooler, leaves Wi-Fi radio time
  scanOn();                                   // scan forever in the background
  cpuIdleClock();                                                   // v0.15.6: 80 MHz from here on, 160 for uploads and downloads

  localStart();                                                     // sensors wired to the hub (v0.12), after Bluetooth (its address names them)

  server.on("/", HTTP_GET, handleRoot);
  server.on("/api/live", HTTP_GET, handleLive);
  server.on("/api/history", HTTP_GET, handleHistory);
  server.on("/api/config", HTTP_POST, handleConfig);
  server.on("/api/admin", HTTP_POST, handleAdmin);
  server.on("/setup", HTTP_GET, handleSetupGet);
  server.on("/setup", HTTP_POST, handleSetupSave);
  server.on("/setup/status", HTTP_GET, handleSetupStatus);
  server.on("/setup/rescan", HTTP_POST, handleSetupRescan);
  server.on("/setup/finish", HTTP_POST, handleSetupFinish);
  server.on("/diag", HTTP_GET, handleDiagPage);
  server.on("/api/diag", HTTP_GET, handleDiagApi);
  server.on("/api/diag/check", HTTP_POST, handleDiagCheck);
  server.on("/api/do", HTTP_POST, handleDo);
  server.on("/api/settings", handleSettingsApi);
  { static const char *keep[] = {"X-GW"}; server.collectHeaders(keep, 1); }
  server.on("/update", HTTP_GET, handleUpdatePage);
  server.on("/update", HTTP_POST, handleUpdateDone, handleUpdateUpload);
  server.on("/update/node", HTTP_POST, handleNodeFwDone, handleNodeFwUpload);   // a signed node bundle (v0.14.0)
  server.onNotFound([]() {
    if (fromHotspot()) {                           // phones probing for a captive portal land on the setup page
      server.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/setup");
      server.send(302, "text/plain", "");
      return;
    }
    server.send(404, "text/plain", "not found");
  });
  server.begin();
  lastDayPush = lastUpload = hSlotAt = listenSince = millis();
  {                                                // the node firmware to hand out (v0.14.0): kept in the spare slot, or built in
    char why[48];
    bool kept = nfwLoad(0, why, sizeof why);
    { char w1[48]; if (nfwLoad(1, w1, sizeof w1)) evr(M_UPDATE, S_ACT_LO, "NODE_FW_READY", "Node firmware %s ready (%s, %s)", nfws[1].ver, nfws[1].from, w1); }
    if (nfw.ok) evr(M_UPDATE, S_ACT_LO, "NODE_FW_READY", "Node firmware %s ready (%s, %s)", nfw.ver, nfw.from, why);
    else evr(M_UPDATE, kept ? S_ACT_LO : S_DIAG, "NODE_FW_NONE", "No node firmware (%s): install a release on the cloud dashboard, or upload node-fw.bin on /update", why);
    if (!GW_FW_KEY) evr(M_HUB, S_WARN_LO, "NO_RELEASE_KEY", "Built without the release key: this hub refuses updates from the cloud");
  }
  if (trialActive) Serial.printf("Firmware %s is on trial (%u crashes allowed)\n", FW_VERSION, TRIAL_CRASHES - 1);
  if (!esp_ota_get_next_update_partition(NULL)) Serial.println("WARNING: no second app slot, so over-the-air updates are off. Flash once over USB.");
  startWatchdog();
}

void loop() {
  server.handleClient();
  uint32_t now = millis();
  if (apRetryAt && !apOn && (int32_t)(now - apRetryAt) >= 0) openSetup(0, "retry");
  if (rescanAt && (int32_t)(now - rescanAt) >= 0) {
    rescanAt = 0;
    uint32_t keep = apCloseAt;
    closeSetup();
    openSetup(0, "searching again for networks");    // scans first, then reopens
    apCloseAt = keep;
  }

  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) {
    char down[24] = "";
    if (wifiDownAt) snprintf(down, sizeof down, " after %lu s down", (unsigned long)(sinceMs(now, wifiDownAt) / 1000));
    evr(M_WIFI, S_ACT_HI, "WIFI_UP", "Wi-Fi up%s: %s, %s, channel %d, %d dBm, access point %s", down, WiFi.SSID().c_str(), WiFi.localIP().toString().c_str(),
             (int)WiFi.channel(), (int)WiFi.RSSI(), WiFi.BSSIDstr().c_str());
    Serial.printf("Dashboard: http://%s/  (http://%s.local/)\n", WiFi.localIP().toString().c_str(), hostNm);
    if (!everConnected || setupSt == SETUP_TESTING) ledWorked();   // three blinks: it's on the Wi-Fi
    everConnected = true;
    wifiAuthFails = wifiJoinFails = 0;
    wifiFailReason = 0;
    wifiUps++;
    wifiDownAt = 0;
    if (mdnsUp) MDNS.end();                          // re-announce on the (possibly new) network address
    mdnsUp = MDNS.begin(hostNm);
    if (mdnsUp) MDNS.addService("http", "tcp", 80);
    wifiRebootMark = 0;
  }
  if (!connected && wasConnected) { wifiDownAt = now ? now : 1; evr(M_WIFI, S_WARN_HI, "WIFI_DOWN", "Wi-Fi down"); }
  wasConnected = connected;
  {                                                // the status light (v0.21.0)
    static uint32_t cutAt = 0;
    bool cut = cfg.ssid.length() && everConnected && (!connected || (lastUploadCode < 0 && lastUploadCode != -100 && uploadFailStreak >= 3));
    if (!cut) cutAt = 0; else if (!cutAt) cutAt = now | 1;
    bool installing = false;
    if (jobBusy) for (const Node &n : nodes) if (n.used && n.updating) installing = true;   // a routine check stays dark
    bool buttonWindow = apCloseAt && (int32_t)(apCloseAt - now) > 0;
    bool joining = setupSt == SETUP_TESTING || (cfg.ssid.length() && !everConnected && !apOn);
    bool asking = apOn && setupSt != SETUP_OK && (!connected || buttonWindow);
    ledShow = ledPick(installing, joining, asking, pairLeftS() > 0, cutAt ? sinceMs(now, cutAt) : 0);
  }

  // Online/offline events per node (not while the scan is paused for a node job or an update)
  static uint32_t lastOnlineCheck = 0;
  if (now - lastOnlineCheck >= 1000 && !jobBusy && !otaBusy) {
    lastOnlineCheck = now;
    char went[MAX_NODES][18]; bool up[MAX_NODES]; int nw = 0;
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used && nodes[i].firstSeen) {
      bool on = sinceMs(millis(), nodes[i].lastSeen) < staleFor(i);   // millis() under the lock (v0.12.2)
      if (on != nodes[i].online) { nodes[i].online = on; strlcpy(went[nw], nodes[i].mac, 18); up[nw++] = on; }
    }
    xSemaphoreGive(lock);
    for (int k = 0; k < nw; k++) evr(M_NODE, up[k] ? S_ACT_HI : S_WARN_HI, up[k] ? "NODE_ONLINE" : "NODE_OFFLINE", up[k] ? "Node %s online" : "Node %s offline (nothing heard for %lu s)", went[k], (unsigned long)(STALE_MS / 1000));
  }
  trialMaybeConfirm();
  privLoop();                                      // v0.24.0
  nodeUpdaterLoop();
  cloudFwLoop();                                   // a release asked for on the cloud dashboard (v0.14.0)

  // A health record every 6 h (v0.13.6): the state of each module, so the records show how the hub held up.
  static uint32_t lastHealth = 0;
  if (now - lastHealth >= 6UL * 3600 * 1000) {
    lastHealth = now;
    int on = 0, all = 0;
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used && !nodes[i].local) { all++; if (sinceMs(millis(), nodes[i].lastSeen) < staleFor(i)) on++; }
    xSemaphoreGive(lock);
    if (now > 60000) evr(M_HUB, S_ACT_LO, "HEALTH", "Up %lu h; %lu KB free (low %lu); Wi-Fi %s %d dBm; nodes %d of %d on; uploads %lu OK, %lu failed",
                         (unsigned long)(now / 3600000), (unsigned long)(ESP.getFreeHeap() / 1024), (unsigned long)(ESP.getMinFreeHeap() / 1024),
                         connected ? "up" : "down", connected ? (int)WiFi.RSSI() : 0, on, all, (unsigned long)uploadsOk, (unsigned long)uploadsFail);
  }

  // Setup hotspot: open when no Wi-Fi is saved, when the saved one isn't found after power-up, or when the
  // BOOT button is held for 3 s. Wi-Fi retries pause while a phone is on it (they would knock it off).
  // The button (v0.15.6), BOOT or the case button: click to restart, hold 3 s for the hotspot, 10 s for a factory reset.
  static BtnState btn = {};
  switch (btn.step(digitalRead(SETUP_BTN_PIN) == LOW || digitalRead(SETUP_BTN2_PIN) == LOW, false, now)) {
    case BTN_MARK_HOLD: ledBlink(1); break;          // 3 s: let go now for the hotspot
    case BTN_MARK_LONG: ledBlink(2); break;          // 10 s: let go now for a factory reset
    case BTN_CLICK:     buttonRestart(false); break;
    case BTN_DOUBLE:                                 // v0.23.0: "it's me": the app shows this hub
      hubPressAt = millis() | 1; hubPressTold = false; pressPending = true;
      evr(M_HUB, S_ACT_LO, "HUB_ITS_ME", "Button: double click, it's me");
      ledGlow();
      break;
    case BTN_HOLD:      openSetup(SETUP_OPEN_MS, "button"); break;
    case BTN_LONG:      buttonRestart(true); break;
    default: break;
  }
  if (!apOn && !everConnected && cfg.ssid.length() && (now >= SETUP_AFTER_MS || wifiAuthFails >= 3))
    openSetup(0, wifiAuthFails >= 3 ? "saved Wi-Fi refused the password" : "saved Wi-Fi not found");
  if (setupBeginAt && (int32_t)(now - setupBeginAt) >= 0) { setupBeginAt = 0; setupTestStart(); }
  if (setupSt == SETUP_TESTING && setupStAt) {
    if (connected) {
      setupSt = SETUP_OK;
      apCloseAt = (now + 600000) | 1;                // the hotspot stays 10 minutes for "Finish setup"
      evr(M_WIFI, S_ACT_HI, "SETUP_WIFI_OK", "Setup page: joined %s", cfg.ssid.c_str());
    } else if (sinceMs(now, setupStAt) > SETUP_TEST_MS || wifiAuthFails >= 2) {
      setupSt = SETUP_FAIL;
      WiFi.disconnect(false);
      evr(M_WIFI, S_WARN_LO, "SETUP_WIFI_FAIL", "Setup page: couldn't join %s (reason %u)", cfg.ssid.c_str(), (unsigned)wifiFailReason);
    }
  }
  if (setupFinishAt && (int32_t)(now - setupFinishAt) >= 0) {
    setupFinishAt = 0;
    setupSt = SETUP_IDLE;
    if (setupNeedRestart) { delay(200); ESP.restart(); }
    closeSetup();
  }
  int apClients = apOn ? WiFi.softAPgetStationNum() : 0;
  if (apOn && apClients && !connected && cfg.ssid.length() && !staPaused && setupSt != SETUP_TESTING) {
    staPaused = true;
    WiFi.setAutoReconnect(false);
    WiFi.disconnect();
    Serial.println("Setup page in use: Wi-Fi retries paused");
  }
  if (staPaused && !apClients) {
    staPaused = false;
    WiFi.setAutoReconnect(true);
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  }
  if (apOn) {
    if (apClients) apIdleSince = 0; else if (!apIdleSince) apIdleSince = now ? now : 1;
    bool buttonWindow = apCloseAt && (int32_t)(apCloseAt - now) > 0;
    if (connected && !buttonWindow && apIdleSince && now - apIdleSince >= 120000) closeSetup();
  }

  // Wi-Fi watchdog. Auto-reconnect handles short drops, but when the router or mesh disappears for minutes
  // (a nightly reboot, say) the ESP32 can stop retrying. Start over every 30 s until it's back; after 30 min,
  // restart the hub once. Readings keep queuing in RAM meanwhile and upload when Wi-Fi returns.
  static uint32_t downSince = 0, lastKick = 0;
  if (connected || !cfg.ssid.length() || staPaused) downSince = 0;
  else {
    if (!downSince) downSince = lastKick = now ? now : 1;
    if (now - lastKick >= WIFI_RETRY_MS) {
      lastKick = now;
      Serial.printf("Wi-Fi down %lu s: reconnecting\n", (unsigned long)((now - downSince) / 1000));
      WiFi.disconnect();
      WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
    }
    if (now - downSince >= WIFI_REBOOT_MS && wifiRebootMark != WIFI_REBOOT_MAGIC && !apOn) {
      evr(M_HUB, S_FATAL, "WIFI_REBOOT", "Wi-Fi down 30 min: restarting the hub (once per outage)");
      wifiRebootMark = WIFI_REBOOT_MAGIC;
      delay(200);
      ESP.restart();
    }
  }

  // Wi-Fi up, but nothing gets through (v0.13.7). On 2026-11-29 the hub stopped answering and stopped sending
  // at 05:24 without crashing, and stayed that way until it was restarted by hand at 10:46. Wi-Fi can report
  // "connected" while no traffic passes, and nothing above acts on that. The sign: uploads failing with no reply
  // at all (a network error, not an HTTP error from the cloud). Reconnect every 10 min; after 30 min, restart the
  // hub (the readings waiting in memory are lost then). If that didn't help, the next restart waits 6 hours.
  static uint32_t netBadSince = 0, lastNetKick = 0;
  static uint8_t netKicks = 0;
  bool netErr = connected && lastUploadCode < 0 && lastUploadCode != -100 && uploadFailStreak >= 3;
  if (lastUploadGood) { netRebootMark = 0; netKicks = 0; }
  uint8_t net = netStep(now, lastUploadGood, netErr, netRebootMark == NET_REBOOT_MAGIC, NET_KICK_MS, NET_REBOOT_MS, netBadSince, lastNetKick);
  if (net == NET_KICK) {
    evr(M_WIFI, S_WARN_HI, "NET_STUCK", "Wi-Fi up, but nothing gets through for %lu min (%u uploads failed: %s): reconnecting",
        (unsigned long)((now - netBadSince) / 60000), (unsigned)uploadFailStreak, lastUploadErr);
    bool full = ++netKicks > 1 && !apOn;             // a plain reconnect didn't help: Wi-Fi off and on
    WiFi.disconnect(full);
    if (full) { delay(300); WiFi.setHostname(hostNm); WiFi.mode(WIFI_STA); WiFi.setSleep((wifi_ps_type_t)HUB_WIFI_PS); }
    WiFi.begin(cfg.ssid.c_str(), cfg.pass.c_str());
  } else if (net == NET_RESTART && !otaBusy && !jobBusy) {
    netRebootMark = NET_REBOOT_MAGIC;
    evr(M_HUB, S_FATAL, "NET_REBOOT", "Nothing has got through for %lu min (%s): restarting the hub",
        (unsigned long)((now - netBadSince) / 60000), lastUploadErr);
    delay(200);
    ESP.restart();
  }

  // The scan result list is cleared during each upload pause (every 30 s), while the scan is stopped.
  // Bluetooth device list (v0.12.1): the library stores every device it hears, with no limit, until cleared.
  // Clear it every 10 s (only safe while the scan is stopped), so a busy room can't use up the memory.
  static uint32_t lastScanClear = 0;
  if (now - lastScanClear >= SCAN_CLEAR_MS && !jobBusy && !otaBusy && listenMode != LISTEN_REST) {
    lastScanClear = now;
    scan->stop();
    delay(5);                                      // a Bluetooth event already in progress finishes first
    scan->clearResults();
    scanOn();
    scanClears++;
  }
  if (!(lsMask & LS_ON) && Serial.available()) serviceLocalSerial();   // no sensor task: still answer serial commands
  if (now - lastDayPush >= DAY_BUCKET_MS) pushDay();
  if (now - hSlotAt >= H_SLOT_MS) rotateHealthSlot();
  // Listen when a reading is due, rest in between (v0.19.0). An upload holds the loop and the radio for seconds, so one
  // that is due waits for that reading too, 12 s at most.
  static uint32_t lastDueLook = 0, heldAt = 0;
  static bool dueSoon = false;
  if (now - lastDueLook >= 100) {
    lastDueLook = now;
    bool contact = false;
    for (const Hand &h : hands) if (h.used && h.op == 't') contact = true;
    xSemaphoreTake(lock, portMAX_DELAY);
    uint8_t want = listenWant(now, contact);
    dueSoon = anyDue(now, 6000, 6500, false);   // a private reading comes 2.5 s after its moment
    xSemaphoreGive(lock);
    if (want != listenMode && !jobBusy && !otaBusy) {
      listenOnMs += listenedMs(now);
      listenSince = now;
      if (want == LISTEN_HARD) listenHardN++;
      scan->stop();
      delay(5);
      listenMode = want;
      if (want == LISTEN_REST) scan->clearResults();
      scan->setWindow(scanWindow());
      scanOn();
    }
  }
  static uint32_t lastTemp = 0;
  if (!lastTemp || now - lastTemp >= 15000) {
    lastTemp = now ? now : 1;
    float t = temperatureRead();
    if (t > -40 && t < 125) chipC = isnan(chipC) ? t : chipC + (t - chipC) / 8;
  }
  if (jobBusy || otaBusy || !uploadDue(now, connected)) heldAt = 0;
  else if (dueSoon && (!heldAt || now - heldAt < 12000)) { if (!heldAt) heldAt = now ? now : 1; }
  else { heldAt = 0; lastUpload = now; uploadSoon = false; uploadBatch(); }   // waits for a node job, then goes at once (v0.17.0)
  if (doReset == 2 && !jobBusy && !otaBusy) {        // v0.20.0
    factoryReset();
    evr(M_HUB, S_ACT_HI, "FACTORY_RESET", "Admin site: factory reset (Wi-Fi and settings cleared; identity, node links and calibration kept)");
    delay(300);
    ESP.restart();
  }
  if (doRestartAt && (int32_t)(now - doRestartAt) >= 0 && !jobBusy && !otaBusy) { delay(100); ESP.restart(); }
  setTrialLoop();                                  // v0.16.0: keep or roll back settings on trial

  static uint32_t lastPrint = 0;
  if (now - lastPrint >= 10000) {
    lastPrint = now;
    Serial.printf("[%s %s] ", connected ? "WiFi OK" : "WiFi down", connected ? WiFi.localIP().toString().c_str() : "");
    xSemaphoreTake(lock, portMAX_DELAY);
    int shown = 0;
    for (int i = 0; i < MAX_SENSORS; i++) if (sensors[i].used) {
      Serial.printf("%s=%u  ", sensors[i].name, sensors[i].raw);
      shown++;
    }
    xSemaphoreGive(lock);
    Serial.printf(shown ? "| BLE %u heard, %u new" : "no nodes heard yet (BLE %u heard, %u new)", (unsigned)advHeard, (unsigned)advFresh);
    xSemaphoreTake(lock, portMAX_DELAY);
    for (int i = 0; i < MAX_NODES; i++) if (nodes[i].used && nodes[i].ivlMs)
      Serial.printf(" | node %s every %.1f s%s, lost %lu of %lu", nodes[i].mac + 12, nodes[i].ivlMs / 1000.0f, nodePriv[i] ? " private" : "", (unsigned long)nodes[i].lost, (unsigned long)(nodes[i].lost + nodes[i].rx));
    xSemaphoreGive(lock);
    if (PRIVATE_HUB) Serial.printf(" | private link %s, %lu good, %lu not ours", privMode == PRIV_HIGH ? "high" : privMode == PRIV_LOW ? "low" : "off", (unsigned long)privGood, (unsigned long)(privBad + privOther));
    Serial.println();
    advHeard = advFresh = 0;
  }
#if GW_CRASH_TEST
  if (now > 20000) { Serial.println("Crash test build: crashing on purpose"); delay(50); abort(); }
#endif
  delay(apOn ? 2 : 10);                              // v0.19.0, was 2: the setup hotspot answers quicker with 2
}
