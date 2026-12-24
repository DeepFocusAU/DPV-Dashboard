/*
  DpvSim.h - Made up DPV and dive data for testing without hardware.
  Nothing in here talks to a sensor or a radio.
*/
#ifndef DpvSim_h
#define DpvSim_h

#include <DpvTelemetry.h>

// Rises from 0 to 1 and back to 0 over one period
DPV_FN float dpvTriangle(uint32_t t, uint32_t period) {
  uint32_t p = t % period;
  uint32_t half = period / 2;
  return p < half ? (float)p / half : (float)(period - p) / (period - half);
}

// 12S pack: 60 s on the trigger, 20 s off, until the pack is empty. Two minutes later it starts again full.
class DpvBatterySim {
  public:
    static constexpr float CAPACITY_WH = 1000.0f;
    static constexpr uint32_t EMPTY_MS = 120000;

    DPV_FN void reset() { *this = DpvBatterySim(); }

    DPV_FN void step(uint32_t elapsedMs) {
      if (_emptyMs >= EMPTY_MS) reset();
      _ms += elapsedMs;
      uint32_t seconds = _ms / 1000;
      bool empty = wattHours >= CAPACITY_WH;
      if (empty) _emptyMs += elapsedMs;
      motorOn = !empty && (seconds % 80) < 60;
      amps = motorOn ? 10.0f + 4.0f * dpvTriangle(seconds, 20) : (empty ? 0.0f : 0.1f);
      volts = 50.4f - 8.4f * (wattHours / CAPACITY_WH) - 0.05f * amps;
      wattHours += volts * amps * elapsedMs / 3600000.0f;
      if (wattHours > CAPACITY_WH) wattHours = CAPACITY_WH;
      temperatureC = 20.0f + (seconds < 1800 ? seconds / 120.0f : 15.0f);
    }

    // Fills the measurements and leaves the sender id and sequence alone
    DPV_FN void fill(DpvTelemetry &t) const {
      t.centivolts = (uint16_t)(volts * 100 + 0.5f);
      t.deciamps = (int16_t)(amps * 10 + 0.5f);
      t.deciWattHours = (uint16_t)(wattHours * 10 + 0.5f);
      t.temperatureC = (int8_t)temperatureC;
      t.flags = dpvWithGear((uint8_t)(DPV_FLAG_SIMULATED | (motorOn ? DPV_FLAG_MOTOR_ON : 0)), gear());
    }

    // Starts in 4 like the DPV, then a different one for each time on the trigger
    DPV_FN int gear() const { return motorOn ? (_ms / 80000 + 3) % 5 + 1 : 0; }

    float volts = 50.4f;
    float amps = 0;
    float wattHours = 0;
    float temperatureC = 20;
    bool motorOn = false;

  private:
    uint32_t _ms = 0;
    uint32_t _emptyMs = 0;
};

// Repeating 6 minute dive: 10 s surface, descent to 18 m, bottom, ascent, 20 s surface
class DpvDiveSim {
  public:
    static constexpr float BOTTOM_METRES = 18.0f;

    DPV_FN void reset() { *this = DpvDiveSim(); }

    DPV_FN void step(uint32_t elapsedMs) {
      _ms += elapsedMs;
      float t = (float)(_ms % 360000) / 1000.0f;
      if (t < 10) depth = 0;
      else if (t < 70) depth = BOTTOM_METRES * (t - 10) / 60;
      else if (t < 220) depth = BOTTOM_METRES + 1.5f * dpvTriangle((uint32_t)((t - 70) * 1000), 30000);
      else if (t < 340) depth = BOTTOM_METRES * (340 - t) / 120;
      else depth = 0;
      temperatureC = 24.0f - depth * 0.35f;
      heading = (float)((_ms / 100) % 3600) / 10.0f;
      roll = 40.0f * dpvTriangle(_ms, 14000) - 20.0f;
      pitch = 24.0f * dpvTriangle(_ms, 22000) - 12.0f;
    }

    float depth = 0;
    float temperatureC = 24;
    float heading = 0;
    float roll = 0;   // Positive: right side down
    float pitch = 0;  // Positive: nose up

  private:
    uint32_t _ms = 0;
};

#endif
