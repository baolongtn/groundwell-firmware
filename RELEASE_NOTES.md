## What changed

**Hub 0.17.0**
- Its own name on the network: http://gw-0001.local, and gw-0001 in the router's list. Two hubs no longer share plants.local.
- Uploads keep their 2 minute pace. One that came due during a node check or update used to be skipped.
- Live readings: while the hub's page is open on the admin site, readings arrive within seconds.
- Reports its Wi-Fi signal, memory, uptime and every node it hears, linked or not.
- Takes Blink, Check nodes and Restart from the admin site.
- Finds an updating node about 30 seconds sooner.
- Removed to make room: Arduino IDE uploads over Wi-Fi, and the breadboard sensors wired to a hub (DHT11, photoresistor).

**Node 0.16.0 (EVT1)**
- The green light says what happened: 1 blink it started, 3 its hub linked it, 6 it started on new firmware.

**During a node update** the node is dark and quiet for 2 to 3 minutes. Don't press its button. This update installs from the version before, so the 6 blinks at the end are the first sign you will see.

