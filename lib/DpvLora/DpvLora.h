/*
  DpvLora.h - 433 MHz LoRa link between the sender unit and the display.

  A proof of concept that takes the place of lib/DpvBle, with the same frames and
  the same functions. The sender sends each reading once, then listens until the
  next one. The display answers straight after a reading, so they never talk at
  the same time. Two senders near each other take turns, see DpvSendTimer.h.

  NEVER POWER A LORA BOARD WITHOUT ITS ANTENNA. Sending without one can destroy the radio.

  Build with DPV_RADIO_LORA, and also DPV_LORA_SX1262 if the board has that chip
  and not an SX1276 or SX1278. The two kinds can talk to each other.
*/
#ifndef DpvLora_h
#define DpvLora_h

#include <DpvTelemetry.h>
#include "DpvLoraDisplay.h"
#include "DpvPacketRadio.h"

// Both ends must use the same values
static const float DPV_LORA_MHZ = 433.92f;
static const float DPV_LORA_BANDWIDTH_KHZ = 125;
static const uint8_t DPV_LORA_SPREADING = 9;  // A reading takes 0.17 s to send. Each step up doubles that.
static const uint8_t DPV_LORA_CODING = 5;     // 4/5
static const uint32_t DPV_LORA_READING_MS = 165;  // To send one, with the settings above
static const uint8_t DPV_LORA_SYNC_WORD = 0x12;
// Australia allows 25 mW (14 dBm) EIRP at 433.05 to 434.79 MHz, which includes the
// antenna's gain. This leaves room for a 4 dBi antenna.
static const int8_t DPV_LORA_POWER_DBM = 10;

class PhysicalLayer;

// Uses the default SPI bus, which must be started first. It can be shared with a screen.
class DpvLoraRadio : public DpvPacketRadio {
  public:
    // The SX1278 only needs cs, as it is asked over SPI if anything has arrived. The
    // SX1262 needs them all.
    explicit DpvLoraRadio(int cs, int reset = -1, int irq = -1, int busy = -1)
        : _cs(cs), _reset(reset), _irq(irq), _busy(busy) {}
    bool begin() override;
    void sleep() override;
    bool send(const uint8_t *data, size_t length) override;
    size_t receive(uint8_t *data, size_t size, DpvSignal &signal) override;

  private:
    bool finishSending();

    const int _cs, _reset, _irq, _busy;
    PhysicalLayer *_chip = nullptr;
    bool _sending = false;
    bool _missing = false;  // Did not answer at the last start
    uint32_t _sentAt = 0;
};

class DpvLoraSender {
  public:
    explicit DpvLoraSender(DpvPacketRadio &radio) : _radio(radio) {}
    bool begin(uint16_t senderId);
    // Restarts the radio if it has stopped working
    bool publish(const DpvTelemetry &reading);
    // True once for each command addressed to this sender. Call often.
    bool takeCommand(DpvCommand &command);
    // True once for each reading heard from another sender, with the time it started
    bool takeOther(uint32_t &startedAt);
    const DpvSignal &signal() const { return _signal; }  // Of the latest command

  private:
    DpvPacketRadio &_radio;
    DpvSignal _signal;
    uint16_t _id = 0;
    bool _otherHeard = false;
    uint32_t _otherStartedAt = 0;
};

#endif
