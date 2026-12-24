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
  void printf(const char *f, ...) {
    char b[200]; va_list a; va_start(a, f); vsnprintf(b, sizeof(b), f, a); va_end(a); log += b;
  }
};
extern FakeSerial Serial;
extern uint32_t fakeMillis;
inline uint32_t millis() { return fakeMillis; }
