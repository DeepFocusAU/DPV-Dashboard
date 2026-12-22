#include "NumHelper.h"

int NumHelper::get10ths(float f)
{
  char str[3];
  dtostrf(float_one_point_round(f), 3, 1, str);
  
  // #48 is ASCII code for zero (0), forcing type cast
  return str[2] - 48;
}

float NumHelper::float_one_point_round(float value)
{
   return ((float)((int)(value * 10))) / 10;
}

// Get min or max val from array
float NumHelper::getVal(float vals[], ValType t) 
{
  float val = vals[0];
  
  for (int i=1; i < sizeof(vals) - 1; i++) {
    switch (t) {
      case Min: if (val > vals[i]) val = vals[i]; break;
      case Max: if (val < vals[i]) val = vals[i]; break;
    }
  }
  
  return val;
}