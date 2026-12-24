/*
  BatterySource.h - Real battery readings from an ACS758 current sensor and two resistors.
  Every value below can be changed with a build flag, such as -DDPV_DIVIDER_TOP=220000
*/
#ifndef BatterySource_h
#define BatterySource_h
#ifdef DPV_BATTERY_SENSOR

#include <Arduino.h>
#include <BatteryMeter.h>
#include "ReadingSource.h"

// GPIO 32 to 35 go to the radio on some boards, and only 32 to 39 work with Wi-Fi or Bluetooth
#ifndef DPV_AMPS_PIN
#define DPV_AMPS_PIN 36
#endif
#ifndef DPV_VOLTS_PIN
#define DPV_VOLTS_PIN 39
#endif
#ifndef DPV_DIVIDER_TOP
#define DPV_DIVIDER_TOP 100000
#endif
#ifndef DPV_DIVIDER_BOTTOM
#define DPV_DIVIDER_BOTTOM 3900
#endif
#ifndef DPV_MAX_VOLTS
#define DPV_MAX_VOLTS 60
#endif

class BatterySource : public ReadingSource {
  public:
    BatterySource();
    void start() override;
    void resetEnergy() override;
    void sample() override;
    void read(DpvTelemetry &reading, uint32_t elapsedMs) override;

    void startZeroCalibration();         // Averages the next 10 readings. No current may flow.
    void calibrateVolts(float actual);   // Pack volts measured with a multimeter
    void flipDirection();                // If amps show negative with the motor running
    void clearCalibration();
    void printCalibration();

  private:
    void calibrationStep();
    void saveEnergy();
    void save(const char *key, float value);

    BatteryMeter _meter;
    bool _loaded = false, _wasMotorOn = false;
    uint32_t _currentSum = 0, _voltsSum = 0, _samples = 0, _outside = 0;
    uint8_t _calibrationLeft = 0;
    float _calibrationSum = 0;
    float _savedWattHours = 0;
};

#endif
#endif
