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

// Saved as a number, so keep the order
enum DiveMode : uint8_t {
  DiveSingle,
  DiveDoubles,
  DiveCompass,  // No DPV: everything about it is hidden and its radio is off
  DiveModeCount
};

// Describes one DPV. Saved separately for each one, by its sender's id, and
// swapped when a different sender is paired.
struct DpvProfile {
  uint16_t capacityWh = 0;         // 0 = not set, so no percentage or range is shown
  uint8_t cells = 0;               // Lithium cells in series, 0 = not set
  uint16_t maxWatts = 0;           // Motor at full power, 0 = FULL_POWER_AMPS at the pack's present voltage
  uint8_t whPer100mSingle = 0;     // 0 = not set
  uint8_t whPer100mDoubles = 0;    // 0 = not set
};

static const uint8_t FULL_POWER_AMPS = 50;
static const float CELL_EMPTY_VOLTS = 3.0f;
static const float CELL_FULL_VOLTS = 4.2f;

// Saved on the display. The simulator mode is saved separately, as a real dive
// turns it off.
struct DpvSettings : DpvProfile {
  DiveMode diveMode = DiveSingle;
  bool freshWater = false;
  bool imperial = false;           // Display only: everything is stored in metric
  uint8_t brightness = 4;          // 1-4 = 25-100%
  uint8_t screenTimeout = 0;       // Index into SCREEN_TIMEOUT_MINUTES
  uint8_t sleepAfter = 3;          // Index into SLEEP_MINUTES
  bool flipScreen = false;
  uint16_t pairedSender = 0;       // 0 = not paired

  bool doubles() const { return diveMode == DiveDoubles; }
  bool compassOnly() const { return diveMode == DiveCompass; }
};

static const uint8_t SCREEN_TIMEOUT_MINUTES[] = {0, 1, 5, 10, 30, 60};
static const uint8_t SCREEN_TIMEOUT_COUNT = 6;
// Deep sleep after this long without movement or a button press. 0 = never.
static const uint8_t SLEEP_MINUTES[] = {0, 1, 2, 5, 10, 30};
static const uint8_t SLEEP_COUNT = 6;

#endif
