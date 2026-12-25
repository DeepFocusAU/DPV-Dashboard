/*
  DpvPacketRadio.h - A radio that sends and hears short packets, one at a time.
  Has no Arduino dependency, so what uses it can be tested on a PC with a made up radio.
*/
#ifndef DpvPacketRadio_h
#define DpvPacketRadio_h

#include <stddef.h>
#include <stdint.h>
#include "DpvLoraRange.h"

struct DpvSignal {
  int rssi = 0;   // Strength, dBm
  float snr = 0;  // Above the noise, dB. LoRa still works a little below 0.
};

class DpvPacketRadio {
  public:
    virtual ~DpvPacketRadio() {}
    // Starts listening. Also used to restart it. False if the radio does not answer.
    virtual bool begin(const DpvLoraRange &range) = 0;
    virtual void sleep() = 0;  // Until begin()
    // Returns before the packet has gone. Listens again by itself after it.
    virtual bool send(const uint8_t *data, size_t length) = 0;
    // Copies a packet heard since the last call. Returns its length, 0 if there is none.
    virtual size_t receive(uint8_t *data, size_t size, DpvSignal &signal) = 0;
};

#endif
