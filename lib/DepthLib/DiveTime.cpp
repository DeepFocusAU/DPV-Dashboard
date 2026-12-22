/*
  DiveTime.cpp - Library for representing an DiveTime reading
  Created by Damien Siviero, 2 July 2019
*/
#include "DiveTime.h"

DiveTime::DiveTime() {


}

DiveTime::DiveTime(unsigned long diveMillis) {

    update(diveMillis);  
}

void DiveTime::update(unsigned long diveMillis) {
  
    absoluteSeconds = diveMillis / 1000;

    uint32_t t = absoluteSeconds;

    absoluteMinutes = absoluteSeconds / 60;

    seconds = t % 60;

    t = (t - seconds) / 60;
    minutes = t % 60;

    t = (t - minutes) / 60;
    hours = t;
}


void DiveTime::reset() {

  hours = 0;
  minutes = 0;
  seconds = 0;
  absoluteSeconds = 0;
  absoluteMinutes = 0;
}

