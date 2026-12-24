#include "DpvApp.h"

static const float DIVE_START_METRES = 0.5f;
static const float DIVE_PAUSE_METRES = 0.3f;  // Lower than the start, so waves don't toggle it
static const uint32_t NEW_DIVE_AFTER_MS = 10 * 60 * 1000;

static const float SIM_SURFACE_MBAR = 1013;
// Used by the simulator only, when the real values have not been set
static const float SIM_MAX_WATTS = 800;
static const float SIM_WH_PER_100M_SINGLE = 20;
static const float SIM_WH_PER_100M_DOUBLES = 30;

void DiveTimer::update(float depth, uint32_t now) {
  if (_submerged) {
    _totalMs += now - _lastAt;
    if (depth < DIVE_PAUSE_METRES) {
      _submerged = false;
      _surfacedAt = now;
    }
  } else if (depth > DIVE_START_METRES) {
    if (now - _surfacedAt > NEW_DIVE_AFTER_MS) _totalMs = 0;
    _submerged = true;
  }
  _lastAt = now;
}

bool DpvAutoSleep::due(const DpvInputs &in, uint8_t minutes) {
  if (in.depthValid) _depthSeen = true;
  if (in.depthValid && in.depth > DIVE_PAUSE_METRES) {
    _dived = true;
    _divedAt = in.now;
  }
  if (_dived && in.now - _divedAt > NEW_DIVE_AFTER_MS) _dived = false;

  bool cannotTell = !in.attitudeValid || (_depthSeen && !in.depthValid);
  if (cannotTell || in.movements != _movements) _activeAt = in.now;
  _movements = in.movements;
  return minutes && !_dived && in.now - _activeAt >= minutes * 60000UL;
}

bool DpvApp::setSimulator(SimulatorMode mode) {
  if (mode != SimulatorOff && _reallyUnderWater) return false;
  if (mode == _mode) return true;
  _mode = mode;
  _timer.reset();
  _depthAnswered = false;
  _dive.reset();
  return true;
}

void DpvApp::update(const DpvInputs &in, const DpvSettings &settings) {
  uint32_t elapsed = in.now - _lastAt;
  _lastAt = in.now;

  // Never show made up data on a real dive
  _reallyUnderWater = in.depthValid && in.depth > DIVE_START_METRES;
  if (_reallyUnderWater && _mode != SimulatorOff) setSimulator(SimulatorOff);
  if (settings.compassOnly()) {  // No sender to simulate with
    if (_mode == SimulatorSender) setSimulator(SimulatorOff);
    if (_mode == SimulatorBoth) setSimulator(SimulatorHandset);
  }
  _model.simulator = _mode;
  _model.simulatorAllowed = !_reallyUnderWater;

  // Live readings always win. Once the depth sensor has answered, losing it shows
  // as a fault and not as made up depth.
  if (simulatesDepth() && in.depthValid && !_depthAnswered) {
    _depthAnswered = true;
    _timer.reset();
  }
  if (simulatesDepth() && !_depthAnswered) {
    _dive.step(elapsed);
    _model.depthValid = true;
    _model.depth = _dive.depth;
    _model.pressure = SIM_SURFACE_MBAR + _dive.depth * 101;
    _model.waterTemperature = _dive.temperatureC;
  } else {
    _model.depthValid = in.depthValid;
    _model.depth = in.depth > 0 ? in.depth : 0;
    _model.pressure = in.pressure;
    _model.waterTemperature = in.waterTemperature;
  }
  _model.attitudeValid = in.attitudeValid;
  _model.headingValid = in.headingValid;
  _model.heading = in.heading;
  _model.roll = in.roll;
  _model.pitch = in.pitch;
  if (_model.depthValid) _timer.update(_model.depth, in.now);
  else if (_timer.submerged()) _timer.update(DIVE_START_METRES, in.now);  // Sensor lost: assume still diving
  _model.diveSeconds = _timer.seconds();
  _model.diving = _timer.submerged();

  const DpvTelemetry &t = in.telemetry;
  bool valid = !settings.compassOnly() && in.linkFresh && !(t.flags & DPV_FLAG_NO_SENSOR);
  bool simulated = valid && (t.flags & DPV_FLAG_SIMULATED);
  // While waiting for the sender to start simulating, don't mix in real data
  if (senderShouldSimulate() && !simulated) valid = false;

  _model.signalLost = !settings.compassOnly() && !in.linkFresh;
  _model.dpvValid = valid;
  _model.volts = t.centivolts / 100.0f;
  _model.amps = t.deciamps / 10.0f;
  _model.wattHoursUsed = t.deciWattHours / 10.0f;

  float capacity = settings.capacityWh;
  float per100m = settings.doubles() ? settings.whPer100mDoubles : settings.whPer100mSingle;
  float maxWatts = settings.maxWatts;
  if (simulated) {
    if (maxWatts <= 0) maxWatts = SIM_MAX_WATTS;
    if (capacity <= 0) capacity = DpvBatterySim::CAPACITY_WH;
    if (per100m <= 0) per100m = settings.doubles() ? SIM_WH_PER_100M_DOUBLES : SIM_WH_PER_100M_SINGLE;
  }
  float left = capacity - _model.wattHoursUsed;
  _model.wattHoursLeft = left > 0 ? left : 0;
  _model.chargeValid = valid && capacity > 0;
  _model.chargePercent = capacity > 0 ? 100 * _model.wattHoursLeft / capacity : 0;
  _model.rangeValid = _model.chargeValid && per100m > 0;
  _model.rangeMetres = per100m > 0 ? 100 * _model.wattHoursLeft / per100m : 0;

  float watts = _model.volts * _model.amps;
  _model.motorValid = valid && maxWatts > 0;
  _model.motorPercent = maxWatts > 0 && watts > 0 ? 100 * watts / maxWatts : 0;

  const char *previousBanner = _model.banner, *previousMessage = _model.dpvMessage;
  chooseMessages(simulated, settings.compassOnly());
  bool bannerStarted = _model.banner && _model.banner != previousBanner;
  bool messageStarted = _model.dpvAlarm && _model.dpvMessage != previousMessage;
  const bool chargeWasLow = _chargeLow;
  if (_model.chargeValid) _chargeLow = batteryLow(_model.chargePercent);
  _newAlarm = _model.diving && (bannerStarted || messageStarted || (_chargeLow && !chargeWasLow));
}

void DpvApp::chooseMessages(bool dpvSimulated, bool compassOnly) {
  _model.banner = _model.depthValid ? nullptr : "NO DEPTH SENSOR";

  _model.dpvAlarm = false;
  if (compassOnly) {
    _model.dpvMessage = nullptr;
  } else if (_model.signalLost) {  // First, as without it nothing else is known
    _model.dpvMessage = "NO DPV SIGNAL";
    _model.dpvAlarm = true;
  } else if (senderShouldSimulate() && !_model.dpvValid) {
    _model.dpvMessage = "SIM: WAITING FOR SENDER";
  } else if (dpvSimulated && _reallyUnderWater) {  // Other made up data is not marked
    _model.dpvMessage = "SIMULATED DPV DATA";
  } else if (!_model.dpvValid) {
    _model.dpvMessage = "DPV SENDER HAS NO SENSOR";
    _model.dpvAlarm = true;
  } else {
    _model.dpvMessage = nullptr;
  }
}
