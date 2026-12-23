#ifndef SettingsStore_h
#define SettingsStore_h

#include <DpvAttitude.h>
#include <DpvSettings.h>

DpvSettings settingsLoad();
bool settingsSave(const DpvSettings &s);
CompassCalibration compassLoad();
bool compassSave(const CompassCalibration &c);

#endif
