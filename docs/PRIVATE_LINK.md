# The private link (node 0.21.0, hub 0.24.0)

Readings can go from node to hub over the product's own radio link (IEEE 802.15.4, channel 25) instead of Bluetooth. It is a trial: **off by default**, and switched on per hub and per node from the admin site.

## What goes where

| | Private link on | Private link off |
|---|---|---|
| Readings | private, encrypted, repeated until the hub answers | Bluetooth, 16 copies, no answer |
| Pairing, daily check, settings, updates | Bluetooth | Bluetooth |
| If it fails | 3 readings with no answer: back to Bluetooth by itself | |

So Bluetooth is not gone yet. It is the way in, and the safety net.

## How it works

- A reading goes out 2.5 s after its moment in the schedule. The hub answers each copy it hears. No answer: 3 quick repeats, then about one every 0.3 s, 16 copies at most in 3.7 s. Each wait has a part picked by chance, so two nodes that send in the same instant don't meet again at every repeat. A reading with no answer at all is dropped.
- The hub has one antenna for Wi-Fi, Bluetooth and this. It gives the private link first place only from just before a node is due until its reading is in. That is under 1% of the time for one node and about 4% for eight.
- The node's radio can't do both, so it restarts to change over. That takes about a second and it keeps its place in the schedule. Every other start (battery, button, crash) opens Bluetooth first.
- When the hub needs the node (daily check, a setting, an update), its answer says so. The node opens Bluetooth, and goes private again 3 minutes after the hub was in.
- After falling back, a node stays on Bluetooth for 30 minutes, then 2, 6 and 12 hours while the private link keeps failing.
- Any press of the button, and FAST, moves it to Bluetooth.

## Switch it on

Admin site > the hub > Settings. **Hub first**, then each node: "Private link (trial)" = 1. A node changes over within about 10 minutes. To go back: nodes to 0 first, then the hub. Over USB: `CFG SET private 1`, on the hub first, then on the node.

## See how it does

- Admin site > the hub > Traffic: readings lost in the last hour and day, tries per reading, and whether it went back to Bluetooth.
- Hub, on USB: `node ... private, lost 2 of 1440` in the line it prints, and `NODE_PRIVATE`, `NODE_ASKED_OVER` events.
- Node, on USB: `Private link: #12 answered on try 1` for each reading. `INFO` adds `sent`, `answered`, `missed`, `busy`.
- Both at once, to a file, overnight: `python tools/gw_log.py --hub COM23 --node COM30`. Type `node INFO` or `hub CFG SET private 1` in its window to talk to a board.

## Before it ships to customers

- The hub's answer isn't encrypted (the radio makes it by itself). Someone nearby with the right radio could fake one, and the node would think a reading arrived.
- A hub remembers a node's last 4 starts. A recording from before that could be played back as an old reading.
- Bluetooth can only go once pairing and updates run over the private link too. That needs a new bootloader on the node.

## Tests

The cases to run on real boards, and what isn't covered: [PRIVATE_LINK_TESTS.md](PRIVATE_LINK_TESTS.md).

- `tools/link_test.cpp`: the frame, the encryption against mbedTLS, tampering and playback, when the hub listens, when the node changes over.
- `tools/private_sim.cpp`: days of running in seconds, with the hub's real code against model nodes: eight nodes, weak signal, hub restarts and outages, an older hub, slow readings. It must lose no more than Bluetooth does in the same spot.
