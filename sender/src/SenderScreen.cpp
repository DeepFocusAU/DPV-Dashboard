#ifdef DPV_T_DISPLAY
#include "SenderScreen.h"
#include <Adafruit_ST7789.h>
#include <DpvPanel.h>
#include <SPI.h>

// Fixed connections on the T-Display board
static const int PIN_MOSI = 19, PIN_SCLK = 18, PIN_CS = 5, PIN_DC = 16, PIN_RST = 23, PIN_BACKLIGHT = 4;
static const int WIDTH = 240, HEIGHT = 135;

static Adafruit_ST7789 tft(&SPI, PIN_CS, PIN_DC, PIN_RST);
static DpvPanel panel(tft, WIDTH, HEIGHT);
static const int STRIP_ROWS = 27;
static uint16_t pixels[Canvas::WIDTH * STRIP_ROWS];

bool senderScreenBegin() {
  SPI.begin(PIN_SCLK, -1, PIN_MOSI, PIN_CS);
  tft.init(135, 240);
  tft.setSPISpeed(40000000);
  tft.setRotation(1);
  tft.fillScreen(0);
  pinMode(PIN_BACKLIGHT, OUTPUT);
  digitalWrite(PIN_BACKLIGHT, HIGH);
  return true;
}

static void drawWifi(Canvas &c, const DpvWifiStatus &w) {
  c.clear();
  char text[24];
  if (w.phase == WifiLoading) {
    snprintf(text, sizeof(text), "%d%%", w.percent);
    c.text(WIDTH / 2, 25, "LOADING FIRMWARE", fontBody, INK_WHITE, AlignCentre);
    c.text(WIDTH / 2, 65, text, fontLarge, INK_WHITE, AlignCentre);
    return;
  }
  c.text(8, 8, w.phase == WifiJoining ? "JOINING WI-FI" : w.own ? "JOIN THIS WI-FI" : "ON WI-FI", fontSmall, INK_LABEL);
  c.text(8, 24, w.network, fontBody, INK_WHITE);
  if (w.phase == WifiJoining) return;
  c.text(8, 50, "OPEN", fontSmall, INK_LABEL);
  c.text(8, 66, w.address, fontBody, INK_WHITE);
  c.text(8, 92, "PASSWORD", fontSmall, INK_LABEL);
  c.text(8, 108, w.password, fontBody, INK_WHITE);
}

static void draw(Canvas &c, const DpvTelemetry &r, bool sent) {
  c.clear();
  char text[24];

  bool simulated = r.flags & DPV_FLAG_SIMULATED;
  bool noSensor = r.flags & DPV_FLAG_NO_SENSOR;
  bool noVoltage = dpvNoVoltage(r);
  if (!sent || simulated || noSensor || noVoltage) {
    c.fillRect(0, 0, WIDTH, 22, sent && simulated ? INK_AMBER : INK_RED);
    c.text(WIDTH / 2, 6, !sent ? "NOT SENDING" : (simulated ? "SIMULATED DATA" : noSensor ? "NO SENSOR" : "NO VOLTAGE"), fontSmall, INK_BLACK,
           AlignCentre);
  }

  c.text(8, 32, "VOLTS", fontSmall, INK_LABEL);
  snprintf(text, sizeof(text), noSensor ? "--" : "%.1f", r.centivolts / 100.0f);
  c.text(8, 49, text, fontLarge, INK_WHITE);
  c.text(232, 32, "AMPS", fontSmall, INK_LABEL, AlignRight);
  snprintf(text, sizeof(text), noSensor ? "--" : "%.1f", r.deciamps / 10.0f);
  c.text(232, 49, text, fontLarge, INK_WHITE, AlignRight);

  c.text(8, 88, "USED", fontSmall, INK_LABEL);
  snprintf(text, sizeof(text), noSensor ? "--" : "%.1f Wh", r.deciWattHours / 10.0f);
  c.text(8, 105, text, fontBody, INK_WHITE);
  c.text(232, 88, "SENDER", fontSmall, INK_LABEL, AlignRight);
  snprintf(text, sizeof(text), "%04X", r.senderId);
  c.text(232, 105, text, fontBody, INK_WHITE, AlignRight);
}

void senderScreenShow(const SenderStatus &s) {
  for (int top = 0; top < HEIGHT; top += STRIP_ROWS) {
    Canvas strip(pixels, top, STRIP_ROWS);
    if (s.wifi.phase != WifiOff) drawWifi(strip, s.wifi);
    else draw(strip, s.reading, s.sent);
    panel.show(strip);
  }
}
#endif
