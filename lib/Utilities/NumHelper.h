/*
  NumHelper.h - Library for helping number 
  Created by Damien Siviero, 10 July 2019
*/
#ifndef NumHelper_h
#define NumHelper_h

#include <Arduino.h>

enum ValType 
{ 
    Min, 
    Max 
};

class NumHelper
{
  public:
    static float float_one_point_round(float value);
    static float getVal(float vals[], ValType t);
    static int get10ths(float f);
};

#endif
