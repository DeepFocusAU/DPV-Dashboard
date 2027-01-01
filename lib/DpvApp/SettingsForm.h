/*
  SettingsForm.h - The handset's settings for its web page. The same ones as in its settings menu,
  with the same limits. Has no Arduino dependency.
*/
#ifndef SettingsForm_h
#define SettingsForm_h

#include <DpvForm.h>
#include "DpvSettings.h"

// lora: has a LoRa radio, so a range to choose
std::string settingsForm(const DpvSettings &settings, SimulatorMode simulator, bool lora, bool attitudeZeroed, bool attitudeForward);

// Changes the settings named in values, or none of them if any is not possible. Returns what is wrong, or nothing.
std::string settingsFormSave(const DpvFormValues &values, DpvSettings &settings, SimulatorMode &simulator,
                             ZeroAction &zero);

#endif
