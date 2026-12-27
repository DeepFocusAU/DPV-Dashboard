#include "DpvLoraDisplay.h"

static const uint32_t RESET_READINGS = 10;  // An energy reset has failed if it has not worked by then
// After a reading the sender needs a moment before it listens. Another DPV may send half way
// to the next one, and the answer must be over by then.
static const uint32_t ANSWER_AFTER_MS = 30, ANSWER_BEFORE_MS = 150;
static const uint32_t FEWEST_READINGS = 5;
static const float DB_PER_BAR = 5;  // Under 1 cm of sea water
// Readings start getting lost about 5.5 dB before the datasheet's limit, measured with the DPV's hull closed. With
// 7 dB for each colour that is in the red, with 1.5 dB to spare.
static const float DB_FULL_SCALE = 21;

bool DpvLoraDisplay::begin() {
  _tunedLong = _long;
  _begun = true;
  return start();
}

bool DpvLoraDisplay::start() {
  _asleep = false;
  return _working = _radio.begin(dpvLoraRange(_tunedLong));
}

void DpvLoraDisplay::setLongRange(bool on) {
  _wantLong = on;
  _rangeTries = 0;
  if (!_heard) _long = on;  // Used at the next start of the radio
}

void DpvLoraDisplay::tune(bool toLong, uint32_t now) {
  _changing = _answerDue = false;
  _tunedLong = toLong;
  _startedAt = now;
  start();
}

void DpvLoraDisplay::end() { _radio.sleep(); }

// Nothing is heard. A loose wire can leave the radio off or with the wrong settings, so it is set up
// again. At times that is on the other range, as another handset may have changed the sender.
void DpvLoraDisplay::restart(uint32_t now) {
  _quietRestarts++;
  bool other = _heard ? _quietRestarts % 3 == 0 : _quietRestarts % 2 == 1;
  tune(other ? !_long : _long, now);
}

bool DpvLoraDisplay::read(DpvTelemetry &reading, uint32_t now) const {
  reading = _latest;
  return _heard && now - _heardAt < lostMs();
}

float DpvLoraDisplay::signalLevel() const {
  const DpvLoraRange &range = dpvLoraRange(_long);
  float strength = _signal.rssi - range.weakestDbm, clearance = _signal.snr - range.weakestSnr;
  return (strength < clearance ? strength : clearance) / DB_PER_BAR;
}

int DpvLoraDisplay::signalPercent(uint32_t now) const {
  if (!_heard || now - _heardAt >= lostMs()) return -1;
  float percent = signalLevel() * DB_PER_BAR * 100 / DB_FULL_SCALE;
  return percent < 0 ? 0 : percent > 100 ? 100 : (int)percent;
}

int DpvLoraDisplay::percentHeard(uint32_t now) const {
  if (!_counting) return -1;
  const DpvLoraRange &range = dpvLoraRange(_long);
  uint32_t expected = (now - _countingSince) / range.intervalMs;
  if (expected < FEWEST_READINGS) return -1;
  if (expected > range.windowReadings) expected = range.windowReadings;
  uint32_t got = 0;
  // Half a reading more, or one on the edge would come and go
  for (uint32_t i = 0; i < _arrivalCount && i < (uint32_t)ARRIVALS; i++) {
    if (now - _arrivals[i] < expected * range.intervalMs + range.intervalMs / 2) got++;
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

void DpvLoraDisplay::requestWifi(uint32_t now) {
  DpvTelemetry t = {};
  _wifiFailed = !read(t, now);
  if (_wifiFailed) return;
  _wifiWanted = !(t.flags & DPV_FLAG_WIFI);
  _wifiAt = now;
  _wifiAsking = true;
}

void DpvLoraDisplay::setPaired(uint16_t senderId) {
  _wifiAsking = false;
  if (_resetting) _resetFailed = true;  // It was meant for the DPV before this one
  _resetting = false;
  _pairedId = senderId;
  _heard = _answerDue = _several = false;
  _rangeTries = 0;
  forgetArrivals();
}

void DpvLoraDisplay::startPairing(uint32_t now) {
  _strongestId = 0;
  _pairing = true;
  _pairingFailed = false;
  _pairingAt = now;
  _changing = false;
  if (_tunedLong) tune(false, now);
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
    _strongestLong = _tunedLong;
  }
  bool wanted = _pairedId ? t.senderId == _pairedId : (!_heard || t.senderId == _latest.senderId);
  if (!wanted) {
    if (!_pairedId) {
      _several = true;
      _otherHeardAt = now;
    }
    return;
  }
  if (_long != _tunedLong) {
    _long = _tunedLong;
    forgetArrivals();
  }
  if (_long == _wantLong) _rangeTries = 0;
  _quietRestarts = 0;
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
    if (_wifiAsking) _wifiFailed = true;
    _wifiAsking = false;
    _resetting = _pairing = _heard = _several = _changing = false;
    forgetArrivals();
    return;
  }
  if (_begun) _startedAt = now;
  _begun = false;
  if (_changing && (int32_t)(now - _changeAt) >= 0) tune(_wantLong, now);  // The command has gone
  const uint32_t retryMs = dpvLoraRange(_tunedLong).retryMs;
  bool quiet = !_working || !_heard || now - _heardAt > retryMs;
  if (_asleep) tune(_long, now);
  else if (quiet && !_pairing && now - _startedAt > retryMs) restart(now);
  if (!_counting) {
    _counting = true;
    _countingSince = now;
  }

  uint8_t data[DPV_FRAME_SIZE];
  DpvSignal signal;
  size_t length = _working ? _radio.receive(data, sizeof(data), signal) : 0;
  DpvTelemetry t = {};
  if (dpvDecode(data, length, t)) hear(t, signal, now);

  const uint32_t pairNormalMs = DPV_RANGE_NORMAL.pairingMs;
  if (_pairing && !_tunedLong && now - _pairingAt > pairNormalMs) tune(true, now);
  if (_pairing && now - _pairingAt > pairNormalMs + DPV_RANGE_LONG.pairingMs) {
    _pairing = false;
    _newlyPaired = _strongestId;  // 0 if none was heard, which keeps the old pairing
    _pairingFailed = !_newlyPaired;
    if (_newlyPaired) {
      setPaired(_newlyPaired);
      _long = _strongestLong;
    }
    tune(_long, now);
  }

  bool fresh = read(t, now);
  bool simulating = (t.flags & DPV_FLAG_SIMULATED) != 0;
  bool switchSimulator = fresh && _request != NoRequest && simulating != (_request == RequestOn);
  if (fresh && _request == RequestOff && !simulating) _request = NoRequest;
  bool wifiDone = fresh && ((t.flags & DPV_FLAG_WIFI) != 0) == _wifiWanted;
  if (_wifiAsking && (wifiDone || now - _wifiAt > RESET_READINGS * dpvLoraRange(_long).intervalMs)) {
    _wifiAsking = false;
    _wifiFailed = !wifiDone;
  }
  bool resetDone = fresh && (t.deciWattHours == 0 || t.deciWattHours < _resetFrom);
  if (_resetting && (resetDone || now - _resetAt > RESET_READINGS * dpvLoraRange(_long).intervalMs)) {
    _resetting = false;
    _resetFailed = !resetDone;
  }

  if (!_answerDue || now - _heardAt < ANSWER_AFTER_MS) return;
  _answerDue = false;  // One for each reading
  bool switchRange = fresh && _pairedId && _long != _wantLong && _rangeTries < MOST_RANGE_TRIES;
  if (_pairing || now - _heardAt > ANSWER_BEFORE_MS) return;
  if (!(switchRange || switchSimulator || (fresh && (_resetting || _wifiAsking)))) return;
  DpvCommand c = {t.senderId, DPV_COMMAND_RESET_ENERGY, _resetToken};
  if (fresh && _wifiAsking) c = {t.senderId, DPV_COMMAND_WIFI, (uint8_t)(_wifiWanted ? 1 : 0)};
  if (switchSimulator) c = {t.senderId, DPV_COMMAND_SIMULATOR, (uint8_t)(_request == RequestOn ? 1 : 0)};
  if (switchRange) c = {t.senderId, DPV_COMMAND_LONG_RANGE, (uint8_t)(_wantLong ? 1 : 0)};
  DpvCommandFrame frame = dpvEncodeCommand(c);
  _working = _radio.send(frame.bytes, DPV_COMMAND_SIZE);
  if (switchRange && _working) {
    _rangeTries++;
    _changing = true;
    _changeAt = now + dpvLoraRange(_long).commandMs + 50;
  }
}
