/*
  groundwell link trial, node side. A TEST BUILD, not node firmware: it sends counters, not plant readings.

  Question: does a private IEEE 802.15.4 link lose fewer readings than today's Bluetooth broadcasts, at the same spot and
  time? Every 10 s this node sends the same message twice:
    1. over Bluetooth, the way node 0.20.0 does: 16 copies, 250 ms apart, on channels 37, 38 and 39, nobody answers;
    2. over the private link on channel 25, until the hub answers, 16 copies at most.
  Both at +4 dBm, from the same antenna. LinkTrialHub listens to the two in turns and counts.

  Board: XIAO nRF52840 on the GROUNDWELL EVT1 board (or bare). Build for Seeeduino:nrf52:xiaonRF52840.
  Load: coin cell OUT, USB in, double-tap reset, copy LinkTrialNode.uf2 to the drive. Then USB out, coin cell in.
  Back: the same way with GroundwellNode-evt1.uf2. This build never writes the flash, so calibration and the link to the
  hub are still there.

  Light: a short green flash each time the hub answers. It only answers during the private turns (3 minutes in 6).

  The radio is driven directly (RADIO registers). Bluefruit and the SoftDevice stay off, so nothing else uses it.
*/
#include <initializer_list>
#include <Arduino.h>
#include "trial_packet.h"

static const int8_t TX_DBM = 4;                    // node 0.20.0's power
static uint16_t nodeId, bootId, privAsked = 0, privAcked = 0, privSent = 0;
static uint8_t  bleAddr[6];
static uint32_t seqNo = 0;
static uint8_t  sn154 = 0;
static uint8_t  txBuf[132] __attribute__((aligned(4))), rxBuf[132] __attribute__((aligned(4)));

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
  NRF_RADIO->CCACTRL = RADIO_CCACTRL_CCAMODE_CarrierMode | (0x14UL << RADIO_CCACTRL_CCACORRTHRES_Pos) | (0x02UL << RADIO_CCACTRL_CCACORRCNT_Pos);
  NRF_RADIO->FREQUENCY = 5 + 5 * (GT_CHANNEL - 11);
}
// Sends txBuf and waits for the hub's answer. True if it came.
static bool privSend(uint8_t sn) {
  bool ok = false;
  taskENTER_CRITICAL();                            // 3 ms at most: the answer comes 0.2 ms after our last bit
  NRF_RADIO->PACKETPTR = (uint32_t)txBuf;
  NRF_RADIO->SHORTS = RADIO_SHORTS_RXREADY_CCASTART_Msk | RADIO_SHORTS_CCAIDLE_TXEN_Msk | RADIO_SHORTS_CCABUSY_DISABLE_Msk |
                      RADIO_SHORTS_TXREADY_START_Msk | RADIO_SHORTS_PHYEND_DISABLE_Msk;
  NRF_RADIO->EVENTS_DISABLED = 0; NRF_RADIO->EVENTS_PHYEND = 0; NRF_RADIO->EVENTS_CCABUSY = 0;
  NRF_RADIO->TASKS_RXEN = 1;                       // listen first: another 802.15.4 device may be sending
  uint32_t n = 0; while (!NRF_RADIO->EVENTS_DISABLED && ++n < 30000) {}          // 3 ms or more (micros() stands still in here)
  if (NRF_RADIO->EVENTS_PHYEND) {
    NRF_RADIO->PACKETPTR = (uint32_t)rxBuf; rxBuf[0] = 0;
    NRF_RADIO->SHORTS = RADIO_SHORTS_RXREADY_START_Msk | RADIO_SHORTS_PHYEND_DISABLE_Msk;
    NRF_RADIO->EVENTS_DISABLED = 0; NRF_RADIO->EVENTS_CRCOK = 0; NRF_RADIO->EVENTS_PHYEND = 0;
    NRF_RADIO->TASKS_RXEN = 1;
    for (n = 0; !NRF_RADIO->EVENTS_DISABLED && ++n < 12000;) {}                  // 1.1 ms or more: 0.19 ms pause + 0.35 ms answer
    ok = NRF_RADIO->EVENTS_DISABLED && NRF_RADIO->EVENTS_CRCOK && rxBuf[0] == 5 && (rxBuf[1] & 7) == 2 && rxBuf[3] == sn;
  }
  taskEXIT_CRITICAL();
  radioOff();
  return ok;
}

// ---- the rest ----
static uint16_t supplyMv() {
  volatile int16_t v = 0;
  NRF_SAADC->RESOLUTION = SAADC_RESOLUTION_VAL_12bit; NRF_SAADC->ENABLE = 1;
  for (int i = 0; i < 8; i++) { NRF_SAADC->CH[i].PSELP = 0; NRF_SAADC->CH[i].PSELN = 0; }
  NRF_SAADC->CH[0].CONFIG = (SAADC_CH_CONFIG_GAIN_Gain1_6 << SAADC_CH_CONFIG_GAIN_Pos) | (SAADC_CH_CONFIG_REFSEL_Internal << SAADC_CH_CONFIG_REFSEL_Pos) | (SAADC_CH_CONFIG_TACQ_10us << SAADC_CH_CONFIG_TACQ_Pos);
  NRF_SAADC->CH[0].PSELP = SAADC_CH_PSELP_PSELP_VDD;
  NRF_SAADC->RESULT.PTR = (uint32_t)&v; NRF_SAADC->RESULT.MAXCNT = 1;
  NRF_SAADC->EVENTS_STARTED = NRF_SAADC->EVENTS_END = NRF_SAADC->EVENTS_STOPPED = 0;
  NRF_SAADC->TASKS_START = 1; waitEv(NRF_SAADC->EVENTS_STARTED, 1000);
  NRF_SAADC->TASKS_SAMPLE = 1; waitEv(NRF_SAADC->EVENTS_END, 1000);
  NRF_SAADC->TASKS_STOP = 1; waitEv(NRF_SAADC->EVENTS_STOPPED, 1000);
  NRF_SAADC->ENABLE = 0;
  return v > 0 ? (uint16_t)((uint32_t)v * 3600 / 4096) : 0;
}

// The XIAO's spare memory chip: asleep, as in node 0.20.0 (flashSleep).
static void flashSleep() {
  const uint32_t CS = 25, SCK_ = 21, IO0 = 20, IO2 = 22, IO3 = 23;
  const uint32_t OUT = (GPIO_PIN_CNF_DIR_Output << GPIO_PIN_CNF_DIR_Pos) | (GPIO_PIN_CNF_INPUT_Disconnect << GPIO_PIN_CNF_INPUT_Pos);
  NRF_P0->OUTSET = (1UL << CS) | (1UL << IO2) | (1UL << IO3); NRF_P0->OUTCLR = (1UL << SCK_) | (1UL << IO0);
  for (uint32_t p : {CS, SCK_, IO0, IO2, IO3}) NRF_P0->PIN_CNF[p] = OUT;
  delayMicroseconds(50); NRF_P0->OUTCLR = 1UL << CS; delayMicroseconds(1);
  for (int b = 7; b >= 0; b--) {
    if ((0xB9 >> b) & 1) NRF_P0->OUTSET = 1UL << IO0; else NRF_P0->OUTCLR = 1UL << IO0;
    delayMicroseconds(1); NRF_P0->OUTSET = 1UL << SCK_; delayMicroseconds(1); NRF_P0->OUTCLR = 1UL << SCK_;
  }
  delayMicroseconds(1); NRF_P0->OUTSET = 1UL << CS; delayMicroseconds(20);
}

static uint32_t rnd() {                            // the chip's own random numbers
  uint32_t r = 0; NRF_RNG->TASKS_START = 1;
  for (int i = 0; i < 4; i++) { NRF_RNG->EVENTS_VALRDY = 0; waitEv(NRF_RNG->EVENTS_VALRDY, 2000); r = r << 8 | (NRF_RNG->VALUE & 255); }
  NRF_RNG->TASKS_STOP = 1; return r;
}
static void sleepUntil(uint32_t t) { int32_t d = (int32_t)(t - millis()); if (d > 0) delay(d); }

void setup() {
  Serial.begin(115200);
  for (int p : {LED_RED, LED_GREEN, LED_BLUE}) { pinMode(p, OUTPUT); digitalWrite(p, HIGH); }   // off
  flashSleep();
  digitalWrite(D10, HIGH); pinMode(D10, OUTPUT);   // EVT1's 24 MHz oscillator off (low would power it)
  for (int p : {D3, D6, D7, D8}) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }                  // soil circuits at rest
  uint32_t a = NRF_FICR->DEVICEADDR[0], b = NRF_FICR->DEVICEADDR[1];
  nodeId = a & 0xFFFF;
  for (int i = 0; i < 4; i++) bleAddr[i] = a >> (8 * i);
  bleAddr[4] = (b & 255) ^ 0x54; bleAddr[5] = (b >> 8 & 255) | 0xC0;      // not the node's usual address: the normal hubs must not mix them up
  bootId = rnd() & 0xFFFF; randomSeed(rnd());
  delay(1500);
  Serial.printf("groundwell link trial node %04X, start %04X. Counters only, no plant readings.\n", nodeId, bootId);
}

void loop() {
  static uint32_t cycle = millis() + 50;
  sleepUntil(cycle);
  GtMsg m{nodeId, bootId, seqNo, 0, 0, supplyMv(), privAsked, privAcked, privSent};
  uint8_t msg[GT_LEN];

  hfOn(); bleMode();
  for (uint8_t c = 0; c < GT_COPIES; c++) {
    sleepUntil(cycle + c * GT_BLE_GAP_MS + random(0, 11));             // Bluetooth adds 0 to 10 ms too, so two nodes don't stay in step
    hfOn();
    m.at = millis() - cycle; m.copy = c; gtPack(m, msg);
    bleSend(gtBlePdu(bleAddr, msg, txBuf));
    hfOff();
  }

  bool got = false; uint8_t c = 0, sn = ++sn154;
  hfOn(); privMode(); hfOff();
  privAsked++;
  for (; c < GT_COPIES && !got; c++) {
    sleepUntil(cycle + GT_PRIV_AT_MS + gtPrivDelay(c) + random(0, 5));
    hfOn();
    m.at = millis() - cycle; m.copy = c; m.privAsked = privAsked; m.privAcked = privAcked; m.privSent = ++privSent;
    gtPack(m, msg); gt154Frame(sn, nodeId, msg, txBuf);
    got = privSend(sn);
    hfOff();
  }
  NRF_RADIO->POWER = 0;
  if (got) { privAcked++; digitalWrite(LED_GREEN, LOW); delay(15); digitalWrite(LED_GREEN, HIGH); }
  if (usbIn()) Serial.printf("reading %lu: private %s after %u cop%s, %u mV\n", (unsigned long)seqNo, got ? "answered" : "not answered", c, c == 1 ? "y" : "ies", m.mv);

  seqNo++; cycle += GT_CYCLE_MS;
}
