#include "DpvDefaults.h"
#include <math.h>
#include <string.h>
#include "DpvList.h"

int dpvDefaultCount() { return DPV_LIST_COUNT; }
const DpvDefault &dpvDefault(int index) { return DPV_LIST[index]; }

int dpvDefaultFind(uint8_t id) {
  for (int i = 0; i < DPV_LIST_COUNT; i++) if (id && DPV_LIST[i].id == id) return i;
  return -1;
}

static int firstOfMaker(int index) {
  for (int i = 0; i < index; i++) if (!strcmp(DPV_LIST[i].maker, DPV_LIST[index].maker)) return i;
  return index;
}

int dpvDefaultNextMaker(int index) {
  // A maker's models need not be together in the list
  for (int i = index < 0 ? 0 : firstOfMaker(index) + 1; i < DPV_LIST_COUNT; i++) if (firstOfMaker(i) == i) return i;
  return -1;
}

int dpvDefaultNextModel(int index) {
  if (index < 0) return index;
  for (int i = 1; i < DPV_LIST_COUNT; i++) {
    int next = (index + i) % DPV_LIST_COUNT;
    if (!strcmp(DPV_LIST[next].maker, DPV_LIST[index].maker)) return next;
  }
  return index;
}

void dpvDefaultApply(DpvProfile &p, const DpvDefault &d) {
  p.defaultId = d.id;
  p.battery = d.battery;
  p.cells = d.cells;
  p.capacityWh = d.capacityWh;
  for (int i = 0; i < 2; i++) {
    p.cruiseWatts[i] = d.cruiseWatts[i];
    p.maxWatts[i] = d.maxWatts[i];
    p.use[i] = d.use[i];
  }
}

float dpvUseAtMax(const DpvProfile &p, bool doubles) {
  float use = p.use[doubles] / 10.0f, cruise = p.cruiseWatts[doubles], most = p.wattsAtMax(doubles);
  if (use <= 0 || cruise <= 0 || most <= 0) return 0;
  // Power goes up with the cube of speed, so energy over a distance with power to the 2/3
  int listed = dpvDefaultFind(p.defaultId);
  if (listed < 0) return use * powf(most / cruise, 2 / 3.0f);
  const DpvDefault &d = DPV_LIST[listed];
  float ratio = most / cruise * d.cruiseWatts[doubles] / d.maxWatts[doubles];
  return d.maxUse[doubles] / 10.0f * use * 10 / d.use[doubles] * powf(ratio, 2 / 3.0f);
}
