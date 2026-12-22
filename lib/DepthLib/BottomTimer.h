/*
  BottomTimer.h - Library for representing an oxygen BottomTimer reading
  Created by Damien Siviero, 2 July 2019
*/
#ifndef BottomTimer_h
#define BottomTimer_h

#include <Arduino.h>
#include <Wire.h>
#include "MS5837.h"
#include "DiveTime.h"

/*
#define CALIBRATION_AIR 0.21f     // Calibration FO2 for AIR
#define CALIBRATION_O2 0.98f      // Calibration FO2 for OXYGEN
#define CALIBRATION_AIR_MVMIN 7
#define CALIBRATION_AIR_MVMAX 13
#define CALIBRATION_O2_MVMIN 32.6
#define CALIBRATION_O2_MVMAX 62
*/

enum TimerStatus { 
  Stopped, 
  Counting
};

class BottomTimer  {
  public:
  
	BottomTimer();

  void setSaltWater(bool isSalt);
  void setMetric(bool isMetric);
  
  void read();  
  void init();  

  TimerStatus status = TimerStatus::Stopped;
  
  void timerStart();  
  void timerStop();   
 // void timerReset();    
 // void TimerRestart();  

  float temperature;
  float depth;
  float pressure;

  DiveTime diveTime;
  DiveTime lastTime;
  
  private:
  
  void totalDiveTime();  

  MS5837 _sensor;

  

  unsigned long _counter;

  bool _isSaltWater = true;
  bool _isMetric = true;

};

#endif
