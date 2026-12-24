#include "Ina228Source.h"
#ifdef DPV_BATTERY_SENSOR
#include <Preferences.h>

static const uint8_t REG_CONFIG = 0x00;
static const uint8_t REG_ADC_CONFIG = 0x01;
static const uint8_t REG_VSHUNT = 0x04;
static const uint8_t REG_VBUS = 0x05;
static const uint8_t REG_DIETEMP = 0x06;
static const uint8_t REG_DEVICE_ID = 0x3F;

// All three inputs continuously: volts 1052 us, shunt 4120 us, temperature 540 us, averaged
// 128 times. One result takes 0.73 s, which smooths the motor controller's switching.
static const uint16_t ADC_SETTINGS = (0xF << 12) | (5 << 9) | (7 << 6) | (4 << 3) | 4;

static const uint32_t FIRST_RESULT_MS = 800;

static const uint8_t CALIBRATION_READINGS = 10;
static const float SAVE_EVERY_WH = 1.0f;  // The most that is lost if power is cut
static const char *STORE = "battery";

static BatteryMeterConfig meterConfig() {
  BatteryMeterConfig c;
  c.shuntOhms = DPV_SHUNT_MICROOHMS / 1e6f;
  c.seriesOhms = DPV_SENSE_MILLIOHMS / 1e3f;
  c.maxVolts = DPV_MAX_VOLTS;
  c.maxAmps = DPV_MAX_AMPS;
  return c;
}

Ina228Source::Ina228Source(TwoWire &wire) : _wire(wire), _meter(meterConfig()) {}

void Ina228Source::start() {
  if (!_started) {  // Also called when the simulator is turned off
    _started = true;
    _wire.begin(DPV_INA_SDA, DPV_INA_SCL, 100000);
    _wire.setTimeOut(20);
    Preferences store;
    if (store.begin(STORE, true)) {
      _meter.setWattHours(store.getFloat("wh", 0));
      float zero = store.getFloat("zero", 0);
      if (zero != 0 && !_meter.setZero(zero)) Serial.println("Saved zero ignored: it doesn't fit this shunt");
      store.end();
    }
    _savedWattHours = _meter.wattHours();
  }
  _connected = connect();
  Serial.println(_connected ? "INA228 started" : "ERROR: INA228 not answering");
}

bool Ina228Source::connect() {
  uint32_t id = 0;
  _connectedAt = millis();
  return readRegister(REG_DEVICE_ID, 2, id) && (id >> 4) == 0x228 &&
         writeRegister(REG_CONFIG, 0) &&  // +-163.84 mV range
         writeRegister(REG_ADC_CONFIG, ADC_SETTINGS);
}

void Ina228Source::resetEnergy() {
  _meter.setWattHours(0);
  saveEnergy();
}

void Ina228Source::read(DpvTelemetry &reading, uint32_t elapsedMs) {
  // The settings are read back because a sensor that lost power restarts with its own
  uint32_t settings = 0, shunt = 0, bus = 0, temperature = 0;
  bool waiting = _connected && millis() - _connectedAt < FIRST_RESULT_MS;
  bool ok = _connected && !waiting && readRegister(REG_ADC_CONFIG, 2, settings) && settings == ADC_SETTINGS &&
            readRegister(REG_VSHUNT, 3, shunt) && readRegister(REG_VBUS, 3, bus) &&
            readRegister(REG_DIETEMP, 2, temperature);
  if (!ok) {
    if (!waiting) {
      if (_connected) Serial.println("ERROR: INA228 stopped answering");
      if (_calibrationLeft) Serial.println("Zero calibration stopped");
      _calibrationLeft = 0;
      _connected = connect();
    }
    reading.centivolts = 0;
    reading.deciamps = 0;
    reading.deciWattHours = (uint16_t)lroundf(_meter.wattHours() * 10);
    reading.temperatureC = 0;
    reading.flags = DPV_FLAG_NO_SENSOR;
    return;
  }

  int32_t shuntCounts = (int32_t)(shunt << 8) >> 12;  // 20 bit signed, in the top of 24 bits
  _meter.update(shuntCounts, bus >> 4, (int16_t)temperature * 0.0078125f, elapsedMs);
  _meter.fill(reading);
  if (_calibrationLeft) calibrationStep();

  bool stopped = _wasMotorOn && !_meter.motorOn();
  _wasMotorOn = _meter.motorOn();
  float change = fabsf(_meter.wattHours() - _savedWattHours);
  if (change >= SAVE_EVERY_WH || (stopped && change >= 0.1f)) saveEnergy();
}

void Ina228Source::startZeroCalibration() {
  if (!_connected) {
    Serial.println("Can't calibrate: INA228 not answering");
    return;
  }
  _calibrationAmps = _calibrationVolts = 0;
  _calibrationLeft = CALIBRATION_READINGS;
  Serial.println("Calibrating zero amps for 10 seconds. The motor must be disconnected.");
}

void Ina228Source::calibrationStep() {
  _calibrationAmps += _meter.rawAmps() / CALIBRATION_READINGS;
  _calibrationVolts += _meter.volts() / CALIBRATION_READINGS;
  if (--_calibrationLeft) return;
  if (_meter.calibrateZero(_calibrationAmps, _calibrationVolts)) {
    saveZero(_meter.zero());
    Serial.printf("Zero saved: %.5f A per volt\n", _meter.zero());
  } else {
    Serial.printf("Zero NOT saved: read %.2f A at %.1f V. Is the motor disconnected?\n",
                  _calibrationAmps, _calibrationVolts);
  }
}

void Ina228Source::restoreDefaultZero() {
  _calibrationLeft = 0;
  _meter.useDefaultZero();
  saveZero(0);
  Serial.println("Zero calibration cleared");
}

void Ina228Source::saveEnergy() {
  _savedWattHours = _meter.wattHours();
  Preferences store;
  if (!store.begin(STORE, false) || !store.putFloat("wh", _savedWattHours))
    Serial.println("ERROR: energy count not saved");
  store.end();
}

void Ina228Source::saveZero(float ampsPerVolt) {
  Preferences store;
  if (!store.begin(STORE, false) || !store.putFloat("zero", ampsPerVolt))
    Serial.println("ERROR: zero not saved");
  store.end();
}

bool Ina228Source::readRegister(uint8_t reg, uint8_t bytes, uint32_t &value) {
  _wire.beginTransmission((uint8_t)DPV_INA_ADDRESS);
  _wire.write(reg);
  if (_wire.endTransmission(false) != 0) return false;
  if (_wire.requestFrom((uint8_t)DPV_INA_ADDRESS, bytes) != bytes) return false;
  value = 0;
  while (bytes--) value = (value << 8) | (uint8_t)_wire.read();
  return true;
}

bool Ina228Source::writeRegister(uint8_t reg, uint16_t value) {
  _wire.beginTransmission((uint8_t)DPV_INA_ADDRESS);
  _wire.write(reg);
  _wire.write((uint8_t)(value >> 8));
  _wire.write((uint8_t)value);
  return _wire.endTransmission() == 0;
}

#endif
