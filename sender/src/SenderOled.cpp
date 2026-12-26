#if defined(DPV_C3_OLED) || defined(DPV_HELTEC)
#include "SenderScreen.h"
#include <U8g2lib.h>
#include <Wire.h>

#ifdef DPV_HELTEC
// 0.96" 128x64 OLED. The board definition has the pins.
static const int WIDTH = 128, LINE = 16, BASELINE = 12;
static U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, RST_OLED, SCL_OLED, SDA_OLED);
static const uint8_t *const FONT = u8g2_font_7x13_tr;  // 18 characters a line
#else
// Fixed connections on the ESP32-C3 board with the 0.42" OLED
static const int PIN_SDA = 5, PIN_SCL = 6;
static const int WIDTH = 72, LINE = 10, BASELINE = 8;
static U8G2_SSD1306_72X40_ER_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE);
static const uint8_t *const FONT = u8g2_font_5x7_tr;  // 14 characters a line
#endif

static bool linkPage = false;

bool senderScreenBegin() {
#ifdef DPV_HELTEC
  pinMode(Vext, OUTPUT);  // Powers the screen on most versions
  digitalWrite(Vext, LOW);
  pinMode(RST_OLED, OUTPUT);
  digitalWrite(RST_OLED, LOW);
  delay(20);
  digitalWrite(RST_OLED, HIGH);
  delay(20);
  Wire.begin(SDA_OLED, SCL_OLED);
#else
  Wire.begin(PIN_SDA, PIN_SCL);
#endif
  Wire.beginTransmission(0x3C);
  bool found = Wire.endTransmission() == 0;
  oled.setBusClock(400000);
  oled.begin();
  oled.setFont(FONT);
  return found;
}

void senderScreenPower(bool on) { oled.setPowerSave(!on); }

void senderScreenNextPage() { linkPage = !linkPage; }

static void line(int number, const char *text) { oled.drawStr(0, number * LINE + BASELINE, text); }

// Under the title: volts and amps, energy and temperature, reading number
static void showReadings(const SenderStatus &s) {
  const DpvTelemetry &r = s.reading;
  char text[24];
  if (r.flags & DPV_FLAG_NO_SENSOR) {
    line(1, "No readings");
  } else {
    snprintf(text, sizeof(text), "%.1fV %.1fA", r.centivolts / 100.0f, r.deciamps / 10.0f);
    line(1, text);
#ifdef DPV_BATTERY_SENSOR
    snprintf(text, sizeof(text), "%.1fWh", r.deciWattHours / 10.0f);  // Temperature is not measured
#else
    snprintf(text, sizeof(text), "%.1fWh %dC", r.deciWattHours / 10.0f, r.temperatureC);
#endif
    line(2, text);
  }
  snprintf(text, sizeof(text), "%s %u", s.sent ? "Sent" : "Failed", r.sequence);
  line(3, text);
}

// Under the title: how the radio is doing. The handset only answers to pass on a command.
static void showLink(const SenderStatus &s) {
  char text[24];
  snprintf(text, sizeof(text), "Sent %lu%s", (unsigned long)s.sentCount, s.longRange ? " LONG" : "");
  line(1, text);
  snprintf(text, sizeof(text), "Fail %lu Up %lum", (unsigned long)s.failedCount, millis() / 60000);
  line(2, text);
  if (s.commandHeard && s.commandRssi) snprintf(text, sizeof(text), "Heard %d dBm", s.commandRssi);
  else if (s.commandHeard) snprintf(text, sizeof(text), "Command heard");
  else snprintf(text, sizeof(text), "No command yet");
  line(3, text);
}

// Under the title: the network, the address, and the page's password
static void showWifi(const DpvWifiStatus &w) {
  char text[24];
  if (w.phase == WifiLoading) {
    line(1, "New firmware");
    snprintf(text, sizeof(text), "%d%%", w.percent);
    line(2, text);
    oled.drawFrame(0, 3 * LINE + 2, WIDTH, LINE - 4);
    oled.drawBox(0, 3 * LINE + 2, WIDTH * w.percent / 100, LINE - 4);
    return;
  }
  line(1, w.network);
  if (w.phase == WifiJoining) return line(2, "Joining...");
  line(2, w.address + strlen("http://"));
  snprintf(text, sizeof(text), WIDTH < 100 ? "%s" : "PW %s", w.password);
  line(3, text);
}

void senderScreenShow(const SenderStatus &s) {
  const uint8_t flags = s.reading.flags;
  char text[24];

  oled.clearBuffer();
  oled.drawBox(0, 0, WIDTH, LINE);
  oled.setDrawColor(0);
  snprintf(text, sizeof(text), " %s %04X",
           s.wifi.phase != WifiOff ? "WI-FI" : !s.sent ? "NO RADIO" : (flags & DPV_FLAG_SIMULATED) ? "SIM" : (flags & DPV_FLAG_NO_SENSOR) ? "NO SENSR"
           : dpvNoVoltage(s.reading) ? "NO VOLTS" : "LIVE",
           s.reading.senderId);
  oled.drawStr(0, BASELINE, text + (WIDTH < 100));  // No room for the space on the small one
  oled.setDrawColor(1);
  if (s.wifi.phase != WifiOff) showWifi(s.wifi);
  else if (linkPage) showLink(s);
  else showReadings(s);
  oled.sendBuffer();
}
#endif
