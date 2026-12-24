/*
  Ina228Source.h - Real battery readings from an INA228 module and a shunt.
  Every value below can be changed with a build flag, such as -DDPV_SHUNT_MICROOHMS=1000
*/
#ifndef Ina228Source_h
#define Ina228Source_h
#ifdef DPV_BATTERY_SENSOR

#include <Arduino.h>
#include <Wire.h>
#include <BatteryMeter.h>
#include "ReadingSource.h"

// Kept off the OLED's pins, so that turning the OLED off can't disturb readings
#ifndef DPV_INA_SDA
#if CONFIG_IDF_TARGET_ESP32S3
#define DPV_INA_SDA 41  // Heltec V3
#define DPV_INA_SCL 42
#else
#define DPV_INA_SDA 23  // Heltec V2 style
#define DPV_INA_SCL 22
#endif
#endif
#ifndef DPV_INA_ADDRESS
#define DPV_INA_ADDRESS 0x40
#endif
#ifndef DPV_SHUNT_MICROOHMS
#define DPV_SHUNT_MICROOHMS 750  // 100 A, 75 mV
#endif
#ifndef DPV_SENSE_MILLIOHMS
#define DPV_SENSE_MILLIOHMS 10500  // R1 plus fuse F1
#endif
#ifndef DPV_MAX_VOLTS
#define DPV_MAX_VOLTS 60
#endif
#ifndef DPV_MAX_AMPS
#define DPV_MAX_AMPS 80
#endif

class Ina228Source : public ReadingSource {
  public:
    explicit Ina228Source(TwoWire &wire = Wire1);
    void start() override;
    void resetEnergy() override;
    void read(DpvTelemetry &reading, uint32_t elapsedMs) override;

    // Averages the next 10 readings as zero amps. The motor must be disconnected.
    void startZeroCalibration();
    void restoreDefaultZero();
    bool connected() const { return _connected; }

  private:
    bool connect();
    bool readRegister(uint8_t reg, uint8_t bytes, uint32_t &value);
    bool writeRegister(uint8_t reg, uint16_t value);
    void calibrationStep();
    void saveEnergy();
    void saveZero(float ampsPerVolt);

    TwoWire &_wire;
    BatteryMeter _meter;
    bool _started = false, _connected = false, _wasMotorOn = false;
    uint8_t _calibrationLeft = 0;
    float _calibrationAmps = 0, _calibrationVolts = 0;
    float _savedWattHours = 0;
    uint32_t _connectedAt = 0;
};

#endif
#endif
