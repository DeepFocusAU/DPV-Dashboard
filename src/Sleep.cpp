#include "Sleep.h"
#include <Arduino.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <esp_wake_stub.h>
#include <rom/ets_sys.h>
#include <soc/rtc_cntl_reg.h>
#include <soc/rtc_io_channel.h>
#include <soc/rtc_io_reg.h>
#include <soc/timer_group_reg.h>
#include "Pins.h"

/*
  Piezo buttons only give a short pulse, so the two pulses may not overlap and
  the second can be over before the firmware has started. So either button
  wakes the chip, and wakeStub, which runs from memory within about a
  millisecond, waits for the other one. If it doesn't come, the chip goes
  straight back to sleep with the screen still off.
*/
static const int TOGETHER_MS = 500;
// The chip runs from its 40 MHz crystal here. ets_delay_us doesn't know that yet,
// and would only wait a third as long.
static const uint32_t CYCLES_PER_MS = 40000;

static inline uint32_t RTC_IRAM_ATTR cycles() {
  uint32_t count;
  __asm__ __volatile__("rsr %0, ccount" : "=a"(count));
  return count;
}

static_assert(PIN_BUTTON_NEXT == 2 && PIN_BUTTON_SELECT == 25, "Change BOTH_BUTTONS too");
static const uint32_t BOTH_BUTTONS = BIT(RTCIO_GPIO2_CHANNEL) | BIT(RTCIO_GPIO25_CHANNEL);

static const gpio_num_t HELD_PINS[] = {(gpio_num_t)TFT_LED, (gpio_num_t)TFT_CS, (gpio_num_t)TFT_RST,
                                       (gpio_num_t)PIN_LORA_CS,
                                       // Still needed while asleep, for the buttons to wake it
                                       (gpio_num_t)PIN_NEXT_SUPPLY, (gpio_num_t)PIN_SELECT_SUPPLY};

// Only registers, ROM functions and RTC memory can be used here
static void RTC_IRAM_ATTR wakeStub() {
  uint32_t pressed = REG_GET_FIELD(RTC_CNTL_EXT_WAKEUP1_STATUS_REG, RTC_CNTL_EXT_WAKEUP1_STATUS);
  uint32_t before = 0;
  for (int ms = 0; ms < TOGETHER_MS; ms++) {
    uint32_t now = REG_GET_FIELD(RTC_GPIO_IN_REG, RTC_GPIO_IN_NEXT);
    pressed |= now & before;  // High for a millisecond, so not just noise
    before = now;
    if ((pressed & BOTH_BUTTONS) == BOTH_BUTTONS) {
      esp_default_wake_deep_sleep();
      return;  // Carries on starting up
    }
    // Both watchdogs may be running, as in any start
    REG_WRITE(TIMG_WDTFEED_REG(0), 1);
    REG_WRITE(RTC_CNTL_WDTWPROTECT_REG, RTC_CNTL_WDT_WKEY_VALUE);
    REG_WRITE(RTC_CNTL_WDTFEED_REG, RTC_CNTL_WDT_FEED);
    REG_WRITE(RTC_CNTL_WDTWPROTECT_REG, 0);
    for (uint32_t start = cycles(); cycles() - start < CYCLES_PER_MS;) {}
  }
  REG_SET_BIT(RTC_CNTL_EXT_WAKEUP1_REG, RTC_CNTL_EXT_WAKEUP1_STATUS_CLR);
  esp_wake_stub_sleep(&wakeStub);
}

void sleepReleasePins() {
  for (gpio_num_t pin : HELD_PINS) gpio_hold_dis(pin);
}

void sleepUntilBothButtons() {
  for (gpio_num_t pin : HELD_PINS) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, pin == TFT_LED ? LOW : HIGH);
    gpio_hold_en(pin);
  }

  for (gpio_num_t pin : {(gpio_num_t)PIN_BUTTON_NEXT, (gpio_num_t)PIN_BUTTON_SELECT}) {
    rtc_gpio_init(pin);
    rtc_gpio_set_direction(pin, RTC_GPIO_MODE_INPUT_ONLY);
    rtc_gpio_pullup_dis(pin);
    rtc_gpio_pulldown_en(pin);
  }
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);  // Keeps the pull-downs, and pins readable
  esp_sleep_enable_ext1_wakeup(BIT64(PIN_BUTTON_NEXT) | BIT64(PIN_BUTTON_SELECT), ESP_EXT1_WAKEUP_ANY_HIGH);
  esp_set_deep_sleep_wake_stub(&wakeStub);
  esp_deep_sleep_start();
}
