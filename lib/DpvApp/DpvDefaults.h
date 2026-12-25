/*
  DpvDefaults.h - The list of known DPVs. Choosing one fills in the settings, which can then be
  changed: only the settings are used, apart from the shape of the DPV's power curve below.
*/
#ifndef DpvDefaults_h
#define DpvDefaults_h

#include "DpvSettings.h"

struct DpvDefault {
  uint8_t id;  // Saved, so never reused
  const char *maker, *name;
  BatteryType battery;
  uint8_t cells;
  uint16_t capacityWh;
  // Single, then doubles
  uint16_t cruiseWatts[2], maxWatts[2];
  uint16_t use[2], maxUse[2];  // Tenths of a Wh per 100 m, at cruise and at max
};

int dpvDefaultCount();
const DpvDefault &dpvDefault(int index);
int dpvDefaultFind(uint8_t id);  // -1 if it is not in the list

// Stepping through the list by maker, then by that maker's models. -1 is no DPV, after the last maker.
int dpvDefaultNextMaker(int index);
int dpvDefaultNextModel(int index);

void dpvDefaultApply(DpvProfile &profile, const DpvDefault &dpv);

// Wh per 100 m at full power, 0 if not known. The list's figure, moved by how the diver's own
// settings differ from it. Without one, from the cruise figures alone.
float dpvUseAtMax(const DpvProfile &profile, bool doubles);

#endif
