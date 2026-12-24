/*
  SurfacePressure.h - Works out the air pressure at the surface, which is zero
  depth. It changes with weather and altitude, and each sensor reads a little
  differently. No Arduino dependency, so it can be tested on a PC.

  The first 10 seconds after a start decide it, if they are steady, as they are in
  air. A handset that starts under water uses the last one measured instead.
*/
#ifndef SurfacePressure_h
#define SurfacePressure_h

#include <stdint.h>

// The sensor's readings carry no check, so a bad connection can give a wild one
// that would start a dive. Only believes a reading that is near the one before.
class PressureCheck {
  public:
    void lost() { _any = false; }
    bool believable(float mbar);

  private:
    bool _any = false;
    float _last = 0;
};

class SurfacePressure {
  public:
    static constexpr float SEA_LEVEL = 1013;

    // saved is the last one measured, in millibar. Ignored if it can't be right.
    explicit SurfacePressure(float saved = SEA_LEVEL);

    void update(float mbar, uint32_t now);  // With every reading
    void lost() { _watching = false; }      // The sensor stopped answering

    // False while deciding, for at most 10 seconds after the first reading
    bool decided() const { return _decided; }
    // True if it was measured since the start, so it is worth saving
    bool measured() const { return _measured; }
    float mbar() const { return _surface; }

  private:
    void measure(float mbar);

    float _surface;
    float _lowestSurface = 0;  // Since the start
    bool _decided = false;
    bool _measured = false;
    bool _watching = false;
    uint32_t _since = 0;
    float _lowest = 0;
    float _highest = 0;
};

#endif
