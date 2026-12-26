/*
  DpvAttitude.h - Heading, roll and pitch from a 9 axis motion sensor, and the
  compass calibration. No Arduino dependency, so it can be tested on a PC.

  All vectors are in the handset's frame: x forward, y right, z down.
*/
#ifndef DpvAttitude_h
#define DpvAttitude_h

#include <stdint.h>

struct Vec3 {
  float x = 0, y = 0, z = 0;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
float length(Vec3 v);
Vec3 normalised(Vec3 v);

// Which way the motion sensor's printed Y arrow points in the housing, seen from
// above with the chip side up. In quarter turns clockwise.
enum SensorDirection : uint8_t { SensorYForward, SensorYRight, SensorYBack, SensorYLeft, SensorDirectionCount };
// From the frame of a sensor with Y forward to the handset's
Vec3 turned(Vec3 v, SensorDirection y);

// The handset's attitude when it was zeroed: which way was down, in the frame of a
// sensor with Y forward. So it stays right when the setting for the arrow is changed.
struct AttitudeZero {
  bool valid = false;
  Vec3 down = {0, 0, 1};
  // Which way was forward, from lifting the nose. All 0 if that wasn't done: then the setting
  // for the arrow says it.
  Vec3 forward;
  bool knowsForward() const { return valid && dot(forward, forward) > 0.9f && dot(forward, forward) < 1.1f; }
};

// Turns the sensor's frame into one that is level when the handset was zeroed. Used
// on every reading, so the heading's tilt compensation is right too.
class Levelling {
  public:
    Levelling() {}
    Levelling(const AttitudeZero &zero, SensorDirection y);
    Vec3 apply(Vec3 v) const { return {dot(v, _forward), dot(v, _right), dot(v, _down)}; }

  private:
    Vec3 _forward = {1, 0, 0}, _right = {0, 1, 0}, _down = {0, 0, 1};
};

// Measures an AttitudeZero. First which way is down, averaged over 2 seconds held level. Then
// the nose is lifted 20 degrees or more and held for a second, which shows where forward is.
class ZeroCapture {
  public:
    enum Step : uint8_t { Off, Level, Lift };
    static const uint32_t LEVEL_MS = 2000, HOLD_MS = 1000, LIFT_MS = 20000;
    void start(uint32_t now);
    Step step() const { return _step; }
    void stop() { _step = Off; }
    // accel is in the frame of a sensor with Y forward. True once, when it ends. Then
    // result.valid is false if it was moved while level, and result.knowsForward() is false
    // if the nose wasn't lifted in time.
    bool add(Vec3 accel, uint32_t now, AttitudeZero &result);

  private:
    Step _step = Off;
    bool _moved = false;
    uint32_t _startedAt = 0, _heldSince = 0;
    int _count = 0;
    Vec3 _first, _sum;
    AttitudeZero _level;
};

struct CompassCalibration {
  bool valid = false;
  Vec3 offset;            // Steady field of the handset itself, in milligauss
  Vec3 scale = {1, 1, 1};
  Vec3 apply(Vec3 raw) const;
};

// Collects the largest and smallest reading on each axis while the handset is
// turned in every direction
class CompassCalibrator {
  public:
    static const uint32_t DURATION_MS = 30000;
    void start(uint32_t now);
    bool running() const { return _running; }
    int secondsLeft(uint32_t now) const;
    void add(Vec3 raw);
    // True once, when time is up. result.valid says whether it was turned enough.
    bool finish(uint32_t now, CompassCalibration &result);

  private:
    bool _running = false;
    uint32_t _startedAt = 0;
    bool _any = false;
    Vec3 _min, _max;
};

// Notices when the handset is moved, turned or knocked. Compares with the reading
// at the last movement, so the sensor's own steady errors don't matter.
class MovementDetector {
  public:
    // accel in g, gyro in rad/s. True if it moved. The first reading counts too.
    bool moved(Vec3 accel, Vec3 gyro);

  private:
    bool _started = false;
    Vec3 _accel, _gyro;
};

class DpvAttitude {
  public:
    void reset() { *this = DpvAttitude(); }
    // accel in g (reads +1 upwards at rest), gyro in rad/s, mag calibrated
    void update(Vec3 accel, Vec3 gyro, Vec3 mag, float dt);

    float roll() const;     // Degrees, right side down is positive
    float pitch() const;    // Degrees, nose up is positive
    float heading() const;  // Degrees magnetic, 0 to 360

    // +1 or -1 once enough movement has shown which way the gyro counts, or 0
    int gyroSign() const { return _gyroSign; }

  private:
    void learnGyroSign(Vec3 downNow, Vec3 predicted);

    bool _started = false;
    Vec3 _down, _mag, _lastDown, _gyroBias;
    int _gyroSign = 0;
    float _agreement = 0;
    float _movement = 0;
};

#endif
