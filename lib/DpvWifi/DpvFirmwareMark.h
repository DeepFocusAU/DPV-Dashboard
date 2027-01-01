/*
  DpvFirmwareMark.h - Every firmware file has a mark in it, DPVFW|board|build|version|, so that a
  board can refuse firmware made for another one. Has no Arduino dependency.
*/
#ifndef DpvFirmwareMark_h
#define DpvFirmwareMark_h

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Looks for "DPVFW|board|" in a file that arrives in pieces
class DpvMarkFinder {
  public:
    // mark is the running firmware's own. Only its first two parts have to match.
    void begin(const char *mark) {
      const char *end = strchr(mark, '|');
      if (end) end = strchr(end + 1, '|');
      _mark = mark;
      _length = end ? (size_t)(end + 1 - mark) : 0;
      _matched = 0;
      _found = false;
    }
    void add(const uint8_t *data, size_t length) {
      for (size_t i = 0; i < length && !_found && _length; i++) {
        // The first letter is a D, and board names have no capitals, so a match can only start again there
        if (data[i] == (uint8_t)_mark[_matched]) _matched++;
        else _matched = data[i] == (uint8_t)_mark[0];
        _found = _matched == _length;
      }
    }
    bool found() const { return _found; }

  private:
    const char *_mark = "";
    size_t _length = 0, _matched = 0;
    bool _found = false;
};

#endif
