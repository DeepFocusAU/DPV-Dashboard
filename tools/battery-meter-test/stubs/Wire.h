// A pretend I2C bus with one INA228 on it
#pragma once
#include <map>
#include <stdint.h>
#include <vector>
struct TwoWire {
  bool present = true;
  std::map<uint8_t, uint32_t> regs{{0x01, 0xFB68}, {0x3F, 0x2281}};
  std::vector<uint8_t> out;
  uint8_t pointer = 0;
  int left = 0;
  void powerCycle() { regs[0x01] = 0xFB68; }
  static int width(uint8_t r) { return r == 0x04 || r == 0x05 ? 3 : 2; }
  bool begin(int, int, uint32_t) { return true; }
  void setTimeOut(uint16_t) {}
  void beginTransmission(uint8_t) { out.clear(); }
  size_t write(uint8_t b) { out.push_back(b); return 1; }
  uint8_t endTransmission(bool = true) {
    if (!present) return 2;
    pointer = out[0];
    if (out.size() == 3) regs[pointer] = out[1] << 8 | out[2];
    return 0;
  }
  uint8_t requestFrom(uint8_t, uint8_t n) { left = n; return present && n == width(pointer) ? n : 0; }
  int read() { left--; return regs[pointer] >> (8 * left) & 0xFF; }
};
extern TwoWire Wire1;
