#include "DpvBle.h"
#include <NimBLEDevice.h>

static const uint32_t SIGNAL_TIMEOUT_MS = 5000;
static const uint32_t CHECK_INTERVAL_MS = 250;
static const uint32_t PAIRING_MS = 5000;
static const uint32_t RESET_TIMEOUT_MS = 10000;
static const float WEAKEST_DBM = -95, DB_PER_BAR = 10;

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static DpvTelemetry latest = {};
static uint32_t heardAt = 0;
static bool heard = false;
static float averageRssi = 0;  // Of the latest sender, as it jumps about between repeats
static uint16_t pairedId = 0;
static bool pairingActive = false;
static uint16_t strongestId = 0;
static int strongestRssi = -999;

class TelemetryCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *device) override {
    std::string data = device->getManufacturerData();
    if (data.size() != 2 + DPV_FRAME_SIZE) return;
    const uint8_t *bytes = (const uint8_t *)data.data();
    DpvTelemetry t = {};
    if (dpvReadU16(bytes) != DPV_BLE_COMPANY_ID || !dpvDecode(bytes + 2, DPV_FRAME_SIZE, t)) return;
    portENTER_CRITICAL(&lock);
    if (pairingActive && device->getRSSI() > strongestRssi) {
      strongestRssi = device->getRSSI();
      strongestId = t.senderId;
    }
    bool wanted = pairedId ? t.senderId == pairedId : (!heard || t.senderId == latest.senderId);
    if (wanted) {
      // Repeats don't count: the sender's radio keeps sending the last reading if its program stops
      if (!heard || t.senderId != latest.senderId || t.sequence != latest.sequence) heardAt = millis();
      bool same = heard && t.senderId == latest.senderId;
      averageRssi = same ? averageRssi * 0.8f + device->getRSSI() * 0.2f : device->getRSSI();
      latest = t;
      heard = true;
    }
    portEXIT_CRITICAL(&lock);
  }
};
static TelemetryCallbacks telemetryCallbacks;

bool DpvBleDisplay::begin() {
  bool ok = NimBLEDevice::init("");
  ok = NimBLEDevice::setPower(DPV_TX_POWER_DBM) && ok;

  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->setConnectableMode(BLE_GAP_CONN_MODE_NON);
  adv->setMinInterval(DPV_ADVERT_INTERVAL_MS * 1000 / 625);
  adv->setMaxInterval(DPV_ADVERT_INTERVAL_MS * 1000 / 625);

  // Leaves radio time free for sending commands
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&telemetryCallbacks, true);
  scan->setActiveScan(false);
  scan->setInterval(100);
  scan->setWindow(60);
  scan->setMaxResults(0);
  return scan->start(0) && ok;
}

void DpvBleDisplay::end() { NimBLEDevice::deinit(); }

void DpvBleDisplay::pause() {
  NimBLEDevice::getScan()->stop();
  if (_broadcasting) NimBLEDevice::getAdvertising()->stop();
  _broadcasting = false;
}

bool DpvBleDisplay::read(DpvTelemetry &reading, uint32_t now) {
  portENTER_CRITICAL(&lock);
  reading = latest;
  // Signed, because a reading can arrive just after the caller took the time
  bool fresh = heard && (int32_t)(now - heardAt) < (int32_t)SIGNAL_TIMEOUT_MS;
  portEXIT_CRITICAL(&lock);
  return fresh;
}

float DpvBleDisplay::signalLevel() {
  portENTER_CRITICAL(&lock);
  float rssi = averageRssi;
  portEXIT_CRITICAL(&lock);
  return (rssi - WEAKEST_DBM) / DB_PER_BAR;
}

void DpvBleDisplay::requestSimulator(bool on) {
  _request = on ? RequestOn : RequestOff;
}

void DpvBleDisplay::requestEnergyReset(uint32_t now) {
  DpvTelemetry t = {};
  _resetFailed = !read(t, now);
  if (_resetFailed) return;
  _resetFrom = t.deciWattHours;
  _resetToken = (uint8_t)(1 + (_resetToken + esp_random() % 254) % 255);  // Never the previous one
  _resetAt = now;
  _resetting = true;
}

void DpvBleDisplay::requestWifi(uint32_t now) {
  DpvTelemetry t = {};
  _wifiFailed = !read(t, now);
  if (_wifiFailed) return;
  _wifiWanted = !(t.flags & DPV_FLAG_WIFI);
  _wifiAt = now;
  _wifiAsking = true;
}

void DpvBleDisplay::setPaired(uint16_t senderId) {
  _wifiAsking = false;
  if (_resetting) _resetFailed = true;  // It was meant for the DPV before this one
  _resetting = false;
  portENTER_CRITICAL(&lock);
  pairedId = senderId;
  heard = false;
  portEXIT_CRITICAL(&lock);
}

void DpvBleDisplay::startPairing(uint32_t now) {
  portENTER_CRITICAL(&lock);
  strongestId = 0;
  strongestRssi = -999;
  pairingActive = true;
  portEXIT_CRITICAL(&lock);
  _pairing = true;
  _pairingFailed = false;
  _pairingAt = now;
}

bool DpvBleDisplay::takePaired(uint16_t &senderId) {
  if (!_newlyPaired) return false;
  senderId = _newlyPaired;
  _newlyPaired = 0;
  return true;
}

void DpvBleDisplay::update(uint32_t now) {
  if (now - _checkedAt < CHECK_INTERVAL_MS) return;
  _checkedAt = now;

  if (!_listening) {
    if (NimBLEDevice::getScan()->isScanning()) NimBLEDevice::getScan()->stop();
    if (_broadcasting) NimBLEDevice::getAdvertising()->stop();
    if (_resetting) _resetFailed = true;
    if (_wifiAsking) _wifiFailed = true;
    _wifiAsking = false;
    _broadcasting = _resetting = _pairing = false;
    portENTER_CRITICAL(&lock);
    pairingActive = false;
    heard = false;
    portEXIT_CRITICAL(&lock);
    return;
  }
  if (!NimBLEDevice::getScan()->isScanning()) NimBLEDevice::getScan()->start(0);

  if (_pairing && now - _pairingAt > PAIRING_MS) {
    portENTER_CRITICAL(&lock);
    pairingActive = false;
    _newlyPaired = strongestId;  // 0 if none was heard, which keeps the old pairing
    portEXIT_CRITICAL(&lock);
    _pairing = false;
    _pairingFailed = !_newlyPaired;
    if (_newlyPaired) setPaired(_newlyPaired);
  }

  DpvTelemetry t = {};
  bool fresh = read(t, now);
  bool simulating = (t.flags & DPV_FLAG_SIMULATED) != 0;
  bool switchSimulator = fresh && _request != NoRequest && simulating != (_request == RequestOn);
  if (fresh && _request == RequestOff && !simulating) _request = NoRequest;
  bool wifiDone = fresh && ((t.flags & DPV_FLAG_WIFI) != 0) == _wifiWanted;
  if (_wifiAsking && (wifiDone || now - _wifiAt > RESET_TIMEOUT_MS)) {
    _wifiAsking = false;
    _wifiFailed = !wifiDone;
  }
  bool resetDone = fresh && (t.deciWattHours == 0 || t.deciWattHours < _resetFrom);
  if (_resetting && (resetDone || now - _resetAt > RESET_TIMEOUT_MS)) {
    _resetting = false;
    _resetFailed = !resetDone;
  }
  bool send = switchSimulator || (fresh && (_resetting || _wifiAsking));

  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  if (send) {
    DpvCommand c = {t.senderId, DPV_COMMAND_RESET_ENERGY, _resetToken};
    if (_wifiAsking) c = {t.senderId, DPV_COMMAND_WIFI, (uint8_t)(_wifiWanted ? 1 : 0)};
    if (switchSimulator) c = {t.senderId, DPV_COMMAND_SIMULATOR, (uint8_t)(_request == RequestOn ? 1 : 0)};
    DpvCommandFrame frame = dpvEncodeCommand(c);
    uint8_t payload[2 + DPV_COMMAND_SIZE];
    dpvWriteU16(payload, DPV_BLE_COMPANY_ID);
    memcpy(payload + 2, frame.bytes, DPV_COMMAND_SIZE);
    NimBLEAdvertisementData data;
    data.setManufacturerData(payload, sizeof(payload));
    adv->setAdvertisementData(data);
    if (!adv->isAdvertising()) adv->start();
    _broadcasting = true;
  } else if (_broadcasting) {
    adv->stop();
    _broadcasting = false;
  }
}
