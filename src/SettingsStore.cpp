#include "SettingsStore.h"
#include <Preferences.h>
#include <stddef.h>

static const char *const SPACE = "dpv";

// Each DPV's settings have its sender id in their names. 0000 is before pairing.
struct ProfileKey {
  char text[16];
  ProfileKey(const char *name, uint16_t sender) { snprintf(text, sizeof(text), "%s%04X", name, sender); }
  operator const char *() const { return text; }
};

// Damien's DPVs, so that they need no typing. A name that was saved comes first, even an empty one.
static const struct { uint16_t sender; const char *name; } KNOWN[] = {{0x9054, "Cuda-DS"}};

static void loadName(Preferences &p, uint16_t sender, DpvProfile &d) {
  if (p.isKey(ProfileKey("name", sender))) {
    p.getString(ProfileKey("name", sender), d.name, sizeof(d.name));
    return;
  }
  for (const auto &known : KNOWN) if (known.sender == sender) snprintf(d.name, sizeof(d.name), "%s", known.name);
}

static bool loadProfile(Preferences &p, uint16_t sender, DpvProfile &d) {
  if (!p.isKey(ProfileKey("cap", sender))) return false;
  d.capacityWh = p.getUShort(ProfileKey("cap", sender), 0);
  d.cells = p.getUChar(ProfileKey("cells", sender), 0);
  // Older firmware had no battery type, and 34 cells meant NiMH
  d.battery = (BatteryType)(p.getUChar(ProfileKey("type", sender), d.cells == 34 ? BatteryNimh : BatteryLithium) % BatteryTypeCount);
  d.maxWatts[0] = p.getUShort(ProfileKey("watts", sender), 0);
  d.maxWatts[1] = p.getUShort(ProfileKey("watts2", sender), 0);
  d.cruiseWatts[0] = p.getUShort(ProfileKey("cruise", sender), 0);
  d.cruiseWatts[1] = p.getUShort(ProfileKey("cruise2", sender), 0);
  // It also saved these as whole Wh
  d.use[0] = p.getUShort(ProfileKey("use", sender), p.getUChar(ProfileKey("single", sender), 0) * 10);
  d.use[1] = p.getUShort(ProfileKey("use2", sender), p.getUChar(ProfileKey("doubles", sender), 0) * 10);
  d.defaultId = p.getUChar(ProfileKey("default", sender), 0);
  return true;
}

void settingsSelectDpv(DpvSettings &s, uint16_t sender) {
  DpvProfile saved;
  Preferences p;
  bool found = p.begin(SPACE, true) && loadProfile(p, sender, saved);
  p.end();
  // What was entered before the first pairing is kept for the DPV then paired
  if (found || (s.pairedSender && s.pairedSender != sender)) static_cast<DpvProfile &>(s) = saved;
  if (p.begin(SPACE, true)) loadName(p, sender, s);
  p.end();
  s.pairedSender = sender;
}

DpvSettings settingsLoad() {
  DpvSettings s;
  Preferences p;
  if (!p.begin(SPACE, true)) return s;  // Nothing saved yet
  s.diveMode = (DiveMode)(p.getUChar("mode", s.diveMode) % DiveModeCount);
  s.freshWater = p.getBool("fresh", s.freshWater);
  s.imperial = p.getBool("imperial", s.imperial);
  s.brightness = constrain(p.getUChar("bright", s.brightness), 1, 4);
  s.screenTimeout = p.getUChar("timeout", s.screenTimeout) % SCREEN_TIMEOUT_COUNT;
  s.endDiveAfter = p.getUChar("endDive", s.endDiveAfter) % END_DIVE_COUNT;
  s.sleepAfter = p.getUChar("sleep", s.sleepAfter) % SLEEP_COUNT;
  s.flipScreen = p.getBool("flip", s.flipScreen);
  s.sensorDirection = p.getUChar("sensor", s.sensorDirection) % SENSOR_DIRECTIONS;
  s.pairedSender = p.getUShort("sender", s.pairedSender);
  s.longRange = p.getBool("long", s.longRange);
  if (!loadProfile(p, s.pairedSender, s)) {  // Saved by firmware that had one set for all DPVs
    s.capacityWh = p.getUShort("capacity", 0);
    s.use[0] = p.getUChar("single", 0) * 10;
    s.use[1] = p.getUChar("doubles", 0) * 10;
  }
  loadName(p, s.pairedSender, s);
  p.end();
  return s;
}

bool settingsSave(const DpvSettings &s) {
  Preferences p;
  if (!p.begin(SPACE, false)) return false;
  bool ok = p.putUShort(ProfileKey("cap", s.pairedSender), s.capacityWh) > 0;
  ok = p.putUChar(ProfileKey("cells", s.pairedSender), s.cells) > 0 && ok;
  ok = p.putUChar(ProfileKey("type", s.pairedSender), s.battery) > 0 && ok;
  ok = p.putUShort(ProfileKey("watts", s.pairedSender), s.maxWatts[0]) > 0 && ok;
  ok = p.putUShort(ProfileKey("watts2", s.pairedSender), s.maxWatts[1]) > 0 && ok;
  ok = p.putUShort(ProfileKey("cruise", s.pairedSender), s.cruiseWatts[0]) > 0 && ok;
  ok = p.putUShort(ProfileKey("cruise2", s.pairedSender), s.cruiseWatts[1]) > 0 && ok;
  ok = p.putUShort(ProfileKey("use", s.pairedSender), s.use[0]) > 0 && ok;
  ok = p.putUShort(ProfileKey("use2", s.pairedSender), s.use[1]) > 0 && ok;
  ok = p.putUChar(ProfileKey("default", s.pairedSender), s.defaultId) > 0 && ok;
  p.putString(ProfileKey("name", s.pairedSender), s.name);  // Returns the length, so 0 for none
  ok = p.putUChar("mode", s.diveMode) > 0 && ok;
  ok = p.putBool("fresh", s.freshWater) > 0 && ok;
  ok = p.putBool("imperial", s.imperial) > 0 && ok;
  ok = p.putUChar("bright", s.brightness) > 0 && ok;
  ok = p.putUChar("timeout", s.screenTimeout) > 0 && ok;
  ok = p.putUChar("endDive", s.endDiveAfter) > 0 && ok;
  ok = p.putUChar("sleep", s.sleepAfter) > 0 && ok;
  ok = p.putBool("flip", s.flipScreen) > 0 && ok;
  ok = p.putUChar("sensor", s.sensorDirection) > 0 && ok;
  ok = p.putUShort("sender", s.pairedSender) > 0 && ok;
  ok = p.putBool("long", s.longRange) > 0 && ok;
  p.end();
  return ok;
}

CompassCalibration compassLoad() {
  CompassCalibration c;
  Preferences p;
  if (!p.begin(SPACE, true)) return c;
  if (p.getBytesLength("compass") == sizeof(c)) p.getBytes("compass", &c, sizeof(c));
  p.end();
  return c;
}

bool compassSave(const CompassCalibration &c) {
  Preferences p;
  if (!p.begin(SPACE, false)) return false;
  bool ok = p.putBytes("compass", &c, sizeof(c)) == sizeof(c);
  p.end();
  return ok;
}

AttitudeZero zeroLoad() {
  AttitudeZero zero;
  Preferences p;
  if (!p.begin(SPACE, true)) return zero;
  // Before forward was added it was shorter, with the same start
  const size_t length = p.getBytesLength("zero");
  if (length == sizeof(zero) || length == offsetof(AttitudeZero, forward)) p.getBytes("zero", &zero, sizeof(zero));
  p.end();
  return zero;
}

bool zeroSave(const AttitudeZero &zero) {
  Preferences p;
  if (!p.begin(SPACE, false)) return false;
  bool ok = p.putBytes("zero", &zero, sizeof(zero)) == sizeof(zero);
  p.end();
  return ok;
}

bool arrowCheckOnce() {
  Preferences p;
  if (!p.begin(SPACE, false)) return false;
  const bool first = !p.isKey("arrowCheck");
  if (first) p.putBool("arrowCheck", true);
  p.end();
  return first;
}

SimulatorMode simulatorLoad() {
  Preferences p;
  if (!p.begin(SPACE, true)) return SimulatorOff;
  uint8_t mode = p.getUChar("sim", SimulatorOff);
  p.end();
  return mode < SimulatorModeCount ? (SimulatorMode)mode : SimulatorOff;
}

bool simulatorSave(SimulatorMode mode) {
  Preferences p;
  if (!p.begin(SPACE, false)) return false;
  bool ok = p.putUChar("sim", mode) > 0;
  p.end();
  return ok;
}

bool depthFittedLoad() {
  Preferences p;
  if (!p.begin(SPACE, true)) return false;
  bool fitted = p.getBool("depth", false);
  p.end();
  return fitted;
}

bool depthFittedSave(bool fitted) {
  Preferences p;
  if (!p.begin(SPACE, false)) return false;
  bool ok = p.putBool("depth", fitted) > 0;
  p.end();
  return ok;
}

float surfaceLoad() {
  Preferences p;
  if (!p.begin(SPACE, true)) return 0;
  float mbar = p.getFloat("surface", 0);
  p.end();
  return mbar;
}

bool surfaceSave(float mbar) {
  Preferences p;
  if (!p.begin(SPACE, false)) return false;
  bool ok = p.putFloat("surface", mbar) > 0;
  p.end();
  return ok;
}
