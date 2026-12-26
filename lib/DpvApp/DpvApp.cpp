#include "DpvApp.h"
#include "DpvDefaults.h"
#include <math.h>

// The simulator and Wi-Fi stop here, before a dive starts
static const float UNDER_WATER_METRES = 0.5f;

// No deep sleep at this depth, or for this long after it. As long as the longest End Dive
// Delay, as sleeping loses the times.
static const float AWAKE_METRES = 0.3f;
static const uint32_t AWAKE_AFTER_MS = 10 * 60 * 1000;

static const float SIM_SURFACE_MBAR = 1013;
static const float SIM_MBAR_PER_METRE = 101;

// SimulatorFull runs the batteries down in about 10 minutes, so that a whole charge
// can be watched, and stops by itself in case it is forgotten
static const float FULL_BATTERY_SPEED = 10;
static const uint32_t FULL_HANDSET_BATTERY_MS = 10 * 60 * 1000;
static const uint32_t FULL_SIGNAL_STEP_MS = 15 * 1000;  // Shows each number of bars in turn
static const uint32_t FULL_LIMIT_MS = 30 * 60 * 1000;

// A sender is normally heard within a second or two, so before that nothing is wrong
// The depth sensor needs about 0.3 s to start
static const uint32_t FIND_DEPTH_MS = 1500;

// Used by the simulator only, when the real values have not been set
static const float SIM_MAX_WATTS = 800;
static const float SIM_WH_PER_100M_SINGLE = 20;
static const float SIM_WH_PER_100M_DOUBLES = 30;

void DiveTimer::update(bool known, float depth, uint32_t now, uint32_t endDiveSeconds) {
  const uint32_t elapsed = now - _lastAt;
  _lastAt = now;
  if (_submerged) _bottomMs += elapsed;
  else if (_surfaceMs < 0x80000000) _surfaceMs += elapsed;  // Stops after 24 days, rather than starting again
  if (!known) return;

  if (_submerged && depth < SURFACED_METRES) {
    _submerged = false;
    _surfaceMs = 0;
  } else if (!_submerged && depth > START_METRES) {
    if (_surfaceMs > endDiveSeconds * 1000) _bottomMs = 0;
    _submerged = _dived = true;
  }
}

int SignalBars::update(bool heard, float level) {
  static const float SLACK = 0.2f;  // Either way, or it would flicker between two
  if (!heard) return _bars = 0;
  if (!_bars) _bars = 1 + (int)fmaxf(0, fminf(level, MOST - 1));
  while (_bars < MOST && level >= _bars + SLACK) _bars++;
  while (_bars > 1 && level < _bars - 1 - SLACK) _bars--;
  return _bars;
}

bool DpvAutoSleep::due(const DpvInputs &in, uint8_t minutes) {
  if (in.depthValid) _depthSeen = true;
  if (in.depthValid && in.depth > AWAKE_METRES) {
    _dived = true;
    _divedAt = in.now;
  }
  if (_dived && in.now - _divedAt > AWAKE_AFTER_MS) _dived = false;

  bool cannotTell = !in.attitudeValid || (_depthSeen && !in.depthValid);
  if (cannotTell || in.movements != _movements) _activeAt = in.now;
  _movements = in.movements;
  return minutes && !_dived && in.now - _activeAt >= minutes * 60000UL;
}

bool DpvApp::setSimulator(SimulatorMode mode) {
  if (mode != SimulatorOff && _reallyUnderWater) return false;
  // Choosing the same one again only matters if the depth sensor has been lost since
  if (mode == _mode && !(simulatesDepth() && _depthAnswered)) return true;
  _mode = mode;
  _timer.reset();
  _depthAnswered = false;
  _dive.reset();
  _battery.reset();
  _fullMs = 0;
  _realDepthSeen = false;
  return true;
}

// Replaces every reading. The DPV is scaled to its settings, to use their whole range.
void DpvApp::simulateEverything(DpvInputs &in, uint32_t elapsed, const DpvSettings &settings) {
  _fullMs += elapsed;
  _dive.step(elapsed);
  in.depthValid = in.attitudeValid = in.headingValid = in.linkFresh = true;
  in.severalDpvs = false;
  in.signalLevel = 3.5f - _fullMs / FULL_SIGNAL_STEP_MS % SignalBars::MOST;
  in.depth = _dive.depth;
  in.pressure = SIM_SURFACE_MBAR + _dive.depth * SIM_MBAR_PER_METRE;
  in.waterTemperature = _dive.temperatureC;
  in.heading = _dive.heading;
  in.roll = _dive.roll;
  in.pitch = _dive.pitch;
  in.handsetPercent = 100 - (int)(_fullMs % FULL_HANDSET_BATTERY_MS * 100 / FULL_HANDSET_BATTERY_MS);

  if (_battery.wattHours >= DpvBatterySim::CAPACITY_WH) _battery.reset();
  float before = _battery.wattHours;
  _battery.step(elapsed);
  _battery.wattHours = fminf(before + (_battery.wattHours - before) * FULL_BATTERY_SPEED, DpvBatterySim::CAPACITY_WH);
  float volts = settings.cells ? settings.fullVolts() / (12 * 4.2f) : 1;  // The simulated battery has 12 lithium cells
  float maxWatts = settings.wattsAtMax(settings.doubles());
  float watts = maxWatts ? maxWatts / SIM_MAX_WATTS : 1;
  float capacity = settings.capacityWh ? settings.capacityWh / DpvBatterySim::CAPACITY_WH : 1;
  in.telemetry = DpvTelemetry();
  in.telemetry.flags = DPV_FLAG_SIMULATED;
  in.telemetry.centivolts = (uint16_t)(_battery.volts * volts * 100 + 0.5f);
  in.telemetry.deciamps = (int16_t)(_battery.amps * watts / volts * 10 + 0.5f);
  in.telemetry.deciWattHours = (uint16_t)(_battery.wattHours * capacity * 10 + 0.5f);
}

void DpvApp::update(const DpvInputs &real, const DpvSettings &settings) {
  uint32_t elapsed = real.now - _lastAt;
  _lastAt = real.now;

  // Never show made up data on a real dive
  _reallyUnderWater = real.depthValid ? real.depth > UNDER_WATER_METRES
                                      : _mode == SimulatorOff && _timer.submerged();  // Sensor lost in a dive
  if (_reallyUnderWater && _mode != SimulatorOff) setSimulator(SimulatorOff);
  _compassOnly = settings.compassOnly();
  if (_mode == SimulatorFull) {
    // Without the real depth, it could no longer tell when a real dive starts
    if (real.depthValid) _realDepthSeen = true;
    bool depthLost = _realDepthSeen && !real.depthValid && !lookingForDepth(real);
    if (depthLost || _fullMs >= FULL_LIMIT_MS) setSimulator(SimulatorOff);
  }
  DpvInputs in = real;
  if (_mode == SimulatorFull) simulateEverything(in, elapsed, settings);
  _model.simulator = _mode;
  if (_compassOnly) {  // No sender to simulate with. The choice is kept for the other modes.
    if (_mode == SimulatorSender) _model.simulator = SimulatorOff;
    if (_mode == SimulatorBoth) _model.simulator = SimulatorHandset;
  }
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
    _model.pressure = SIM_SURFACE_MBAR + _dive.depth * SIM_MBAR_PER_METRE;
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
  _model.handsetPercent = in.handsetPercent;
  _timer.update(_model.depthValid, _model.depth, in.now, END_DIVE_SECONDS[settings.endDiveAfter]);  // Sensor lost in a dive: assume still diving
  _model.diveSeconds = _timer.seconds();
  _model.diving = _timer.submerged();
  _model.surfaced = _timer.surfaced();
  _model.surfaceSeconds = _timer.surfaceSeconds();

  const DpvTelemetry &t = in.telemetry;
  bool valid = !settings.compassOnly() && in.linkFresh && !in.severalDpvs && !(t.flags & DPV_FLAG_NO_SENSOR);
  bool simulated = valid && (t.flags & DPV_FLAG_SIMULATED);
  // While waiting for the sender to start simulating, don't mix in real data
  if (senderShouldSimulate() && !simulated) valid = false;

  const bool noVoltage = valid && dpvNoVoltage(t);  // The volts still show, but say nothing about the charge

  _model.signalLost = !settings.compassOnly() && !in.linkFresh;
  int bars = _signal.update(in.linkFresh, in.signalLevel);
  _model.signalBars = settings.compassOnly() ? -1 : bars;
  _model.dpvValid = valid;
  _model.volts = t.centivolts / 100.0f;
  _model.amps = t.deciamps / 10.0f;
  _model.wattHoursUsed = t.deciWattHours / 10.0f;

  float capacity = settings.capacityWh;
  float per100m = settings.use[settings.doubles()] / 10.0f;
  float maxWatts = settings.wattsAtMax(settings.doubles());
  if (simulated) {
    if (maxWatts <= 0) maxWatts = SIM_MAX_WATTS;
    if (capacity <= 0) capacity = DpvBatterySim::CAPACITY_WH;
    if (per100m <= 0) per100m = settings.doubles() ? SIM_WH_PER_100M_DOUBLES : SIM_WH_PER_100M_SINGLE;
  }
  if (maxWatts <= 0) maxWatts = FULL_POWER_AMPS * _model.volts;  // Works for any battery type
  if (valid && !noVoltage && !simulated && settings.cells) {
    // From the resting volts, which also works for a pack that was not full at the start
    _resting.update(in.now, _model.volts, _model.amps, _model.wattHoursUsed, settings, settings.pairedSender);
    _model.chargeValid = _resting.known();
    _model.chargePercent = _resting.percent();
    _model.wattHoursLeft = capacity * _model.chargePercent / 100;
  } else {
    _resting.lost();
    float left = capacity - _model.wattHoursUsed;
    _model.wattHoursLeft = left > 0 ? left : 0;
    _model.chargeValid = valid && !noVoltage && capacity > 0;
    _model.chargePercent = capacity > 0 ? 100 * _model.wattHoursLeft / capacity : 0;
  }
  _model.leftValid = _model.chargeValid && capacity > 0;
  _model.rangeValid = _model.leftValid && per100m > 0;
  _model.rangeMetres = per100m > 0 ? 100 * _model.wattHoursLeft / per100m : 0;
  float per100mAtMax = dpvUseAtMax(settings, settings.doubles());
  _model.maxRangeValid = _model.leftValid && per100mAtMax > 0;
  _model.maxRangeMetres = per100mAtMax > 0 ? 100 * _model.wattHoursLeft / per100mAtMax : 0;

  float watts = _model.volts * _model.amps;
  _model.motorValid = valid && !noVoltage && maxWatts > 0;
  _model.motorPercent = maxWatts > 0 && watts > 0 ? 100 * watts / maxWatts : 0;

  const char *previousBanner = _model.banner, *previousMessage = _model.dpvMessage;
  chooseMessages(simulated, settings.compassOnly(), in.severalDpvs, noVoltage);
  if (lookingForDepth(real)) _model.banner = nullptr;
  if (lookingForDpv(in, settings)) {
    _model.dpvMessage = nullptr;
    _model.dpvAlarm = false;
  }
  bool bannerStarted = _model.banner && _model.banner != previousBanner;
  bool messageStarted = _model.dpvAlarm && _model.dpvMessage != previousMessage;
  const bool chargeWasLow = _chargeLow;
  if (_model.chargeValid) _chargeLow = batteryLow(_model.chargePercent);
  _newAlarm = _model.diving && (bannerStarted || messageStarted || (_chargeLow && !chargeWasLow));
}

// True just after starting, until the depth sensor answers
bool DpvApp::lookingForDepth(const DpvInputs &real) {
  if (!_started) _startedAt = real.now;
  if (real.depthValid) _depthEverSeen = true;
  return !_depthEverSeen && real.now - _startedAt < FIND_DEPTH_MS;
}

// True for a few seconds after starting, pairing or leaving Compass mode, until
// this DPV is heard
bool DpvApp::lookingForDpv(const DpvInputs &in, const DpvSettings &settings) {
  if (!_started || settings.compassOnly() || settings.pairedSender != _lookingFor) {
    _started = true;
    _dpvHeard = false;
    _lookingSince = in.now;
    _lookingFor = settings.pairedSender;
  }
  if (in.linkFresh) _dpvHeard = true;
  return !_dpvHeard && in.now - _lookingSince < in.dpvLostMs;
}

void DpvApp::chooseMessages(bool dpvSimulated, bool compassOnly, bool severalDpvs, bool noVoltage) {
  _model.banner = _model.depthValid ? nullptr : "NO DEPTH SENSOR";
  _model.bannerGuides = false;

  _model.dpvAlarm = false;
  if (compassOnly) {
    _model.dpvMessage = nullptr;
  } else if (_model.signalLost) {  // First, as without it nothing else is known
    _model.dpvMessage = "NO DPV SIGNAL";
    _model.dpvAlarm = true;
  } else if (severalDpvs) {
    _model.dpvMessage = "2 DPVs HEARD: PAIR ONE";
  } else if (senderShouldSimulate() && !_model.dpvValid) {
    _model.dpvMessage = "SIM: WAITING FOR SENDER";
  } else if (dpvSimulated && _reallyUnderWater) {  // Other made up data is not marked
    _model.dpvMessage = "SIMULATED DPV DATA";
  } else if (!_model.dpvValid) {
    _model.dpvMessage = "DPV SENDER HAS NO SENSOR";
    _model.dpvAlarm = true;
  } else if (noVoltage) {
    _model.dpvMessage = "NO VOLTAGE DETECTED";
    _model.dpvAlarm = true;
  } else {
    _model.dpvMessage = nullptr;
  }
}
