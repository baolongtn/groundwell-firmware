## What changed

**Hub 0.24.1 and node 0.21.6: the private link, as a trial**
- Node 0.21.6: the same code as 0.21.5, to test an update over the air from it on USB.
- Node 0.21.5: a node on USB no longer freezes after an update over the air. An update from 0.21.3 or 0.21.4 still does: press its reset button once.
- Node 0.21.4: a reading in the dark takes 1 s instead of 5. At night, private readings went out late and bunched together.
- Node 0.21.3: on USB, the computer finds the node again after an update over the air. Before, its port was there but hung until the node restarted.
- Readings can go over the product's own encrypted radio link, and the hub answers each one. It is off until you switch it on (admin site > hub > Settings): the hub first, then each node.
- Bluetooth stays for pairing, settings and updates, and as the way back: after 3 readings without an answer a node returns to it by itself.
- The admin site shows how many readings each node lost in the last hour and day, on either link. Needs the cloud update that goes with it.
- A hub finds a missing node again, also when it only reads every 30 minutes.
- With the trial off, nodes work exactly as on 0.20.0.

**Hub 0.23.0 and node 0.20.0: "it's me"**
- Double click a sensor's button. It glows once, and the app opens that plant and can send you a notification. The hub's own button does the same for the hub.
- In the app, "Which sensor is this?" makes the hub listen closely for 2 minutes, so the answer comes within seconds. Without it, it can take until the sensor's next reading, up to a minute.
- A single click still restarts, 0.6 s after you let go, once it is clear no second click is coming. Holding 3 s and 10 s works as before.
- Needs the cloud update that goes with it. Older hubs ignore the double click.

**Hub 0.22.0: one release for EVT1 and DVT1 nodes**
- A release now carries the node firmware for both boards. Press Update once: each hub gives each node the build for its board.
- The hub fetches the DVT1 build only once it has a DVT1 node.
- Nothing changes on EVT1 nodes: node firmware stays 0.19.0.

**Hub 0.21.0 and node 0.19.0: install both, and change the coin cells of EVT1 nodes afterwards**
- Fixes a battery drain on EVT1 boards. An unused 24 MHz oscillator was powered all the time, about 6 mA by the board's design figure. It is now off, on nodes and on hubs.
- Hub: a button restart no longer drops USB, so the serial port keeps working on Windows.
- A status light, dark in normal running. Hub: slow blink, its setup hotspot is open; fast blink, joining Wi-Fi or installing; double blink, listening for a new sensor; three quick blinks, it worked; one long blink every 10 s, cut off for 10 minutes.
- Node: a double flash every 2 s while it waits for a hub, for 10 minutes at most, and one flash at each fast reading. Its button now answers in green only: one blink at 3 s, two at 10 s, three for a factory reset.
- The hub's firmware downloads survive a bad connection: a download that stalls goes on where it stopped. After a failure the hub tries again in 5 minutes, and "Try again" on the admin site starts it at its next upload.

**Hub 0.20.0 and node 0.18.0**
- Factory reset from the admin site (Platform > Data, or a hub's Owner and support tab). A node forgets its hub and its settings and is a new sensor again. A hub forgets its Wi-Fi and opens its setup hotspot. Factory calibration stays, and so do a hub's serial and linked nodes. Holding the button for 10 seconds still does the same.
- A node is only reset by the hub it is linked to, after that hub has proved its link.

**Hub 0.19.2 and node 0.17.2**
- A click of SW1 now acts like the XIAO's reset button on USB too: the serial port goes away and comes back. Before, the computer could lose the board until you unplugged it. Nothing else changes.

**Node 0.17.1 (EVT1): install this one.** In 0.17.0 a linked node sent only one reading in ten. The other nine were refused by its radio and lost.

**Hub 0.19.1**
- Finishes node updates. A Bluetooth link could get stuck on the hub after an update, so the node was never confirmed and showed as "Updating" for good.
- No longer restarts by mistake after three failed uploads.
- Keeps trying when Wi-Fi is up but nothing gets through: it turns Wi-Fi off and on, and restarts again every 6 hours.
- The setup page gives a Wi-Fi its full time to connect.

**Hub 0.19.0**
- Runs cooler: its Bluetooth receiver rests between readings. It listens when a node is due, while you add a sensor, and while a node is missing.
- Shows the chip's temperature on its page (Details) and on the admin site.
- Set the hub's own air correction again after this update: it will warm its air sensor less.
- A node you move or reset is noticed within a couple of minutes. Another hub's node nearby shows within 10 minutes.

**Hub 0.18.0**
- Never connects to another hub's node. It shows it as nearby and keeps no readings from it. Moving a node still works: use Move on the admin site, or hold its button 10 s and add it.
- Listens hard at the moment its own nodes are due, so they can send less.
- New page at http://gw-0001.local: Health (what is wrong and what to do), Sensors, Nodes, Log, Details, Settings, and a debug file to download. It replaces the dashboard and /diag.
- A node of its own is dropped only after two refusals, never after a lost connection.

**Node 0.17.0 (EVT1)**
- Opens up to its hub every 10 minutes, not at every reading.
- No more 10 minutes of nonstop broadcasting after a restart.
- 16 copies of each reading, not 24.

**Good to know:** a check, a move or an update of a node now starts within 10 minutes. Click its SW1 button to make it at once. Update the hub before the nodes (the hub does this by itself).

**During a node update** the node is dark and quiet for 2 to 3 minutes, then blinks green 6 times.

