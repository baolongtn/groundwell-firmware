#pragma once
/*
  The private link, hub side (v0.24.0). What goes over the air: gw_link.h. Off unless the setting "private" is 1.

  Wi-Fi, Bluetooth and this link share one antenna. So the hub takes turns (measured in the link trial, 2027-01-01: lost
  0 of 88 readings; listening all the time at high priority shut the Wi-Fi out completely):
    high   from a quarter second before a node is due until its reading is in, or it has given up: ahead of Wi-Fi.
    low    while Bluetooth is looking for something too (after a start, a node missing, pairing, someone watching):
           behind Wi-Fi, switched off and on four times a second, because this radio can stay deaf after losing the antenna.
    off    the rest of the time.
  A task of its own does this, so an upload that holds the main loop can't make it miss a node.

  A node on the private link is asked back to Bluetooth by the "frame pending" bit in the radio's answers: for its checks,
  settings, updates and moves, all of which stay on Bluetooth.
*/
#include "gw_link.h"
extern "C" {
#include <esp_coex_i154.h>                           // it has no C++ guard of its own
}
#include <esp_ieee802154.h>
#include <esp_coexist.h>
#include <mbedtls/aes.h>

// ---- private peers (host-tested: tools/private_sim.cpp) ----
struct PrivPeer {                                    // one node on the private link, by its MAC
  char mac[18];
  uint8_t key[16];
  GwlPeer seen;
  uint32_t at, anchor, seq, doorAt;                  // last frame; its regular moment; its last reading; when it was asked over
  bool used, anchored, pend;
  uint8_t falls;
  float tries;                                       // which copy came through first, averaged
};
static PrivPeer privPeers[MAX_NODES];
enum : uint8_t { PRIV_OFF, PRIV_LOW, PRIV_HIGH };
// ---- end private peers ----
struct PrivRaw { uint32_t ms; int8_t rssi; uint8_t p[GWL_MAX]; };
static QueueHandle_t privQ = nullptr;
static volatile uint32_t privOther = 0;              // frames for us that aren't ours to read
static uint32_t privBad = 0, privGood = 0;
static uint8_t privMode = PRIV_OFF;
static bool privUp = false;

// From the radio's interrupt. It only copies: the task reads the frame.
extern "C" void IRAM_ATTR esp_ieee802154_receive_done(uint8_t *frame, esp_ieee802154_frame_info_t *info) {
  BaseType_t woke = pdFALSE;
  if (privQ && frame[0] < GWL_MAX) {
    static PrivRaw r;                                // one interrupt at a time
    r.ms = (uint32_t)(esp_timer_get_time() / 1000); r.rssi = info->rssi;
    memcpy(r.p, frame, frame[0] + 1);
    xQueueSendFromISR(privQ, &r, &woke);
  } else privOther = privOther + 1;
  esp_ieee802154_receive_handle_done(frame);
  if (woke) portYIELD_FROM_ISR();
}

static void privAes(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
  mbedtls_aes_context c; mbedtls_aes_init(&c); mbedtls_aes_setkey_enc(&c, key, 128); mbedtls_aes_crypt_ecb(&c, MBEDTLS_AES_ENCRYPT, in, out); mbedtls_aes_free(&c);
}

static void privRadio(uint8_t mode, bool again) {
  if (mode == privMode && !again) return;
  if (privMode != PRIV_OFF) esp_ieee802154_sleep();
  if (mode != PRIV_OFF) {
    bool hi = mode == PRIV_HIGH;
    esp_ieee802154_coex_config_t c; c.idle = IEEE802154_IDLE; c.txrx = hi ? IEEE802154_HIGH : IEEE802154_LOW; c.txrx_at = hi ? IEEE802154_HIGH : IEEE802154_MIDDLE;
    esp_ieee802154_set_coex_config(c);
    esp_coex_ieee802154_ack_pti_set(hi ? IEEE802154_HIGH : IEEE802154_MIDDLE);
    esp_ieee802154_receive();
  }
  privMode = mode;
}

static void privMacBytes(const char *mac, uint8_t out[6]) {   // "AA:..:FF" to the order on the air (lowest first)
  for (int i = 0; i < 6; i++) out[5 - i] = (uint8_t)strtoul(mac + 3 * i, nullptr, 16);
}
static PrivPeer *privPeer(const char *mac, bool make) {
  PrivPeer *old = nullptr;
  for (PrivPeer &p : privPeers) {
    if (p.used && !strcmp(p.mac, mac)) return &p;
    if (!old || !p.used || (old->used && millis() - p.at > millis() - old->at)) old = &p;
  }
  if (!make) return nullptr;
  memset(old, 0, sizeof *old);
  old->used = true;
  strlcpy(old->mac, mac, sizeof old->mac);
  uint8_t m[6]; privMacBytes(mac, m);
  gwlNodeKey(nodeKey, m, old->key);
  return old;
}

static void privFrame(PrivRaw &r) {
  const uint8_t *m = gwlMac(r.p);
  char mac[18];
  if (!m) { privBad++; return; }
  snprintf(mac, sizeof mac, "%02X:%02X:%02X:%02X:%02X:%02X", m[5], m[4], m[3], m[2], m[1], m[0]);
  xSemaphoreTake(lock, portMAX_DELAY);
  bool mine = !mineOnlyMode || mineHas(mac);
  xSemaphoreGive(lock);
  if (!mine) { privBad++; return; }
  PrivPeer *p = privPeer(mac, true);
  GwlCtl c; const uint8_t *d; uint8_t n;
  if (!gwlOpen(r.p, privAes, p->key, p->seen, c, d, n)) { privBad++; return; }
  privGood++;
  bool first = !p->at, fresh = first || c.seq != p->seq;
  uint32_t was = p->at;
  p->at = r.ms | 1; p->seq = c.seq; p->falls = c.falls;
  if (c.flags & GWL_ON_BEAT) { p->anchor = r.ms - c.at; p->anchored = true; }
  if (!fresh) return;                                // it didn't hear our answer: same reading again
  p->tries = p->tries > 0 ? p->tries + (c.copy + 1 - p->tries) / 8 : c.copy + 1;
  BTHomePacket bp;
  if (n < 3 || d[0] != 0xD2 || d[1] != 0xFC || !parseBTHome(d + 2, n - 2, bp)) { privBad++; return; }
  handlePacket(mac, r.rssi, 1, false, bp, false, true);
  if (bp.hasPid) Serial.printf("Reading %s #%u private try %u %d dBm %d mV\n", mac + 12, bp.pid, c.copy + 1, r.rssi, bp.hasVolt ? (int)(bp.volt * 1000) : 0);
  if (p->pend) {                                     // our answer said: open Bluetooth. It restarts now; listen for it
    p->doorAt = r.ms | 1;
    bleHardUntil = (millis() + 25000) | 1;
    evr(M_NODE, S_ACT_LO, "NODE_ASKED_OVER", "Node %s: asked to open Bluetooth", mac);
  }
  if (first || r.ms - was > 600000) evr(M_NODE, S_ACT_HI, "NODE_PRIVATE", "Node %s is on the private link (%d dBm, try %u)", mac, r.rssi, c.copy + 1);
}

// Which nodes should open Bluetooth: theirs is the next word when a check, a setting, a move or an update waits.
static void privDoors(uint32_t now) {
  for (PrivPeer &p : privPeers) {
    if (!p.used) continue;
    xSemaphoreTake(lock, portMAX_DELAY);
    int i = findNode(p.mac, false);
    bool want = i >= 0 && nodePriv[i] && now > 60000 && !jobBusy && !otaBusy && !nodes[i].updating &&
                (!nodes[i].nextCheckAt || (int32_t)(now - nodes[i].nextCheckAt) >= 0);
    xSemaphoreGive(lock);
    if (want == p.pend) continue;
    uint8_t m[6]; privMacBytes(p.mac, m);
    if (want) p.pend = esp_ieee802154_add_pending_addr(m, true) == ESP_OK;
    else { esp_ieee802154_clear_pending_addr(m, true); p.pend = false; }
  }
}

// ---- private turns (host-tested: tools/private_sim.cpp) ----
// Is this node set to use the private link? From its settings as last read back ("...;c=1:60,28:1" (2: it compares the links)).
static bool privMeant(int i) {
  for (const char *t = nodeSet[i].rb; (t = strstr(t, "28:")); t++) if (t != nodeSet[i].rb && (t[-1] == '=' || t[-1] == ',') && (t[3] == '1' || t[3] == '2') && (!t[4] || t[4] == ',' || t[4] == ';')) return true;
  return false;
}
static uint8_t privWant(uint32_t now) {
  for (PrivPeer &p : privPeers) {
    if (!p.used || !p.at) continue;
    int i = findNode(p.mac, false);
    if (i < 0 || !nodePriv[i]) continue;
    if (now - p.at < 80) return PRIV_HIGH;           // our answer may not have reached it: it asks again at once
    uint32_t per = nodeSet[i].repMs ? nodeSet[i].repMs : NODE_INTERVAL_MS, since = now - p.at;
    // A node that isn't there keeps the antenna for 4 s each time. After 3 misses it is on Bluetooth anyway, and while a
    // node is being updated or a file comes in, one miss is enough to stop waiting for it.
    if (since > (jobBusy || otaBusy ? per + per / 2 : 4 * per + per / 2)) continue;
    if (p.anchored && since > per / 2 && gwlDue(now, p.anchor, per, 250, GWL_LAST_MS + 500)) return PRIV_HIGH;
  }
  // A node on Bluetooth that is meant to go private is quiet at its moment: it has probably just gone. It kept its schedule,
  // give or take a second, and its first private reading comes 1.5 s after its Bluetooth one would have.
  for (int i = 0; i < MAX_NODES && !jobBusy && !otaBusy; i++) {
    const Node &n = nodes[i];
    if (!n.used || n.local || nodePriv[i] || !n.lastFreshAt || !privMeant(i)) continue;
    uint32_t per = nodeSet[i].repMs ? nodeSet[i].repMs : NODE_INTERVAL_MS, since = now - n.lastFreshAt, ph = since % per;
    if (per >= 20000 && since > per && since < 4 * per + per / 2 && ph >= 1200 && ph <= 6700) return PRIV_HIGH;
  }
  // Something is missing or expected: then Bluetooth listens too. Until the Wi-Fi is up it gets the antenna every other 30 s.
  if (listenMode != LISTEN_REST && !jobBusy && !otaBusy && (WiFi.status() == WL_CONNECTED || (now / 30000) % 2)) return PRIV_LOW;
  return PRIV_OFF;
}

// ---- end private turns ----

static void privTask(void *) {
  static PrivRaw r;
  uint32_t againAt = 0, doorsAt = 0;
  for (;;) {
    if (xQueueReceive(privQ, &r, pdMS_TO_TICKS(10)) == pdTRUE) { privFrame(r); while (xQueueReceive(privQ, &r, 0) == pdTRUE) privFrame(r); }
    uint32_t now = millis();
    if (!PRIVATE_HUB) { privRadio(PRIV_OFF, false); delay(200); continue; }
    uint8_t want = privWant(now);
    bool again = want == PRIV_LOW && privMode == PRIV_LOW && now - againAt >= 250;
    if (want != privMode || again) { privRadio(want, again); againAt = now; }
    if (now - doorsAt >= 500) { doorsAt = now; privDoors(now); }
  }
}

// From loop(): starts the link the first time it is switched on.
static void privLoop() {
  if (!PRIVATE_HUB || privUp) return;
  privUp = true;
  privQ = xQueueCreate(16, sizeof(PrivRaw));
  uint8_t ext[8] = {0}; esp_read_mac(ext, ESP_MAC_IEEE802154);
  esp_err_t e = esp_ieee802154_enable();
  esp_ieee802154_set_channel(GWL_CHANNEL);
  esp_ieee802154_set_panid(gwlPan(nodeKey));
  esp_ieee802154_set_short_address(GWL_HUB);
  esp_ieee802154_set_extended_address(ext);
  esp_ieee802154_set_coordinator(false);
  esp_ieee802154_set_promiscuous(false);
  esp_ieee802154_set_pending_mode(ESP_IEEE802154_AUTO_PENDING_ENHANCED);
  esp_ieee802154_set_rx_when_idle(true);             // always: otherwise its interrupt may switch the radio off itself, and that can crash
  esp_ieee802154_sleep();
  esp_err_t x = esp_coex_wifi_i154_enable();         // share the antenna by priority
  bool ok = privQ && e == ESP_OK && x == ESP_OK && xTaskCreate(privTask, "gwpriv", 5120, nullptr, 3, nullptr) == pdPASS;
  evr(M_HUB, ok ? S_ACT_HI : S_WARN_HI, "PRIVATE_LINK", ok ? "Private link on: channel %u, network %04X" : "Private link couldn't start (channel %u, network %04X)", GWL_CHANNEL, gwlPan(nodeKey));
}
