#include "SettingsStore.h"
#include <Preferences.h>

static const char *const SPACE = "dpv";

DpvSettings settingsLoad() {
  DpvSettings s;
  Preferences p;
  if (!p.begin(SPACE, true)) return s;  // Nothing saved yet
  s.capacityWh = p.getUShort("capacity", s.capacityWh);
  s.whPer100mSingle = p.getUChar("single", s.whPer100mSingle);
  s.whPer100mDoubles = p.getUChar("doubles", s.whPer100mDoubles);
  s.doubles = p.getBool("mode", s.doubles);
  s.freshWater = p.getBool("fresh", s.freshWater);
  s.imperial = p.getBool("imperial", s.imperial);
  s.brightness = constrain(p.getUChar("bright", s.brightness), 1, 4);
  s.screenTimeout = p.getUChar("timeout", s.screenTimeout) % SCREEN_TIMEOUT_COUNT;
  s.sleepAfter = p.getUChar("sleep", s.sleepAfter) % SLEEP_COUNT;
  s.flipScreen = p.getBool("flip", s.flipScreen);
  s.pairedSender = p.getUShort("sender", s.pairedSender);
  p.end();
  return s;
}

bool settingsSave(const DpvSettings &s) {
  Preferences p;
  if (!p.begin(SPACE, false)) return false;
  bool ok = p.putUShort("capacity", s.capacityWh) > 0;
  ok = p.putUChar("single", s.whPer100mSingle) > 0 && ok;
  ok = p.putUChar("doubles", s.whPer100mDoubles) > 0 && ok;
  ok = p.putBool("mode", s.doubles) > 0 && ok;
  ok = p.putBool("fresh", s.freshWater) > 0 && ok;
  ok = p.putBool("imperial", s.imperial) > 0 && ok;
  ok = p.putUChar("bright", s.brightness) > 0 && ok;
  ok = p.putUChar("timeout", s.screenTimeout) > 0 && ok;
  ok = p.putUChar("sleep", s.sleepAfter) > 0 && ok;
  ok = p.putBool("flip", s.flipScreen) > 0 && ok;
  ok = p.putUShort("sender", s.pairedSender) > 0 && ok;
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
