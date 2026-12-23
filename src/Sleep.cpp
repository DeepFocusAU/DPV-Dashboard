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

static_assert(PIN_BUTTON_NEXT == 2 && PIN_BUTTON_SELECT == 34, "Change BOTH_BUTTONS too");
static const uint32_t BOTH_BUTTONS = BIT(RTCIO_GPIO2_CHANNEL) | BIT(RTCIO_GPIO34_CHANNEL);

static const gpio_num_t HELD_PINS[] = {(gpio_num_t)TFT_LED, (gpio_num_t)TFT_CS, (gpio_num_t)TFT_RST};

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
    ets_delay_us(1000);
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

  // SELECT is on an input only pin and has its own pull-down resistor
  rtc_gpio_init((gpio_num_t)PIN_BUTTON_NEXT);
  rtc_gpio_set_direction((gpio_num_t)PIN_BUTTON_NEXT, RTC_GPIO_MODE_INPUT_ONLY);
  rtc_gpio_pullup_dis((gpio_num_t)PIN_BUTTON_NEXT);
  rtc_gpio_pulldown_en((gpio_num_t)PIN_BUTTON_NEXT);
  esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);  // Keeps the pull-down, and pins readable
  esp_sleep_enable_ext1_wakeup(BIT64(PIN_BUTTON_NEXT) | BIT64(PIN_BUTTON_SELECT), ESP_EXT1_WAKEUP_ANY_HIGH);
  esp_set_deep_sleep_wake_stub(&wakeStub);
  esp_deep_sleep_start();
}
