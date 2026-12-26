#ifndef DpvSettings_h
#define DpvSettings_h

#include <stdint.h>

// Saved as a number, so keep the order
enum SimulatorMode : uint8_t {
  SimulatorOff,
  SimulatorHandset,  // Display makes up depth, time and temperature if its sensor is missing
  SimulatorSender,   // Sender makes up DPV data
  SimulatorBoth,     // Both of the above
  SimulatorFull,     // Display makes up everything, even with real sensors and a sender
  SimulatorModeCount
};

// Asked for in the menu or on the web page
enum ZeroAction : uint8_t { ZeroNothing, ZeroNow, ZeroRemove };

// Saved as a number, so keep the order
enum DiveMode : uint8_t {
  DiveSingle,
  DiveDoubles,
  DiveCompass,  // No DPV: everything about it is hidden and its radio is off
  DiveModeCount
};

// Describes one DPV. Saved separately for each one, by its sender's id, and
// swapped when a different sender is paired.
static const uint8_t FEWEST_CELLS = 6, MOST_CELLS = 24;  // Lithium

// Saved as a number, so keep the order
enum BatteryType : uint8_t { BatteryLithium, BatteryNimh, BatteryLeadAcid, BatteryTypeCount };

// The batteries to choose from, after not set. Then come the lithium packs.
struct BatteryChoice { BatteryType type; uint8_t cells; };
static const BatteryChoice BATTERIES[] = {{BatteryNimh, 34}, {BatteryNimh, 22}, {BatteryNimh, 20},
                                          {BatteryLeadAcid, 12}, {BatteryLeadAcid, 6}};
static const int BATTERY_COUNT = sizeof(BATTERIES) / sizeof(BATTERIES[0]);

static const int NAME_LENGTH = 12;

struct DpvProfile {
  char name[NAME_LENGTH + 1] = "";  // Shown instead of its sender's id
  uint8_t defaultId = 0;            // Last chosen from the list in DpvDefaults.h, 0 = none
  uint16_t capacityWh = 0;          // 0 = not set, so no percentage or range is shown
  BatteryType battery = BatteryLithium;
  uint8_t cells = 0;                // In series, 0 = not set
  // For single, then doubles. 0 = not set.
  uint16_t use[2] = {0, 0};         // Tenths of a Wh per 100 m at cruise
  uint16_t cruiseWatts[2] = {0, 0};
  uint16_t maxWatts[2] = {0, 0};    // Without it, single is FULL_POWER_AMPS at the pack's present
                                    // voltage, and doubles the same as single

  uint16_t wattsAtMax(bool doubles) const { return doubles && maxWatts[1] ? maxWatts[1] : maxWatts[0]; }
  // A cell that is empty under load, and full while charging. Lithium: at rest.
  float emptyVolts() const { return cells * (battery == BatteryNimh ? 1.0f : battery == BatteryLeadAcid ? 1.5f : 3.0f); }
  float fullVolts() const { return cells * (battery == BatteryNimh ? 1.5f : battery == BatteryLeadAcid ? 2.45f : 4.2f); }
};

static const uint8_t FULL_POWER_AMPS = 50;

// Saved on the display. The simulator mode is saved separately, as a real dive
// turns it off.
struct DpvSettings : DpvProfile {
  DiveMode diveMode = DiveSingle;
  bool freshWater = false;
  bool imperial = false;           // Display only: everything is stored in metric
  uint8_t brightness = 4;          // 1-4 = 25-100%
  uint8_t screenTimeout = 0;       // Index into SCREEN_TIMEOUT_MINUTES
  uint8_t endDiveAfter = 1;        // Index into END_DIVE_SECONDS
  uint8_t sleepAfter = 3;          // Index into SLEEP_MINUTES
  bool flipScreen = false;
  uint8_t sensorDirection = 0;     // A SensorDirection: which way the motion sensor's Y arrow points
  uint16_t pairedSender = 0;       // 0 = not paired
  bool longRange = false;          // Of the LoRa radio, see DpvLoraRange.h

  bool doubles() const { return diveMode == DiveDoubles; }
  bool compassOnly() const { return diveMode == DiveCompass; }
};

static const uint8_t SCREEN_TIMEOUT_MINUTES[] = {0, 1, 5, 10, 30, 60};
static const uint8_t SCREEN_TIMEOUT_COUNT = 6;
// Deep sleep after this long without movement or a button press. 0 = never.
static const uint8_t SLEEP_MINUTES[] = {0, 1, 2, 5, 10, 30};
static const uint8_t SLEEP_COUNT = 6;
// How long at the surface ends a dive, in the range that Shearwater offers
static const uint16_t END_DIVE_SECONDS[] = {20, 60, 120, 180, 300, 600};
static const uint8_t END_DIVE_COUNT = 6;
static const uint8_t SENSOR_DIRECTIONS = 4;

#endif
