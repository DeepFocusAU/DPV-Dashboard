/*
  RestingCharge.h - Battery percentage from the pack's volts while no current flows.
  Under load the volts sag, so then it keeps the last resting percentage and takes off the
  watt hours used since, if the capacity is known.
*/
#ifndef RestingCharge_h
#define RestingCharge_h

#include "DpvSettings.h"

class RestingCharge {
  public:
    // The volts are still climbing for a while after the motor stops
    static const uint32_t REST_MS = 60000;

    // Call with every valid reading. used: watt hours counted by the sender.
    void update(uint32_t now, float volts, float amps, float used, const DpvProfile &profile, uint16_t sender);
    void lost() { _resting = false; }  // No reading, so the motor may be running

    bool known() const { return _known; }
    float percent() const { return _percent; }

    static float percentAt(float volts, const DpvProfile &profile);

  private:
    bool _known = false, _resting = false;
    uint32_t _restingSince = 0;
    float _percentAtRest = 0, _usedAtRest = 0, _percent = 0;
    uint8_t _cells = 0;
    BatteryType _battery = BatteryLithium;
    uint16_t _sender = 0;
};

#endif
