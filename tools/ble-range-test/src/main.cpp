/*
  Bluetooth range test: takes the place of the display.
  Listens for the sender unit (the firmware in /sender) and logs signal strength and lost readings to flash
  once a second, because USB can't be used while the unit is submerged.
  The LED blinks for every new reading received.
*/
#include <Arduino.h>
#include <DpvBle.h>
#include <LittleFS.h>
#include <NimBLEDevice.h>

// LOLIN D32 Pro has an active low LED on GPIO 5
#ifndef DPV_LED_PIN
#define DPV_LED_PIN 5
#endif
#ifndef DPV_LED_ON
#define DPV_LED_ON LOW
#endif

static const uint32_t FLUSH_EVERY_ROWS = 5;
static const size_t MIN_FREE_BYTES = 16 * 1024;

// Totals for one second, filled by the Bluetooth task
struct Interval {
  uint32_t adverts;   // Broadcasts heard, including repeats
  uint32_t received;  // New readings
  uint32_t lost;      // Readings skipped, found when the next one arrives
  int32_t rssiSum;
  int8_t rssiMin;
  int8_t rssiMax;
};

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static Interval current = {};
static DpvTelemetry latest = {};
static bool locked = false;  // Stay with the first sender heard
static uint32_t senderRestarts = 0;

static String logPath;
static int logNumber = 0;
static String pendingRows;
static uint32_t pendingCount = 0;
static bool logging = false;

static uint32_t totalReceived = 0;
static uint32_t totalLost = 0;
static uint32_t silentSeconds = 0;
static uint32_t secondsSinceFirst = 0;
static uint32_t markCount = 0;

static void setLed(bool on) {
  digitalWrite(DPV_LED_PIN, on ? DPV_LED_ON : !DPV_LED_ON);
}

static void onReading(const DpvTelemetry &t, int8_t rssi) {
  portENTER_CRITICAL(&lock);
  if (!locked || t.senderId == latest.senderId) {
    int16_t step = locked ? (int16_t)(t.sequence - latest.sequence) : 1;
    if (step != 0) {
      if (step > 0) current.lost += step - 1;
      else senderRestarts++;
      current.received++;
      latest = t;
      locked = true;
    }
    if (current.adverts == 0 || rssi < current.rssiMin) current.rssiMin = rssi;
    if (current.adverts == 0 || rssi > current.rssiMax) current.rssiMax = rssi;
    current.adverts++;
    current.rssiSum += rssi;
  }
  portEXIT_CRITICAL(&lock);
}

class ScanCallbacks : public NimBLEScanCallbacks {
  void onResult(const NimBLEAdvertisedDevice *device) override {
    std::string data = device->getManufacturerData();
    if (data.size() != 2 + DPV_FRAME_SIZE) return;
    const uint8_t *bytes = (const uint8_t *)data.data();
    DpvTelemetry t = {};
    if (dpvReadU16(bytes) == DPV_BLE_COMPANY_ID && dpvDecode(bytes + 2, DPV_FRAME_SIZE, t)) {
      onReading(t, device->getRSSI());
    }
  }
};
static ScanCallbacks scanCallbacks;

static String pathFor(int number) {
  char path[24];
  snprintf(path, sizeof(path), "/log_%03d.csv", number);
  return String(path);
}

static int highestLogNumber() {
  int highest = 0;
  File root = LittleFS.open("/");
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    int n = 0;
    if (sscanf(f.name(), "log_%d.csv", &n) == 1 && n > highest) highest = n;
  }
  return highest;
}

static void flushLog() {
  if (!logging || pendingRows.isEmpty()) return;
  if (LittleFS.totalBytes() - LittleFS.usedBytes() < MIN_FREE_BYTES) {
    logging = false;
    Serial.println("ERROR: flash full, logging stopped. Dump the logs, then type: wipe");
    return;
  }
  File f = LittleFS.open(logPath, FILE_APPEND);
  size_t written = f ? f.print(pendingRows) : 0;
  if (f) f.close();
  if (written != pendingRows.length()) {
    logging = false;
    Serial.println("ERROR: could not write the log, logging stopped");
  }
  pendingRows = "";
  pendingCount = 0;
}

static void startLog() {
  logNumber = highestLogNumber() + 1;
  logPath = pathFor(logNumber);
  pendingRows = "time_s,adverts,received,lost,rssi_avg,rssi_min,rssi_max,sequence,volts,amps,wh,mark\n";
  pendingCount = 0;
  logging = true;
  flushLog();
}

static void dumpLog(int number) {
  File f = LittleFS.open(pathFor(number), FILE_READ);
  if (!f) {
    Serial.printf("No log %d\n", number);
    return;
  }
  Serial.printf("----- log %d start -----\n", number);
  uint8_t buffer[256];
  while (size_t n = f.read(buffer, sizeof(buffer))) Serial.write(buffer, n);
  Serial.printf("----- log %d end -----\n", number);
}

static void printSummary() {
  uint32_t expected = totalReceived + totalLost;
  Serial.printf("Received %u of %u readings (%.1f%% lost), %u of %u s silent, %u sender restarts\n",
                totalReceived, expected, expected ? 100.0f * totalLost / expected : 0.0f,
                silentSeconds, secondsSinceFirst, senderRestarts);
}

static void printHelp() {
  Serial.println("Commands: list | dump (previous run) | dump <n> | mark | summary | wipe | help");
}

static void handleCommand(String cmd) {
  cmd.trim();
  if (cmd.isEmpty()) return;
  flushLog();
  if (cmd == "list") {
    File root = LittleFS.open("/");
    for (File f = root.openNextFile(); f; f = root.openNextFile()) {
      Serial.printf("%s  %u bytes\n", f.name(), (unsigned)f.size());
    }
  } else if (cmd == "dump") {
    // Plugging in USB restarts the board, so the test is the run before this one
    dumpLog(logNumber - 1);
  } else if (cmd.startsWith("dump ")) {
    dumpLog(cmd.substring(5).toInt());
  } else if (cmd == "mark") {
    Serial.printf("Mark %u\n", ++markCount);
  } else if (cmd == "summary") {
    printSummary();
  } else if (cmd == "wipe") {
    logging = false;
    if (LittleFS.format()) {
      startLog();
      Serial.println("All logs erased");
    } else {
      Serial.println("ERROR: erase failed");
    }
  } else {
    printHelp();
  }
}

static void readSerial() {
  static String line;
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      handleCommand(line);
      line = "";
    } else if (line.length() < 32) {
      line += c;
    }
  }
}

static void logSecond(uint32_t seconds) {
  portENTER_CRITICAL(&lock);
  Interval i = current;
  current = {};
  DpvTelemetry t = latest;
  bool heardSender = locked;
  portEXIT_CRITICAL(&lock);

  totalReceived += i.received;
  totalLost += i.lost;
  if (heardSender) {
    secondsSinceFirst++;
    if (i.adverts == 0) silentSeconds++;
  }

  char row[128];
  if (i.adverts > 0) {
    snprintf(row, sizeof(row), "%u,%u,%u,%u,%.1f,%d,%d,%u,%.2f,%.1f,%.1f,%u\n", seconds, i.adverts,
             i.received, i.lost, (float)i.rssiSum / i.adverts, i.rssiMin, i.rssiMax, t.sequence,
             t.centivolts / 100.0f, t.deciamps / 10.0f, t.deciWattHours / 10.0f, markCount);
  } else {
    // No signal: leave the measurements empty rather than repeating old values
    snprintf(row, sizeof(row), "%u,0,0,0,,,,,,,,%u\n", seconds, markCount);
  }
  Serial.print(row);
  if (logging) {
    pendingRows += row;
    if (++pendingCount >= FLUSH_EVERY_ROWS) flushLog();
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(DPV_LED_PIN, OUTPUT);
  setLed(false);

  Serial.println("\nDPV range test DISPLAY");
  if (LittleFS.begin(true)) {
    startLog();
    Serial.printf("Logging to log %d\n", logNumber);
  } else {
    Serial.println("ERROR: no flash storage, results will only show over USB");
  }
  printHelp();

  NimBLEDevice::init("");
  NimBLEScan *scan = NimBLEDevice::getScan();
  scan->setScanCallbacks(&scanCallbacks, true);  // true: report repeats too
  scan->setActiveScan(false);
  scan->setInterval(100);
  scan->setWindow(100);
  scan->setMaxResults(0);  // Callbacks only, nothing stored
  if (!scan->start(0)) Serial.println("ERROR: Bluetooth scan did not start");
}

void loop() {
  static uint32_t nextSecondAt = 1000;
  static uint16_t shownSequence = 0;
  static bool shownAny = false;
  static uint32_t ledOffAt = 0;
  uint32_t now = millis();

  portENTER_CRITICAL(&lock);
  uint16_t sequence = latest.sequence;
  bool heardSender = locked;
  portEXIT_CRITICAL(&lock);

  if (heardSender && (!shownAny || sequence != shownSequence)) {
    shownAny = true;
    shownSequence = sequence;
    ledOffAt = now + 60;
    setLed(true);
  } else if ((int32_t)(now - ledOffAt) >= 0) {
    setLed(false);
  }

  if ((int32_t)(now - nextSecondAt) >= 0) {
    logSecond(nextSecondAt / 1000);
    nextSecondAt += 1000;
    if (!NimBLEDevice::getScan()->isScanning()) NimBLEDevice::getScan()->start(0);
  }

  readSerial();
  delay(5);
}
