/*
  ReadingSource.h - Where the sender's battery readings come from.
  The real sensor is in BatterySource.h, used by builds with DPV_BATTERY_SENSOR.
*/
#ifndef ReadingSource_h
#define ReadingSource_h

#include <DpvSim.h>

class ReadingSource {
  public:
    virtual ~ReadingSource() {}
    virtual void start() {}
    // Battery has been charged. A real source must also keep its count through a restart.
    virtual void resetEnergy() {}
    // Called often between readings, for a source that averages
    virtual void sample() {}
    // Fills the measurements and flags. elapsedMs is the time since the last call.
    virtual void read(DpvTelemetry &reading, uint32_t elapsedMs) = 0;
};

class NoSensorSource : public ReadingSource {
  public:
    void read(DpvTelemetry &reading, uint32_t) override {
      reading.centivolts = 0;
      reading.deciamps = 0;
      reading.deciWattHours = 0;
      reading.temperatureC = 0;
      reading.flags = DPV_FLAG_NO_SENSOR;
    }
};

class SimulatedSource : public ReadingSource {
  public:
    void start() override { _sim.reset(); }
    void resetEnergy() override { _sim.reset(); }
    void read(DpvTelemetry &reading, uint32_t elapsedMs) override {
      _sim.step(elapsedMs);
      _sim.fill(reading);
    }

  private:
    DpvBatterySim _sim;
};

#endif
