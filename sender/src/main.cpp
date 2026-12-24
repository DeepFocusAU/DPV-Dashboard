/*
  DPV sender unit.
  Sends one reading a second. The simulator starts off, except on the ESP32-C3
  test sender (DPV_START_SIMULATOR). It is switched from the display's settings
  menu, or by typing "sim on" / "sim off" over USB.
*/
#include <Arduino.h>
#include <DpvBle.h>
#include "ReadingSource.h"

#if defined(DPV_T_DISPLAY) || defined(DPV_C3_OLED)
#define DPV_HAS_SCREEN
#include "SenderScreen.h"
#endif

#ifndef DPV_LED_ON
#define DPV_LED_ON HIGH
#endif

static DpvBleSender radio;
static NoSensorSource noSensor;  // Replace with the real sensor
static SimulatedSource simulated;
static ReadingSource *source = &noSensor;

static DpvTelemetry reading = {};
static uint32_t nextReadingAt = 0;

static void setLed(bool on) {
#ifdef DPV_LED_PIN
  digitalWrite(DPV_LED_PIN, on ? DPV_LED_ON : !DPV_LED_ON);
#else
  (void)on;
#endif
}

static void setSimulator(bool on) {
  ReadingSource *wanted = on ? (ReadingSource *)&simulated : (ReadingSource *)&noSensor;
  if (wanted == source) return;  // Commands are repeated
  source = wanted;
  source->start();
  Serial.printf("Simulator %s\n", on ? "ON" : "off");
}

static void readSerial() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c != '\n' && c != '\r') {
      if (line.length() < 32) line += c;
      continue;
    }
    line.trim();
    if (line == "sim on") setSimulator(true);
    else if (line == "sim off") setSimulator(false);
    else if (!line.isEmpty()) Serial.println("Commands: sim on | sim off");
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

  reading.senderId = (uint16_t)(ESP.getEfuseMac() >> 32);
#ifdef DPV_HAS_SCREEN
  bool screenOk = senderScreenBegin();
#endif
  bool ok = radio.begin(reading.senderId);
  Serial.printf("\nDPV SENDER, id %04X\n", reading.senderId);
  if (!ok) Serial.println("ERROR: Bluetooth did not start correctly");
#ifdef DPV_HAS_SCREEN
  Serial.println(screenOk ? "Screen started" : "ERROR: screen not answering");
#endif
  Serial.println("Commands: sim on | sim off");
#ifdef DPV_START_SIMULATOR
  setSimulator(true);
#endif
  nextReadingAt = millis();
}

void loop() {
  DpvCommand command = {};
  if (radio.takeCommand(command)) {
    static uint8_t lastResetToken = 0;
    if (command.type == DPV_COMMAND_SIMULATOR) setSimulator(command.value == 1);
    if (command.type == DPV_COMMAND_RESET_ENERGY && command.value != lastResetToken) {
      lastResetToken = command.value;
      source->resetEnergy();
      Serial.println("Energy count reset");
    }
  }
  readSerial();

  if ((int32_t)(millis() - nextReadingAt) >= 0) {
    nextReadingAt += DPV_READING_INTERVAL_MS;
    reading.sequence++;
    source->read(reading, DPV_READING_INTERVAL_MS);
    bool ok = radio.publish(reading);
    Serial.printf("seq %u  %.2f V  %.1f A  %.1f Wh%s%s%s\n", reading.sequence,
                  reading.centivolts / 100.0f, reading.deciamps / 10.0f, reading.deciWattHours / 10.0f,
                  (reading.flags & DPV_FLAG_SIMULATED) ? "  SIMULATED" : "",
                  (reading.flags & DPV_FLAG_NO_SENSOR) ? "  NO SENSOR" : "",
                  ok ? "" : "  ERROR: not sent");
#ifdef DPV_HAS_SCREEN
    senderScreenShow(reading, ok);
#endif
    setLed(ok);
    delay(40);
    setLed(false);
  }
  delay(5);
}
