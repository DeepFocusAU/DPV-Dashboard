/*
  DPV sender unit.
  Sends about one reading a second, over Bluetooth or LoRa (DPV_RADIO_LORA). The
  simulator starts off, except on boards with DPV_START_SIMULATOR. It is switched
  from the display's settings menu, or by typing "sim on" / "sim off" over USB.

  With DPV_BUTTON_PIN, the screen turns off 5 minutes after the last press. A press
  turns it on again, or changes its page. Readings are sent all the time.

  With DPV_BATTERY_SENSOR, an ACS758 and two resistors measure the battery. Over USB, "zero"
  calibrates zero amps, "volts 25.2" sets the volts to what a multimeter shows, "amps 8.4" does the
  same with an ammeter, "flip" swaps the current's direction, "cal" shows the calibration and "cal clear" removes it.
  With DPV_ADS1115 as well, "ads" shows the converter's four inputs, "inputs 0 1" sets which ones
  have the amps and the volts.
*/
#include <Arduino.h>
#ifdef DPV_RADIO_LORA
#include <DpvLora.h>
#include <Preferences.h>
#include <DpvSendTimer.h>
#include <SPI.h>
#else
#include <DpvBle.h>
#endif
#include "ReadingSource.h"
#ifdef DPV_BATTERY_SENSOR
#include "BatterySource.h"
#endif

#if defined(DPV_T_DISPLAY) || defined(DPV_C3_OLED) || defined(DPV_HELTEC)
#define DPV_HAS_SCREEN
#include "SenderScreen.h"
#endif

#ifndef DPV_LED_ON
#define DPV_LED_ON HIGH
#endif

static const uint32_t READING_INTERVAL_MS = 1000;

#ifdef DPV_RADIO_LORA
// These pins come from the board definition
#ifdef DPV_LORA_SX1262
static DpvLoraRadio loraRadio(SS, RST_LoRa, DIO0, BUSY_LoRa);
#else
static DpvLoraRadio loraRadio(SS, RST_LoRa);
#endif
static DpvLoraSender radio(loraRadio);
#else
static DpvBleSender radio;
#endif
#ifdef DPV_RADIO_LORA
#define RANGE_COMMANDS " | range long | range normal"
#else
#define RANGE_COMMANDS ""
#endif
#ifdef DPV_BATTERY_SENSOR
static BatterySource battery;
static const char *COMMANDS = "Commands: sim on | sim off" RANGE_COMMANDS " | zero | volts 25.2 | amps 8.4 | flip | cal | cal clear"
#ifdef DPV_ADS1115
                              " | ads | inputs 0 1"
#endif
    ;
#else
static NoSensorSource battery;
static const char *COMMANDS = "Commands: sim on | sim off" RANGE_COMMANDS;
#endif
static SimulatedSource simulated;
static ReadingSource *source = &battery;

#ifdef DPV_HAS_SCREEN
static SenderStatus status;
#endif
static DpvTelemetry reading = {};
#ifdef DPV_RADIO_LORA
static DpvSendTimer timer;

// The handset chooses, and it is kept over a restart
static void setLongRange(bool on) {
  if (on == radio.longRange()) return;
  Preferences p;
  if (!p.begin("radio", false) || !p.putBool("long", on)) Serial.println("ERROR: radio range not saved");
  p.end();
  bool ok = radio.setLongRange(on);
  timer.start(millis() + 300, dpvLoraRange(on));  // The handset changes over first
  Serial.printf("Radio range %s%s\n", on ? "LONG" : "normal", ok ? "" : "  ERROR: radio did not start correctly");
}

static bool loadLongRange() {
  Preferences p;
  if (!p.begin("radio", true)) return false;  // Nothing saved yet
  bool on = p.getBool("long", false);
  p.end();
  return on;
}
#else
static uint32_t nextReadingAt = 0;
#endif
static uint32_t lastReadingAt = 0;

static bool readingDue(uint32_t now) {
#ifdef DPV_RADIO_LORA
  uint32_t otherAt;
  if (radio.takeOther(otherAt)) timer.heardOther(otherAt);
  if (!timer.due(now)) return false;
  timer.sent(now, esp_random());
#else
  if ((int32_t)(now - nextReadingAt) < 0) return false;
  nextReadingAt += READING_INTERVAL_MS;
#endif
  return true;
}

static void setLed(bool on) {
#ifdef DPV_LED_PIN
  digitalWrite(DPV_LED_PIN, on ? DPV_LED_ON : !DPV_LED_ON);
#else
  (void)on;
#endif
}

static void setSimulator(bool on) {
  ReadingSource *wanted = on ? (ReadingSource *)&simulated : (ReadingSource *)&battery;
  if (wanted == source) return;  // Commands are repeated
  source = wanted;
  source->start();
  Serial.printf("Simulator %s\n", on ? "ON" : "off");
}

#ifdef DPV_BUTTON_PIN
static const uint32_t SCREEN_ON_MS = 5 * 60000;
static bool screenOn = true;
static uint32_t pressedAt = 0;

static void readButton() {
  static bool wasDown = false;
  static uint32_t changedAt = 0;
  uint32_t now = millis();
  bool down = digitalRead(DPV_BUTTON_PIN) == LOW;
  if (down != wasDown && now - changedAt > 30) {  // Contacts bounce
    wasDown = down;
    changedAt = now;
    if (down) {
      pressedAt = now;
      if (screenOn) senderScreenNextPage();
      else senderScreenPower(screenOn = true);
      senderScreenShow(status);
    }
  }
  if (screenOn && now - pressedAt > SCREEN_ON_MS) senderScreenPower(screenOn = false);
}
#endif

static void readSerial() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') {
      if (line.length() < 32) line += c;
      continue;
    }
    line.trim();
#ifdef DPV_ADS1115
    int first, second;
#endif
    if (line == "sim on") setSimulator(true);
    else if (line == "sim off") setSimulator(false);
#ifdef DPV_RADIO_LORA
    else if (line == "range long") setLongRange(true);  // Until a paired handset sets it again
    else if (line == "range normal") setLongRange(false);
#endif
#ifdef DPV_BATTERY_SENSOR
    else if (line == "zero" || line.startsWith("volts ") || line.startsWith("amps ")) {
      if (source != &battery) Serial.println("Type sim off first, and wait a few seconds");
      else if (line == "zero") battery.startZeroCalibration();
      else if (line[0] == 'v') battery.calibrateVolts(line.substring(6).toFloat());
      else battery.calibrateAmps(line.substring(5).toFloat());
    }
    else if (line == "flip") battery.flipDirection();
    else if (line == "cal") battery.printCalibration();
    else if (line == "cal clear") battery.clearCalibration();
#ifdef DPV_ADS1115
    else if (line == "ads") battery.printInputs();
    else if (sscanf(line.c_str(), "inputs %d %d", &first, &second) == 2) battery.setInputs(first, second);
#endif
#endif
    else if (!line.isEmpty()) Serial.println(COMMANDS);
    line = "";
  }
}

void setup() {
  setCpuFrequencyMhz(80);
  Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
  Serial.setTxTimeoutMs(1);  // Don't hold up the radio if the PC stops reading
#endif
#ifdef DPV_LED_PIN
  pinMode(DPV_LED_PIN, OUTPUT);
#endif
  setLed(false);

#ifdef DPV_BUTTON_PIN
  pinMode(DPV_BUTTON_PIN, INPUT_PULLUP);
#endif

  reading.senderId = (uint16_t)(ESP.getEfuseMac() >> 32);
#ifdef DPV_HAS_SCREEN
  bool screenOk = senderScreenBegin();
#endif
#ifdef DPV_RADIO_LORA
  SPI.begin(SCK, MISO, MOSI);
#endif
#ifdef DPV_RADIO_LORA
  bool ok = radio.begin(reading.senderId, loadLongRange());
#else
  bool ok = radio.begin(reading.senderId);
#endif
  Serial.printf("\nDPV SENDER, id %04X\n", reading.senderId);
  if (!ok) Serial.println("ERROR: radio did not start correctly");
#ifdef DPV_HAS_SCREEN
  Serial.println(screenOk ? "Screen started" : "ERROR: screen not answering");
#endif
  Serial.println(COMMANDS);
  source->start();
#ifdef DPV_START_SIMULATOR
  setSimulator(true);
#endif
#ifdef DPV_RADIO_LORA
  timer.start(millis(), dpvLoraRange(radio.longRange()));
#else
  nextReadingAt = millis();
#endif
  lastReadingAt = millis() - READING_INTERVAL_MS;
}

void loop() {
  DpvCommand command = {};
  if (radio.takeCommand(command)) {
#ifdef DPV_HAS_SCREEN
    status.commandHeard = true;
#ifdef DPV_RADIO_LORA
    status.commandRssi = radio.signal().rssi;
#endif
#endif
#ifdef DPV_RADIO_LORA
    if (command.type == DPV_COMMAND_LONG_RANGE) setLongRange(command.value == 1);
#endif
    static uint8_t lastResetToken = 0;
    if (command.type == DPV_COMMAND_SIMULATOR) setSimulator(command.value == 1);
    if (command.type == DPV_COMMAND_RESET_ENERGY && command.value != lastResetToken) {
      lastResetToken = command.value;
      source->resetEnergy();
      Serial.println("Energy count reset");
    }
  }
  readSerial();
  source->sample();
#ifdef DPV_BUTTON_PIN
  readButton();
#endif

  uint32_t now = millis();
  if (readingDue(now)) {
    reading.sequence++;
    source->read(reading, now - lastReadingAt);
    lastReadingAt = now;
    bool ok = radio.publish(reading);
    Serial.printf("seq %u  %.2f V  %.1f A  %.1f Wh%s%s%s\n", reading.sequence,
                  reading.centivolts / 100.0f, reading.deciamps / 10.0f, reading.deciWattHours / 10.0f,
                  (reading.flags & DPV_FLAG_SIMULATED) ? "  SIMULATED" : "",
                  (reading.flags & DPV_FLAG_NO_SENSOR) ? "  NO SENSOR" : dpvNoVoltage(reading) ? "  NO VOLTAGE" : "",
                  ok ? "" : "  ERROR: not sent");
#ifdef DPV_HAS_SCREEN
    status.reading = reading;
    status.sent = ok;
#ifdef DPV_RADIO_LORA
    status.longRange = radio.longRange();
#endif
    if (ok) status.sentCount++;
    else status.failedCount++;
    senderScreenShow(status);
#endif
    setLed(ok);
    delay(40);
    setLed(false);
  }
  delay(5);
}
