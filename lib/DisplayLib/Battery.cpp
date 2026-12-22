/*
  Battery.cpp - Library for representing a lihtium battery
  Created by Damien Siviero, 2 July 2020
*/
#include "Battery.h"

#define BATTERY_READ_COUNT 10

Battery::Battery(uint8_t pin, float div, uint8_t c) {  
    _readPin = pin;
    _dividerMulti = div;
    cellCount = c;
}

uint8_t asigmoidal(uint16_t voltage, uint16_t minVoltage, uint16_t maxVoltage) {
	uint8_t result = 101 - (101 / pow(1 + pow(1.33 * (voltage - minVoltage)/(maxVoltage - minVoltage) ,4.5), 3));
	return result >= 100 ? 100 : result;
}

uint8_t Battery::getStateOfCharge(bool loaded) {

    float v = (loaded) ? voltageLoad : voltageNoLoad;
    int singleMAH = (int)(v / cellCount * 1000);

    return (singleMAH == 0 ) ? 0 : asigmoidal(singleMAH, 3000, 4200);
}

BatteryState Battery::getStateOfChargeIncrement(bool loaded) {

    BatteryState soc;

    switch (getStateOfCharge(loaded)) {
      case 0 ... 10:
        soc = Critical; break;
      case 11 ... 24:
        soc = P00; break;
      case 25 ... 49:
        soc = P25; break;
      case 50 ... 74:
        soc = P50; break;
      case 75 ... 85:
        soc = P75; break;
      case 86 ... 98:
        soc = P99; break;
      case 99 ... 100:
        soc = Charging; break;
    }

    return soc;
}

float Battery::readADC() {
  double reading = analogRead(_readPin); // Reference voltage is 3v3 so maximum reading is 3v3 = 4095 in range 0 to 4095

  
  if(reading < 1 || reading > 4095) {
    reading = 0;
  }
  else {
    reading = (-0.000000000009824 * pow(reading,3) + 0.000000016557283 * pow(reading,2) + 0.000854596860691 * reading + 0.065440348345433);
  } 
  

  return reading;
}

float Battery::getVoltage() {  
  RunningAverage RA(BATTERY_READ_COUNT);
  
  for (int i = 0; i < BATTERY_READ_COUNT; i++)
  {
    RA.addValue(readADC());
  }   

  //float volt = ((3.3 * RA.getAverage()) /  4095) * BATTERY_VDIV_MULTIPLIER;
  float volt = RA.getAverage() * _dividerMulti;
  
  /*
	Serial.print("bat=");
	Serial.print(volt);
	Serial.println("v");
  */ 
  
  return volt;
}

float Battery::read(bool loaded) {    
    
    float v = getVoltage();
    
    if (loaded)  {
        voltageLoad = v;
    } 
    else {
        voltageNoLoad = v;
    }

    // Update the voltage load score, if not getting called as PO2 > SP for extended period
    if (voltageLoad > voltageNoLoad) voltageLoad = voltageNoLoad;

    return v;
}