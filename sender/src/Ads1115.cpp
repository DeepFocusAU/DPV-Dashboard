#include "Ads1115.h"
#ifdef DPV_ADS1115
#include <Wire.h>

static const uint8_t CONVERSION = 0, CONFIG = 1;  // Registers
static const float MV_PER_COUNT = 0.125f;         // On the 4.096 V range

bool Ads1115::find() {
  for (_address = 0x48; _address <= 0x4B; _address++) {
    Wire.beginTransmission(_address);
    if (Wire.endTransmission() == 0) return true;
  }
  _address = 0;
  return false;
}

bool Ads1115::readRegister(uint8_t number, int16_t &value) {
  if (!found()) return false;
  Wire.beginTransmission(_address);
  Wire.write(number);
  if (Wire.endTransmission() != 0) return false;
  if (Wire.requestFrom(_address, (uint8_t)2) != 2) return false;
  uint8_t high = Wire.read(), low = Wire.read();
  value = (int16_t)(high << 8 | low);
  return true;
}

bool Ads1115::start(uint8_t input) {
  if (!found()) return false;
  Wire.beginTransmission(_address);
  Wire.write(CONFIG);
  Wire.write(0xC3 | (input & 3) << 4);  // One conversion of this input against ground, 4.096 V range
  Wire.write(0xE3);                     // 860 a second, alert pin off
  bool ok = Wire.endTransmission() == 0;
  _startedAt = micros();
  return ok;
}

bool Ads1115::take(float &millivolts) {
  int16_t value;
  if (!readRegister(CONVERSION, value)) return false;
  millivolts = value * MV_PER_COUNT;
  return true;
}

bool Ads1115::average(uint8_t input, float &millivolts) {
  float sum = 0, one = 0;
  for (int i = 0; i < 16; i++) {
    if (!start(input)) return false;
    while (!ready()) delayMicroseconds(100);
    if (!take(one)) return false;
    sum += one;
  }
  millivolts = sum / 16;
  return true;
}
#endif
