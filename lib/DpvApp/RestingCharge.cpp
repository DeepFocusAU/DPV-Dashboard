#include "RestingCharge.h"
#include <math.h>

struct ChargePoint { float volts, percent; };  // Of one cell

// Analog Devices, "Inaccuracies of Estimating Remaining Cell Capacity with Voltage Measurements
// Alone", 0.1C at 20 C. Most of the charge is between 1.25 and 1.30 V, so this is rough.
static const ChargePoint NIMH[] = {{1.00f, 0}, {1.05f, 2}, {1.10f, 5}, {1.15f, 8}, {1.20f, 13},
                                   {1.25f, 29}, {1.30f, 83}, {1.35f, 94}, {1.40f, 100}};
// Commonly used open circuit values for 4.2 V cells. Not for LiFePO4.
static const ChargePoint LITHIUM[] = {{3.00f, 0}, {3.45f, 5}, {3.68f, 10}, {3.74f, 20}, {3.77f, 30}, {3.79f, 40},
                                      {3.82f, 50}, {3.87f, 60}, {3.92f, 70}, {3.98f, 80}, {4.06f, 90}, {4.20f, 100}};

// EnerSys Genesis pure lead: 12.84 V or more is full and 12 V is 35%. The line through these is
// carried on down to empty.
static const ChargePoint LEAD_ACID[] = {{1.925f, 0}, {2.00f, 35}, {2.14f, 100}};

template <int N> static float lookUp(const ChargePoint (&points)[N], float volts) {
  if (volts <= points[0].volts) return points[0].percent;
  for (int i = 1; i < N; i++) {
    const ChargePoint &a = points[i - 1], &b = points[i];
    if (volts < b.volts) return a.percent + (b.percent - a.percent) * (volts - a.volts) / (b.volts - a.volts);
  }
  return points[N - 1].percent;
}

float RestingCharge::percentAt(float volts, const DpvProfile &profile) {
  if (!profile.cells) return 0;
  float cell = volts / profile.cells;
  switch (profile.battery) {
    case BatteryNimh: return lookUp(NIMH, cell);
    case BatteryLeadAcid: return lookUp(LEAD_ACID, cell);
    default: return lookUp(LITHIUM, cell);
  }
}

void RestingCharge::update(uint32_t now, float volts, float amps, float used, const DpvProfile &profile, uint16_t sender) {
  if (sender != _sender || profile.cells != _cells || profile.battery != _battery) {
    _known = _resting = false;
    _sender = sender;
    _cells = profile.cells;
    _battery = profile.battery;
  }
  if (amps != 0) {
    _resting = false;
  } else if (!_resting) {
    _resting = true;
    _restingSince = now;
  }
  if (used < _usedAtRest) _usedAtRest = used;  // The sender's count was reset

  // The first reading is used at once, to have something to show
  if (_resting && (!_known || now - _restingSince >= REST_MS)) {
    float percent = percentAt(volts, profile);
    if (!_known || fabsf(percent - _percentAtRest) >= 1 || used != _usedAtRest) _percentAtRest = percent;  // Don't flicker
    _usedAtRest = used;
    _known = true;
  }
  _percent = _percentAtRest;
  if (profile.capacityWh) _percent -= 100 * (used - _usedAtRest) / profile.capacityWh;
  _percent = fminf(fmaxf(_percent, 0), 100);
}
