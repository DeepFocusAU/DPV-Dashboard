/*
  Battery.h - Library for representing a lihtium battery
  Created by Damien Siviero, 2 July 2020
*/
#ifndef Battery_h
#define Battery_h

#include <Arduino.h>
#include <RunningAverage.h>

enum BatteryState {
    Charging = 100,
    P99 = 99,
    P75 = 75,
    P50 = 50,
    P25 = 25,
    P11 = 11,
    P00 = 0,
    Critical = -1
};

enum LoadState {
  Load,
  NoLoad
};

class Battery 
{
  public:
    Battery(uint8_t pin, float div, uint8_t c);
    uint8_t getStateOfCharge(bool loaded);
    uint8_t cellCount = 1;
    float voltageLoad;
    float voltageNoLoad;
    float read(bool loaded);
    BatteryState getStateOfChargeIncrement(bool loaded);
  private:
    float getVoltage();  
    float readADC();
    uint8_t _readPin;
    float _dividerMulti;
};

#endif
