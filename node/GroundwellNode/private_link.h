#pragma once
/*
  The private link, node side (v0.21.0). What goes over the air: gw_link.h. Off unless the setting "private" is 1.

  The radio can't be Bluetooth's and ours at once, so a node is in one of two modes, and a restart (about a second) moves
  it from one to the other:
    Bluetooth  everything as before: readings, the hub's checks, settings, updates, pairing. Every start that nothing else
               explains (power, the button, a crash) begins here, so a hub can always reach the node.
    private    only readings. Each goes out at a fixed moment after its schedule and is repeated until the hub answers.
  Bluetooth to private: 3 minutes after the hub was last in, or 10 minutes after a start.
  Private to Bluetooth: the hub asks for it in its answer (it has a check, settings or an update), 3 readings in a row
  got no answer, the setting was turned off, or the button (any use of it, and FAST: the hub only listens at the
  regular moments on the private link).
  In private mode Bluefruit and the SoftDevice never start, so the RADIO registers are ours.
*/
#include "gw_link.h"

static bool     privNow = false;                     // this start runs the private link
static uint8_t  gwmHow = GWM_BT, gwmFalls = 0;       // how this start came about; falls back to Bluetooth in a row
static uint32_t privKeepWait = 0;                    // ms to the next reading, from before the restart (0 = read at once)
static uint8_t  privKey[16], privMac[6], privSession[6];
static uint16_t privPan = 0;
static uint32_t privCounter = 0, privSeq = 0, privAnswered = 0, privMissed = 0;
static uint8_t  privMissRun = 0;
static struct { bool on, beat; uint8_t copy, len, svc[GWL_DATA_MAX]; uint32_t t0; } px;   // the reading going out
static uint8_t  txBuf[GWL_MAX + 4] __attribute__((aligned(4))), rxBuf[132] __attribute__((aligned(4)));
enum : uint8_t { LT_ANSWER = 1, LT_GO_BACK = 2 };

// ---- through a restart ----
// The mode sits in GPREGRET2 (top bits 11, then the falls, then how), which a lost supply clears: Bluetooth then. The rest
// sits in memory nobody else uses, with a checksum: if it is gone, the node only loses its place in the schedule.
struct GwKeep { uint32_t magic, seq, waitMs, identMs, fastMs; uint8_t pid, pad[3]; uint32_t check; };
static GwKeep *const keepAt = (GwKeep *)0x20037F00UL;
static const uint32_t KEEP_MAGIC = 0x4B505747;
static uint32_t keepSum(const GwKeep &k) { uint32_t h = 2166136261u; const uint8_t *p = (const uint8_t *)&k; for (size_t i = 0; i < offsetof(GwKeep, check); i++) { h ^= p[i]; h *= 16777619u; } return h; }

static void modeRead() {                             // first thing at a start
  uint8_t v = NRF_POWER->GPREGRET2;
  NRF_POWER->GPREGRET2 = 0;                          // used once: a crash from here on comes back on Bluetooth
  GwKeep k = *keepAt;
  keepAt->magic = 0;
  if ((v & 0xC0) != 0xC0) return;
  gwmHow = v & 3; gwmFalls = v >> 2 & 15;
  if (k.magic != KEEP_MAGIC || k.check != keepSum(k)) return;
  packetId = k.pid; privSeq = k.seq;
  if (k.identMs && k.identMs <= IDENT_MS) identUntil = (millis() + k.identMs) | 1;
  if (k.fastMs && k.fastMs <= FAST_FOR_MS) fastUntil = (millis() + k.fastMs) | 1;
  if (k.waitMs < 3600000) privKeepWait = k.waitMs;
}
static uint32_t leftMs(uint32_t until) { return until && (int32_t)(until - millis()) > 0 ? until - millis() : 0; }
static void modeRestart(uint8_t how, uint32_t waitMs) {
  GwKeep k = {KEEP_MAGIC, privSeq, waitMs, leftMs(identUntil), leftMs(fastUntil), packetId, {0, 0, 0}, 0};
  uint8_t v = 0xC0 | (gwmFalls > 15 ? 15 : gwmFalls) << 2 | how, on = 0;
  Serial.printf("Radio: restarting %s\n", how == GWM_PRIVATE ? "into the private link" : how == GWM_DOOR ? "into Bluetooth: the hub wants in" : how == GWM_FALL ? "into Bluetooth: no answer on the private link" : "into Bluetooth");
  Serial.flush();
  delay(20);
  sd_softdevice_is_enabled(&on);
  if (on) { sd_power_gpregret_clr(1, 0xFF); sd_power_gpregret_set(1, v); } else NRF_POWER->GPREGRET2 = v;
  leaveUsb();
  __disable_irq();
  k.check = keepSum(k);
  *keepAt = k;
  __DSB();
  NVIC_SystemReset();
}

// If private mode ever hangs: a timer nothing here can hold up restarts the node, onto Bluetooth. (Not the chip's watchdog:
// it would keep running after the restart.) 3 minutes, longer than any calibration command takes.
extern "C" void RTC2_IRQHandler(void) { NVIC_SystemReset(); }
static void guardKick() { if (privNow) NRF_RTC2->TASKS_CLEAR = 1; }
static void guardOn() {
  NRF_RTC2->PRESCALER = 4095;                        // 8 ticks a second
  NRF_RTC2->CC[0] = 180 * 8; NRF_RTC2->EVENTS_COMPARE[0] = 0; NRF_RTC2->INTENSET = RTC_INTENSET_COMPARE0_Msk;
  NVIC_ClearPendingIRQ(RTC2_IRQn); NVIC_SetPriority(RTC2_IRQn, 0); NVIC_EnableIRQ(RTC2_IRQn);
  NRF_RTC2->TASKS_CLEAR = 1; NRF_RTC2->TASKS_START = 1;
}

// ---- the radio ----
// Its 32 MHz crystal: USB needs it too, so it is only stopped without USB.
static bool usbIn() { return NRF_POWER->USBREGSTATUS & POWER_USBREGSTATUS_VBUSDETECT_Msk; }
static void hfOn() {
  const uint32_t X = (CLOCK_HFCLKSTAT_SRC_Xtal << CLOCK_HFCLKSTAT_SRC_Pos) | (CLOCK_HFCLKSTAT_STATE_Running << CLOCK_HFCLKSTAT_STATE_Pos);
  if ((NRF_CLOCK->HFCLKSTAT & X) == X) return;     // already running
  NRF_CLOCK->EVENTS_HFCLKSTARTED = 0; NRF_CLOCK->TASKS_HFCLKSTART = 1;
  uint32_t t = micros(); while (!NRF_CLOCK->EVENTS_HFCLKSTARTED && micros() - t < 5000) {}
}
static void hfOff() { if (!usbIn()) NRF_CLOCK->TASKS_HFCLKSTOP = 1; }

static bool waitEv(volatile uint32_t &ev, uint32_t us) { uint32_t t = micros(); while (!ev) if (micros() - t > us) return false; return true; }
static void radioReset() {                         // every register back to its default, off
  NRF_RADIO->POWER = 0; (void)NRF_RADIO->POWER; NRF_RADIO->POWER = 1;
  NRF_RADIO->INTENCLR = 0xFFFFFFFF;
  NRF_RADIO->TXPOWER = (uint8_t)TX_POWER_DBM;
}
static void radioOff() { NRF_RADIO->SHORTS = 0; NRF_RADIO->EVENTS_DISABLED = 0; if (NRF_RADIO->STATE) { NRF_RADIO->TASKS_DISABLE = 1; waitEv(NRF_RADIO->EVENTS_DISABLED, 500); } }

static void privMode() {
  radioReset();
  NRF_RADIO->MODE = RADIO_MODE_MODE_Ieee802154_250Kbit;
  NRF_RADIO->MODECNF0 = RADIO_MODECNF0_RU_Fast | (RADIO_MODECNF0_DTX_Center << RADIO_MODECNF0_DTX_Pos);
  NRF_RADIO->PCNF0 = (8UL << RADIO_PCNF0_LFLEN_Pos) | (RADIO_PCNF0_PLEN_32bitZero << RADIO_PCNF0_PLEN_Pos) | (RADIO_PCNF0_CRCINC_Include << RADIO_PCNF0_CRCINC_Pos);
  NRF_RADIO->PCNF1 = 127UL << RADIO_PCNF1_MAXLEN_Pos;
  NRF_RADIO->CRCCNF = 2 | (RADIO_CRCCNF_SKIPADDR_Ieee802154 << RADIO_CRCCNF_SKIPADDR_Pos);
  NRF_RADIO->CRCPOLY = 0x11021; NRF_RADIO->CRCINIT = 0;
  // Is the channel free? Signal strength only: busy above -60 dBm (-92 + 32). The scale is
  // 1 dB a step: the datasheet's "times 4" is wrong (nRF52840 erratum 236). 8 here meant -84 dBm, and a noisy spot
  // held back the first three copies of every reading. Not the correlator with a
  // count above 0: it takes noise for another radio. In the link trial it held back most copies, once 33 of 33.
  NRF_RADIO->CCACTRL = RADIO_CCACTRL_CCAMODE_EdMode | (32UL << RADIO_CCACTRL_CCAEDTHRES_Pos);
  NRF_RADIO->FREQUENCY = 5 + 5 * (GWL_CHANNEL - 11);
}
static uint32_t dSent = 0, dBusy = 0, dStuck = 0, dOther = 0;   // what came of each try, for INFO
static uint8_t privSend(uint8_t sn, bool look) {
  uint8_t ok = 0;
  __asm volatile("" ::: "memory"); __DMB();        // txBuf is in memory before the radio reads it
  taskENTER_CRITICAL();                            // about 4 ms: the answer comes 0.2 ms after our last bit
  NRF_RADIO->PACKETPTR = (uint32_t)txBuf;
  NRF_RADIO->SHORTS = (look ? RADIO_SHORTS_RXREADY_CCASTART_Msk | RADIO_SHORTS_CCAIDLE_TXEN_Msk | RADIO_SHORTS_CCABUSY_DISABLE_Msk : 0) |
                      RADIO_SHORTS_TXREADY_START_Msk | RADIO_SHORTS_PHYEND_DISABLE_Msk;
  NRF_RADIO->EVENTS_DISABLED = 0; NRF_RADIO->EVENTS_PHYEND = 0; NRF_RADIO->EVENTS_CCABUSY = 0;
  if (look) NRF_RADIO->TASKS_RXEN = 1; else NRF_RADIO->TASKS_TXEN = 1;
  uint32_t n = 0; while (!NRF_RADIO->EVENTS_DISABLED && ++n < 80000) {}          // 7 ms or more, a full frame takes 3.3 (micros() stands still in here)
  if (NRF_RADIO->EVENTS_CCABUSY) dBusy++; else if (!NRF_RADIO->EVENTS_PHYEND) dStuck++;
  if (NRF_RADIO->EVENTS_PHYEND) {
    dSent++;
    NRF_RADIO->PACKETPTR = (uint32_t)rxBuf; rxBuf[0] = 0;
    // END, not PHYEND: on the nRF52840 PHYEND only comes when sending. The link trial waited for it once and never saw an answer.
    NRF_RADIO->SHORTS = RADIO_SHORTS_RXREADY_START_Msk | RADIO_SHORTS_END_DISABLE_Msk;
    NRF_RADIO->EVENTS_END = 0; NRF_RADIO->EVENTS_CRCERROR = 0;
    NRF_RADIO->EVENTS_DISABLED = 0; NRF_RADIO->EVENTS_CRCOK = 0; NRF_RADIO->EVENTS_PHYEND = 0;
    NRF_RADIO->TASKS_RXEN = 1;
    for (n = 0; !NRF_RADIO->EVENTS_DISABLED && ++n < 12000;) {}                  // 1.1 ms or more: 0.19 ms pause + 0.35 ms answer
    __DMB(); __asm volatile("" ::: "memory");      // the radio wrote rxBuf behind the compiler's back
    if (NRF_RADIO->EVENTS_DISABLED && NRF_RADIO->EVENTS_CRCOK && rxBuf[0] == 5 && (rxBuf[1] & 7) == 2 && rxBuf[3] == sn)
      ok = rxBuf[1] & 0x10 ? LT_GO_BACK : LT_ANSWER;
    if (ok) {} else if (NRF_RADIO->EVENTS_CRCOK || NRF_RADIO->EVENTS_CRCERROR) dOther++;
  }
  taskEXIT_CRITICAL();
  radioOff();
  return ok;
}


// One AES block, by the chip (the SoftDevice is off, so the ECB unit is ours).
static void privAes(const uint8_t key[16], const uint8_t in[16], uint8_t out[16]) {
  static struct { uint8_t key[16], in[16], out[16]; } d __attribute__((aligned(4)));
  memcpy(d.key, key, 16); memcpy(d.in, in, 16);
  __asm volatile("" ::: "memory"); __DMB();
  NRF_ECB->ECBDATAPTR = (uint32_t)&d;
  do {
    NRF_ECB->EVENTS_ENDECB = 0; NRF_ECB->EVENTS_ERRORECB = 0; NRF_ECB->TASKS_STARTECB = 1;
    for (uint32_t n = 0; !NRF_ECB->EVENTS_ENDECB && !NRF_ECB->EVENTS_ERRORECB && n < 10000; n++) {}
  } while (NRF_ECB->EVENTS_ERRORECB);
  __DMB(); __asm volatile("" ::: "memory");
  memcpy(out, d.out, 16);
}

static uint32_t privCompare() { return PRIVATE_LINK == 2 ? gwmCompareMs(REPORT_MS) : 0; }
static bool privWanted() { return PRIVATE_LINK && keyOk && !setRec.trial; }

static void privBegin() {
  uint32_t a = NRF_FICR->DEVICEADDR[0], b = NRF_FICR->DEVICEADDR[1];      // the node's Bluetooth address (random static)
  for (int i = 0; i < 4; i++) privMac[i] = a >> (8 * i);
  privMac[4] = b; privMac[5] = (b >> 8) | 0xC0;
  gwlNodeKey(linkKey, privMac, privKey);
  privPan = gwlPan(linkKey);
  NRF_RNG->CONFIG = 1; NRF_RNG->TASKS_START = 1;                          // with bias correction
  for (int i = 0; i < 10; i++) {
    NRF_RNG->EVENTS_VALRDY = 0; waitEv(NRF_RNG->EVENTS_VALRDY, 5000);
    if (i < 6) privSession[i] = NRF_RNG->VALUE; else privCounter = privCounter << 4 | (NRF_RNG->VALUE & 15);
  }
  NRF_RNG->TASKS_STOP = 1;
  randomSeed(privSession[0] | privSession[1] << 8 | privSession[2] << 16);
  guardOn();
}

// A reading to send. t0: its sending moment. beat: it is on the regular schedule.
static void privStart(const uint8_t *svc, uint8_t len, uint32_t t0, bool beat) {
  px.on = true; px.beat = beat; px.copy = 0; px.len = len > GWL_DATA_MAX ? GWL_DATA_MAX : len; px.t0 = t0;
  memcpy(px.svc, svc, px.len);
  privSeq++;
}
static uint32_t privWaitMs() {                       // until the next copy
  if (!px.on) return UINT32_MAX;
  int32_t d = (int32_t)(px.t0 + gwlDelay(px.copy, gwlPick(privMac, privSeq, px.copy)) - millis());
  return d > 0 ? d : 0;
}
// Sends the copies that are due. What came of the reading: 0 nothing yet, LT_ANSWER, LT_GO_BACK, or 0xFF for no answer at all.
static uint8_t privService() {
  while (px.on && privWaitMs() == 0) {
    uint32_t late = millis() - px.t0;
    GwlCtl c = {privSeq, (uint16_t)(late > 65535 ? 65535 : late), px.copy, (uint8_t)(px.beat ? GWL_ON_BEAT : 0), privAnswered, dSent, gwmFalls};
    hfOn(); privMode();
    c.at = (uint16_t)(millis() - px.t0);
    gwlSeal(txBuf, privAes, privKey, privPan, privMac, privSession, ++privCounter, c, px.svc, px.len);
    uint8_t ans = privSend((uint8_t)privSeq, px.copy < 3);
    NRF_RADIO->POWER = 0;
    hfOff();
    px.copy++;
    if (ans) { px.on = false; privAnswered++; privMissRun = 0; if (privAnswered >= 60) gwmFalls = 0; return ans; }
    if (px.copy >= GWL_COPIES) { px.on = false; privMissed++; privMissRun++; return 0xFF; }
  }
  return 0;
}
