/*
  DPV display unit (handset).

  The pages and menu are in lib/DpvUi, what they show is worked out in
  lib/DpvApp, and the radio is in lib/DpvBle or lib/DpvLora. This file connects them to the
  hardware. Over USB, "n" and "s" act as the NEXT and SELECT buttons, and "w" turns Wi-Fi
  on. lib/DpvWifi has the web page.
*/
#include <Arduino.h>
#include <DpvApp.h>
#ifdef DPV_RADIO_LORA
#include <DpvLora.h>
#else
#include <DpvBle.h>
#endif
#include <DpvPanel.h>
#include <DpvUi.h>
#include <DpvWifi.h>
#include <SettingsForm.h>
#include <SPI.h>
#ifdef DPV_SCREEN_ST7789
#include <Adafruit_ST7789.h>
#else
#include <Adafruit_ILI9341.h>
#endif
#include "Buttons.h"
#include "Pins.h"
#include "Sensors.h"
#include "SettingsStore.h"
#include "Sleep.h"

static const uint32_t FRAME_MS = 50;
static const uint32_t ZERO_RESULT_MS = 6000;
static const int BACKLIGHT_CHANNEL = 0;

// The two libraries take CS and DC in a different order
#ifdef DPV_SCREEN_ST7789
static Adafruit_ST7789 tft(&SPI, TFT_CS, TFT_DC, TFT_RST);
#else
static Adafruit_ILI9341 tft(&SPI, TFT_DC, TFT_CS, TFT_RST);
#endif
static DpvPanel panel(tft, Canvas::WIDTH, Canvas::HEIGHT);
static const int STRIP_ROWS = 40;  // The page is drawn in strips to save memory
static_assert(STRIP_ROWS <= DpvPanel::MOST_ROWS, "DpvPanel can't show this many rows at once");
static uint16_t pixels[Canvas::WIDTH * STRIP_ROWS];
static float savedSurface = 0;  // Millibar
static SimulatorMode savedSimulator = SimulatorOff;  // The last one chosen, used again after a restart
static bool depthFitted = false;  // Saved. The depth sensor has answered since depth was last chosen to be made up.

static DpvSettings settings;
static DpvApp app;
static DpvUi ui;
static DpvAutoSleep autoSleep;
#ifdef DPV_RADIO_LORA
static DpvLoraRadio loraRadio(PIN_LORA_CS);
static DpvLoraDisplay radio(loraRadio);
#else
static DpvBleDisplay radio;
#endif

static bool screenOn = true;
static uint32_t lastPressAt = 0;
static bool calibrationFailed = false;
static bool attitudeZeroed = false;
static bool attitudeForward = false;
static bool zeroing = false;
static bool zeroFailed = false;
static uint32_t zeroEndedAt = 0;  // 0 when that has been shown for long enough

static void applyScreenSettings() {
  static int rotation = -1;
  int wanted = settings.flipScreen ? 1 : 3;
  if (wanted != rotation) {
    rotation = wanted;
    tft.setRotation(rotation);
    panel.redrawAll();
  }
  ledcWrite(BACKLIGHT_CHANNEL, screenOn ? settings.brightness * 255 / 4 : 0);
}

static void setScreenOn(bool on) {
  screenOn = on;
  if (!on) {  // Also blanked, so old readings don't stay up if the backlight isn't wired
    tft.fillScreen(0);
    panel.redrawAll();
  }
  applyScreenSettings();
}

static void save() {
  if (!settingsSave(settings)) Serial.println("ERROR: settings not saved");
  sensorsSetWater(settings.freshWater);
  sensorsSetDirection((SensorDirection)settings.sensorDirection);
#ifdef DPV_RADIO_LORA
  radio.setLongRange(settings.longRange);
#endif
  radio.setListening(!settings.compassOnly());
  applyScreenSettings();
}

static void saveSimulator(SimulatorMode mode) {
  if (mode == savedSimulator) return;
  savedSimulator = mode;
  if (!simulatorSave(mode)) Serial.println("ERROR: simulator mode not saved");
}

static void setZero(const AttitudeZero &zero) {
  attitudeZeroed = zero.valid;
  attitudeForward = zero.knowsForward();
  if (!zeroSave(zero)) Serial.println("ERROR: attitude zero not saved");
}

static void changeZero(ZeroAction action) {
  if (action == ZeroNow) {
    zeroing = true;
    sensorsStartZero();
  } else if (action == ZeroRemove) {
    sensorsSetZero(AttitudeZero());
    setZero(AttitudeZero());
  }
}

static void saveDepthFitted(bool fitted) {
  if (fitted == depthFitted) return;
  depthFitted = fitted;
  if (!depthFittedSave(fitted)) Serial.println("ERROR: depth sensor fitted not saved");
}

static void chooseSimulator(SimulatorMode mode) {
  if (app.setSimulator(mode)) {
    saveSimulator(mode);
    // Making depth up was chosen with no sensor connected, so this is a bench handset
    bool makesDepth = mode != SimulatorOff && mode != SimulatorSender;
    if (makesDepth && !sensorsRead().depthValid) saveDepthFitted(false);
  }
  // Even if already off here, as the sender may have been left on before a restart
  if (mode == SimulatorOff) radio.requestSimulator(false);
}

// LiPo cell voltage to percent, averaged because the ESP32's ADC is noisy
static int handsetPercent() {
  static float average = 0;
  static int shown = -1;
  float volts = analogReadMilliVolts(PIN_BATTERY) * 2 / 1000.0f;
  average = average == 0 ? volts : average * 0.98f + volts * 0.02f;
  if (average < 2.5f) return shown = -1;  // No battery, running from USB
  float x = 1.33f * constrain((average - 3.0f) / 1.2f, 0.0f, 1.0f);
  float percent = fminf(100, 101.5f - 101 / powf(1 + powf(x, 4.5f), 3));
  // A little past the next whole percent before changing, or it flickers between two
  if (shown < 0 || percent < shown - 0.3f || percent > shown + 1.3f || percent == 100) shown = (int)percent;
  return shown;
}

static void drawWifi(const DpvWifiStatus &wifi) {
  for (int top = 0; top < Canvas::HEIGHT; top += STRIP_ROWS) {
    Canvas strip(pixels, top, STRIP_ROWS);
    DpvUi::renderWifi(strip, wifi, dpvFirmwareVersion());
    panel.show(strip);
  }
}

// The web page
class HandsetPage : public DpvWifiHost {
  public:
#ifdef DPV_RADIO_LORA
    static const bool LORA = true;
#else
    static const bool LORA = false;
#endif
    std::string settings() override { return settingsForm(settings_(), app.simulator(), LORA, attitudeZeroed, attitudeForward); }

    std::string save(const DpvFormValues &values) override {
      // Alone, as the DPV settings on the page belong to the one before
      if (values.size() == 1 && values[0].first == "sender") return pair(values[0].second);
      SimulatorMode simulator = app.simulator();
      ZeroAction zero = ZeroNothing;
      std::string wrong = settingsFormSave(values, settings_(), simulator, zero);
      if (!wrong.empty()) return wrong;
      changeZero(zero);
      if (simulator != app.simulator()) chooseSimulator(simulator);
      ::save();
      return "";
    }

    std::string live() override {
      char id[8] = "";
      if (settings_().pairedSender) snprintf(id, sizeof(id), "%04X", settings_().pairedSender);
      return "{\"sender\":" + dpvJsonText(id) + "}";
    }

    const char *refusesFirmware() override {
      int percent = handsetPercent();
      return percent >= 0 && batteryLow(percent) ? "Charge the handset first" : nullptr;
    }

    void loading(const DpvWifiStatus &wifi) override {
#ifndef DPV_RADIO_LORA
      if (wifi.percent == 0) radio.pause();  // They share an antenna
#endif
      drawWifi(wifi);
    }

  private:
    static DpvSettings &settings_() { return ::settings; }

    static std::string pair(const std::string &text) {
      char *end;
      unsigned long id = strtoul(text.c_str(), &end, 16);
      if (text.size() != 4 || *end || !id || !isxdigit(text[0])) return "The id is the 4 characters on the sender's screen";
      settingsSelectDpv(settings_(), (uint16_t)id);
      radio.setPaired((uint16_t)id);
      ::save();
      return "";
    }
};
static HandsetPage page;
static DpvWifi wifi(page, "handset");

static void press(UiEvent event, uint32_t now) {
  lastPressAt = now;
  autoSleep.pressed(now);
  if (!screenOn) {  // The first press only wakes the screen
    setScreenOn(true);
    return;
  }
  if (wifi.active()) {
    if (event == UiSelect) wifi.stop();
    return;
  }
  UiActions actions = ui.handle(event, settings, app.model(), now);
  if (actions.saveSettings) save();
  if (actions.setSimulator) chooseSimulator(actions.simulator);
  if (actions.wifi) wifi.start();
  if (actions.senderWifi) radio.requestWifi(now);
  if (actions.pair) radio.startPairing(now);
  changeZero(actions.zero);
  if (actions.calibrateCompass) {
    calibrationFailed = false;
    sensorsStartCompassCalibration();
  }
  if (actions.resetCharge) {
    if (app.simulator() == SimulatorFull) app.resetSimulatedCharge();
    else radio.requestEnergyReset(now);
  }
}

// Does not return: waking up is a restart
static void goToSleep() {
  Serial.println("Going to sleep. Press NEXT and SELECT together to wake.");
  Serial.flush();
  radio.end();
  sensorsSleep();
  tft.fillScreen(0);
  // The same commands on both screens
  tft.sendCommand(0x28);  // Display off
  tft.sendCommand(0x10);  // Sleep
  ledcDetachPin(TFT_LED);
  sleepUntilBothButtons();
}

#ifdef DPV_RADIO_LORA
// For the radio page, and a line over USB for each reading
static void updateRadioTest(uint32_t now) {
  DpvModel &m = app.model();
  m.radioTest = true;
  m.radioWorking = radio.working();
  m.radioHeard = radio.heard();
  m.radioRssi = radio.signal().rssi;
  m.radioSnr = radio.signal().snr;
  m.radioLong = radio.longRange();
  m.radioRefused = radio.rangeRefused();
  m.radioWindowSeconds = radio.windowSeconds();
  m.radioPercent = radio.percentHeard(now);
  m.radioSilentSeconds = radio.silentMs(now) / 1000;

  static uint16_t printed = 0;
  DpvTelemetry t;
  if (!radio.read(t, now) || t.sequence == printed) return;
  printed = t.sequence;
  Serial.printf("LoRa reading %u  %d dBm  SNR %.1f dB  %d%% heard  %s range\n", t.sequence, m.radioRssi, m.radioSnr,
                m.radioPercent, m.radioLong ? "long" : "normal");
}
#endif

static void updateApp(uint32_t now) {
  DpvInputs in;
  in.now = now;
  in.handsetPercent = handsetPercent();
  SensorData sensors = sensorsRead();
  in.depthValid = sensors.depthValid;
  if (in.depthValid) saveDepthFitted(true);
  in.depth = sensors.depth;
  in.pressure = sensors.pressure;
  in.waterTemperature = sensors.waterTemperature;
  in.attitudeValid = sensors.motionValid;
  in.movements = sensors.movements;
  in.roll = sensors.roll;
  in.pitch = sensors.pitch;
  in.headingValid = sensors.motionValid && sensors.compassCalibrated;
  in.heading = sensors.heading;
  in.linkFresh = radio.read(in.telemetry, now);
  in.signalLevel = radio.signalLevel();
#ifdef DPV_RADIO_LORA
  in.severalDpvs = radio.several(now);
  in.dpvLostMs = radio.lostMs();
#endif
  if (app.simulator() == SimulatorFull) autoSleep.pressed(now);  // Don't cut the made up dive short
  if (ui.page() == DpvUi::PageRadio || wifi.active()) {  // Stay on during a range test, or a visit to the web page
    lastPressAt = now;
    autoSleep.pressed(now);
  }
  if (autoSleep.due(in, SLEEP_MINUTES[settings.sleepAfter])) goToSleep();
  app.update(in, settings);
#ifdef DPV_RADIO_LORA
  updateRadioTest(now);
#endif
  app.model().wifiAllowed = app.model().simulatorAllowed;
  if (wifi.active() && !app.model().wifiAllowed) wifi.stop();  // Under water
  app.model().senderWifi = in.linkFresh && (in.telemetry.flags & DPV_FLAG_WIFI);
  app.model().senderWifiAsking = radio.wifiAsking();
  app.model().senderWifiFailed = radio.wifiFailed();
  app.model().pairing = radio.pairing();
  app.model().pairingFailed = radio.pairingFailed();
  app.model().resettingCharge = radio.resetting();
  app.model().chargeResetFailed = radio.resetFailed() && app.simulator() != SimulatorFull;
  app.model().calibrationSeconds = sensors.calibrationSeconds;
  app.model().compass = !sensors.motionValid       ? CompassNoSensor
                        : sensors.calibrating       ? CompassCalibrating
                        : calibrationFailed         ? CompassFailed
                        : sensors.compassCalibrated ? CompassReady
                                                    : CompassNotCalibrated;

  CompassCalibration compass;
  if (sensorsTakeCalibration(compass)) {
    calibrationFailed = !compass.valid;
    if (compass.valid && !compassSave(compass)) Serial.println("ERROR: compass calibration not saved");
  }

  AttitudeZero zero;
  if (sensorsTakeZero(zero)) {
    zeroing = false;
    zeroFailed = !zero.valid;
    zeroEndedAt = now | 1;
    if (zero.valid) setZero(zero);
    Serial.println(!zero.valid ? "Attitude not zeroed: hold the handset still"
                   : zero.knowsForward() ? "Attitude zeroed, with forward" : "Attitude zeroed. The nose wasn't lifted, so forward is from Sensor Y arrow");
  }
  app.model().zeroing = zeroing;
  app.model().zeroLift = zeroing && sensorsZeroStep() == ZeroCapture::Lift;
  app.model().attitudeForward = attitudeForward;
  app.model().zeroFailed = zeroFailed;
  app.model().attitudeZeroed = attitudeZeroed;
  // On every page, as it can be started from the web page too
  if (zeroing) {
    zeroEndedAt = 0;
    app.model().bannerGuides = true;
    app.model().banner = app.model().zeroLift ? "LIFT NOSE 30\x7f AND HOLD" : "HOLD DPV LEVEL";
  } else if (zeroEndedAt) {
    app.model().bannerGuides = !zeroFailed && attitudeForward;
    app.model().banner = zeroFailed ? "ZERO FAILED, IT MOVED" : attitudeForward ? "ATTITUDE ZERO DONE" : "ZERO: NOSE NOT LIFTED";
    if (now - zeroEndedAt > ZERO_RESULT_MS) zeroEndedAt = 0;
  }

  // Only worth a write to flash if it changed by more than 2 cm of water
  if (sensors.surfacePressure > 0 && fabsf(sensors.surfacePressure - savedSurface) > 2) {
    savedSurface = sensors.surfacePressure;
    if (!surfaceSave(savedSurface)) Serial.println("ERROR: surface pressure not saved");
  }

  // The app also stops the simulator by itself when the handset goes under water.
  // Off is saved then, so a restart during the dive can't bring it back.
  if (!app.model().simulatorAllowed) saveSimulator(SimulatorOff);
  static bool senderSimulating = false;
  if (app.senderShouldSimulate() != senderSimulating) {
    senderSimulating = app.senderShouldSimulate();
    radio.requestSimulator(senderSimulating);
  }

  uint16_t sender;
  if (radio.takePaired(sender)) {
    settingsSelectDpv(settings, sender);
    save();
  }
}

void setup() {
  Serial.begin(115200);
  setCpuFrequencyMhz(160);

  // Keeps the LoRa module off the screen's bus, whether or not it is used
  pinMode(PIN_LORA_CS, OUTPUT);
  digitalWrite(PIN_LORA_CS, HIGH);
  sleepReleasePins();
  SPI.begin(SCK, PIN_LORA_MISO, MOSI);  // First, as the screen and LoRa libraries would use the default pins
  settings = settingsLoad();
  ledcSetup(BACKLIGHT_CHANNEL, 5000, 8);
  ledcAttachPin(TFT_LED, BACKLIGHT_CHANNEL);
#ifdef DPV_SCREEN_ST7789
  tft.init(240, 320);
  tft.setSPISpeed(40000000);  // The library's 32 MHz comes out as 26.7 on the ESP32
#else
  tft.begin(40000000);
#endif
  tft.fillScreen(0);
  applyScreenSettings();

  buttonsBegin();
  savedSurface = surfaceLoad();
  const AttitudeZero zero = zeroLoad();
  attitudeZeroed = zero.valid;
  attitudeForward = zero.knowsForward();
  // Damien's handset had Sensor Y arrow set to Left to correct the heading, which swapped roll
  // and pitch. This swaps them back once, if no nose lift has shown where forward really is.
  if (arrowCheckOnce() && attitudeZeroed && !attitudeForward && settings.sensorDirection == SensorYLeft) {
    settings.sensorDirection = SensorYForward;
    settingsSave(settings);
    Serial.println("Sensor Y arrow changed from Left to Forward");
  }
  sensorsSetDirection((SensorDirection)settings.sensorDirection);
  sensorsSetZero(zero);
  sensorsBegin(settings.freshWater, compassLoad(), savedSurface);
  radio.setPaired(settings.pairedSender);
#ifdef DPV_RADIO_LORA
  radio.setLongRange(settings.longRange);
#endif
  radio.setListening(!settings.compassOnly());
  savedSimulator = simulatorLoad();
  app.setSimulator(savedSimulator);
  depthFitted = depthFittedLoad();
  if (depthFitted) app.expectDepthSensor();
  if (!radio.begin()) Serial.println("ERROR: radio did not start correctly");
  Serial.printf("DPV DISPLAY ready, firmware %s %s. Keys: n = next, s = select, w = Wi-Fi\n", dpvFirmwareBuild(), dpvFirmwareVersion());
}

void loop() {
  static uint32_t frameAt = 0;
  uint32_t now = millis();
  bool pressed = false;

  UiEvent event;
  while (buttonsTake(event)) {
    press(event, now);
    pressed = true;
  }
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 'n' || c == 's') {
      press(c == 'n' ? UiNext : UiSelect, now);
      pressed = true;
    } else if (c == 'w' && app.model().wifiAllowed) {
      wifi.start();
    }
  }

  radio.update(now);
  wifi.loop();
  dpvFirmwareRunning(now);
  if (pressed || now - frameAt >= FRAME_MS) {
    frameAt = now;
    ui.tick(now, app.model());
    updateApp(now);
    if (app.newAlarm()) {
      lastPressAt = now;
      if (!screenOn) {
        screenOn = true;
        applyScreenSettings();
      }
    }
    uint32_t timeout = SCREEN_TIMEOUT_MINUTES[settings.screenTimeout] * 60000UL;
    if (screenOn && timeout && now - lastPressAt > timeout) setScreenOn(false);
    if (wifi.active()) {
      if (!screenOn) setScreenOn(true);
      drawWifi(wifi.status());
    } else if (screenOn) {
      for (int top = 0; top < Canvas::HEIGHT; top += STRIP_ROWS) {
        Canvas strip(pixels, top, STRIP_ROWS);
        ui.render(strip, app.model(), settings);
        panel.show(strip);
      }
    }
  }
  delay(2);
}
