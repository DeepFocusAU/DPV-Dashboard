#ifdef DPV_NANO_GEAR
#include "GearInput.h"
#include <Arduino.h>
#include <GearDecoder.h>
#include <driver/rmt.h>

#if CONFIG_IDF_TARGET_ESP32S3
static const rmt_channel_t CHANNEL = RMT_CHANNEL_4;  // The first four can't receive
#else
static const rmt_channel_t CHANNEL = RMT_CHANNEL_0;
#endif

static GearDecoder decoder;
static RingbufHandle_t pulses = nullptr;

// The hardware measures the pulses, so that a busy loop can't change them
bool gearInputBegin() {
  rmt_config_t config = RMT_DEFAULT_CONFIG_RX((gpio_num_t)DPV_GEAR_PIN, CHANNEL);
  config.clk_div = 80;                      // 1 us
  config.rx_config.idle_threshold = 5000;   // Longer than any pulse, and shorter than the gap between them
  config.rx_config.filter_ticks_thresh = 200;  // Ignores spikes under 2.5 us
  if (rmt_config(&config) != ESP_OK || rmt_driver_install(CHANNEL, 1024, 0) != ESP_OK) return false;
  return rmt_get_ringbuf_handle(CHANNEL, &pulses) == ESP_OK && pulses && rmt_rx_start(CHANNEL, true) == ESP_OK;
}

int gearInputRead() {
  size_t size = 0;
  while (pulses) {
    rmt_item32_t *items = (rmt_item32_t *)xRingbufferReceive(pulses, &size, 0);
    if (!items) break;
    // One item for each pulse. More means noise in it, which can't match a gear.
    bool clean = size == sizeof(rmt_item32_t) && items[0].level0 == 1;
    decoder.pulse(clean ? items[0].duration0 : 0, millis());
    vRingbufferReturnItem(pulses, items);
  }
  return decoder.gear(millis());
}
#endif
