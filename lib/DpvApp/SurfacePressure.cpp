#include "SurfacePressure.h"

// Air is about 600 mbar at 4200 m. The highest allows for a strong high at sea
// level (1045) and a sensor reading 40 too high.
static const float LOWEST_AIR = 600;
static const float HIGHEST_AIR = 1085;
static const uint32_t WATCH_MS = 10000;
static const float STEADY = 3;      // Millibar, which is 3 cm of water
// The most it can rise in total. A descent too slow to notice then still starts a
// dive by 0.6 m, and depth never reads more than 10 cm short because of it.
static const float MOST_RISE = 10;

// 2 m of water. Readings are about 0.1 s apart, so no diver moves this far between them.
static const float BIGGEST_STEP = 200;

bool PressureCheck::believable(float mbar) {
  float step = mbar - _last;
  bool near = _any && step < BIGGEST_STEP && step > -BIGGEST_STEP;
  _any = true;
  _last = mbar;
  return near;
}

static bool couldBeAir(float mbar) { return mbar >= LOWEST_AIR && mbar <= HIGHEST_AIR; }

SurfacePressure::SurfacePressure(float saved) : _surface(couldBeAir(saved) ? saved : SEA_LEVEL) {}

void SurfacePressure::measure(float mbar) {
  _surface = mbar;
  if (mbar < _lowestSurface) _lowestSurface = mbar;
  _measured = true;
}

void SurfacePressure::update(float mbar, uint32_t now) {
  if (!_watching) {
    _watching = true;
    _since = now;
    _lowest = _highest = mbar;
  }
  if (mbar < _lowest) _lowest = mbar;
  if (mbar > _highest) _highest = mbar;

  // Certainly under water, so don't wait to show the depth
  bool underWater = !_decided && mbar > HIGHEST_AIR;
  if (!underWater && now - _since < WATCH_MS) return;
  _watching = false;

  bool steady = _highest - _lowest <= STEADY;
  if (!_decided) {
    _decided = true;
    if (steady && couldBeAir(_highest)) measure(_highest);
    // The surface can't be higher than anything measured
    else if (couldBeAir(_lowest) && _lowest < _surface) _surface = _lowest;
    _lowestSurface = _surface;
    return;
  }
  // Follows the weather and altitude. Going down is always right, as nothing under
  // water is below the surface pressure. Going up could be the handset under
  // water, so only a little.
  bool lower = _highest < _surface;
  bool slightlyHigher = steady && _highest <= _lowestSurface + MOST_RISE;
  if ((lower || slightlyHigher) && couldBeAir(_highest)) measure(_highest);
}
