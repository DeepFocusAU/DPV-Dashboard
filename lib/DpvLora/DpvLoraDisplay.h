/*
  DpvLoraDisplay.h - The display's end of the LoRa link. Has the same functions as
  DpvBleDisplay, and also measures the link for range tests. Has no Arduino
  dependency, so it can be tested on a PC.
*/
#ifndef DpvLoraDisplay_h
#define DpvLoraDisplay_h

#include <DpvTelemetry.h>
#include "DpvPacketRadio.h"

class DpvLoraDisplay {
  public:
    explicit DpvLoraDisplay(DpvPacketRadio &radio) : _radio(radio) {}
    bool begin();
    void end();  // Before deep sleep
    void update(uint32_t now);  // Call often from loop()
    // Latest reading. False if there has been no new one for 5 seconds.
    bool read(DpvTelemetry &reading, uint32_t now) const;
    // Off saves power. Nothing is heard or sent until it is turned on again.
    void setListening(bool on) { _listening = on; }
    // Both repeat until the sender reports that it worked
    void requestSimulator(bool on) { _request = on ? RequestOn : RequestOff; }
    void requestEnergyReset(uint32_t now);  // Gives up after 10 seconds

    bool resetting() const { return _resetting; }
    bool resetFailed() const { return _resetFailed; }  // Until the next try

    // Only listen to this sender. 0 = the first one heard.
    void setPaired(uint16_t senderId);
    // Listens for 5 seconds for the strongest sender
    void startPairing(uint32_t now);
    bool pairing() const { return _pairing; }
    bool pairingFailed() const { return _pairingFailed; }  // Until the next try
    // True once after pairing found a sender
    bool takePaired(uint16_t &senderId);

    // Not paired, and more than one DPV has been heard lately, so it could be showing the wrong one
    bool several(uint32_t now) const { return _several && now - _otherHeardAt < 10000; }

    // For range tests
    bool working() const { return _working; }  // The radio itself answers
    bool heard() const { return _heard; }      // This sender, at any time
    const DpvSignal &signal() const { return _signal; }  // Of the latest reading
    uint32_t silentMs(uint32_t now) const { return now - _heardAt; }
    // Readings that arrived out of those sent in the last 20 seconds. -1 for the first few seconds.
    int percentHeard(uint32_t now) const;

  private:
    enum Request : uint8_t { NoRequest, RequestOn, RequestOff };
    void restart(uint32_t now);
    void hear(const DpvTelemetry &reading, const DpvSignal &signal, uint32_t now);

    DpvPacketRadio &_radio;
    bool _working = false;
    bool _listening = true;
    bool _asleep = false;
    uint32_t _startedAt = 0;  // The radio

    uint16_t _pairedId = 0;
    bool _heard = false;
    uint32_t _heardAt = 0;
    DpvTelemetry _latest = {};
    DpvSignal _signal;
    bool _several = false;
    uint32_t _otherHeardAt = 0;
    bool _answerDue = false;  // The sender is listening

    static const int ARRIVALS = 24;
    uint32_t _arrivals[ARRIVALS] = {};  // Times of the latest readings
    uint32_t _arrivalCount = 0;
    bool _counting = false;
    uint32_t _countingSince = 0;

    Request _request = NoRequest;
    uint8_t _resetToken = 0;
    bool _resetting = false;
    bool _resetFailed = false;
    uint16_t _resetFrom = 0;
    uint32_t _resetAt = 0;

    bool _pairing = false;
    bool _pairingFailed = false;
    uint32_t _pairingAt = 0;
    uint16_t _strongestId = 0;
    int _strongestRssi = 0;
    uint16_t _newlyPaired = 0;
};

#endif
