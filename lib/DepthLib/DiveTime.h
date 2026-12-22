/*
  DiveTime.h - Library for representing an oxygen DiveTime reading
  Created by Damien Siviero, 2 July 2019
*/
#ifndef DiveTime_h
#define DiveTime_h

#include <Arduino.h>
#include <Wire.h>
#include "MS5837.h"

/*
#define CALIBRATION_AIR 0.21f     // Calibration FO2 for AIR
#define CALIBRATION_O2 0.98f      // Calibration FO2 for OXYGEN
#define CALIBRATION_AIR_MVMIN 7
#define CALIBRATION_AIR_MVMAX 13
#define CALIBRATION_O2_MVMIN 32.6
#define CALIBRATION_O2_MVMAX 62
*/

class DiveTime  {
  public:
  
	DiveTime();
  
	DiveTime(unsigned long diveMillis);

  int hours;
  int minutes;
  int seconds;
  int absoluteSeconds;
  int absoluteMinutes;
  
  void update(unsigned long diveMillis);   
  void reset();   
  
  private:
   
  

};

#endif
