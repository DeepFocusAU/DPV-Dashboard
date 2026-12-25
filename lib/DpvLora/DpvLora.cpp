#ifdef DPV_RADIO_LORA
#include "DpvLora.h"
#include <Arduino.h>
#include <RadioLib.h>
#include <SPI.h>

static const float CURRENT_LIMIT_MA = 100;  // RadioLib sets 60, which could hold the power down at 12 dBm

#ifdef DPV_LORA_SX1262
typedef SX1262 Chip;
static const float TCXO_VOLTS = 1.8f;  // Powers the crystal on the Heltec V3
#else
typedef SX1278 Chip;
#endif

static uint32_t pinOrNone(int pin) { return pin < 0 ? RADIOLIB_NC : (uint32_t)pin; }

bool DpvLoraRadio::begin(const DpvLoraRange &range) {
  if (!_chip) _chip = new Chip(new Module(pinOrNone(_cs), pinOrNone(_irq), pinOrNone(_reset), pinOrNone(_busy), SPI));
  _sending = false;
  _sendTimeoutMs = 2 * range.readingMs + 400;
  Chip *chip = static_cast<Chip *>(_chip);
#ifndef DPV_LORA_SX1262
  // RadioLib looks for a missing chip for 0.16 s, which would hold up the screen at every retry.
  // Not with a reset pin, as only RadioLib's search resets a chip that has hung.
  if (_missing && _reset < 0) {
    int version = chip->getChipVersion();
    if (version != RADIOLIB_SX1278_CHIP_VERSION && version != RADIOLIB_SX1278_CHIP_VERSION_ALT &&
        version != RADIOLIB_SX1278_CHIP_VERSION_RFM9X) return false;
  }
#endif
  int state = chip->begin(DPV_LORA_MHZ, range.bandwidthKhz, range.spreading, DPV_LORA_CODING,
                          DPV_LORA_SYNC_WORD, range.powerDbm, 8
#ifdef DPV_LORA_SX1262
                          , TCXO_VOLTS
#endif
  );
  _missing = state == RADIOLIB_ERR_CHIP_NOT_FOUND;
  if (state == RADIOLIB_ERR_NONE) state = chip->setCurrentLimit(CURRENT_LIMIT_MA);
  if (state == RADIOLIB_ERR_NONE) state = _chip->startReceive();
  if (state != RADIOLIB_ERR_NONE) Serial.printf("ERROR: LoRa radio did not start, RadioLib code %d\n", state);
  return state == RADIOLIB_ERR_NONE;
}

void DpvLoraRadio::sleep() {
  if (_chip) _chip->sleep();
  _sending = false;
}

// False while a packet is still going out
bool DpvLoraRadio::finishSending() {
  if (!_sending) return true;
  if (_chip->checkIrq(RADIOLIB_IRQ_TX_DONE) <= 0) return false;
  _sending = false;
  _chip->finishTransmit();
  _chip->startReceive();
  return true;
}

bool DpvLoraRadio::send(const uint8_t *data, size_t length) {
  if (!_chip) return false;
  if (!finishSending() && millis() - _sentAt < _sendTimeoutMs) return false;
  if (_sending) return _sending = false;  // The last one never went, so the radio needs a restart
  if (_chip->startTransmit(data, length) != RADIOLIB_ERR_NONE) return false;
  _sending = true;
  _sentAt = millis();
  return true;
}

size_t DpvLoraRadio::receive(uint8_t *data, size_t size, DpvSignal &signal) {
  if (!_chip || !finishSending()) return 0;
  if (_chip->checkIrq(RADIOLIB_IRQ_RX_DONE) <= 0) return 0;
  size_t length = _chip->getPacketLength();
  // Read even if it is no use, as that makes way for the next one
  int state = _chip->readData(data, length < size ? length : size);
  if (state != RADIOLIB_ERR_NONE || length > size) return 0;
  signal.rssi = (int)lroundf(_chip->getRSSI());
  signal.snr = _chip->getSNR();
  return length;
}

bool DpvLoraSender::begin(uint16_t senderId, bool longRange) {
  _id = senderId;
  return setLongRange(longRange);
}

bool DpvLoraSender::setLongRange(bool on) {
  _long = on;
  return _radio.begin(dpvLoraRange(_long));
}

bool DpvLoraSender::publish(const DpvTelemetry &reading) {
  DpvFrame frame = dpvEncode(reading);
  if (_radio.send(frame.bytes, DPV_FRAME_SIZE)) return true;
  return _radio.begin(dpvLoraRange(_long)) && _radio.send(frame.bytes, DPV_FRAME_SIZE);
}

bool DpvLoraSender::takeCommand(DpvCommand &command) {
  uint8_t data[DPV_FRAME_SIZE];
  DpvSignal signal;
  size_t length = _radio.receive(data, sizeof(data), signal);
  DpvTelemetry other = {};
  if (dpvDecode(data, length, other)) {
    _otherHeard = true;
    _otherStartedAt = millis() - dpvLoraRange(_long).readingMs;
  }
  DpvCommand c = {};
  if (!dpvDecodeCommand(data, length, c) || c.senderId != _id) return false;
  command = c;
  _signal = signal;
  return true;
}

bool DpvLoraSender::takeOther(uint32_t &startedAt) {
  bool taken = _otherHeard;
  startedAt = _otherStartedAt;
  _otherHeard = false;
  return taken;
}
#endif
