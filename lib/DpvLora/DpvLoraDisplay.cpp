#include "DpvLoraDisplay.h"

static const uint32_t SIGNAL_TIMEOUT_MS = 5000;
static const uint32_t PAIRING_MS = 5000;
static const uint32_t RESET_TIMEOUT_MS = 10000;
// A loose wire can leave the radio off or with the wrong settings, so it is set up again when nothing is heard
static const uint32_t RESTART_AFTER_MS = 10000;
// After a reading the sender needs a moment before it listens. Another DPV may send half a second
// after this one, and the answer must be over by then.
static const uint32_t ANSWER_AFTER_MS = 30, ANSWER_BEFORE_MS = 150;
static const uint32_t READING_MS = 1000;
static const uint32_t WINDOW_READINGS = 20, FEWEST_READINGS = 5;

bool DpvLoraDisplay::begin() {
  _asleep = false;
  return _working = _radio.begin();
}

void DpvLoraDisplay::end() { _radio.sleep(); }

void DpvLoraDisplay::restart(uint32_t now) {
  _startedAt = now;
  begin();
}

bool DpvLoraDisplay::read(DpvTelemetry &reading, uint32_t now) const {
  reading = _latest;
  return _heard && now - _heardAt < SIGNAL_TIMEOUT_MS;
}

int DpvLoraDisplay::percentHeard(uint32_t now) const {
  if (!_counting) return -1;
  uint32_t expected = (now - _countingSince) / READING_MS;
  if (expected < FEWEST_READINGS) return -1;
  if (expected > WINDOW_READINGS) expected = WINDOW_READINGS;
  uint32_t got = 0;
  // Half a reading more, or one on the edge would come and go
  for (uint32_t i = 0; i < _arrivalCount && i < (uint32_t)ARRIVALS; i++) {
    if (now - _arrivals[i] < expected * READING_MS + READING_MS / 2) got++;
  }
  return got >= expected ? 100 : (int)(got * 100 / expected);
}

void DpvLoraDisplay::requestEnergyReset(uint32_t now) {
  DpvTelemetry t = {};
  _resetFailed = !read(t, now);
  if (_resetFailed) return;
  _resetFrom = t.deciWattHours;
  _resetToken = (uint8_t)(1 + (_resetToken + now % 254) % 255);  // Never the previous one
  _resetAt = now;
  _resetting = true;
}

void DpvLoraDisplay::setPaired(uint16_t senderId) {
  if (_resetting) _resetFailed = true;  // It was meant for the DPV before this one
  _resetting = false;
  _pairedId = senderId;
  _heard = _answerDue = _counting = _several = false;
  _arrivalCount = 0;
}

void DpvLoraDisplay::startPairing(uint32_t now) {
  _strongestId = 0;
  _pairing = true;
  _pairingFailed = false;
  _pairingAt = now;
}

bool DpvLoraDisplay::takePaired(uint16_t &senderId) {
  if (!_newlyPaired) return false;
  senderId = _newlyPaired;
  _newlyPaired = 0;
  return true;
}

void DpvLoraDisplay::hear(const DpvTelemetry &t, const DpvSignal &signal, uint32_t now) {
  if (_pairing && (!_strongestId || signal.rssi > _strongestRssi)) {
    _strongestRssi = signal.rssi;
    _strongestId = t.senderId;
  }
  bool wanted = _pairedId ? t.senderId == _pairedId : (!_heard || t.senderId == _latest.senderId);
  if (!wanted) {
    if (!_pairedId) {
      _several = true;
      _otherHeardAt = now;
    }
    return;
  }
  _latest = t;
  _signal = signal;
  _heard = _answerDue = true;
  _heardAt = now;
  _arrivals[_arrivalCount++ % ARRIVALS] = now;
}

void DpvLoraDisplay::update(uint32_t now) {
  if (!_listening) {
    if (!_asleep) _radio.sleep();
    _asleep = true;
    if (_resetting) _resetFailed = true;
    _resetting = _pairing = _heard = _counting = _several = false;
    _arrivalCount = 0;
    return;
  }
  bool quiet = !_working || !_heard || now - _heardAt > RESTART_AFTER_MS;
  if (_asleep || (quiet && now - _startedAt > RESTART_AFTER_MS)) restart(now);
  if (!_counting) {
    _counting = true;
    _countingSince = now;
  }

  uint8_t data[DPV_FRAME_SIZE];
  DpvSignal signal;
  size_t length = _working ? _radio.receive(data, sizeof(data), signal) : 0;
  DpvTelemetry t = {};
  if (dpvDecode(data, length, t)) hear(t, signal, now);

  if (_pairing && now - _pairingAt > PAIRING_MS) {
    _pairing = false;
    _newlyPaired = _strongestId;  // 0 if none was heard, which keeps the old pairing
    _pairingFailed = !_newlyPaired;
    if (_newlyPaired) setPaired(_newlyPaired);
  }

  bool fresh = read(t, now);
  bool simulating = (t.flags & DPV_FLAG_SIMULATED) != 0;
  bool switchSimulator = fresh && _request != NoRequest && simulating != (_request == RequestOn);
  if (fresh && _request == RequestOff && !simulating) _request = NoRequest;
  bool resetDone = fresh && (t.deciWattHours == 0 || t.deciWattHours < _resetFrom);
  if (_resetting && (resetDone || now - _resetAt > RESET_TIMEOUT_MS)) {
    _resetting = false;
    _resetFailed = !resetDone;
  }

  if (!_answerDue || now - _heardAt < ANSWER_AFTER_MS) return;
  _answerDue = false;  // One for each reading
  if (now - _heardAt > ANSWER_BEFORE_MS || !(switchSimulator || (fresh && _resetting))) return;
  DpvCommand c = {t.senderId, DPV_COMMAND_RESET_ENERGY, _resetToken};
  if (switchSimulator) c = {t.senderId, DPV_COMMAND_SIMULATOR, (uint8_t)(_request == RequestOn ? 1 : 0)};
  DpvCommandFrame frame = dpvEncodeCommand(c);
  _working = _radio.send(frame.bytes, DPV_COMMAND_SIZE);
}
