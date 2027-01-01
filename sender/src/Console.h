/*
  Console.h - Prints to USB, and keeps the last lines for the web page.
*/
#ifndef Console_h
#define Console_h

#include <Arduino.h>
#include <stdarg.h>
#include <stdio.h>
#include <string>

class Console {
  public:
    void println(const char *text) { printf("%s\n", text); }
    __attribute__((format(printf, 2, 3))) void printf(const char *format, ...) {
      char text[200];
      va_list args;
      va_start(args, format);
      vsnprintf(text, sizeof(text), format, args);
      va_end(args);
      Serial.printf("%s", text);
      _recent += text;
      if (_recent.size() > MOST) _recent.erase(0, _recent.find('\n', _recent.size() - MOST) + 1);
    }
    const std::string &recent() const { return _recent; }

  private:
    static const size_t MOST = 700;
    std::string _recent;
};

extern Console console;

#endif
