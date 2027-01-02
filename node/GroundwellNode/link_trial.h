#pragma once
/*
  groundwell link trial, node side (branch link-trial only; built with -DGW_LINK_TRIAL). Not for customers.

  Question: does a private IEEE 802.15.4 link lose fewer readings than today's Bluetooth broadcasts, at the same spot and
  time? In the trial the node sends the same message twice every 10 s:
    1. over Bluetooth, the way node 0.20.0 does: 16 copies, 250 ms apart, on channels 37, 38 and 39, nobody answers;
    2. over the private link on channel 25, until the hub answers, 16 copies at most.
  Both at +4 dBm, from the same antenna. LinkTrialHub listens to the two in turns and counts.

  It comes and goes over the air, so the node never needs a cable:
    - This is the normal node firmware with the trial added. It installs from a normal hub over Bluetooth, and until the
      trial starts it does everything node 0.20.0 does: readings, the link, settings, updates.
    - Every 15 minutes, or at a click of SW1, it restarts and calls for the trial hub on the private link. No answer:
      it carries on as a normal node. An answer: the trial runs.
    - The trial ends when the hub says so (its "Back" button), after 12 hours without an answer, or at a click when the
      trial hub is gone. The node restarts as a normal node and gives its version as 0.19.9, so the hub sends it the
      normal firmware again.
    - If the trial hub never shows up, it stops calling after about 8 hours and asks for the normal firmware too.

  During the trial the radio is driven directly (RADIO registers), before Bluefruit and the SoftDevice start. Nothing
  here writes the flash: calibration, settings and the link to the hub stay. What it remembers through a restart sits in
  GPREGRET2, which a lost supply clears: it is a normal node again then, and calls again after 15 minutes.
*/
#include "trial_packet.h"

enum : uint8_t { LT_IDLE = 0, LT_IN = 1, LT_DONE = 2 };            // bits 7-6 of GPREGRET2
static const uint8_t LT_CALL = 0x20, LT_COUNT = 0x1F;              // bit 5: call at this start; bits 4-0: calls or starts so far
static const uint32_t LT_EVERY_MS = 15UL * 60 * 1000, LT_LOST_MS = 12UL * 3600 * 1000, LT_GUARD_S = 60;
static const uint8_t LT_CALLS_MAX = 31, LT_STARTS_MAX = 6;
enum : uint8_t { LT_ANSWER = 1, LT_GO_BACK = 2 };
static const int8_t TX_DBM = 4;                                    // node 0.20.0's power
static uint8_t  sn154 = 0;
static uint8_t  txBuf[132] __attribute__((aligned(4))), rxBuf[132] __attribute__((aligned(4)));

static uint8_t ltGet() {
  uint8_t on = 0; uint32_t v = 0; sd_softdevice_is_enabled(&on);
  if (on) sd_power_gpregret_get(1, &v); else v = NRF_POWER->GPREGRET2;
  return v;
}
static void ltSet(uint8_t v) {
  uint8_t on = 0; sd_softdevice_is_enabled(&on);
  if (on) { sd_power_gpregret_clr(1, 0xFF); sd_power_gpregret_set(1, v); } else NRF_POWER->GPREGRET2 = v;
}
static uint8_t ltState() { return ltGet() >> 6; }

// If the trial ever hangs: a timer nothing here can hold up restarts the node. (Not the chip's watchdog: it would keep
// running after the restart, and the normal firmware doesn't feed it.)
extern "C" void RTC2_IRQHandler(void) { NVIC_SystemReset(); }
static void guardKick() { NRF_RTC2->TASKS_CLEAR = 1; }
static void guardOn() {
  NRF_RTC2->PRESCALER = 4095;                      // 8 ticks a second
  NRF_RTC2->CC[0] = LT_GUARD_S * 8; NRF_RTC2->EVENTS_COMPARE[0] = 0; NRF_RTC2->INTENSET = RTC_INTENSET_COMPARE0_Msk;
  NVIC_ClearPendingIRQ(RTC2_IRQn); NVIC_SetPriority(RTC2_IRQn, 0); NVIC_EnableIRQ(RTC2_IRQn);
  NRF_RTC2->TASKS_CLEAR = 1; NRF_RTC2->TASKS_START = 1;
}
static void guardOff() {
  NRF_RTC2->TASKS_STOP = 1; NRF_RTC2->INTENCLR = 0xFFFFFFFF; NVIC_DisableIRQ(RTC2_IRQn);
  NRF_RTC2->EVENTS_COMPARE[0] = 0; NVIC_ClearPendingIRQ(RTC2_IRQn); NRF_RTC2->PRESCALER = 0;
}

// ---- clock: the radio needs the 32 MHz crystal. USB needs it too, so it is only stopped without USB ----
static bool usbIn() { return NRF_POWER->USBREGSTATUS & POWER_USBREGSTATUS_VBUSDETECT_Msk; }
static void hfOn() {
  const uint32_t X = (CLOCK_HFCLKSTAT_SRC_Xtal << CLOCK_HFCLKSTAT_SRC_Pos) | (CLOCK_HFCLKSTAT_STATE_Running << CLOCK_HFCLKSTAT_STATE_Pos);
  if ((NRF_CLOCK->HFCLKSTAT & X) == X) return;     // already running
  NRF_CLOCK->EVENTS_HFCLKSTARTED = 0; NRF_CLOCK->TASKS_HFCLKSTART = 1;
  uint32_t t = micros(); while (!NRF_CLOCK->EVENTS_HFCLKSTARTED && micros() - t < 5000) {}
}
static void hfOff() { if (!usbIn()) NRF_CLOCK->TASKS_HFCLKSTOP = 1; }

// ---- radio ----
static bool waitEv(volatile uint32_t &ev, uint32_t us) { uint32_t t = micros(); while (!ev) if (micros() - t > us) return false; return true; }
static void radioReset() {                         // every register back to its default, off
  NRF_RADIO->POWER = 0; (void)NRF_RADIO->POWER; NRF_RADIO->POWER = 1;
  NRF_RADIO->INTENCLR = 0xFFFFFFFF;
  NRF_RADIO->TXPOWER = (uint8_t)TX_DBM;
}
static void radioOff() { NRF_RADIO->SHORTS = 0; NRF_RADIO->EVENTS_DISABLED = 0; if (NRF_RADIO->STATE) { NRF_RADIO->TASKS_DISABLE = 1; waitEv(NRF_RADIO->EVENTS_DISABLED, 500); } }

static void bleMode() {
  radioReset();
  NRF_RADIO->MODE = RADIO_MODE_MODE_Ble_1Mbit;
  NRF_RADIO->MODECNF0 = RADIO_MODECNF0_RU_Fast | (RADIO_MODECNF0_DTX_Center << RADIO_MODECNF0_DTX_Pos);
  NRF_RADIO->PCNF0 = (8UL << RADIO_PCNF0_LFLEN_Pos) | (1UL << RADIO_PCNF0_S0LEN_Pos);
  NRF_RADIO->PCNF1 = (39UL << RADIO_PCNF1_MAXLEN_Pos) | (3UL << RADIO_PCNF1_BALEN_Pos) | (1UL << RADIO_PCNF1_WHITEEN_Pos);
  NRF_RADIO->BASE0 = 0x89BED600; NRF_RADIO->PREFIX0 = 0x8E;         // the advertising access address, 0x8E89BED6
  NRF_RADIO->TXADDRESS = 0;
  NRF_RADIO->CRCCNF = 3 | (RADIO_CRCCNF_SKIPADDR_Skip << RADIO_CRCCNF_SKIPADDR_Pos);
  NRF_RADIO->CRCPOLY = 0x00065B; NRF_RADIO->CRCINIT = 0x555555;
}
static void bleSend(uint8_t len) {                 // one copy on each of the three advertising channels
  static const uint8_t ch[3] = {37, 38, 39}, mhz[3] = {2, 26, 80};
  (void)len;
  __asm volatile("" ::: "memory"); __DMB();
  for (int i = 0; i < 3; i++) {
    NRF_RADIO->FREQUENCY = mhz[i]; NRF_RADIO->DATAWHITEIV = ch[i];
    NRF_RADIO->PACKETPTR = (uint32_t)txBuf;
    NRF_RADIO->SHORTS = RADIO_SHORTS_READY_START_Msk | RADIO_SHORTS_END_DISABLE_Msk;
    NRF_RADIO->EVENTS_DISABLED = 0; NRF_RADIO->TASKS_TXEN = 1;
    waitEv(NRF_RADIO->EVENTS_DISABLED, 2000);
  }
}

static void privMode() {
  radioReset();
  NRF_RADIO->MODE = RADIO_MODE_MODE_Ieee802154_250Kbit;
  NRF_RADIO->MODECNF0 = RADIO_MODECNF0_RU_Fast | (RADIO_MODECNF0_DTX_Center << RADIO_MODECNF0_DTX_Pos);
  NRF_RADIO->PCNF0 = (8UL << RADIO_PCNF0_LFLEN_Pos) | (RADIO_PCNF0_PLEN_32bitZero << RADIO_PCNF0_PLEN_Pos) | (RADIO_PCNF0_CRCINC_Include << RADIO_PCNF0_CRCINC_Pos);
  NRF_RADIO->PCNF1 = 127UL << RADIO_PCNF1_MAXLEN_Pos;
  NRF_RADIO->CRCCNF = 2 | (RADIO_CRCCNF_SKIPADDR_Ieee802154 << RADIO_CRCCNF_SKIPADDR_Pos);
  NRF_RADIO->CRCPOLY = 0x11021; NRF_RADIO->CRCINIT = 0;
  // Is the channel free? Signal strength only: busy above -60 dBm (-92 + 4 x 8). 0.20.0.2 and before used the correlator with a
  // count of 2, which takes noise for another radio: it held back most copies, once 33 of 33 (seen 2027-01-01).
  NRF_RADIO->CCACTRL = RADIO_CCACTRL_CCAMODE_EdMode | (8UL << RADIO_CCACTRL_CCAEDTHRES_Pos);
  NRF_RADIO->FREQUENCY = 5 + 5 * (GT_CHANNEL - 11);
}
// Sends txBuf and waits for the hub's answer. Its "frame pending" bit is the hub saying: the trial is over, go back.
static uint16_t dSent = 0, dBusy = 0, dStuck = 0, dAnswer = 0, dOther = 0, dBadSum = 0;   // what came of each try, for the serial line
// look: check first whether the channel is free, and don't send if it isn't. Later copies go out either way, as Bluetooth's do.
static uint8_t privSend(uint8_t sn, bool look) {
  uint8_t ok = 0;
  __asm volatile("" ::: "memory"); __DMB();        // txBuf is in memory before the radio reads it
  taskENTER_CRITICAL();                            // 3 ms at most: the answer comes 0.2 ms after our last bit
  NRF_RADIO->PACKETPTR = (uint32_t)txBuf;
  NRF_RADIO->SHORTS = (look ? RADIO_SHORTS_RXREADY_CCASTART_Msk | RADIO_SHORTS_CCAIDLE_TXEN_Msk | RADIO_SHORTS_CCABUSY_DISABLE_Msk : 0) |
                      RADIO_SHORTS_TXREADY_START_Msk | RADIO_SHORTS_PHYEND_DISABLE_Msk;
  NRF_RADIO->EVENTS_DISABLED = 0; NRF_RADIO->EVENTS_PHYEND = 0; NRF_RADIO->EVENTS_CCABUSY = 0;
  if (look) NRF_RADIO->TASKS_RXEN = 1; else NRF_RADIO->TASKS_TXEN = 1;
  uint32_t n = 0; while (!NRF_RADIO->EVENTS_DISABLED && ++n < 30000) {}          // 3 ms or more (micros() stands still in here)
  if (NRF_RADIO->EVENTS_CCABUSY) dBusy++; else if (!NRF_RADIO->EVENTS_PHYEND) dStuck++;
  if (NRF_RADIO->EVENTS_PHYEND) {
    dSent++;
    NRF_RADIO->PACKETPTR = (uint32_t)rxBuf; rxBuf[0] = 0;
    // END, not PHYEND: on the nRF52840 PHYEND only comes when sending. 0.20.0.1 waited for it and never saw an answer.
    NRF_RADIO->SHORTS = RADIO_SHORTS_RXREADY_START_Msk | RADIO_SHORTS_END_DISABLE_Msk;
    NRF_RADIO->EVENTS_END = 0; NRF_RADIO->EVENTS_CRCERROR = 0;
    NRF_RADIO->EVENTS_DISABLED = 0; NRF_RADIO->EVENTS_CRCOK = 0; NRF_RADIO->EVENTS_PHYEND = 0;
    NRF_RADIO->TASKS_RXEN = 1;
    for (n = 0; !NRF_RADIO->EVENTS_DISABLED && ++n < 12000;) {}                  // 1.1 ms or more: 0.19 ms pause + 0.35 ms answer
    __DMB(); __asm volatile("" ::: "memory");      // the radio wrote rxBuf behind the compiler's back
    if (NRF_RADIO->EVENTS_CRCERROR) dBadSum++;
    if (NRF_RADIO->EVENTS_DISABLED && NRF_RADIO->EVENTS_CRCOK && rxBuf[0] == 5 && (rxBuf[1] & 7) == 2 && rxBuf[3] == sn)
      ok = rxBuf[1] & 0x10 ? LT_GO_BACK : LT_ANSWER;
    if (ok) dAnswer++; else if (NRF_RADIO->EVENTS_CRCOK) dOther++;
  }
  taskEXIT_CRITICAL();
  radioOff();
  return ok;
}

// ---- the rest ----
static uint32_t ltRandom() {                       // the chip's own random numbers
  uint32_t r = 0; NRF_RNG->TASKS_START = 1;
  for (int i = 0; i < 4; i++) { NRF_RNG->EVENTS_VALRDY = 0; waitEv(NRF_RNG->EVENTS_VALRDY, 2000); r = r << 8 | (NRF_RNG->VALUE & 255); }
  NRF_RNG->TASKS_STOP = 1; return r;
}
static void ltRestart() { leaveUsb(); NVIC_SystemReset(); }
// Waits, and looks at SW1 four times a second. A press restarts the node (see ltBoot for what comes then).
static void ltSleepUntil(uint32_t t) {
  for (;;) {
    guardKick();
    if (digitalRead(PIN_BUTTON) == LOW || buttonLatched()) {
      for (uint32_t t0 = millis(); digitalRead(PIN_BUTTON) == LOW && millis() - t0 < 30000;) { guardKick(); delay(20); }
      ltRestart();
    }
    int32_t d = (int32_t)(t - millis());
    if (d <= 0) return;
    delay(d > 250 ? 250 : d);
  }
}
static uint16_t ltNodeId() { return NRF_FICR->DEVICEADDR[0] & 0xFFFF; }

// Calls for the trial hub: a few private frames every 2 s. They carry start number 0, which the hub answers but doesn't count.
static uint8_t ltCall(uint32_t forMs) {
  uint8_t msg[GT_LEN], ans = 0; GtMsg m = {ltNodeId(), 0, 0, 0, 0, (uint16_t)(readVDD() * 1000), 0, 0, 0};
  gtPack(m, msg);
  for (uint32_t t0 = millis(), n = 0; !ans && millis() - t0 < forMs; n++) {
    ltSleepUntil(t0 + n * 2000 + random(0, 50));
    hfOn(); privMode();
    uint8_t sn = ++sn154; gt154Frame(sn, m.node, msg, txBuf);
    for (int c = 0; c < 3 && !ans; c++) { ans = privSend(sn, c == 0); if (!ans) delay(8); }
    NRF_RADIO->POWER = 0; hfOff();
  }
  return ans;
}

// The trial itself. Only a restart gets out of it.
static void ltRun() {
  uint16_t nodeId = ltNodeId(), bootId = (ltRandom() & 0xFFFF) | 1, privAsked = 0, privAcked = 0;
  uint32_t a = NRF_FICR->DEVICEADDR[0], b = NRF_FICR->DEVICEADDR[1], seqNo = 0, began = millis(), lastAns = began, cycle = began + 50;
  uint8_t bleAddr[6], msg[GT_LEN]; bool settled = false;
  for (int i = 0; i < 4; i++) bleAddr[i] = a >> (8 * i);
  bleAddr[4] = (b & 255) ^ 0x54; bleAddr[5] = (b >> 8 & 255) | 0xC0;      // not the node's own address: normal hubs must not mix them up
  dSent = dBusy = dStuck = dAnswer = dOther = dBadSum = 0;
  Serial.printf("Link trial: node %04X, start %04X. Counters only, no plant readings.\n", nodeId, bootId);
  for (;;) {
    ltSleepUntil(cycle);
    GtMsg m = {nodeId, bootId, seqNo, 0, 0, (uint16_t)(readVDD() * 1000), privAsked, privAcked, dSent};
    hfOn(); bleMode();
    for (uint8_t c = 0; c < GT_COPIES; c++) {
      ltSleepUntil(cycle + c * GT_BLE_GAP_MS + random(0, 11));         // Bluetooth adds 0 to 10 ms too, so two nodes don't stay in step
      hfOn();
      m.at = millis() - cycle; m.copy = c; gtPack(m, msg);
      bleSend(gtBlePdu(bleAddr, msg, txBuf));
      hfOff();
    }
    uint8_t ans = 0, c = 0, sn = ++sn154;
    hfOn(); privMode(); hfOff();
    privAsked++;
    for (; c < GT_COPIES && !ans; c++) {
      ltSleepUntil(cycle + GT_PRIV_AT_MS + gtPrivDelay(c) + random(0, 5));
      hfOn();
      m.at = millis() - cycle; m.copy = c; m.privAsked = privAsked; m.privAcked = privAcked; m.privSent = dSent;      // copies that really went out
      gtPack(m, msg); gt154Frame(sn, nodeId, msg, txBuf);
      ans = privSend(sn, c < 3);
      hfOff();
    }
    NRF_RADIO->POWER = 0;
    uint32_t now = millis();
    if (ans) { privAcked++; lastAns = now; digitalWrite(LED_GREEN, LOW); delay(15); digitalWrite(LED_GREEN, HIGH); }
    if (ans == LT_GO_BACK || now - lastAns > LT_LOST_MS) {
      ltSet(LT_DONE << 6);
      digitalWrite(LED_GREEN, LOW); delay(400); digitalWrite(LED_GREEN, HIGH);
      ltRestart();
    }
    if (!settled && now - began > 3600000UL) { settled = true; ltSet(LT_IN << 6); }      // an hour without trouble: starts count from 0 again
    if (usbIn()) Serial.printf("reading %lu: private %s after %u, %u mV. So far: sent %u, channel busy %u, stuck %u, answers %u, damaged %u\n", (unsigned long)seqNo, ans ? "answered" : "not answered", c, m.mv, dSent, dBusy, dStuck, dAnswer, dBadSum);
    seqNo++; cycle += GT_CYCLE_MS;
  }
}

// At every start, before Bluetooth comes up. Comes back unless the trial runs.
static void ltBoot() {
  uint8_t v = ltGet(), st = v >> 6, n = v & LT_COUNT;
  bool in = st == LT_IN;
  if (!in && !(v & LT_CALL)) return;               // an ordinary start
  ltSet(v & ~LT_CALL);
  flash(2);
  randomSeed(ltRandom()); sn154 = ltRandom();
  guardOn();
  // The hub waits on the private link until it knows a node, so a short call finds it. Later it takes turns, 3 minutes each.
  uint8_t ans = in && n >= LT_STARTS_MAX ? LT_GO_BACK : ltCall(in ? 200000 : 20000);
  Serial.printf("Link trial: called for the hub: %s. Sent %u, channel busy %u, radio stuck %u, answers %u, other frames %u, damaged %u\n",
                ans == LT_ANSWER ? "it answered" : ans == LT_GO_BACK ? "trial over" : "no answer", dSent, dBusy, dStuck, dAnswer, dOther, dBadSum);
  if (ans == LT_ANSWER) { ltSet(LT_IN << 6 | (in ? n + 1 : 1)); ltRun(); }
  if (in || ans == LT_GO_BACK) ltSet(LT_DONE << 6);
  guardOff(); radioReset(); NRF_RADIO->POWER = 0; NRF_RADIO->POWER = 1; hfOff();
}

// From the normal firmware's waiting loop: time to call again?
static void ltTick(bool busy) {
  if (busy || millis() < LT_EVERY_MS) return;
  uint8_t v = ltGet();
  if (v >> 6 != LT_IDLE) return;
  uint8_t n = (v & LT_COUNT) + 1;
  ltSet(n > LT_CALLS_MAX ? LT_DONE << 6 : LT_CALL | n);
  Serial.println("Link trial: restarting to call for the trial hub");
  Serial.flush(); delay(50);
  ltRestart();
}
// A click of SW1: call at the next start.
static void ltClick() { ltSet(ltGet() | LT_CALL); }
