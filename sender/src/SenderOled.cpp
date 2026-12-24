#ifdef DPV_C3_OLED
#include "SenderScreen.h"
#include <U8g2lib.h>
#include <Wire.h>

// Fixed connections on the ESP32-C3 board with the 0.42" OLED
static const int PIN_SDA = 5, PIN_SCL = 6;
static const int WIDTH = 72, LINE = 10;

static U8G2_SSD1306_72X40_ER_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);

bool senderScreenBegin() {
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.beginTransmission(0x3C);
  bool found = Wire.endTransmission() == 0;
  oled.setBusClock(400000);
  oled.begin();
  oled.setFont(u8g2_font_5x7_tr);  // 14 characters a line
  return found;
}

// Four lines: state and sender id, volts and amps, energy and temperature, reading number
void senderScreenShow(const DpvTelemetry &r, bool sent) {
  bool simulated = r.flags & DPV_FLAG_SIMULATED;
  bool noSensor = r.flags & DPV_FLAG_NO_SENSOR;
  char text[24];

  oled.clearBuffer();
  oled.drawBox(0, 0, WIDTH, LINE);
  oled.setDrawColor(0);
  snprintf(text, sizeof(text), "%s %04X", !sent ? "BLE FAIL" : simulated ? "SIM" : noSensor ? "NO SENSR" : "LIVE",
           r.senderId);
  oled.drawStr(1, 8, text);
  oled.setDrawColor(1);

  if (noSensor) {
    oled.drawStr(0, 23, "No readings");
  } else {
    snprintf(text, sizeof(text), "%.1fV %.1fA", r.centivolts / 100.0f, r.deciamps / 10.0f);
    oled.drawStr(0, 18, text);
    snprintf(text, sizeof(text), "%.1fWh %dC", r.deciWattHours / 10.0f, r.temperatureC);
    oled.drawStr(0, 28, text);
  }
  snprintf(text, sizeof(text), "%s %u", sent ? "Sent" : "Failed", r.sequence);
  oled.drawStr(0, 38, text);
  oled.sendBuffer();
}
#endif
