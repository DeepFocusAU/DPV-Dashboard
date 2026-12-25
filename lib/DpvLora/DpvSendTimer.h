/*
  DpvSendTimer.h - Decides when a sender sends, so that two DPVs near each other
  don't keep talking at the same time. Has no Arduino dependency.

  A sender that hears another one sends half way between that one's readings. Two
  that send together can't hear each other, so the time also varies a little,
  which soon separates them.
*/
#ifndef DpvSendTimer_h
#define DpvSendTimer_h

#include "DpvLoraRange.h"

class DpvSendTimer {
  public:
    // Also when the range changes
    void start(uint32_t now, const DpvLoraRange &range) {
      _next = now;
      _interval = range.intervalMs;
      _variation = range.variationMs;
    }
    bool due(uint32_t now) const { return (int32_t)(now - _next) >= 0; }
    void sent(uint32_t now, uint32_t random) {
      _next = now + _interval - _variation + random % (2 * _variation + 1);
    }
    // With the time it started sending
    void heardOther(uint32_t startedAt) { _next = startedAt + _interval / 2; }

  private:
    uint32_t _next = 0, _interval = 1000, _variation = 0;
};

#endif
