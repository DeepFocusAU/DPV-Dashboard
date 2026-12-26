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
