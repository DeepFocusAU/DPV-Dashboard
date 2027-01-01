// A pretend ADS1115 at 0x48, with the sensor on input 0 and the volts on input 1 unless swapped
#pragma once
#include <stdint.h>
double inputMillivolts(int input);
struct FakeWire {
  bool connected = true;
  uint8_t address = 0, bytes[3] = {}, count = 0, pointer = 0, next = 0;
  uint16_t config = 0;
  int16_t result = 0;
  void beginTransmission(uint8_t a) { address = a; count = 0; }
  void write(uint8_t b) { if (count < 3) bytes[count++] = b; }
  uint8_t endTransmission();
  uint8_t requestFrom(uint8_t a, uint8_t n) { next = 0; return connected && a == 0x48 ? n : 0; }
  int read() { return (next++ ? result : result >> 8) & 0xFF; }
};
extern FakeWire Wire;
