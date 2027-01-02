# Testing the private link

Two kinds of test. The **computer tests** run by themselves on every build. The **bench cases** run on real boards with `tools/link_cases.py`, which says what to do, watches both boards over USB, and decides pass or fail.

## Run the bench cases

1. Hub 0.24.1 or later and node 0.21.2 or later, both on USB. No coin cell in the node.
2. Put `link_cases.py` and `gw_log.py` in the same folder. Close every serial monitor, `gw_log.py` too.
3. `python link_cases.py` shows the list. Type a name, or several with commas.
   - `python link_cases.py --auto` runs the ones that need nobody: about 75 minutes.
   - `python link_cases.py --report` shows the results so far. They are kept in `link-tests.csv`.
4. Start with `versions`, then `setup`. End with `finish`.

While testing, the node sends a reading every 20 seconds instead of every minute, so a case takes a third of the time.

## The cases

| Customer does or has | Case | Time | Passes when |
|---|---|---|---|
| Normal use | `close` | 10 min | at most 1 of 30 readings lost, 2.5 tries or fewer |
| Streams video next to the hub | `busywifi` | 10 min | at most 2 lost, and the hub's own page still loads |
| Farthest room, wet pot, metal shelf | `spot` | 2 h each | private loses no more than Bluetooth there (1 point of margin) |
| Nearly empty coin cell | `spot` with an old cell | 2 h | same. The result shows the battery voltage |
| Several plants | `many` | 30 min | each node loses 3% or less |
| A neighbor with groundwell | `close`, with a second hub and node running next to it | 10 min | same as `close` |
| Presses the button | `click`, `ping`, `fast` | 40 min | the hub hears it, and the node goes private again by itself |
| Changes the battery | `nodepower` | 11 min | private again within 13 min |
| Unplugs the hub for a moment | `hubblink` | 8 min | no more readings lost after it is back |
| Unplugs the hub for longer | `hubout` | 20 min | the node goes to Bluetooth and the hub finds it within 7 min |
| The link breaks, and nobody helps | `recover` | 40 min | the node is private again by itself |
| Router restarts, internet out | `router` | 20 min | readings keep coming, and all are uploaded afterwards |
| Daily check by the hub | `checknow` | 8 min | the node comes over to Bluetooth and goes back |
| A setting changed in the app | `setting` | 15 min | it is in force. Needs the admin page that knows the private link |
| Firmware update | `update` | 25 min | the new version runs, and the node is private again |
| Power cut during an update | `updatecut` | 40 min | the node survives and takes the update |
| Link switched off and on | `switchoff` | 13 min | Bluetooth, then private again |
| Weeks of normal use | `soak --hours 8` | a night | 1% lost or less, no crash, uploads go on |

`spot` compares the two links fairly: the node takes 10 minutes on each in turn ("private" set to 2), in the same place, on the same cell. It needs 100 readings on each, which is about 2 hours 15 minutes.

## What the computer tests cover

| File | Covers |
|---|---|
| `tools/link_test.cpp` | encryption, tampered and replayed frames, a neighbor's key, when to listen, when to change radio |
| `tools/private_sim.cpp` | days of running: 1 to 8 nodes, weak signal, hub restarts and outages, an older hub, slow readings, and up to 16 nodes that send in the same instant |
| `tools/hub_packet_test.cpp` | counting readings heard and lost |
| `tools/link_cases_test.py` | the bench script itself, against a pretend hub and node |

## Not covered yet

- **More than 2 or 3 real nodes at once.** 8 and 16 are simulated only.
- **Battery life.** It needs a current meter (PPK2). By calculation: better with a good signal, worse with a poor one.
- **Other homes.** Every result so far is from one house with one router.
- **Heat, cold and damp.** The radio's clock drifts with temperature.
- **DVT1 boards.** Another antenna and another case: repeat `close` and `spot` on them.
- **Faked answers and old recordings played back.** Known gaps, to be closed before customers (see `PRIVATE_LINK.md`).
- **A reading that gets no answer is dropped.** It isn't sent again with the next one yet.
