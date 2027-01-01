# Link trial: Bluetooth against a private link

Does a private radio link (IEEE 802.15.4, the radio Zigbee and Thread use) lose fewer readings than today's Bluetooth
broadcasts, in the same place at the same time? These are test builds, on branch `link-trial` only. Nothing is released.

**Not run on real hardware yet.** The counting, the node's way in and out, and the file checks are tested on a computer.

| File | For |
|---|---|
| `node-link-trial.bin` | the node, over Bluetooth, through the hub's `/update` page (signed) |
| `hub-link-trial.bin` | the hub, over Wi-Fi, same page |
| `node-link-trial.uf2` | the node over USB, only if something goes wrong |

Get them from the newest "link trial" run under Actions: the file `link-trial` at the bottom of the page.

## What you need
- GW-0002, and a spare EVT1 node linked to it, with a fresh coin cell. Not E0:B6: it stays on GW-0001.
- An update password on GW-0002 (its `/setup` page). The user name is `admin`.

## Start
1. Open `http://gw-0002.local/update`. Under **Nodes**, upload `node-link-trial.bin`.
2. Click the node's button. The hub sends the file over Bluetooth, about 4 minutes. Wait until the hub's Nodes page shows
   the node on **0.20.0.2-evt1**. Until the trial starts it works as a normal node.
3. Only then: same `/update` page, at the top, upload `hub-link-trial.bin`. (It takes the place the node file was kept in.)
4. Open `http://gw-trial.local` (or the hub's old IP address). Click the node's button. It calls the hub and joins within
   20 seconds. Without a click it calls every 15 minutes.

While the trial runs, the node sends counters, not plant readings, and GW-0002 looks offline on the admin site.

## Test
- Leave the node about 6 hours or more at each spot. Type the spot's name on the page before you move it.
- Spots: same room, one wall, two walls, the farthest place a customer would use, and in a wet pot.
- The page says "Not enough readings yet" until both links have 300.
- Results sit in memory: a power cut on the hub loses the spot that is running. Finished spots are kept.

**Pass:** private loses no more readings than Bluetooth at every spot, with the Wi-Fi quiet and busy.

## Go back
1. On the page: **Download the numbers**, then **Back to normal firmware**. The hub tells the node first, then restarts
   on its normal firmware. Keep the node in range.
2. The node restarts as a normal node and gives its version as 0.19.9. The hub sends it the normal node firmware over
   Bluetooth as soon as it has the file. If a release is installed from the admin site, the hub fetches it by itself. If
   not, upload `node-fw.bin` from the latest release on `/update`.

Calibration, settings and the link to the hub stay.

## If something goes wrong
- **The node didn't hear "go back":** click its button near the hub. It looks for the trial hub for 3 minutes, finds none,
  and goes back. Without a click it does so after 12 hours.
- **The trial hub never starts:** after about 8 hours the node stops calling and asks for the normal firmware.
- **The hub page is out of reach:** hold the hub's button 10 seconds. If the hub crashes 3 times it goes back by itself.
- **The node is dead:** coin cell out, USB in, double click the XIAO's reset button, copy `GroundwellNode-evt1.uf2` to the
  drive. Never have the coin cell in with USB plugged in.
