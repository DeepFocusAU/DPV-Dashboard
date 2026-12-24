#include "BatterySource.h"
#ifdef DPV_BATTERY_SENSOR
#include <Preferences.h>

static const uint8_t CALIBRATION_READINGS = 10;
static const float SAVE_EVERY_WH = 1.0f;  // The most that is lost if power is cut
static const char *STORE = "battery";

static BatteryMeterConfig meterConfig() {
  BatteryMeterConfig c;
  c.topOhms = DPV_DIVIDER_TOP;
  c.bottomOhms = DPV_DIVIDER_BOTTOM;
  c.maxVolts = DPV_MAX_VOLTS;
  return c;
}

BatterySource::BatterySource() : _meter(meterConfig()) {}

void BatterySource::start() {
  _currentSum = _voltsSum = _samples = _outside = 0;  // Also called when the simulator is turned off
  if (_loaded) return;
  _loaded = true;
  Preferences store;
  if (store.begin(STORE, true)) {
    _meter.setWattHours(store.getFloat("wh", 0));
    _meter.setZero(store.getFloat("zero", BatteryMeter::DEFAULT_ZERO_MV));
    _meter.setVoltsScale(store.getFloat("volts", 1));
    _meter.setReversed(store.getFloat("reversed", _meter.reversed()) != 0);
    store.end();
  }
  _savedWattHours = _meter.wattHours();
  printCalibration();
}

void BatterySource::resetEnergy() {
  _meter.setWattHours(0);
  saveEnergy();
}

// Called every few milliseconds, so that a whole second is averaged. The motor controller's
// current comes in pulses.
void BatterySource::sample() {
  for (int i = 0; i < 4; i++) {
    uint32_t mv = analogReadMilliVolts(DPV_AMPS_PIN);
    _currentSum += mv;
    if (mv < BatteryMeter::LOWEST_MV || mv > BatteryMeter::HIGHEST_MV) _outside++;
    _voltsSum += analogReadMilliVolts(DPV_VOLTS_PIN);
    _samples++;
  }
}

void BatterySource::read(DpvTelemetry &reading, uint32_t elapsedMs) {
  if (!_samples) sample();
  _meter.update((float)_currentSum / _samples, (float)_voltsSum / _samples, _outside * 20 > _samples, elapsedMs);
  _currentSum = _voltsSum = _samples = _outside = 0;
  _meter.fill(reading);
  if (_calibrationLeft) calibrationStep();

  bool stopped = _wasMotorOn && !_meter.motorOn();
  _wasMotorOn = _meter.motorOn();
  float change = fabsf(_meter.wattHours() - _savedWattHours);
  if (change >= SAVE_EVERY_WH || (stopped && change >= 0.1f)) saveEnergy();
}

void BatterySource::startZeroCalibration() {
  _calibrationSum = 0;
  _calibrationLeft = CALIBRATION_READINGS;
  Serial.println("Calibrating zero amps for 10 seconds. Keep the motor off.");
}

void BatterySource::calibrationStep() {
  _calibrationSum += _meter.currentMv() / CALIBRATION_READINGS;
  if (--_calibrationLeft) return;
  if (_meter.setZero(_calibrationSum)) {
    save("zero", _meter.zero());
    Serial.printf("Zero saved: %.0f mV\n", _meter.zero());
  } else {
    Serial.printf("Zero NOT saved: read %.0f mV, expected about 1650. Check VCC is on 3V3 and OU1 is on GPIO %d\n",
                  _calibrationSum, DPV_AMPS_PIN);
  }
}

void BatterySource::calibrateVolts(float actual) {
  float before = _meter.volts();
  if (_meter.calibrateVolts(actual)) {
    save("volts", _meter.voltsScale());
    Serial.printf("Volts saved: %.2f now reads as %.2f\n", before, actual);
  } else {
    Serial.printf("Volts NOT saved: read %.2f V, too far from %.2f. Check the two resistors\n", before, actual);
  }
}

void BatterySource::flipDirection() {
  _meter.setReversed(!_meter.reversed());
  save("reversed", _meter.reversed());
  printCalibration();
}

void BatterySource::clearCalibration() {
  _calibrationLeft = 0;
  _meter.setZero(BatteryMeter::DEFAULT_ZERO_MV);
  _meter.setVoltsScale(1);
  _meter.setReversed(BatteryMeterConfig().reversed);
  save("zero", _meter.zero());
  save("volts", 1);
  save("reversed", _meter.reversed());
  printCalibration();
}

void BatterySource::printCalibration() {
  Serial.printf("Battery sensor: zero %.0f mV, volts x %.3f, battery on %s\n", _meter.zero(), _meter.voltsScale(),
                _meter.reversed() ? "IP-" : "IP+");
}

void BatterySource::saveEnergy() {
  _savedWattHours = _meter.wattHours();
  save("wh", _savedWattHours);
}

void BatterySource::save(const char *key, float value) {
  Preferences store;
  if (!store.begin(STORE, false) || !store.putFloat(key, value)) Serial.println("ERROR: not saved");
  store.end();
}
#endif
