/*
  Converter.h - Library for helping number 
  Created by Damien Siviero, 10 July 2019
*/
#ifndef Converter_h
#define Converter_h

#include <Arduino.h>

class Converter
{
  public:
    static float CelciusToFahrenheit(float value);
    static float MetreToFeet(float value);
};

#endif
