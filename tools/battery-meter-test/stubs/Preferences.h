#pragma once
#include <map>
#include <string>
extern std::map<std::string, float> savedValues;
extern int saves;
struct Preferences {
  bool begin(const char *, bool) { return true; }
  void end() {}
  float getFloat(const char *k, float d) { return savedValues.count(k) ? savedValues[k] : d; }
  size_t putFloat(const char *k, float v) { savedValues[k] = v; saves++; return 4; }
};
