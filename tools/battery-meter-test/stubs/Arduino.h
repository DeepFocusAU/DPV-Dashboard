// Just enough of Arduino to run the sender's sensor code on a PC
#pragma once
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string>
struct FakeSerial {
  std::string log;
  void println(const char *s) { log += s; log += "\n"; }
  __attribute__((format(printf, 2, 3))) void printf(const char *f, ...) {
    char b[200]; va_list a; va_start(a, f); vsnprintf(b, sizeof(b), f, a); va_end(a); log += b;
  }
};
extern FakeSerial Serial;
uint32_t analogReadMilliVolts(uint8_t pin);
inline uint32_t micros() { static uint32_t t = 0; return t += 800; }
inline void delayMicroseconds(int) {}
