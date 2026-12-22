/*
  BottomTimer.cpp - Library for representing an BottomTimer reading
  Created by Damien Siviero, 2 July 2019
*/
#include "BottomTimer.h"
#include "Converter.h"

#define FLUIDSENSITY_SALT 997   // kg/m^3 (seawater)
#define FLUIDSENSITY_FRESH 1029 // kg/m^3 (freshwater)

#define DIVE_TRIGGER_DEPTH 0.5 // metres

BottomTimer::BottomTimer() {

  
}

void BottomTimer::init() {
  
  // Initialize pressure sensor
  // Returns true if initialization was successful
  // We can't continue with the rest of the program unless we can initialize the sensor
  while (!_sensor.init()) {
    Serial.println("Depth Sensor Init failed!");
    Serial.println("Are SDA/SCL connected correctly?");
    Serial.println("\n\n\n");
  }

  status = TimerStatus::Stopped;


  _sensor.setModel(MS5837::MS5837_30BA);

  setSaltWater(_isSaltWater);
}


void BottomTimer::setSaltWater(bool isSalt) {

  _isSaltWater = true;

  if (isSalt) {
    _sensor.setFluidDensity(FLUIDSENSITY_SALT); 
  }
  else
  {
    _sensor.setFluidDensity(FLUIDSENSITY_FRESH); 
  }
  
}

void BottomTimer::setMetric(bool isMetric) {

}



void BottomTimer::totalDiveTime() {
  diveTime.update(millis() - _counter);
}

void BottomTimer::timerStart() {
    Serial.println("*** TIMER STARTED ***");
  _counter = 0;
  diveTime.reset();
  status = TimerStatus::Counting;
}

void BottomTimer::timerStop() {
    Serial.println("*** TIMER STOPPED ***");
  totalDiveTime();
  _counter = 0;
  status = TimerStatus::Stopped;

  //TODO: copy dive time to last time
}

/* 
void BottomTimer::timerReset() {
  // TODO: implement restart function..
}
*/

void BottomTimer::read() {

  _sensor.read();
  
  pressure = _sensor.pressure();

  if (_isMetric) {
    depth = _sensor.depth();
    temperature = _sensor.temperature();
  }
  else {    
    depth = Converter::MetreToFeet(_sensor.depth());
    temperature = Converter::CelciusToFahrenheit(_sensor.temperature());
  }

  // never show a negative depth
  if (depth < 0) depth = 0;

  // auto start dive timer if underwater
  if (status != TimerStatus::Counting && depth > DIVE_TRIGGER_DEPTH) {
    timerStart();
  }

  // auto stop dive timer if on surface
  if (status == TimerStatus::Counting && depth < DIVE_TRIGGER_DEPTH) {
    timerStop();
  }

  if (status == TimerStatus::Counting) {
    totalDiveTime();
  }
}

