/*
  groundwell link trial, hub side. A TEST BUILD, not hub firmware: it reads no plants and sends nothing to the cloud.

  It listens to the trial node (node firmware 0.20.0.2, node/GroundwellNode/link_trial.h) over Bluetooth and over a private IEEE 802.15.4 link, in turns of 3 minutes,
  and counts the readings each one loses. Every other pair of turns it also loads its own Wi-Fi (320 kbit/s), because Wi-Fi,
  Bluetooth and 802.15.4 share one radio in the ESP32-C6. Bluetooth listens 75% of the time, which is what hub 0.18.0 and
  later do when a reading is due; Wi-Fi power saving and the 80 MHz clock are the hub's own.

  Put it on a spare hub through the hub's own page (/update): it then sits in the spare slot and the normal firmware stays in
  the other one. Until a node calls, it waits on the private link. "Back to normal firmware" on the page, or holding the
  button 10 s, ends the trial: it tells the node to go back (the "frame pending" bit in the radio's answers), waits until
  the node has left, 3 minutes at most, and switches back. Crashing three times switches back at once. It reads the saved Wi-Fi and writes only its own results ("gwtrial", cleared on the way back) and the update note.

  Page: http://gw-trial.local or the hub's IP address. Serial (115200) prints one line per turn.
*/
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <BLEDevice.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
extern "C" {
#include <esp_coex_i154.h>                         // it has no C++ guard of its own
}
#include <esp_ieee802154.h>
#include <hal/ieee802154_ll.h>
#include <esp_coexist.h>
#include <esp_ota_ops.h>
#include <esp_mac.h>
#include "trial_packet.h"
#include "trial_stats.h"

static const uint32_t TURN_MS = 183700;              // not a whole number of the node's 10 s cycles, or the same reading would fall on every change
static const uint32_t SHORT_MS = 43700;              // the first 8 turns are short: every switch is tried within 6 minutes
static uint32_t turnMs = SHORT_MS, turnsDone = 0;
static const int      BTN1 = BOOT_PIN, BTN2 = D9;
static const char    *BUILD = "link trial 6";

struct Heard { uint8_t link; GtMsg m; int8_t rssi; uint32_t ms; uint8_t raw[1 + 9 + GT_LEN + 2]; };   // raw: a private frame as it came
static QueueHandle_t q;
static volatile uint32_t rx154 = 0, rx154Other = 0, rxBle = 0;
static TrialStats st;
static BLEScan *scan;
static WebServer server(80);
static WiFiUDP udp;
static uint32_t turnN = 0, turnAt = 0, runAt = 0;
static uint8_t  nowLink = GL_NONE, nowBusy = 0;
static bool     waiting = true;                    // no node has joined yet: stay on the private link, where nodes call
static uint32_t backAt = 0, backHeard = 0;         // going back: since when, and the last frame from a node since then
static String   backNote;
static String   spot = "first spot";
// Settings of the private link, all at high priority (trial 4 showed that helps). The tuning looks for what is left:
//   wake at once: when Wi-Fi takes the antenna, the radio stops listening and Espressif's driver doesn't ask to be told, so
//                 it may stay deaf until something else restarts it. Here it is told, and listens again at once.
//   Bluetooth off: others saw this chip's receiving stall while its Bluetooth was on but idle. A private hub has none.
//   take turns:    the hub knows when the node will call. It listens only then, sends nothing over Wi-Fi until it has the
//                  reading, and leaves the antenna to Wi-Fi the rest of the time. Also the setting outside tuning.
//   Wi-Fi off:     the yardstick. What is still lost here isn't the antenna's fault.
// Trial 5 listened at high priority without a pause while it waited for a node: no page, no node. Waiting is at normal now.
static const char *SET_NAME[GS_SETS] = {"high priority", "+ wake at once", "+ Bluetooth off", "+ Bluetooth off, wake at once", "+ Bluetooth off, take turns", "+ Bluetooth off, Wi-Fi off"};
static const bool  SET_WAKE[GS_SETS] = {false, true, false, true, false, false};
enum : uint8_t { S_TURNS = 4, S_NOWIFI = 5 };
static const uint32_t TUNE_MS = 61700; static const int TUNE_TURNS = 42;
static const uint8_t setNow = S_TURNS;             // the one in use outside tuning (Bluetooth stays on then)
static int      tuneK = -1;                        // tuning: which turn, or -1
static bool     bleOff = false;
static uint16_t wifiAsked[GS_SETS], wifiAnswered[GS_SETS];   // does Wi-Fi still work? The router is asked something every second
static GsCell   tuneRes[GS_SETS][2]; static bool tuneHave = false; static uint8_t tuneDone = 0;   // turns done when it ended

struct Row { char name[20]; uint16_t node, mins; GsCell cell[2][2]; };
static const int ROWS = 8;
static struct { uint32_t magic; uint8_t n; Row r[ROWS]; } saved;
static const uint32_t SAVED_MAGIC = 0x67543031;

RTC_NOINIT_ATTR static uint32_t crashMagic, crashes;
RTC_NOINIT_ATTR static struct { uint32_t magic; Row r; uint32_t sum; } live;   // the running counts, kept through a crash (not a power cut)
static uint32_t liveSum() { uint32_t x = 0x9E3779B9; const uint8_t *p = (const uint8_t *)&live.r; for (size_t i = 0; i < sizeof live.r; i++) x = (x ^ p[i]) * 16777619u; return x; }
static uint32_t crashesSeen = 0;

// ---------------- the private link ----------------
// Called by the radio's interrupt for each good frame sent to us. The radio has already answered it by itself.
// It only copies: the loop reads the frame (trial 3), so nothing in here needs the flash, which may be busy.
extern "C" void IRAM_ATTR esp_ieee802154_receive_done(uint8_t *frame, esp_ieee802154_frame_info_t *info) {
  BaseType_t woke = pdFALSE;
  if (frame[0] == sizeof(Heard::raw) - 1) {
    Heard h; h.link = GL_PRIV; h.rssi = info->rssi; h.ms = (uint32_t)(esp_timer_get_time() / 1000);
    memcpy(h.raw, frame, sizeof h.raw);
    xQueueSendFromISR(q, &h, &woke);
  } else rx154Other = rx154Other + 1;
  esp_ieee802154_receive_handle_done(frame);
  if (woke) portYIELD_FROM_ISR();
}
static void privBegin() {
  esp_ieee802154_enable();
  esp_ieee802154_set_channel(GT_CHANNEL);
  esp_ieee802154_set_panid(GT_PAN);
  esp_ieee802154_set_short_address(GT_HUB_ADDR);
  privHigh(false);
  uint8_t mac[8] = {0}; esp_read_mac(mac, ESP_MAC_IEEE802154); esp_ieee802154_set_extended_address(mac);
  esp_ieee802154_set_coordinator(false);
  esp_ieee802154_set_promiscuous(false);
  esp_ieee802154_set_rx_when_idle(true);           // always (trial 3): with false the radio's interrupt may switch the radio off itself, and that can crash
  esp_ieee802154_sleep();
  esp_err_t e = esp_coex_wifi_i154_enable();       // trial 2: one antenna for Wi-Fi and the private link, shared by priority
  if (e != ESP_OK) Serial.printf("Sharing the antenna with Wi-Fi couldn't be switched on (%d)\n", (int)e);
}
static const ieee802154_ll_rx_abort_events WAKE_EVENT = (ieee802154_ll_rx_abort_events)BIT(IEEE802154_RX_ABORT_BY_COEX_BREAK - 1);
static bool wakeOn = false;
static void privHigh(bool hi) {                    // private receiving ahead of ordinary Wi-Fi, or behind it (the driver's own values)
  esp_ieee802154_coex_config_t c; c.idle = IEEE802154_IDLE; c.txrx = hi ? IEEE802154_HIGH : IEEE802154_LOW; c.txrx_at = hi ? IEEE802154_HIGH : IEEE802154_MIDDLE;
  esp_ieee802154_set_coex_config(c);
  esp_coex_ieee802154_ack_pti_set(hi ? IEEE802154_HIGH : IEEE802154_MIDDLE);
}
static void privListen(bool on) {
  ieee802154_ll_disable_rx_abort_events(WAKE_EVENT);       // not while switching
  if (on) { esp_ieee802154_receive(); if (wakeOn) ieee802154_ll_enable_rx_abort_events(WAKE_EVENT); } else esp_ieee802154_sleep();
}
// Empties the library's list of devices. Only safe while the scan is stopped and its last event is done (trial 2 crashed here).
static void bleScan(bool on) { if (bleOff) return; scan->stop(); delay(10); scan->clearResults(); if (on) scan->start(0, nullptr, false); }

// ---------------- Bluetooth ----------------
class OnAdvert : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice dev) override {
    const uint8_t *p = dev.getPayload(); size_t n = dev.getPayloadLength();
    if (!p) return;
    for (size_t i = 0; i + 1 < n && p[i] && i + 1 + p[i] <= n; i += 1 + p[i]) {       // walk the advert's fields
      if (p[i + 1] != 0xFF || p[i] != 3 + GT_LEN || gtGet16(p + i + 2) != GT_BLE_COMPANY) continue;
      Heard h;
      if (!gtUnpack(p + i + 4, GT_LEN, h.m)) continue;
      h.link = GL_BLE; h.rssi = dev.getRSSI(); h.ms = millis(); rxBle = rxBle + 1;
      xQueueSend(q, &h, 0);
      return;
    }
  }
};

// ---------------- turns ----------------
// Turn k of the tuning: 12 with Bluetooth on, 24 with it off, 6 with the Wi-Fi off too. Then the hub restarts.
static void tunePlan(int k, uint8_t &set, uint8_t &busy) {
  if (k < 12) { set = k & 1; busy = k >> 1 & 1; }
  else if (k < 36) { int m = (k - 12) % 6; set = 2 + m % 3; busy = m / 3; }
  else { set = S_NOWIFI; busy = 0; }
}
static const char *linkName(uint8_t l) { return l == GL_BLE ? "Bluetooth" : l == GL_PRIV ? "private" : "nothing"; }
static void startTurn(uint32_t now) {
  if (!waiting) turnsDone++;
  turnMs = turnsDone > 8 ? TURN_MS : SHORT_MS;
  if (waiting || backAt) turnN = 1;                // private, Wi-Fi quiet
  if (nowLink == GL_BLE) bleScan(false);
  if (nowLink == GL_PRIV) privListen(false);
  st.listen(GL_NONE, 0, now);
  nowLink = turnN & 1; nowBusy = (turnN >> 1) & 1; turnAt = now; turnN++;
  st.set = setNow;
  if (tuneK >= 0 && !backAt) {
    nowLink = GL_PRIV; turnMs = TUNE_MS; tunePlan(tuneK, st.set, nowBusy);
    if (st.set >= 2 && !bleOff) { bleOff = true; BLEDevice::deinit(false); Serial.println("Bluetooth is off for the rest of the tuning."); }
    if (st.set == S_NOWIFI && WiFi.getMode() != WIFI_OFF) { Serial.println("Wi-Fi is off for 6 minutes."); WiFi.disconnect(true); }
    tuneK++;
  }
  wakeOn = !waiting && !backAt && SET_WAKE[st.set];
  privHigh(!waiting);
  if (nowLink == GL_BLE) bleScan(true); else if (!waiting) privListen(true);   // waiting: waitTick decides
  st.listen(nowLink, nowBusy, millis());
  Serial.printf("turn %lu: %s (%s), Wi-Fi %s. Copies heard so far: Bluetooth %lu, private %lu (others' frames %lu). Free memory %lu\n", (unsigned long)turnN, linkName(nowLink), nowLink == GL_PRIV ? SET_NAME[st.set] : "-",
                nowBusy ? "busy" : "quiet", (unsigned long)rxBle, (unsigned long)rx154, (unsigned long)rx154Other, (unsigned long)ESP.getFreeHeap());
}
// "Take turns": is a node about to call? From 0.2 s before its first private copy until the hub has it, or it gives up. And
// 80 ms more, in case our answer got lost and it asks again. A node not heard for a minute may come at any time.
static bool nodeDue(uint32_t now) {
  bool any = false;
  for (auto &d : st.node) if (d.used && now - d.lastMs < 600000) {
    any = true;
    if (now - d.lastMs > 60000 || now - d.lastMs < 80) return true;
    uint32_t in = (now - d.anchorMs) % GT_CYCLE_MS, seq = d.anchorSeq + (now - d.anchorMs) / GT_CYCLE_MS;
    if (in >= GT_PRIV_AT_MS - 200 && in < GT_PRIV_END_MS && d.seen[GL_PRIV][seq % 16] != seq + 1) return true;
  }
  return !any;
}
static bool takingTurns() { return nowLink == GL_PRIV && st.set == S_TURNS && !waiting && !backAt; }
static bool wifiHold(uint32_t now) { return takingTurns() && nodeDue(now); }
static int8_t turnOn = -1;
static void turnsTick(uint32_t now) {
  if (!takingTurns()) { turnOn = -1; return; }
  bool want = nodeDue(now);
  if (turnOn != (int8_t)want) { turnOn = want; privListen(want); }
}
// Asks the router's name service something every second, and counts the answers.
static WiFiUDP dns;
static void wifiCheck(uint32_t now) {
  static uint32_t last = 0; static bool open = false; static int8_t set = -1;
  static const uint8_t Q[17] = {0x67, 0x77, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 2, 0, 1};       // "who runs the internet's names?"
  if (tuneK < 0 || WiFi.status() != WL_CONNECTED) { set = -1; return; }
  if (now - last < 1000) return;
  last = now;
  if (!open) open = dns.begin(4211);
  bool got = false; while (dns.parsePacket() > 0) { got = true; dns.clear(); }
  if (set >= 0) { wifiAsked[set]++; if (got) wifiAnswered[set]++; }
  set = st.set;
  if (dns.beginPacket(WiFi.gatewayIP(), 53)) { dns.write(Q, sizeof Q); dns.endPacket(); }
}
// Wi-Fi load: to the router's "discard" port, so nobody has to answer. Busy: 40 packets of 1000 bytes a second. Quiet: a
// short burst every 2 minutes, about what the normal hub's upload takes.
static void wifiLoad(uint32_t now) {
  static uint32_t last = 0, burstAt = 0; static uint8_t left = 0; static uint8_t junk[1000];
  if (WiFi.status() != WL_CONNECTED) return;
  if (!nowBusy && now - burstAt >= 120000) { burstAt = now; left = 20; }
  if (!(nowBusy || left) || now - last < 25 || wifiHold(now)) return;
  last = now; if (left) left--;
  if (udp.beginPacket(WiFi.gatewayIP(), 9)) { udp.write(junk, sizeof junk); udp.endPacket(); }
}

// ---------------- results ----------------
static void resultsSave() { Preferences p; if (p.begin("gwtrial", false)) { p.putBytes("rows", &saved, sizeof saved); p.end(); } }
static void resultsLoad() {
  Preferences p; memset(&saved, 0, sizeof saved);
  if (p.begin("gwtrial", true)) { spot = p.getString("spot", spot);
    if (p.getBytesLength("tune6") == sizeof tuneRes) { p.getBytes("tune6", tuneRes, sizeof tuneRes); p.getBytes("wifiA", wifiAsked, sizeof wifiAsked); p.getBytes("wifiB", wifiAnswered, sizeof wifiAnswered); tuneDone = p.getUChar("tuneK", 0); tuneHave = true; }
    if (p.getBytesLength("rows") == sizeof saved) p.getBytes("rows", &saved, sizeof saved); p.end(); }
  if (saved.magic != SAVED_MAGIC || saved.n > ROWS) { memset(&saved, 0, sizeof saved); saved.magic = SAVED_MAGIC; }
}
static void rowAdd(const Row &r) { if (saved.n == ROWS) { memmove(saved.r, saved.r + 1, sizeof(Row) * (ROWS - 1)); saved.n--; } saved.r[saved.n++] = r; }
static uint16_t runMins() { uint32_t m = (millis() - runAt) / 60000; return m > 65535 ? 65535 : m; }
static void keepSpot() {                           // the counts so far become a line in the table
  for (auto &d : st.node) {
    GsCell b = gsSum(d.cell[0][0], d.cell[0][1]), p = gsSum(d.cell[1][0], d.cell[1][1]);
    if (!d.used || b.due + p.due == 0) continue;
    if (saved.n == ROWS) { memmove(saved.r, saved.r + 1, sizeof(Row) * (ROWS - 1)); saved.n--; }
    Row &r = saved.r[saved.n++]; memset(&r, 0, sizeof r);
    strlcpy(r.name, spot.c_str(), sizeof r.name); r.node = d.id; r.mins = runMins(); memcpy(r.cell, d.cell, sizeof r.cell);
  }
  st.clearCells(); runAt = millis(); live.magic = 0; resultsSave();
}

static void liveKeep() {
  if (tuneK >= 0) return;                          // tuning counts aren't a spot
  for (auto &d : st.node) if (d.used && gsSum(gsSum(d.cell[0][0], d.cell[0][1]), gsSum(d.cell[1][0], d.cell[1][1])).due) {
    memset(&live.r, 0, sizeof live.r); strlcpy(live.r.name, spot.c_str(), sizeof live.r.name); live.r.node = d.id; live.r.mins = runMins(); memcpy(live.r.cell, d.cell, sizeof live.r.cell);
    live.sum = liveSum(); live.magic = SAVED_MAGIC; return;
  }
}
static void liveRescue(bool crashed) {             // after a crash the counts so far become a line of their own
  if (crashed && live.magic == SAVED_MAGIC && live.sum == liveSum()) { spot = live.r.name; rowAdd(live.r); resultsSave(); Serial.println("The counts from before the crash are kept as an earlier spot."); }
  live.magic = 0;
}

static void tuneCopy() { for (auto &d : st.node) if (d.used && gsSum(d.cell[1][0], d.cell[1][1]).due) { memcpy(tuneRes, d.by, sizeof tuneRes); return; } }
static void tuneKeep() { Preferences p; if (p.begin("gwtrial", false)) { p.putBytes("tune6", tuneRes, sizeof tuneRes); p.putBytes("wifiA", wifiAsked, sizeof wifiAsked); p.putBytes("wifiB", wifiAnswered, sizeof wifiAnswered); p.putUChar("tuneK", tuneK); p.putString("spot", spot); p.end(); } }
static void tunePrint() {
  Serial.printf("TUNING, %d of %d turns done\n", tuneK, TUNE_TURNS);
  for (int i = 0; i < GS_SETS; i++) {
    const GsCell &a = tuneRes[i][0], &b = tuneRes[i][1];
    Serial.printf("  %-30s lost: quiet %lu of %lu, busy %lu of %lu. Router answered %u of %u\n", SET_NAME[i], (unsigned long)(a.due - a.got), (unsigned long)a.due, (unsigned long)(b.due - b.got), (unsigned long)b.due, wifiAnswered[i], wifiAsked[i]);
  }
}
static void tuneStart() { if (waiting || backAt || tuneK >= 0) return; keepSpot(); memset(tuneRes, 0, sizeof tuneRes); memset(wifiAsked, 0, sizeof wifiAsked); memset(wifiAnswered, 0, sizeof wifiAnswered); tuneHave = false; tuneK = 0; startTurn(millis()); }
static void tuneEnd() {                            // the results are kept in flash; a restart brings Bluetooth and Wi-Fi back
  tuneCopy();
  tuneKeep(); live.magic = 0;
  tunePrint();
  Serial.println("Tuning done. Restarting to bring Bluetooth and Wi-Fi back."); Serial.flush(); delay(300); ESP.restart();
}

static String jstr(const String &s) { String o = "\""; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if ((uint8_t)c >= 32) o += c; } return o + "\""; }
static void jrow(String &j, const String &name, uint16_t node, uint16_t mins, const GsCell c[2][2]) {
  char t[140];
  j += "{\"name\":"; j += jstr(name);
  snprintf(t, sizeof t, ",\"node\":\"%02X:%02X\",\"mins\":%u,\"c\":[", node >> 8, node & 255, mins); j += t;
  for (int l = 0; l < 2; l++) for (int b = 0; b < 2; b++) {
    const GsCell &x = c[l][b];
    snprintf(t, sizeof t, "%s[%lu,%lu,%.2f,%.0f]", l + b ? "," : "", (unsigned long)x.due, (unsigned long)x.got, x.got ? (float)x.tries / x.got : 0, x.got ? (float)x.rssi / x.got : 0); j += t;
  }
  float d, m; uint8_t v = gsVerdict(gsSum(c[0][0], c[0][1]), gsSum(c[1][0], c[1][1]), &d, &m);
  snprintf(t, sizeof t, "],\"v\":%u,\"d\":%.2f,\"m\":%.2f", v, d, m); j += t;
}
static void handleData() {
  uint32_t now = millis(); String j; j.reserve(4000); char t[200];
  snprintf(t, sizeof t, "{\"crash\":%lu,\"wait\":%d,\"back\":%d,\"link\":%u,\"busy\":%u,\"left\":%lu,\"up\":%lu,\"rssi\":%d,\"wch\":%d,\"spot\":", (unsigned long)crashesSeen, waiting, backAt != 0, nowLink, nowBusy, (unsigned long)((turnMs - min(now - turnAt, turnMs)) / 1000), (unsigned long)(now / 1000), WiFi.RSSI(), WiFi.channel());
  j = t; j += jstr(spot); j += ",\"note\":"; j += jstr(backNote); j += ",\"live\":[";
  bool any = false;
  for (auto &d : st.node) if (d.used) {
    if (any) j += ","; any = true;
    jrow(j, spot, d.id, runMins(), d.cell);
    uint16_t held = 0; for (auto &a : d.held) for (auto h : a) held += h;
    snprintf(t, sizeof t, ",\"ago\":%lu,\"mv\":%u,\"asked\":%u,\"acked\":%u,\"sent\":%u,\"held\":%u}", (unsigned long)TrialStats::quietS(d, now), d.mv, d.asked, d.acked, d.sent, held); j += t;
  }
  j += "],\"kept\":[";
  for (int i = 0; i < saved.n; i++) { if (i) j += ","; jrow(j, saved.r[i].name, saved.r[i].node, saved.r[i].mins, saved.r[i].cell); j += "}"; }
  if (tuneK >= 0) tuneCopy();
  snprintf(t, sizeof t, "],\"set\":%u,\"tune\":%d,\"tuneLeft\":%lu,\"sets\":[", setNow, tuneK >= 0 ? 1 : !tuneHave ? 0 : tuneDone >= TUNE_TURNS ? 2 : 3, tuneK >= 0 ? (unsigned long)((TUNE_TURNS - tuneK) * (TUNE_MS / 1000) / 60 + 1) : 0UL); j += t;
  for (int i = 0; i < GS_SETS; i++) {
    const GsCell &a = tuneRes[i][0], &b = tuneRes[i][1];
    snprintf(t, sizeof t, "%s[\"%s\",[%lu,%lu,%.2f,0],[%lu,%lu,%.2f,0],%d]", i ? "," : "", SET_NAME[i], (unsigned long)a.due, (unsigned long)a.got, a.got ? (float)a.tries / a.got : 0, (unsigned long)b.due, (unsigned long)b.got, b.got ? (float)b.tries / b.got : 0, wifiAsked[i] ? (int)(100L * wifiAnswered[i] / wifiAsked[i]) : -1); j += t;
  }
  j += "]}";
  server.sendHeader("Cache-Control", "no-store"); server.send(200, "application/json", j);
}
static void csvRow(String &s, const char *name, uint16_t node, uint16_t mins, const GsCell c[2][2]) {
  static const char *L[2] = {"bluetooth", "private"}, *B[2] = {"quiet", "busy"}; char t[160];
  for (int l = 0; l < 2; l++) for (int b = 0; b < 2; b++) {
    const GsCell &x = c[l][b];
    snprintf(t, sizeof t, "\"%s\",%02X:%02X,%u,%s,%s,%lu,%lu,%lu,%.2f,%.0f\n", name, node >> 8, node & 255, mins, L[l], B[b], (unsigned long)x.due, (unsigned long)x.got, (unsigned long)(x.due - x.got), x.got ? (float)x.tries / x.got : 0, x.got ? (float)x.rssi / x.got : 0);
    s += t;
  }
}
static void handleCsv() {
  String s = "spot,node,minutes,link,wifi,readings,received,lost,first_copy_heard,signal_dbm\n";
  for (int i = 0; i < saved.n; i++) csvRow(s, saved.r[i].name, saved.r[i].node, saved.r[i].mins, saved.r[i].cell);
  for (auto &d : st.node) if (d.used) csvRow(s, spot.c_str(), d.id, runMins(), d.cell);
  server.sendHeader("Content-Disposition", "attachment; filename=link-trial.csv"); server.send(200, "text/csv", s);
}

// ---------------- the way back ----------------
static bool goBack(String &why) {
  const esp_partition_t *p = esp_ota_get_next_update_partition(NULL); esp_app_desc_t d;
  if (!p || esp_ota_get_partition_description(p, &d) != ESP_OK || esp_ota_set_boot_partition(p) != ESP_OK) {
    why = "The normal firmware isn't in the other slot. Load it over USB (calibrate site, or GroundwellHub.ino.bin on a working hub page)."; return false;
  }
  Preferences t; if (t.begin("gwtrial", false)) { t.clear(); t.end(); }
  Preferences o; if (o.begin("gwota", false)) { o.putBool("trial", false); o.putString("note", "Back from the link trial."); o.end(); }
  return true;
}
static void tellNodes() {                          // from now on every answer to a node says "go back"
  esp_ieee802154_set_pending_mode(ESP_IEEE802154_AUTO_PENDING_ENHANCED);
  for (auto &d : st.node) if (d.used) {            // both byte orders: no harm, and no doubt
    uint8_t a[2] = {(uint8_t)(d.id & 255), (uint8_t)(d.id >> 8)}, b[2] = {a[1], a[0]};
    esp_ieee802154_add_pending_addr(a, true); esp_ieee802154_add_pending_addr(b, true);
  }
}
static bool nodeLive(uint32_t now) { for (auto &d : st.node) if (d.used && TrialStats::quietS(d, now) < 1200) return true; return false; }
static void restartSoon() { delay(600); crashes = 0; ESP.restart(); }
// Before a node has joined (trial 2): the private link listens all the time once the Wi-Fi is up. Until then it leaves the
// antenna to the Wi-Fi every other 30 s, so the page comes up even if the two don't share well.
static void waitTick(uint32_t now, bool wifi) {
  static int8_t on = -1; static uint32_t said = 0;
  if (!waiting || backAt) return;
  bool want = wifi || (now / 30000) % 2;
  if (on != (int8_t)want) { on = want; privListen(want); }
  if (now - said >= 15000) {
    said = now;
    Serial.printf("Waiting for a node. Wi-Fi %s (status %d), private link %s, calls heard %lu\n", wifi ? WiFi.localIP().toString().c_str() : "not connected", (int)WiFi.status(), want ? "listening" : "resting", (unsigned long)rx154);
  }
}
static void backBegin(uint32_t now) {
  if (backAt) return;
  Serial.println("Going back: telling the node first.");
  backAt = now ? now : 1; backHeard = 0; backNote = "";
  tellNodes(); startTurn(now);
}
static void backTick(uint32_t now) {
  if (!backAt) return;
  bool left = backHeard && now - backHeard > 25000, none = !nodeLive(now);
  if (!left && !none && now - backAt < 180000) return;
  Serial.println(left ? "The node has left." : "No sign that the node left: click its button near the hub.");
  String why; if (goBack(why)) restartSoon();
  backAt = 0; backNote = why; Serial.println(why);
}

#include "trial_page.h"

// ---------------- start ----------------
static void addRoutes() {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", PAGE); });
  server.on("/data", HTTP_GET, handleData);
  server.on("/csv", HTTP_GET, handleCsv);
  server.on("/spot", HTTP_POST, [] { String n = server.arg("name"); n.replace("\"", "'"); n.trim(); if (!n.length()) { server.send(400, "text/plain", "No name."); return; } keepSpot(); spot = n.substring(0, 19); server.send(200, "text/plain", "ok"); });
  server.on("/tune", HTTP_POST, [] { if (waiting || backAt || tuneK >= 0) { server.send(409, "text/plain", tuneK >= 0 ? "Tuning is running already." : "No node has joined yet."); return; } tuneStart(); server.send(200, "text/plain", "Tuning: about 45 minutes. Leave the node where it is. For the last 6 minutes the hub is off the Wi-Fi."); });
  server.on("/back", HTTP_POST, [] {  server.send(200, "text/plain", "Telling the node to go back first: 1 to 3 minutes. Then this page stops answering, and about 30 seconds later the hub's normal page is there again."); backBegin(millis()); });
}

void setup() {
  Serial.begin(115200);
  digitalWrite(D10, HIGH); pinMode(D10, OUTPUT);   // EVT1 board: oscillator off (low would power it)
  pinMode(BTN1, INPUT_PULLUP); pinMode(BTN2, INPUT_PULLUP);
  esp_reset_reason_t r = esp_reset_reason();
  if (crashMagic != SAVED_MAGIC || r == ESP_RST_POWERON) { crashMagic = SAVED_MAGIC; crashes = 0; }
  bool crashed = r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT;
  if (crashed) crashes++;
  crashesSeen = crashes;
  Serial.printf("\ngroundwell %s (test build). Crashes in a row: %lu\n", BUILD, (unsigned long)crashes);
  if (crashes >= 3) { String why; Serial.println("Crashed three times: back to the normal firmware."); if (goBack(why)) restartSoon(); Serial.println(why); }

  q = xQueueCreate(64, sizeof(Heard));
  resultsLoad();
  liveRescue(crashed);
  Preferences cfg; String ssid, pass;
  if (cfg.begin("gwcfg", true)) { ssid = cfg.getString("ssid", ""); pass = cfg.getString("pass", ""); cfg.end(); }
  WiFi.mode(WIFI_STA); WiFi.setSleep(WIFI_PS_MAX_MODEM); WiFi.setHostname("gw-trial"); WiFi.setAutoReconnect(true);
  WiFi.setScanMethod(WIFI_ALL_CHANNEL_SCAN); WiFi.setSortMethod(WIFI_CONNECT_AP_BY_SIGNAL);
  if (ssid.length()) WiFi.begin(ssid.c_str(), pass.c_str()); else Serial.println("No Wi-Fi saved on this hub. Hold the button 10 s to go back.");

  BLEDevice::init("");
  scan = BLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new OnAdvert(), true);
  scan->setActiveScan(false); scan->setInterval(160); scan->setWindow(120);
  privBegin();
  setCpuFrequencyMhz(80);

  addRoutes();
  udp.begin(4210);
  runAt = millis(); startTurn(millis());
}

void loop() {
  static bool up = false; static uint32_t clearedAt = 0, heldAt = 0, savedAt = 0;
  Heard h;
  bool joined = false;
  while (xQueueReceive(q, &h, 0) == pdTRUE) {
    if (h.link == GL_PRIV) { if (!gt154Parse(h.raw, h.m)) { rx154Other = rx154Other + 1; continue; } rx154 = rx154 + 1; }
    st.heard(h.link, h.m, h.rssi, h.ms);
    if (h.m.boot) { joined = true; if (backAt && h.link == GL_PRIV) backHeard = h.ms; }
  }
  uint32_t now = millis();
  st.tick(now);
  if (waiting && joined) { waiting = false; runAt = now; Serial.println("A node has joined: taking turns from now on."); startTurn(now); }
  if (!waiting && !backAt && now - turnAt >= turnMs) { if (tuneK >= 0) { st.listen(GL_NONE, 0, now); tuneCopy(); tuneKeep(); if (tuneK < TUNE_TURNS && tuneK % 6 == 0) tunePrint(); } if (tuneK >= TUNE_TURNS) tuneEnd(); startTurn(now); }
  backTick(now);
  if (nowLink == GL_BLE && now - clearedAt > 10000) { clearedAt = now; bleScan(true); }     // as the normal hub does

  bool on = WiFi.status() == WL_CONNECTED;
  if (on && !up) { Serial.printf("Page: http://%s or http://gw-trial.local\n", WiFi.localIP().toString().c_str()); MDNS.begin("gw-trial"); MDNS.addService("http", "tcp", 80); server.begin(); }
  up = on;
  waitTick(now, on);
  if (on) server.handleClient();
  turnsTick(now);
  wifiLoad(now);
  wifiCheck(now);
  while (Serial.available()) if (tolower(Serial.read()) == 't') {    // "t" on the serial port: start the tuning, for when the page is out of reach
    if (waiting) Serial.println("No node has joined yet."); else if (tuneK >= 0) tunePrint(); else { Serial.println("Tuning: about 45 minutes."); tuneStart(); }
  }
  static uint32_t keptAt = 0; if (now - keptAt > 5000) { keptAt = now; liveKeep(); }
  if (crashes && now > 600000) crashes = 0;
  if (now - savedAt > 900000) {                    // every 15 min: a line on the serial port, in case the page is out of reach
    savedAt = now; String s; for (auto &d : st.node) if (d.used) csvRow(s, spot.c_str(), d.id, runMins(), d.cell); Serial.print(s);
  }
  if (digitalRead(BTN1) == LOW || digitalRead(BTN2) == LOW) {
    if (!heldAt) heldAt = now ? now : 1;
    else if (now - heldAt > 10000) { Serial.println("Button held: back to the normal firmware."); backBegin(now); heldAt = now; }
  } else heldAt = 0;
  delay(2);
}
