#include "Converter.h"

float Converter::CelciusToFahrenheit(float val)
{
   return (val * 9 / 5) + 32;

   //(1°C × 9/5) + 32 = 33.8°F
}

float Converter::MetreToFeet(float val)
{
   return val / 3.28084;
}