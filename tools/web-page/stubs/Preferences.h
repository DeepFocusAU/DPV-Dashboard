#pragma once
#include <Arduino.h>
extern std::map<std::string, std::string> saved;
struct Preferences {
  bool begin(const char *, bool readOnly) { return !readOnly || !saved.empty(); }
  void end() {}
  String getString(const char *k, const char *other) { return saved.count(k) ? String(saved[k]) : String(other); }
  size_t putString(const char *k, const char *v) { saved[k] = v; return strlen(v); }
  bool getBool(const char *k, bool other) { return saved.count(k) ? saved[k] == "1" : other; }
  size_t putBool(const char *k, bool v) { saved[k] = v ? "1" : "0"; return 1; }
};
