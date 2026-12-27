/*
  DpvApp.h - Turns sensor and radio data, real or simulated, into what the
  screen shows. No Arduino dependency, so it can be tested on a PC.
*/
#ifndef DpvApp_h
#define DpvApp_h

#include <DpvSim.h>
#include "DpvSettings.h"
#include "RestingCharge.h"

enum CompassState : uint8_t { CompassNoSensor, CompassNotCalibrated, CompassCalibrating, CompassFailed, CompassReady };

// Everything the pages need. Values are only meaningful when their flag is set.
struct DpvModel {
  bool depthValid = false;
  float depth = 0;
  bool diving = false;  // Stays set if the depth sensor is lost during a dive
  float pressure = 0;   // Millibar, valid with depth. Shown in place of it when not diving.
  float waterTemperature = 0;  // From the depth sensor, so valid with it
  uint32_t diveSeconds = 0;     // Bottom time
  bool surfaced = false;        // After a dive, with the time since
  uint32_t surfaceSeconds = 0;

  bool signalLost = false;  // Nothing heard from the DPV
  int signalBars = -1;      // 0 to 4, or -1 when there is no DPV to hear
  bool dpvValid = false;
  float volts = 0;
  float amps = 0;
  float wattHoursUsed = 0;
  bool chargeValid = false;  // Battery cells or capacity is known
  float chargePercent = 0;
  bool leftValid = false;    // Battery capacity is known
  float wattHoursLeft = 0;
  bool rangeValid = false;   // Consumption is known too
  float rangeMetres = 0;     // At cruise
  bool maxRangeValid = false;  // Cruise and max power are known too
  float maxRangeMetres = 0;  // At full power
  bool motorValid = false;   // Motor power is known
  float motorPercent = 0;    // Of the maximum, so it can pass 100

  bool attitudeValid = false;  // Roll and pitch
  float roll = 0;
  float pitch = 0;
  bool headingValid = false;   // Also needs the compass calibrated
  float heading = 0;
  CompassState compass = CompassNoSensor;
  int calibrationSeconds = 0;
  bool attitudeZeroed = false;
  bool attitudeForward = false;  // The zero also knows where forward is, so Sensor Y arrow isn't used
  bool zeroing = false;     // Being measured, held level
  bool zeroLift = false;    // and then waiting for the nose to be lifted
  bool zeroFailed = false;  // It was moved, or there is no sensor

  int handsetPercent = -1;
  bool pairing = false;
  bool pairingFailed = false;  // The last try heard no sender
  bool resettingCharge = false;    // Waiting for the sender to do it
  bool chargeResetFailed = false;  // The last try had no answer
  bool wifiAllowed = false;       // This handset has it, and is not under water
  bool senderWifi = false;        // On, as the sender last reported
  bool senderWifiAsking = false;  // Waiting for the sender to change it
  bool senderWifiFailed = false;  // The last try had no answer
  bool simulatorAllowed = true;
  SimulatorMode simulator = SimulatorOff;

  // Only for range tests with the LoRa radio. Always real, even in the simulator.
  bool radioTest = false;     // Show the page
  bool radioWorking = false;  // The radio in the handset answers
  bool radioHeard = false;    // Since it started looking for this DPV
  int radioStrength = -1;     // Percent, for the bar. -1 without a signal.
  int radioRssi = 0;          // dBm
  float radioSnr = 0;
  bool radioLong = false;     // Long range is in use
  bool radioRefused = false;  // The sender did not change to the range that was set
  int radioWindowSeconds = 20;  // For the percentage
  int radioPercent = -1;      // Readings that arrived lately, -1 when not known yet
  uint32_t radioSilentSeconds = 0;

  const char *banner = nullptr;      // Alarm across the top
  bool bannerGuides = false;         // It says what to do, and isn't an alarm
  const char *dpvMessage = nullptr;  // About the DPV, in place of its charge at the bottom
  bool dpvAlarm = false;             // The message is an alarm, not a warning
};

struct DpvInputs {
  uint32_t now = 0;
  bool depthValid = false;
  float depth = 0;
  float pressure = 0;  // Millibar
  float waterTemperature = 0;
  bool linkFresh = false;
  float signalLevel = 0;  // Of the latest reading. 0 is the weakest that can be heard, and each 1 is another bar.
  uint32_t dpvLostMs = 5000;  // How long to wait for a first reading before saying there is no signal
  bool severalDpvs = false;  // Heard while not paired, so it is not known whose telemetry this is
  DpvTelemetry telemetry = {};
  bool attitudeValid = false;
  uint32_t movements = 0;  // Changes whenever the handset moves
  float roll = 0;
  float pitch = 0;
  bool headingValid = false;
  float heading = 0;
  int handsetPercent = -1;  // -1 when running from USB
};

// The same for the DPV and the handset. Goes by the whole percent shown, so 10 is low.
inline bool batteryLow(float percent) { return (int)percent <= 10; }

// Dive times as Shearwater computers count them. A dive starts at 0.9 m, their 1100 mbar at
// sea level, but measured from the surface so that it is the same at altitude. Shallower than
// 0.5 m bottom time stops and a surface interval counts instead. Diving again within the End
// Dive Delay carries on the same bottom time, and after that it starts again from zero.
// The gap between the two depths keeps waves from switching it back and forth.
class DiveTimer {
  public:
    static constexpr float START_METRES = 0.9f, SURFACED_METRES = 0.5f;

    void reset() { *this = DiveTimer(); }
    // known: the depth sensor answers. Without it, nothing is taken to have changed.
    void update(bool known, float depth, uint32_t now, uint32_t endDiveSeconds);
    uint32_t seconds() const { return _bottomMs / 1000; }
    bool submerged() const { return _submerged; }
    bool surfaced() const { return _dived && !_submerged; }  // After a dive
    uint32_t surfaceSeconds() const { return _surfaceMs / 1000; }

  private:
    bool _submerged = false;
    bool _dived = false;
    uint32_t _bottomMs = 0;
    uint32_t _surfaceMs = 0;
    uint32_t _lastAt = 0;
};

// The strength of the DPV's signal, as on a phone. 1 is close to being lost.
class SignalBars {
  public:
    static const int MOST = 4;
    int update(bool heard, float level);

  private:
    int _bars = 0;
};

// Decides when to go into deep sleep. Uses the real sensors only, so it works the
// same with the simulator on.
class DpvAutoSleep {
  public:
    void pressed(uint32_t now) { _activeAt = now; }
    // True once the handset has been still for this long. Never while the motion
    // sensor is missing, during a dive or for 10 minutes after it, or if the
    // depth sensor was working and stopped, as that may be during a dive.
    bool due(const DpvInputs &in, uint8_t minutes);

  private:
    uint32_t _activeAt = 0;
    uint32_t _movements = 0;
    bool _depthSeen = false;
    bool _dived = false;
    uint32_t _divedAt = 0;
};

class DpvApp {
  public:
    // Refused, returning false, while the real depth sensor is under water
    bool setSimulator(SimulatorMode mode);
    SimulatorMode simulator() const { return _mode; }
    // For a simulator that was on before a restart, in a handset that has a depth
    // sensor: a sensor that then doesn't answer is a fault, not a reason to make depth up
    void expectDepthSensor() { _depthAnswered = _realDepthSeen = true; }
    bool senderShouldSimulate() const { return !_compassOnly && (_mode == SimulatorSender || _mode == SimulatorBoth); }

    void update(const DpvInputs &real, const DpvSettings &settings);
    void resetSimulatedCharge() { _battery.reset(); }  // For SimulatorFull, which has no sender to ask
    const DpvModel &model() const { return _model; }
    DpvModel &model() { return _model; }

    // True for one update when an alarm starts during a dive
    bool newAlarm() const { return _newAlarm; }

  private:
    bool simulatesDepth() const { return _mode == SimulatorHandset || _mode == SimulatorBoth; }
    void simulateEverything(DpvInputs &in, uint32_t elapsed, const DpvSettings &settings);
    void chooseMessages(bool dpvSimulated, bool compassOnly, bool severalDpvs, bool noVoltage);
    bool lookingForDepth(const DpvInputs &real);
    bool lookingForDpv(const DpvInputs &in, const DpvSettings &settings);

    SimulatorMode _mode = SimulatorOff;
    bool _reallyUnderWater = false;
    bool _depthAnswered = false;  // Since the simulator was started, or expected to
    uint32_t _lastAt = 0;
    bool _newAlarm = false;
    bool _chargeLow = false;  // When last known, so a lost signal doesn't repeat the alarm
    DiveTimer _timer;
    SignalBars _signal;
    DpvDiveSim _dive;
    DpvBatterySim _battery;
    uint32_t _fullMs = 0;           // Time in SimulatorFull
    bool _realDepthSeen = false;    // During it, or expected to be
    bool _compassOnly = false;
    bool _started = false;
    uint32_t _startedAt = 0;
    bool _depthEverSeen = false;
    bool _dpvHeard = false;         // Since it started looking for this one
    uint32_t _lookingSince = 0;
    uint16_t _lookingFor = 0;
    RestingCharge _resting;
    DpvModel _model;
};

#endif
