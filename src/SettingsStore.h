#ifndef SettingsStore_h
#define SettingsStore_h

#include <DpvAttitude.h>
#include <DpvSettings.h>

DpvSettings settingsLoad();
bool settingsSave(const DpvSettings &s);
// Switches to another DPV, bringing back what was saved for it
void settingsSelectDpv(DpvSettings &s, uint16_t sender);
CompassCalibration compassLoad();
bool compassSave(const CompassCalibration &c);
AttitudeZero zeroLoad();
bool zeroSave(const AttitudeZero &zero);
// True once in the life of the handset's saved settings, see main.cpp
bool arrowCheckOnce();
SimulatorMode simulatorLoad();
bool simulatorSave(SimulatorMode mode);
bool depthFittedLoad();  // Whether this handset has a depth sensor
bool depthFittedSave(bool fitted);
float surfaceLoad();  // Millibar, 0 if never saved
bool surfaceSave(float mbar);

#endif
