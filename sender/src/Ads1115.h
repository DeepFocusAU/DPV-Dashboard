/*
  Ads1115.h - Reads the four inputs of an ADS1115 converter module on the screen's I2C wires.
*/
#ifndef Ads1115_h
#define Ads1115_h
#ifdef DPV_ADS1115

#include <Arduino.h>

class Ads1115 {
  public:
    // Looks for it at each address it can have. The screen must have been started first.
    bool find();
    bool found() const { return _address != 0; }
    uint8_t address() const { return _address; }

    // A conversion takes 1.2 ms. start() begins one, and take() collects it once ready() is true.
    bool start(uint8_t input);
    bool ready() const { return micros() - _startedAt >= 1500; }
    bool take(float &millivolts);
    // Waits for several conversions of one input and averages them
    bool average(uint8_t input, float &millivolts);

  private:
    bool readRegister(uint8_t number, int16_t &value);

    uint8_t _address = 0;
    uint32_t _startedAt = 0;
};

#endif
#endif
