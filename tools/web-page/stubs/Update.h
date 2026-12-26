#pragma once
#include <Arduino.h>
enum { UPDATE_ERROR_SIZE = 4 };
// Like the real one: half of the flash, and a file must be whole and start with 0xE9
struct FakeUpdate {
  size_t size = 0;
  std::string data;
  bool begin(size_t n) { data.clear(); size = n; return n > 0 && n <= 0x1E0000; }
  int getError() { return UPDATE_ERROR_SIZE; }
  const char *errorString() { return "Wrong Magic Byte"; }
  size_t write(const uint8_t *d, size_t n) { data.append((const char *)d, n); return (uint8_t)data[0] == 0xE9 ? n : 0; }
  bool end() { return data.size() == size; }
  void abort() { data.clear(); size = 0; }
};
extern FakeUpdate Update;
