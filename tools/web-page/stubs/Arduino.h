// Just enough of Arduino to run the web page's code on a PC. Every other header here includes this one.
#pragma once
#include <functional>
#include <map>
#include <math.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#define PROGMEM
struct String : std::string {
  String(const char *s = "") : std::string(s ? s : "") {}
  String(const std::string &s) : std::string(s) {}
  bool startsWith(const char *s) const { return rfind(s, 0) == 0; }
};
uint32_t millis();
void delay(uint32_t ms);
uint32_t esp_random();
inline uint32_t getCpuFrequencyMhz() { return 80; }
inline bool setCpuFrequencyMhz(uint32_t) { return true; }
struct FakeSerial {
  void println(const char *s) { puts(s); }
  void printf(const char *f, ...) { va_list a; va_start(a, f); vprintf(f, a); va_end(a); fflush(stdout); }
};
extern FakeSerial Serial;
struct FakeEsp { uint64_t getEfuseMac() { return 0x90540000abcdULL; } void restart(); };
extern FakeEsp ESP;
