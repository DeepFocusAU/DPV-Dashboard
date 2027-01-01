/*
  DpvBle.h - Bluetooth link between the sender unit and the display.

  Stands in for the final underwater radio during bench testing. Both sides only
  broadcast short messages, with no connection, so it behaves like a one way
  radio with repeats and can be replaced without touching the rest of the code.
*/
#ifndef DpvBle_h
#define DpvBle_h

#include <Arduino.h>
#include <DpvTelemetry.h>

// Reserved id for testing. A released product needs its own.
static const uint16_t DPV_BLE_COMPANY_ID = 0xFFFF;
static const uint32_t DPV_ADVERT_INTERVAL_MS = 100;  // Each reading is repeated ~10 times
static const int8_t DPV_TX_POWER_DBM = 9;            // ESP32 maximum

class DpvBleSender {
  public:
    bool begin(uint16_t senderId);
    bool publish(const DpvTelemetry &reading);  // Also starts again after pause()
    void pause();  // Leaves the antenna to Wi-Fi
    // True once for each command addressed to this sender
    bool takeCommand(DpvCommand &command);
};

class DpvBleDisplay {
  public:
    bool begin();
    void end();  // Before deep sleep
    void pause();  // Leaves the antenna to Wi-Fi, until the next update()
    void update(uint32_t now);  // Call often from loop()
    // Latest reading. False if there has been no new one for 5 seconds.
    bool read(DpvTelemetry &reading, uint32_t now);
    float signalLevel();  // For the signal bars, see DpvInputs
    // Off saves power. Nothing is heard or sent until it is turned on again.
    void setListening(bool on) { _listening = on; }
    // Both repeat until the sender reports that it worked
    void requestSimulator(bool on);
    void requestEnergyReset(uint32_t now);  // Gives up after 10 seconds

    // Turns the sender's Wi-Fi on, or off if it is on. Gives up after 10 seconds.
    void requestWifi(uint32_t now);
    bool wifiAsking() const { return _wifiAsking; }
    bool wifiFailed() const { return _wifiFailed; }  // Until the next try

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

  private:
    enum Request : uint8_t { NoRequest, RequestOn, RequestOff };
    Request _request = NoRequest;
    bool _listening = true;
    bool _broadcasting = false;
    uint32_t _checkedAt = 0;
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
    uint16_t _newlyPaired = 0;
};

#endif
