/*
  DpvSendTimer.h - Decides when a sender sends, so that two DPVs near each other
  don't keep talking at the same time. Has no Arduino dependency.

  A sender that hears another one sends half way between that one's readings. Two
  that send together can't hear each other, so the time also varies a little,
  which soon separates them.
*/
#ifndef DpvSendTimer_h
#define DpvSendTimer_h

#include <stdint.h>

class DpvSendTimer {
  public:
    static const uint32_t INTERVAL_MS = 1000;
    static const uint32_t VARIATION_MS = 100;  // Either way

    void start(uint32_t now) { _next = now; }
    bool due(uint32_t now) const { return (int32_t)(now - _next) >= 0; }
    void sent(uint32_t now, uint32_t random) {
      _next = now + INTERVAL_MS - VARIATION_MS + random % (2 * VARIATION_MS + 1);
    }
    // With the time it started sending
    void heardOther(uint32_t startedAt) { _next = startedAt + INTERVAL_MS / 2; }

  private:
    uint32_t _next = 0;
};

#endif
