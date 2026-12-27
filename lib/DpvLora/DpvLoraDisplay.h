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
    // Latest reading. False if there has been no new one for 5 seconds,
    // or 16 with long range.
    bool read(DpvTelemetry &reading, uint32_t now) const;
    // Off saves power. Nothing is heard or sent until it is turned on again.
    void setListening(bool on) { _listening = on; }
    // Both repeat until the sender reports that it worked
    void requestSimulator(bool on) { _request = on ? RequestOn : RequestOff; }
    void requestEnergyReset(uint32_t now);  // Gives up after 10 readings

    // Turns the sender's Wi-Fi on, or off if it is on. Gives up after 10 readings.
    void requestWifi(uint32_t now);
    bool wifiAsking() const { return _wifiAsking; }
    bool wifiFailed() const { return _wifiFailed; }  // Until the next try

    bool resetting() const { return _resetting; }
    bool resetFailed() const { return _resetFailed; }  // Until the next try

    // Asks the paired sender to change to this, then follows it. If they differ and nothing is
    // heard, both are listened for in turn. An unpaired handset uses what the sender has.
    void setLongRange(bool on);
    bool longRange() const { return _long; }  // In use now
    // The sender keeps its own range after being asked, so its firmware is probably older
    bool rangeRefused() const { return _long != _wantLong && _rangeTries >= MOST_RANGE_TRIES; }
    uint32_t lostMs() const { return dpvLoraRange(_long).lostMs; }

    // Only listen to this sender. 0 = the first one heard.
    void setPaired(uint16_t senderId);
    // Listens for the strongest sender, for 5 seconds on normal range and then 11 on long range
    void startPairing(uint32_t now);
    bool pairing() const { return _pairing; }
    bool pairingFailed() const { return _pairingFailed; }  // Until the next try
    // True once after pairing found a sender
    bool takePaired(uint16_t &senderId);

    // Not paired, and more than one DPV has been heard lately, so it could be showing the wrong one
    bool several(uint32_t now) const { return _several && now - _otherHeardAt < dpvLoraRange(_long).retryMs; }

    // For range tests
    bool working() const { return _working; }  // The radio itself answers
    bool heard() const { return _heard; }      // This sender, at any time
    const DpvSignal &signal() const { return _signal; }  // Of the latest reading
    // For the signal bars, see DpvInputs. Goes by whichever of strength and noise is nearer its limit.
    float signalLevel() const;
    // The same for the bar on the radio page, 0 to 100. Red, amber and green are a third each. -1 without a signal.
    int signalPercent(uint32_t now) const;
    uint32_t silentMs(uint32_t now) const { return now - _heardAt; }
    // Readings that arrived out of those sent in the last windowSeconds().
    // -1 until 5 were due.
    int percentHeard(uint32_t now) const;
    int windowSeconds() const { return dpvLoraRange(_long).windowReadings * dpvLoraRange(_long).intervalMs / 1000; }

  private:
    enum Request : uint8_t { NoRequest, RequestOn, RequestOff };
    static const uint8_t MOST_RANGE_TRIES = 3;
    bool start();
    void restart(uint32_t now);
    void tune(bool toLong, uint32_t now);
    void forgetArrivals() { _counting = false; _arrivalCount = 0; }
    void hear(const DpvTelemetry &reading, const DpvSignal &signal, uint32_t now);

    DpvPacketRadio &_radio;
    bool _working = false;
    bool _listening = true;
    bool _asleep = false;
    uint32_t _startedAt = 0;  // The radio
    bool _begun = false;      // Just now, by begin(), which does not know the time

    bool _wantLong = false;
    bool _long = false;       // As last heard, or as wanted until then
    bool _tunedLong = false;  // What the radio is on now
    uint8_t _quietRestarts = 0;
    uint8_t _rangeTries = 0;
    bool _changing = false;   // The sender has just been told to change
    uint32_t _changeAt = 0;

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
    bool _wifiAsking = false;
    bool _wifiFailed = false;
    bool _wifiWanted = false;
    uint32_t _wifiAt = 0;

    bool _pairing = false;
    bool _pairingFailed = false;
    uint32_t _pairingAt = 0;
    uint16_t _strongestId = 0;
    bool _strongestLong = false;
    int _strongestRssi = 0;
    uint16_t _newlyPaired = 0;
};

#endif
