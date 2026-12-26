#include "DpvBle.h"
#include <NimBLEDevice.h>

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static uint16_t ownId = 0;
static DpvCommand pendingCommand = {};
static bool hasCommand = false;

class CommandCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *device) override {
    std::string data = device->getManufacturerData();
    if (data.size() != 2 + DPV_COMMAND_SIZE) return;
    const uint8_t *bytes = (const uint8_t *)data.data();
    DpvCommand c = {};
    if (dpvReadU16(bytes) != DPV_BLE_COMPANY_ID) return;
    if (!dpvDecodeCommand(bytes + 2, DPV_COMMAND_SIZE, c) || c.senderId != ownId) return;
    portENTER_CRITICAL(&lock);
    pendingCommand = c;
    hasCommand = true;
    portEXIT_CRITICAL(&lock);
  }
};
static CommandCallbacks commandCallbacks;

static bool startScan() {
  return NimBLEDevice::getScan()->start(0);
}

bool DpvBleSender::begin(uint16_t senderId) {
  ownId = senderId;
  bool ok = NimBLEDevice::init("");
  ok = NimBLEDevice::setPower(DPV_TX_POWER_DBM) && ok;

  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  adv->setConnectableMode(BLE_GAP_CONN_MODE_NON);
  adv->setMinInterval(DPV_ADVERT_INTERVAL_MS * 1000 / 625);
  adv->setMaxInterval(DPV_ADVERT_INTERVAL_MS * 1000 / 625);

  // Listen 20% of the time, enough to catch a command repeated every 100 ms
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&commandCallbacks, true);
  scan->setActiveScan(false);
  scan->setInterval(300);
  scan->setWindow(60);
  scan->setMaxResults(0);
  return startScan() && ok;
}

void DpvBleSender::pause() {
  NimBLEDevice::getScan()->stop();
  NimBLEDevice::getAdvertising()->stop();
}

bool DpvBleSender::publish(const DpvTelemetry &reading) {
  DpvFrame frame = dpvEncode(reading);
  uint8_t payload[2 + DPV_FRAME_SIZE];
  dpvWriteU16(payload, DPV_BLE_COMPANY_ID);
  memcpy(payload + 2, frame.bytes, DPV_FRAME_SIZE);

  NimBLEAdvertisementData data;
  bool ok = data.setManufacturerData(payload, sizeof(payload));
  NimBLEAdvertising *adv = NimBLEDevice::getAdvertising();
  ok = adv->setAdvertisementData(data) && ok;
  if (!adv->isAdvertising()) ok = adv->start() && ok;
  if (!NimBLEDevice::getScan()->isScanning()) startScan();
  return ok;
}

bool DpvBleSender::takeCommand(DpvCommand &command) {
  portENTER_CRITICAL(&lock);
  bool taken = hasCommand;
  if (taken) command = pendingCommand;
  hasCommand = false;
  portEXIT_CRITICAL(&lock);
  return taken;
}
