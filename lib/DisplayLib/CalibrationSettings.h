/*
  CalibrationSettings.h - Library for enums and structs used for cal setting. 
  Kept as primative types for ease of state persistance in ERPROM
  Created by Damien Siviero, 2 July 2019
*/
#ifndef CalibrationSettings_h
#define CalibrationSettings_h

#include <Arduino.h>

enum DisplayBrightness { 
  LAuto = 0,
  L25 = 1,
  L50 = 2, 
  L75 = 3, 
  L100 = 4,
  LNone = 5
};

enum ErrorState { 
  None = 0,
  LifeSupport = 1, 
  BatteryLow = 2,
  System = 3,
  CellRead = 4,
  Calibration = 5,
  WatchDog = 6,
  VotedZero = 0
};

struct CcrSettings {
  unsigned long displayTimeout;
  bool flipScreen;
  DisplayBrightness displayBrighness;
};

#endif
