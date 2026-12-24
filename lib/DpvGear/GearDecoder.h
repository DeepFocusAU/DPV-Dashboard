/*
  GearDecoder.h - Works out the DPV's gear from the pulses its Arduino Nano sends to the
  motor controller (github.com/DeepFocusAU/DPV.trigger, PWM ESC).
  No Arduino code, so it is tested on a PC: tools/gear-test.
*/
#ifndef GearDecoder_h
#define GearDecoder_h

#include <stdint.h>

class GearDecoder {
  public:
    static const int UNKNOWN = -1;
    static const int GEARS = 5;

    // Call for every pulse, with how long it was high
    void pulse(uint32_t microseconds, uint32_t now) {
      int gear = gearOf(microseconds);
      if (gear != _latest) _count = 0;
      _latest = gear;
      if (_count < SAME_PULSES) _count++;
      if (gear == UNKNOWN || _count < SAME_PULSES) return;
      _gear = gear;
      _seenAt = now;
    }

    // 0 is stopped. UNKNOWN when there is no signal, or it is not one of the gears.
    int gear(uint32_t now) {
      if (now - _seenAt > LOST_MS) _gear = UNKNOWN;
      return _gear;
    }

  private:
    // Must match lib/DPV/PWMController.cpp in DPV.trigger. The first is stopped.
    static int gearOf(uint32_t microseconds) {
      static const uint16_t PULSES[GEARS + 1] = {1500, 1650, 1750, 1825, 1885, 2000};
      for (int i = 0; i <= GEARS; i++) {
        if (microseconds + TOLERANCE_US >= PULSES[i] && microseconds <= PULSES[i] + TOLERANCE_US) return i;
      }
      return UNKNOWN;
    }

    static const uint32_t TOLERANCE_US = 25;  // The closest two gears are 60 apart. A Nano's clock is within 0.5%.
    static const uint8_t SAME_PULSES = 3;     // Leaves out noise, and passing gears while the motor slows down
    static const uint32_t LOST_MS = 300;      // The Nano sends 50 pulses a second

    int _latest = UNKNOWN, _gear = UNKNOWN;
    uint8_t _count = 0;
    uint32_t _seenAt = 0;
};

#endif
