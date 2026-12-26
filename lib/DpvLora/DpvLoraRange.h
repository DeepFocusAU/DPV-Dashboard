/*
  DpvLoraRange.h - The two ways the LoRa link can be set up, and the timing that goes with each.
  Both ends must use the same one: the handset chooses, and tells its sender. Has no Arduino
  dependency.

  Long range hears a signal 6 to 8 dB weaker and sends with 2 dB more power, but a reading takes
  1.3 s to send, so they are 5 s apart. See docs/lora.md.
*/
#ifndef DpvLoraRange_h
#define DpvLoraRange_h

#include <stdint.h>

struct DpvLoraRange {
  float bandwidthKhz;
  uint8_t spreading;
  // Australia allows 25 mW (14 dBm) EIRP at 433.05 to 434.79 MHz, which includes the antenna's
  // gain. 10 leaves room for a 4 dBi antenna, and 12 for a 2 dBi one.
  int8_t powerDbm;
  // Time to send one, from the settings above, with 4/5 coding and a preamble of 8
  uint16_t readingMs, commandMs;
  // Between readings, and how much that varies either way. Half of it must fit a reading and its
  // answer, as another DPV sends then.
  uint16_t intervalMs, variationMs;
  uint16_t lostMs;     // Without a reading for this long, there is no signal
  uint16_t retryMs;    // Without one for this long, the handset sets its radio up again
  uint16_t pairingMs;  // To hear every sender at least once
  uint8_t windowReadings;  // For the percentage heard
  float weakestDbm, weakestSnr;  // The limits of the SX1278, from its datasheet
};

static const DpvLoraRange DPV_RANGE_NORMAL = {125, 9, 10, 165, 124, 1000, 100, 5000, 10000, 5000, 20, -131, -12.5f};
// A bandwidth under 62.5 kHz needs a more accurate crystal than these modules have
static const DpvLoraRange DPV_RANGE_LONG = {62.5f, 11, 12, 1319, 992, 5000, 500, 16000, 16000, 11000, 12, -137, -17.5f};

static inline const DpvLoraRange &dpvLoraRange(bool isLong) { return isLong ? DPV_RANGE_LONG : DPV_RANGE_NORMAL; }

#endif
