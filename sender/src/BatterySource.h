/*
  BatterySource.h - Real battery readings from an ACS758 current sensor and two resistors.
  They go to the ESP32's own pins, or with DPV_ADS1115 to an ADS1115 converter module.
  Every value below can be changed with a build flag, such as -DDPV_DIVIDER_TOP=220000
*/
#ifndef BatterySource_h
#define BatterySource_h
#ifdef DPV_BATTERY_SENSOR

#include <Arduino.h>
#include <BatteryMeter.h>
#include "ReadingSource.h"
#include "Ads1115.h"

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
#ifdef DPV_ADS1115
#define DPV_DIVIDER_BOTTOM 5500  // Measured on the Cuda's 12S rig
#else
#define DPV_DIVIDER_BOTTOM 3900
#endif
#endif
// What the amps input shows with no current: half of the sensor's supply
#ifndef DPV_ZERO_MV
#ifdef DPV_ADS1115
#define DPV_ZERO_MV 1250  // Sensor on 5 V, halved by two equal resistors
#define DPV_AMPS_SHARE 0.5f
#else
#define DPV_ZERO_MV 1650  // Sensor on 3.3 V
#endif
#endif
#ifndef DPV_AMPS_SHARE
#define DPV_AMPS_SHARE 1.0f  // How much of the sensor's output reaches the input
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
    void calibrateAmps(float actual);    // Load current measured with an ammeter
    void flipDirection();                // If amps show negative with the motor running
    void clearCalibration();
    void printCalibration();
#ifdef DPV_ADS1115
    void printInputs();                     // What is on each input of the module
    void setInputs(int amps, int volts);    // Which of its inputs, 0 to 3
#endif

  private:
    void calibrationStep();
    void clearSamples();
    void addAmps(float mv);
#ifdef DPV_ADS1115
    Ads1115 _ads;
    int _ampsInput = 0, _voltsInput = 1;
    bool _readingVolts = false, _converting = false;
#endif
    void saveEnergy();
    void save(const char *key, float value);

    BatteryMeter _meter;
    bool _loaded = false, _wasMotorOn = false;
    float _currentSum = 0, _voltsSum = 0;
    uint32_t _currentCount = 0, _voltsCount = 0, _outside = 0;
    uint8_t _calibrationLeft = 0;
    float _calibrationSum = 0;
    float _savedWattHours = 0;
};

#endif
#endif
