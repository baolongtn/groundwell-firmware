/*
  groundwell link trial, hub side. A TEST BUILD, not hub firmware: it reads no plants and sends nothing to the cloud.

  It listens to the trial node (node firmware 0.20.0.1, node/GroundwellNode/link_trial.h) over Bluetooth and over a private IEEE 802.15.4 link, in turns of 3 minutes,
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
#include <esp_ieee802154.h>
#include <esp_ota_ops.h>
#include <esp_mac.h>
#include "trial_packet.h"
#include "trial_stats.h"

static const uint32_t TURN_MS = 183700;              // not a whole number of the node's 10 s cycles, or the same reading would fall on every change
static const int      BTN1 = BOOT_PIN, BTN2 = D9;
static const char    *BUILD = "link trial 1";

struct Heard { uint8_t link; GtMsg m; int8_t rssi; uint32_t ms; };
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

struct Row { char name[20]; uint16_t node, mins; GsCell cell[2][2]; };
static const int ROWS = 8;
static struct { uint32_t magic; uint8_t n; Row r[ROWS]; } saved;
static const uint32_t SAVED_MAGIC = 0x67543031;

RTC_NOINIT_ATTR static uint32_t crashMagic, crashes;

// ---------------- the private link ----------------
// Called by the radio's interrupt for each good frame sent to us. The radio has already answered it by itself.
extern "C" void IRAM_ATTR esp_ieee802154_receive_done(uint8_t *frame, esp_ieee802154_frame_info_t *info) {
  Heard h; BaseType_t woke = pdFALSE;
  if (gt154Parse(frame, h.m)) {
    h.link = GL_PRIV; h.rssi = info->rssi; h.ms = (uint32_t)(esp_timer_get_time() / 1000); rx154 = rx154 + 1;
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
  uint8_t mac[8] = {0}; esp_read_mac(mac, ESP_MAC_IEEE802154); esp_ieee802154_set_extended_address(mac);
  esp_ieee802154_set_coordinator(false);
  esp_ieee802154_set_promiscuous(false);
  esp_ieee802154_set_rx_when_idle(false);
  esp_ieee802154_sleep();
}
static void privListen(bool on) {
  esp_ieee802154_set_rx_when_idle(on);
  if (on) esp_ieee802154_receive(); else esp_ieee802154_sleep();
}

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
static const char *linkName(uint8_t l) { return l == GL_BLE ? "Bluetooth" : l == GL_PRIV ? "private" : "nothing"; }
static void startTurn(uint32_t now) {
  if (waiting || backAt) turnN = 1;                // private, Wi-Fi quiet
  if (nowLink == GL_BLE) scan->stop();
  if (nowLink == GL_PRIV) privListen(false);
  st.listen(GL_NONE, 0, now);
  nowLink = turnN & 1; nowBusy = (turnN >> 1) & 1; turnAt = now; turnN++;
  if (nowLink == GL_BLE) { scan->clearResults(); scan->start(0, nullptr, false); } else privListen(true);
  st.listen(nowLink, nowBusy, millis());
  Serial.printf("turn %lu: %s, Wi-Fi %s. Copies heard so far: Bluetooth %lu, private %lu (others' frames %lu). Free memory %lu\n", (unsigned long)turnN, linkName(nowLink),
                nowBusy ? "busy" : "quiet", (unsigned long)rxBle, (unsigned long)rx154, (unsigned long)rx154Other, (unsigned long)ESP.getFreeHeap());
}
// Wi-Fi load: to the router's "discard" port, so nobody has to answer. Busy: 40 packets of 1000 bytes a second. Quiet: a
// short burst every 2 minutes, about what the normal hub's upload takes.
static void wifiLoad(uint32_t now) {
  static uint32_t last = 0, burstAt = 0; static uint8_t left = 0; static uint8_t junk[1000];
  if (WiFi.status() != WL_CONNECTED) return;
  if (!nowBusy && now - burstAt >= 120000) { burstAt = now; left = 20; }
  if (!(nowBusy || left) || now - last < 25) return;
  last = now; if (left) left--;
  if (udp.beginPacket(WiFi.gatewayIP(), 9)) { udp.write(junk, sizeof junk); udp.endPacket(); }
}

// ---------------- results ----------------
static void resultsSave() { Preferences p; if (p.begin("gwtrial", false)) { p.putBytes("rows", &saved, sizeof saved); p.end(); } }
static void resultsLoad() {
  Preferences p; memset(&saved, 0, sizeof saved);
  if (p.begin("gwtrial", true)) { if (p.getBytesLength("rows") == sizeof saved) p.getBytes("rows", &saved, sizeof saved); p.end(); }
  if (saved.magic != SAVED_MAGIC || saved.n > ROWS) { memset(&saved, 0, sizeof saved); saved.magic = SAVED_MAGIC; }
}
static uint16_t runMins() { uint32_t m = (millis() - runAt) / 60000; return m > 65535 ? 65535 : m; }
static void keepSpot() {                           // the counts so far become a line in the table
  for (auto &d : st.node) {
    GsCell b = gsSum(d.cell[0][0], d.cell[0][1]), p = gsSum(d.cell[1][0], d.cell[1][1]);
    if (!d.used || b.due + p.due == 0) continue;
    if (saved.n == ROWS) { memmove(saved.r, saved.r + 1, sizeof(Row) * (ROWS - 1)); saved.n--; }
    Row &r = saved.r[saved.n++]; memset(&r, 0, sizeof r);
    strlcpy(r.name, spot.c_str(), sizeof r.name); r.node = d.id; r.mins = runMins(); memcpy(r.cell, d.cell, sizeof r.cell);
  }
  st.clearCells(); runAt = millis(); resultsSave();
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
  uint32_t now = millis(); String j; j.reserve(2400); char t[200];
  snprintf(t, sizeof t, "{\"wait\":%d,\"back\":%d,\"link\":%u,\"busy\":%u,\"left\":%lu,\"up\":%lu,\"rssi\":%d,\"wch\":%d,\"spot\":", waiting, backAt != 0, nowLink, nowBusy, (unsigned long)((TURN_MS - min(now - turnAt, TURN_MS)) / 1000), (unsigned long)(now / 1000), WiFi.RSSI(), WiFi.channel());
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

static const char PAGE[] PROGMEM = R"PG(<!doctype html><meta charset=utf-8><meta name=viewport content="width=device-width,initial-scale=1"><title>groundwell link trial</title>
<style>body{font:16px/1.45 system-ui,sans-serif;margin:0;background:#fff9f4;color:#3b2f24}main{max-width:860px;margin:auto;padding:18px}h1{font-size:22px;margin:0}h2{font-size:17px;margin:22px 0 6px}
.c{background:#fff;border:1px solid #e9dccd;border-radius:8px;padding:14px;margin:12px 0}table{border-collapse:collapse;width:100%}th,td{text-align:right;padding:6px 8px;border-bottom:1px solid #f0e5d8}th:first-child,td:first-child{text-align:left}
.v{font-size:18px;font-weight:600;margin:10px 0 2px}.s{color:#6d5d4c;font-size:14px}button,input,a.b{font:inherit;padding:8px 12px;border-radius:6px;border:1px solid #b9a78f;background:#fff;color:inherit;text-decoration:none}button{cursor:pointer}.g{color:#2f7a45}.r{color:#b0412a}.o{overflow-x:auto}</style>
<main><h1>groundwell link trial</h1><p class=s>A test build. This hub reads no plants and sends nothing to the cloud while it runs.</p><p id=now class=s></p><div id=live></div>
<div class=c><b>Moving the node?</b> <span class=s>Name the new spot. The counts so far are kept below and a new count starts.</span><p><input id=nm maxlength=19 placeholder="Kitchen, 2 walls"> <button id=sp>New spot</button></p></div>
<div id=kept></div><p><a class=b href=/csv>Download the numbers</a> <button id=bk>Back to normal firmware</button></p><p id=msg class=s></p></main><script>
const $=i=>document.getElementById(i),E=s=>String(s).replace(/[&<>"]/g,c=>'&#'+c.charCodeAt(0)+';'),P=c=>c[0]?(100*(c[0]-c[1])/c[0]).toFixed(1)+'%':'-';
const sum=(a,b)=>[a[0]+b[0],a[1]+b[1],a[1]+b[1]?(a[2]*a[1]+b[2]*b[1])/(a[1]+b[1]):0,a[1]+b[1]?(a[3]*a[1]+b[3]*b[1])/(a[1]+b[1]):0];
const V=['Not enough readings yet. Leave it about 6 hours per spot.','No clear difference.','Private loses fewer readings.','Private loses more readings.'],K=['s','','g','r'];
function T(r){const R=(n,c)=>'<tr><td>'+n+'<td>'+c[0]+'<td>'+(c[0]-c[1])+'<td>'+P(c)+'<td>'+(c[1]?c[2].toFixed(1):'-')+'<td>'+(c[1]?Math.round(c[3])+' dBm':'-');const c=r.c;
return'<div class=o><table><tr><th><th>Readings<th>Lost<th>Lost %<th>First copy heard<th>Signal'+R('<b>Bluetooth</b>',sum(c[0],c[1]))+R('<b>Private</b>',sum(c[2],c[3]))+R('Bluetooth, Wi-Fi quiet',c[0])+R('Private, Wi-Fi quiet',c[2])+R('Bluetooth, Wi-Fi busy',c[1])+R('Private, Wi-Fi busy',c[3])+'</table></div><p class="v '+K[r.v]+'">'+V[r.v]+'</p>'+(r.v?'<p class=s>Private minus Bluetooth: '+(r.d>0?'+':'')+r.d.toFixed(1)+' points, give or take '+r.m.toFixed(1)+'.</p>':'')}
async function go(){try{const d=await(await fetch('/data',{cache:'no-store'})).json();if(d.note)$('msg').textContent=d.note;$('now').textContent=d.back?'Telling the node to go back to its normal firmware.':d.wait?'Waiting for the node to call. It calls every 15 minutes, or when you click its button.':'Now listening to '+['Bluetooth','private'][d.link]+', Wi-Fi '+(d.busy?'busy':'quiet')+', '+d.left+' s left in this turn. Hub Wi-Fi channel '+d.wch+', '+d.rssi+' dBm.';
$('live').innerHTML=d.live.map(r=>'<div class=c><h2>Node '+E(r.node)+' at '+E(r.name)+'</h2><p class=s>'+r.mins+' min. Last heard '+r.ago+' s ago'+(r.held?', <b>'+r.held+' readings missed since then</b>':'')+'. Supply '+(r.mv/1000).toFixed(2)+' V.</p>'+T(r)+'</div>').join('')||'<div class=c>No node has joined yet.</div>';
$('kept').innerHTML=d.kept.length?'<h2>Earlier spots</h2>'+d.kept.map(r=>'<details class=c><summary>'+E(r.name)+', node '+E(r.node)+', '+r.mins+' min: Bluetooth '+P(sum(r.c[0],r.c[1]))+', private '+P(sum(r.c[2],r.c[3]))+' lost</summary>'+T(r)+'</details>').join(''):''}catch(e){$('now').textContent='No answer from the hub. Trying again.'}}
$('sp').onclick=async()=>{const n=$('nm').value.trim();if(!n){$('msg').textContent='Type a name for the new spot first.';return}await fetch('/spot',{method:'POST',body:new URLSearchParams({name:n})});$('nm').value='';go()};
$('bk').onclick=async()=>{if(!confirm('Go back to the normal hub firmware? This clears the results on the hub. Download the numbers first.'))return;const r=await fetch('/back',{method:'POST'});$('msg').textContent=await r.text()};
go();setInterval(go,20000)</script>)PG";

// ---------------- start ----------------
static void addRoutes() {
  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", PAGE); });
  server.on("/data", HTTP_GET, handleData);
  server.on("/csv", HTTP_GET, handleCsv);
  server.on("/spot", HTTP_POST, [] { String n = server.arg("name"); n.replace("\"", "'"); n.trim(); if (!n.length()) { server.send(400, "text/plain", "No name."); return; } keepSpot(); spot = n.substring(0, 19); server.send(200, "text/plain", "ok"); });
  server.on("/back", HTTP_POST, [] {  server.send(200, "text/plain", "Telling the node to go back first: 1 to 3 minutes. Then this page stops answering, and about 30 seconds later the hub's normal page is there again."); backBegin(millis()); });
}

void setup() {
  Serial.begin(115200);
  digitalWrite(D10, HIGH); pinMode(D10, OUTPUT);   // EVT1 board: oscillator off (low would power it)
  pinMode(BTN1, INPUT_PULLUP); pinMode(BTN2, INPUT_PULLUP);
  esp_reset_reason_t r = esp_reset_reason();
  if (crashMagic != SAVED_MAGIC || r == ESP_RST_POWERON) { crashMagic = SAVED_MAGIC; crashes = 0; }
  if (r == ESP_RST_PANIC || r == ESP_RST_INT_WDT || r == ESP_RST_TASK_WDT || r == ESP_RST_WDT) crashes++;
  Serial.printf("\ngroundwell %s (test build). Crashes in a row: %lu\n", BUILD, (unsigned long)crashes);
  if (crashes >= 3) { String why; Serial.println("Crashed three times: back to the normal firmware."); if (goBack(why)) restartSoon(); Serial.println(why); }

  q = xQueueCreate(64, sizeof(Heard));
  resultsLoad();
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
    st.heard(h.link, h.m, h.rssi, h.ms);
    if (h.m.boot) { joined = true; if (backAt && h.link == GL_PRIV) backHeard = h.ms; }
  }
  uint32_t now = millis();
  st.tick(now);
  if (waiting && joined) { waiting = false; runAt = now; Serial.println("A node has joined: taking turns from now on."); startTurn(now); }
  if (!waiting && !backAt && now - turnAt >= TURN_MS) startTurn(now);
  backTick(now);
  if (nowLink == GL_BLE && now - clearedAt > 10000) { clearedAt = now; scan->clearResults(); }     // as the normal hub does

  bool on = WiFi.status() == WL_CONNECTED;
  if (on && !up) { Serial.printf("Page: http://%s or http://gw-trial.local\n", WiFi.localIP().toString().c_str()); MDNS.begin("gw-trial"); MDNS.addService("http", "tcp", 80); server.begin(); }
  up = on;
  if (on) server.handleClient();
  wifiLoad(now);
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
