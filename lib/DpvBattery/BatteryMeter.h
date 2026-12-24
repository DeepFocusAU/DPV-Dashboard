/*
  BatteryMeter.h - Turns raw INA228 readings into volts, amps and energy used.
  No Arduino code, so it is tested on a PC: tools/battery-meter-test.
*/
#ifndef BatteryMeter_h
#define BatteryMeter_h

#include <DpvTelemetry.h>
#include <math.h>

struct BatteryMeterConfig {
  float shuntOhms = 0.00075f;     // 100 A, 75 mV shunt
  float seriesOhms = 10.5f;       // R1 plus fuse F1 in the sense + wire
  float maxVolts = 60.0f;         // Fault above this
  float maxAmps = 80.0f;          // Fault above this, in either direction
  float motorOnAmps = 1.0f;       // Motor counts as running above this, and stopped below half of it
};

class BatteryMeter {
  public:
    static constexpr float VOLTS_PER_COUNT = 195.3125e-6f;
    static constexpr float SHUNT_VOLTS_PER_COUNT = 312.5e-9f;  // +-163.84 mV range
    static constexpr float BUS_INPUT_OHMS = 1.0e6f;
    static constexpr int32_t SHUNT_COUNT_LIMIT = 524287;       // 20 bit signed
    static constexpr float MAX_WATT_HOURS = 6553.5f;           // Most the radio format can hold

    explicit BatteryMeter(const BatteryMeterConfig &config) : _config(config) { useDefaultZero(); }

    // The chip's voltage input draws current through R1 and F1, so amps read low by an
    // amount that follows the voltage. This is what gets added back, in amps per volt.
    void useDefaultZero() { _ampsPerVolt = defaultZero(); }
    float zero() const { return _ampsPerVolt; }
    bool setZero(float ampsPerVolt) {
      // The input is 0.8 to 1.2 Mohm. Anything far outside means current was flowing.
      if (!(ampsPerVolt > defaultZero() * 0.5f && ampsPerVolt < defaultZero() * 1.6f)) return false;
      _ampsPerVolt = ampsPerVolt;
      return true;
    }

    // Call with the motor disconnected. Returns false, changing nothing, if that can't be right.
    bool calibrateZero(float averageRawAmps, float averageVolts) {
      return averageVolts >= 10.0f && setZero(-averageRawAmps / averageVolts);
    }

    void setWattHours(float wattHours) {
      _wattHours = (wattHours >= 0 && wattHours <= MAX_WATT_HOURS) ? wattHours : 0;
    }
    float wattHours() const { return _wattHours; }

    void update(int32_t shuntCounts, uint32_t busCounts, float temperatureC, uint32_t elapsedMs) {
      _volts = busCounts * VOLTS_PER_COUNT;
      _rawAmps = shuntCounts * SHUNT_VOLTS_PER_COUNT / _config.shuntOhms;
      _amps = _rawAmps + _ampsPerVolt * _volts;
      _temperatureC = temperatureC;
      _clipped = shuntCounts >= SHUNT_COUNT_LIMIT || shuntCounts <= -SHUNT_COUNT_LIMIT;

      // Charging or regeneration is negative and gives energy back
      _wattHours += (double)_volts * _amps * elapsedMs / 3600000.0;
      if (_wattHours < 0) _wattHours = 0;
      if (_wattHours > MAX_WATT_HOURS) _wattHours = MAX_WATT_HOURS;

      if (_amps > _config.motorOnAmps) _motorOn = true;
      else if (_amps < _config.motorOnAmps / 2) _motorOn = false;
    }

    float volts() const { return _volts; }
    float amps() const { return _amps; }
    float rawAmps() const { return _rawAmps; }
    bool motorOn() const { return _motorOn; }
    bool fault() const {
      return _clipped || _volts > _config.maxVolts || fabsf(_amps) > _config.maxAmps;
    }

    // Fills the measurements and leaves the sender id and sequence alone
    void fill(DpvTelemetry &t) const {
      t.centivolts = (uint16_t)lroundf(_volts * 100);
      t.deciamps = (int16_t)lroundf(_amps * 10);
      t.deciWattHours = (uint16_t)lround(_wattHours * 10);
      float c = _temperatureC < -128 ? -128 : _temperatureC > 127 ? 127 : _temperatureC;
      t.temperatureC = (int8_t)lroundf(c);
      t.flags = (uint8_t)((_motorOn ? DPV_FLAG_MOTOR_ON : 0) | (fault() ? DPV_FLAG_FAULT : 0));
    }

  private:
    float defaultZero() const { return _config.seriesOhms / BUS_INPUT_OHMS / _config.shuntOhms; }

    BatteryMeterConfig _config;
    float _ampsPerVolt = 0;
    float _volts = 0, _amps = 0, _rawAmps = 0, _temperatureC = 0;
    double _wattHours = 0;  // A float would lose the small steps of an idle pack
    bool _motorOn = false, _clipped = false;
};

#endif
