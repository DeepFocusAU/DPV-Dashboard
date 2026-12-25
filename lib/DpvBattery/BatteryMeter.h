/*
  BatteryMeter.h - Turns the millivolts on two analogue pins into volts, amps and energy
  used. Current comes from an ACS758 sensor and volts from two resistors.
  No Arduino code, so it is tested on a PC: tools/battery-meter-test.
*/
#ifndef BatteryMeter_h
#define BatteryMeter_h

#include <DpvTelemetry.h>
#include <math.h>

struct BatteryMeterConfig {
  float topOhms = 100000;      // Pack positive to the volts pin
  float bottomOhms = 3900;     // Volts pin to ground
  float zeroMv = 1650;         // Expected with no current: half of the sensor's supply, at the pin
  float ampsPerZero = 62.5f;   // Zero reading / millivolts per amp. The same at any supply: 2500 / 40 for an ACS758-050B
  bool reversed = true;        // Battery on IP-: more current is a lower reading
  float maxVolts = 60;         // Fault above this
  float ignoreAmps = 1;        // Less than this counts as none
};

class BatteryMeter {
  public:
    static constexpr float LOWEST_MV = 160, HIGHEST_MV = 3050;  // The ESP32 can't read outside these
    static constexpr float LEAST_VOLTS = DPV_LEAST_CENTIVOLTS / 100.0f;  // Below this there is no pack
    static constexpr float LEAST_CALIBRATION_AMPS = 3;
    static constexpr float MAX_WATT_HOURS = 6553.5f;   // Most the radio format can hold

    explicit BatteryMeter(const BatteryMeterConfig &config) : _config(config), _zero(config.zeroMv), _tracked(config.zeroMv) {}

    // Reading with no current, in millivolts. Anything far from the expected value is not
    // a two way sensor on the right supply.
    bool setZero(float mv) {
      if (!(fabsf(mv - _config.zeroMv) < _config.zeroMv * 0.15f)) return false;
      _zero = _tracked = mv;
      return true;
    }
    float zero() const { return _zero; }
    float expectedZero() const { return _config.zeroMv; }

    // Corrects for the resistors and for the ESP32, which can be 10% out
    bool setVoltsScale(float scale) {
      if (!(scale > 0.8f && scale < 1.25f)) return false;
      _voltsScale = scale;
      return true;
    }
    float voltsScale() const { return _voltsScale; }
    bool calibrateVolts(float actual) {
      return _volts >= LEAST_VOLTS && setVoltsScale(_voltsScale * actual / _volts);
    }

    // Corrects for the sensor's own error
    bool setAmpsScale(float scale) {
      if (!(scale > 0.8f && scale < 1.25f)) return false;
      _ampsScale = scale;
      return true;
    }
    float ampsScale() const { return _ampsScale; }
    // Too little current gives a poor result, because the zero is only good to a fraction of an amp
    bool calibrateAmps(float actual) {
      return fabsf(_amps) >= LEAST_CALIBRATION_AMPS && setAmpsScale(_ampsScale * actual / _amps);
    }

    void setReversed(bool reversed) { _config.reversed = reversed; }
    bool reversed() const { return _config.reversed; }

    void setWattHours(float wattHours) {
      _wattHours = (wattHours >= 0 && wattHours <= MAX_WATT_HOURS) ? wattHours : 0;
    }
    float wattHours() const { return _wattHours; }

    // Averages since the last call. clipped: some samples were outside what the ESP32 can read.
    void update(float currentMv, float voltsMv, bool clipped, uint32_t elapsedMs) {
      _currentMv = currentMv;
      _clipped = clipped;
      _volts = voltsMv / 1000 * (_config.topOhms + _config.bottomOhms) / _config.bottomOhms * _voltsScale;
      // No pack. The ESP32's own pins still show about 140 mV, and an ADS1115 slightly below ground.
      if (voltsMv < LOWEST_MV) _volts = 0;

      // The sensor's zero and its millivolts per amp both follow the supply, so dividing by
      // the zero cancels the supply and the ESP32's own error
      _amps = (currentMv - _tracked) / _tracked * _config.ampsPerZero * _ampsScale;
      if (_config.reversed) _amps = -_amps;
      if (!packPresent()) {
        _amps = 0;
      } else if (fabsf(_amps) < _config.ignoreAmps) {
        // No motor draws this little, so it is the zero moving with temperature. Follow it
        // slowly, but not far from where it was calibrated.
        float share = elapsedMs / 60000.0f;
        _tracked += (currentMv - _tracked) * (share < 1 ? share : 1);
        float most = _config.zeroMv * MAX_TRACK;
        _tracked = fminf(fmaxf(_tracked, _zero - most), _zero + most);
        _amps = 0;
      }

      // Charging or regeneration is negative and gives energy back
      _wattHours += (double)_volts * _amps * elapsedMs / 3600000.0;
      if (_wattHours < 0) _wattHours = 0;
      if (_wattHours > MAX_WATT_HOURS) _wattHours = MAX_WATT_HOURS;
    }

    bool packPresent() const { return _volts >= LEAST_VOLTS; }
    float volts() const { return _volts; }
    float amps() const { return _amps; }
    float currentMv() const { return _currentMv; }
    bool motorOn() const { return _amps > 0; }

    // Fills the measurements and leaves the sender id and sequence alone
    void fill(DpvTelemetry &t) const {
      t.centivolts = (uint16_t)lroundf(_volts * 100);
      t.deciamps = (int16_t)lroundf(_amps * 10);
      t.deciWattHours = (uint16_t)lround(_wattHours * 10);
      t.temperatureC = 0;  // Not measured
      t.flags = 0;
      if (motorOn()) t.flags |= DPV_FLAG_MOTOR_ON;
      if (_clipped || _volts > _config.maxVolts) t.flags |= DPV_FLAG_FAULT;
    }

  private:
    static constexpr float MAX_TRACK = 0.036f;  // Share of the zero. A bit over 2 A

    BatteryMeterConfig _config;
    float _zero, _tracked, _voltsScale = 1, _ampsScale = 1;
    float _volts = 0, _amps = 0, _currentMv = 0;
    double _wattHours = 0;  // A float would lose small steps
    bool _clipped = false;
};

#endif
