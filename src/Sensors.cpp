#include "Sensors.h"
#include <Arduino.h>
#include <MS5837.h>
#include <SurfacePressure.h>
#include <Wire.h>
#include "Lsm9ds1.h"
#include "Pins.h"

// Change to MS5837_02BA for a Bar02. The Bar100 uses a different chip.
static const uint8_t DEPTH_MODEL = MS5837::MS5837_30BA;
static const uint8_t DEPTH_ADDRESS = 0x76;
static const float DENSITY_SALT = 1029;  // kg/m^3
static const float DENSITY_FRESH = 997;
static const float GRAVITY = 9.80665f;

static const uint32_t STEP_MS = 20;
static const uint32_t RETRY_MS = 1000;
// A single failed motion reading is usually over by the next try
static const uint32_t QUICK_RETRY_MS = 100;
static const int QUICK_RETRIES = 3;

/*
  How the motion sensor is mounted: the chip axis that points forward, and the
  one that points right, when the handset is level. The frame is Lsm9ds1.h's: z is
  out of the top of the chip, and x is opposite to the accelerometer's x arrow.
  The defaults are for a board lying flat, components up, y forward. Settings >
  Handset > Sensor Y arrow turns it from there. The compass calibration is from
  before that turn, so it stays right when the setting is changed.
*/
static const Vec3 CHIP_FORWARD = {0, 1, 0};
static const Vec3 CHIP_RIGHT = {1, 0, 0};

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static SensorData shared;
static volatile float density = DENSITY_SALT;
static volatile SensorDirection direction = SensorYForward;
static volatile bool startCalibration = false;
static volatile bool sleepWanted = false;
static volatile bool asleep = false;
static CompassCalibration calibration;
static CompassCalibration finishedCalibration;
static bool calibrationFinished = false;
static AttitudeZero zero;
static bool zeroChanged = true;
static volatile bool startZero = false;
static volatile ZeroCapture::Step zeroStep = ZeroCapture::Off;
static AttitudeZero finishedZero;
static bool zeroFinished = false;
static SurfacePressure surface;

// A restart in the middle of a reading leaves a sensor waiting to send the rest,
// and it then answers nothing else. Clock pulses let it finish.
static void startBus(TwoWire &wire, int sda, int scl) {
  wire.end();
  pinMode(sda, INPUT_PULLUP);
  pinMode(scl, OUTPUT_OPEN_DRAIN);
  for (int i = 0; i < 18; i++) {
    digitalWrite(scl, LOW);
    delayMicroseconds(10);
    digitalWrite(scl, HIGH);
    delayMicroseconds(10);
  }
  wire.begin(sda, scl);
}

static const bool DEPTH_HAS_OWN_BUS = PIN_DEPTH_SDA != PIN_SDA;
static TwoWire &depthWire = DEPTH_HAS_OWN_BUS ? Wire1 : Wire;

static void startDepthBus() {
  if (!DEPTH_HAS_OWN_BUS) return;  // Restarted for the motion sensor instead
  startBus(depthWire, PIN_DEPTH_SDA, PIN_DEPTH_SCL);
  depthWire.setTimeOut(10);  // A faulty wire must not hold up the motion sensor. The longest message takes 1 ms.
}

static Vec3 toHandset(Vec3 v) {
  static const Vec3 chipDown = cross(CHIP_FORWARD, CHIP_RIGHT);
  return {dot(v, CHIP_FORWARD), dot(v, CHIP_RIGHT), dot(v, chipDown)};
}

static bool depthAnswers() {
  depthWire.beginTransmission(DEPTH_ADDRESS);
  return depthWire.endTransmission() == 0;
}

// One failed depth reading is usually over by the next try, so it isn't an alarm yet
static const uint32_t DEPTH_RETRY_MS = 100;
static const int DEPTH_RETRIES = 3;

// One short step at a time, as each conversion takes 20 ms
static void stepDepth(SensorData &data, uint32_t now) {
  static MS5837 sensor(depthWire);
  static PressureCheck check;
  static enum { Missing, StartPressure, StartTemperature, Finish } state = Missing;
  static int failures = 0;  // In a row
  static uint32_t nextAt = 0;
  if ((int32_t)(now - nextAt) < 0) return;

  bool ok = depthAnswers();
  nextAt = now + 2 * STEP_MS;
  if (ok) {
    switch (state) {
      case Missing:
        sensor.setModel(DEPTH_MODEL);
        if (sensor.init()) {
          Serial.println("Depth sensor found");
          state = StartPressure;
        } else {
          Serial.println("Depth sensor calibration data is not valid");
          nextAt = now + RETRY_MS;
        }
        return;
      case StartPressure:
        sensor.startPressure();
        state = StartTemperature;
        return;
      case StartTemperature:
        sensor.startTemperature();
        state = Finish;
        return;
      case Finish:
        state = StartPressure;
        ok = sensor.finish() && check.believable(sensor.pressure());
        break;
    }
  }

  if (!ok) {  // The last values stay up for the first few tries
    if (state != Missing && failures++ < DEPTH_RETRIES) {
      state = StartPressure;
      nextAt = now + DEPTH_RETRY_MS;
      return;
    }
    if (state != Missing) Serial.println("Depth sensor stopped answering");
    state = Missing;
    failures = 0;
    data.depthValid = false;
    check.lost();
    surface.lost();
    startDepthBus();
    nextAt = now + RETRY_MS;
    return;
  }

  failures = 0;
  data.pressure = sensor.pressure();
  surface.update(data.pressure, now);
  data.depth = surface.decided() ? (data.pressure - surface.mbar()) * 100 / (density * GRAVITY) : 0;
  if (surface.measured()) data.surfacePressure = surface.mbar();
  data.waterTemperature = sensor.temperature();
  data.depthValid = true;
}

static void endZero(const AttitudeZero &result) {
  portENTER_CRITICAL(&lock);
  if (result.valid) {
    zero = result;
    zeroChanged = true;
  }
  finishedZero = result;
  zeroFinished = true;
  portEXIT_CRITICAL(&lock);
}

static void stepMotion(SensorData &data, uint32_t now) {
  static ZeroCapture capture;
  if (startZero) {
    startZero = false;
    capture.start(now);
  }
  if (capture.step() != ZeroCapture::Off && !data.motionValid) {  // Nothing to measure with
    capture.stop();
    endZero(AttitudeZero());
  }
  zeroStep = capture.step();
  static DpvAttitude attitude;
  static CompassCalibrator calibrator;
  static MovementDetector movement;
  static bool found = false;
  static int failures = 0;  // Readings in a row
  static uint32_t nextAt = 0;
  static uint32_t lastAt = 0;
  if ((int32_t)(now - nextAt) < 0) return;

  Vec3 accel, gyro, mag;
  if (!found) {
    found = lsm9ds1Begin();
    if (!found) {
      startBus(Wire, PIN_SDA, PIN_SCL);
      nextAt = now + RETRY_MS;
      return;
    }
    Serial.println("Motion sensor found");
    failures = 0;
    attitude.reset();
    lastAt = now;
    return;
  }
  if (!lsm9ds1Read(accel, gyro, mag)) {
    nextAt = now + QUICK_RETRY_MS;
    if (failures++ < QUICK_RETRIES) return;  // The last values stay up meanwhile
    Serial.println("Motion sensor stopped answering");
    found = data.motionValid = false;
    return;
  }
  failures = 0;

  if (movement.moved(accel, gyro)) data.movements++;
  mag = toHandset(mag);
  if (startCalibration) {
    startCalibration = false;
    calibrator.start(now);
  }
  calibrator.add(mag);
  CompassCalibration result;
  if (calibrator.finish(now, result)) {
    portENTER_CRITICAL(&lock);
    if (result.valid) calibration = result;
    finishedCalibration = result;
    calibrationFinished = true;
    portEXIT_CRITICAL(&lock);
  }

  accel = toHandset(accel);
  AttitudeZero captured;
  if (capture.add(accel, now, captured)) endZero(captured);

  static SensorDirection used = SensorYForward;
  static Levelling levelling;
  SensorDirection y = direction;
  portENTER_CRITICAL(&lock);
  const bool changed = zeroChanged || y != used;
  const AttitudeZero wanted = zero;
  zeroChanged = false;
  portEXIT_CRITICAL(&lock);
  if (changed) {
    levelling = Levelling(wanted, y);
    attitude.reset();  // What it has settled on is for the old frame
    used = y;
  }
  auto toLevel = [&](Vec3 v) { return levelling.apply(turned(v, y)); };
  attitude.update(toLevel(accel), toLevel(toHandset(gyro)), toLevel(calibration.apply(mag)), (now - lastAt) / 1000.0f);
  lastAt = now;
  // Seen on the prototype on 2026-12-26: rolled right, this read left, with pitch right. References
  // disagree on whether the accelerometer's x arrow is to the left or right of its y arrow. Turned
  // round here, saved zeros and compass calibrations stay valid.
  data.roll = -attitude.roll();
  data.pitch = attitude.pitch();
  data.heading = attitude.heading();
  data.motionValid = true;
  data.compassCalibrated = calibration.valid;
  data.calibrating = calibrator.running();
  data.calibrationSeconds = calibrator.secondsLeft(now);
}

static void sensorTask(void *) {
  SensorData data;
  TickType_t wake = xTaskGetTickCount();
  while (!sleepWanted) {
    uint32_t now = millis();
    stepMotion(data, now);
    stepDepth(data, now);
    portENTER_CRITICAL(&lock);
    shared = data;
    portEXIT_CRITICAL(&lock);
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(STEP_MS));
  }
  lsm9ds1Sleep();  // The depth sensor sleeps by itself between readings
  asleep = true;
  vTaskDelete(nullptr);
}

void sensorsSetWater(bool freshWater) { density = freshWater ? DENSITY_FRESH : DENSITY_SALT; }

void sensorsSetDirection(SensorDirection yArrow) { direction = yArrow; }

void sensorsSetZero(const AttitudeZero &wanted) {
  portENTER_CRITICAL(&lock);
  zero = wanted;
  zeroChanged = true;
  portEXIT_CRITICAL(&lock);
}

void sensorsStartZero() { startZero = true; }

ZeroCapture::Step sensorsZeroStep() { return zeroStep; }

bool sensorsTakeZero(AttitudeZero &result) {
  portENTER_CRITICAL(&lock);
  bool taken = zeroFinished;
  if (taken) result = finishedZero;
  zeroFinished = false;
  portEXIT_CRITICAL(&lock);
  return taken;
}

void sensorsBegin(bool freshWater, const CompassCalibration &compass, float savedSurface) {
  sensorsSetWater(freshWater);
  calibration = compass;
  surface = SurfacePressure(savedSurface);
  startBus(Wire, PIN_SDA, PIN_SCL);
  startDepthBus();
  xTaskCreatePinnedToCore(sensorTask, "sensors", 4096, nullptr, 2, nullptr, 0);
}

void sensorsStartCompassCalibration() { startCalibration = true; }

bool sensorsTakeCalibration(CompassCalibration &result) {
  portENTER_CRITICAL(&lock);
  bool taken = calibrationFinished;
  if (taken) result = finishedCalibration;
  calibrationFinished = false;
  portEXIT_CRITICAL(&lock);
  return taken;
}

SensorData sensorsRead() {
  portENTER_CRITICAL(&lock);
  SensorData copy = shared;
  portEXIT_CRITICAL(&lock);
  return copy;
}

void sensorsSleep() {
  sleepWanted = true;
  for (int i = 0; i < 50 && !asleep; i++) delay(10);
}
