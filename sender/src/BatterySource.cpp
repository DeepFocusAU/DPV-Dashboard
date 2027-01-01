#include "BatterySource.h"
#ifdef DPV_BATTERY_SENSOR
#include <Preferences.h>
#include "Console.h"

static const uint8_t CALIBRATION_READINGS = 10;
static const float SAVE_EVERY_WH = 1.0f;  // The most that is lost if power is cut
#if defined(DPV_RING_SENSOR) && defined(DPV_ADS1115)
static const char *STORE = "battery_rads";  // The calibration of one build means nothing to the others
#elif defined(DPV_RING_SENSOR)
static const char *STORE = "battery_ring";
#elif defined(DPV_ADS1115)
static const char *STORE = "battery_ads";
#else
static const char *STORE = "battery";
#endif

static BatteryMeterConfig meterConfig() {
  BatteryMeterConfig c;
  c.topOhms = DPV_DIVIDER_TOP;
  c.bottomOhms = DPV_DIVIDER_BOTTOM;
  c.maxVolts = DPV_MAX_VOLTS;
  c.zeroMv = DPV_ZERO_MV;
  c.ampsPerZero = DPV_AMPS_PER_ZERO;
  return c;
}

BatterySource::BatterySource() : _meter(meterConfig()) {}

void BatterySource::start() {
  clearSamples();  // Also called when the simulator is turned off
  if (_loaded) return;
  _loaded = true;
  Preferences store;
  if (store.begin(STORE, true)) {
    _meter.setWattHours(store.getFloat("wh", 0));
    _meter.setZero(store.getFloat("zero", _meter.expectedZero()));
    _meter.setVoltsScale(store.getFloat("volts", 1));
    _meter.setAmpsScale(store.getFloat("amps", 1));
    _meter.setReversed(store.getFloat("reversed", _meter.reversed()) != 0);
#ifdef DPV_ADS1115
    _ampsInput = store.getFloat("amps in", _ampsInput);
    _voltsInput = store.getFloat("volts in", _voltsInput);
#endif
    store.end();
  }
  _savedWattHours = _meter.wattHours();
#ifdef DPV_ADS1115
  printInputs();
#endif
  printCalibration();
}

void BatterySource::resetEnergy() {
  _meter.setWattHours(0);
  saveEnergy();
}

void BatterySource::clearSamples() {
  _currentSum = _voltsSum = 0;
  _currentCount = _voltsCount = _outside = 0;
}

void BatterySource::addAmps(float mv) {
#ifdef DPV_ADS1115
  const float highest = 2 * _meter.zero() - BatteryMeter::LOWEST_MV;  // The sensor's own limit
#else
  const float highest = BatteryMeter::HIGHEST_MV;
#endif
  _currentSum += mv;
  _currentCount++;
  if (mv < BatteryMeter::LOWEST_MV || mv > highest) _outside++;
}

// Called every few milliseconds, so that a whole second is averaged. The motor controller's
// current comes in pulses.
void BatterySource::sample() {
#ifdef DPV_ADS1115
  if (_converting) {
    if (!_ads.ready()) return;
    float mv;
    _converting = false;
    if (!_ads.take(mv)) return;
    if (_readingVolts) {
      _voltsSum += mv;
      _voltsCount++;
    } else {
      addAmps(mv);
    }
    _readingVolts = !_readingVolts;
  }
  _converting = _ads.start(_readingVolts ? _voltsInput : _ampsInput);
#else
  for (int i = 0; i < 4; i++) {
    addAmps(analogReadMilliVolts(DPV_AMPS_PIN));
    _voltsSum += analogReadMilliVolts(DPV_VOLTS_PIN);
    _voltsCount++;
  }
#endif
}

void BatterySource::read(DpvTelemetry &reading, uint32_t elapsedMs) {
#ifndef DPV_ADS1115
  if (!_currentCount) sample();
#else
  if (!_currentCount || !_voltsCount) {  // The module is not answering. Its wires may be loose.
    _calibrationLeft = 0;
    clearSamples();
    _meter.update(_meter.zero(), 0, false, 0);
    _meter.fill(reading);
    reading.flags = DPV_FLAG_NO_SENSOR;
    _converting = false;
    _ads.find();
    return;
  }
#endif
  _meter.update(_currentSum / _currentCount, _voltsSum / _voltsCount, _outside * 20 > _currentCount, elapsedMs);
  clearSamples();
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
  console.println("Calibrating zero amps for 10 seconds. Keep the motor off.");
}

void BatterySource::calibrationStep() {
  _calibrationSum += _meter.currentMv() / CALIBRATION_READINGS;
  if (--_calibrationLeft) return;
  if (_meter.setZero(_calibrationSum)) {
    save("zero", _meter.zero());
    console.printf("Zero saved: %.0f mV\n", _meter.zero());
  } else {
#ifdef DPV_ADS1115
    console.printf("Zero NOT saved: read %.0f mV, expected about %.0f. Type ads to see every input\n", _calibrationSum,
                  _meter.expectedZero());
#else
    console.printf("Zero NOT saved: read %.0f mV, expected about %.0f. Check VCC is on 3V3 and OU1 is on GPIO %d\n",
                  _calibrationSum, _meter.expectedZero(), DPV_AMPS_PIN);
#endif
  }
}

void BatterySource::calibrateVolts(float actual) {
  float before = _meter.volts();
  if (_meter.calibrateVolts(actual)) {
    save("volts", _meter.voltsScale());
    console.printf("Volts saved: %.2f now reads as %.2f\n", before, actual);
  } else {
    console.printf("Volts NOT saved: read %.2f V, too far from %.2f. Check the two resistors\n", before, actual);
  }
}

void BatterySource::calibrateAmps(float actual) {
  float before = _meter.amps();
  if (_meter.calibrateAmps(actual)) {
    save("amps", _meter.ampsScale());
    console.printf("Amps saved: %.1f now reads as %.1f\n", before, actual);
  } else if (before * actual < 0) {
    console.println("Amps NOT saved: the direction is wrong. Type flip first");
  } else {
    console.printf("Amps NOT saved: read %.1f A, needs at least %.0f A and to be near %.1f\n", before,
                  BatteryMeter::LEAST_CALIBRATION_AMPS, actual);
  }
}

void BatterySource::flipDirection() {
  _meter.setReversed(!_meter.reversed());
  save("reversed", _meter.reversed());
  printCalibration();
}

void BatterySource::clearCalibration() {
  _calibrationLeft = 0;
  _meter.setZero(_meter.expectedZero());
  _meter.setVoltsScale(1);
  _meter.setAmpsScale(1);
  _meter.setReversed(BatteryMeterConfig().reversed);
  save("zero", _meter.zero());
  save("volts", 1);
  save("amps", 1);
  save("reversed", _meter.reversed());
  printCalibration();
}

void BatterySource::printCalibration() {
  console.printf("Battery sensor: zero %.0f mV, volts x %.3f, amps x %.3f, battery on %s\n", _meter.zero(),
                _meter.voltsScale(), _meter.ampsScale(), _meter.reversed() ? "IP-" : "IP+");
}

#ifdef DPV_ADS1115
void BatterySource::setInputs(int amps, int volts) {
  if (amps < 0 || amps > 3 || volts < 0 || volts > 3 || amps == volts) {
    console.println("Type two different inputs from 0 to 3, amps first, such as inputs 0 1");
    return;
  }
  _ampsInput = amps;
  _voltsInput = volts;
  clearSamples();
  save("amps in", amps);
  save("volts in", volts);
  printInputs();
}

void BatterySource::printInputs() {
  _converting = false;
  if (!_ads.find()) {
    console.println("ADS1115 NOT FOUND. Check its V, G, SCL (15) and SDA (4) wires");
    return;
  }
  console.printf("ADS1115 at 0x%02X\n", _ads.address());
  for (int input = 0; input < 4; input++) {
    float mv;
    if (!_ads.average(input, mv)) {
      console.printf("  A%d not answering\n", input);
      continue;
    }
    console.printf("  A%d %5.0f mV%s\n", input, mv, input == _ampsInput ? "  amps" : input == _voltsInput ? "  volts" : "");
    if (input == _ampsInput) console.printf("     With the motor off, the sensor's supply is about %.1f V\n", mv * 2 / 1000 / DPV_AMPS_SHARE);
  }
}
#endif

void BatterySource::saveEnergy() {
  _savedWattHours = _meter.wattHours();
  save("wh", _savedWattHours);
}

void BatterySource::save(const char *key, float value) {
  Preferences store;
  if (!store.begin(STORE, false) || !store.putFloat(key, value)) console.println("ERROR: not saved");
  store.end();
}
#endif
