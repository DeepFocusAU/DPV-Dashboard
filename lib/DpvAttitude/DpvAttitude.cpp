#include "DpvAttitude.h"
#include <math.h>

static const float DEGREES = 57.29578f;
static const float SETTLE_WITH_GYRO_S = 1.0f;
static const float SETTLE_WITHOUT_GYRO_S = 0.25f;

float length(Vec3 v) { return sqrtf(dot(v, v)); }

Vec3 normalised(Vec3 v) {
  float l = length(v);
  return l > 1e-6f ? v * (1 / l) : v;
}

Vec3 turned(Vec3 v, SensorDirection y) {
  switch (y) {
    case SensorYRight: return {-v.y, v.x, v.z};
    case SensorYBack: return {-v.x, -v.y, v.z};
    case SensorYLeft: return {v.y, -v.x, v.z};
    default: return v;
  }
}

Levelling::Levelling(const AttitudeZero &zero, SensorDirection y) {
  const float size = length(zero.down);
  if (!zero.valid || !(size > 0.9f && size < 1.1f)) return;  // Also refuses NAN
  _down = turned(normalised(zero.down), y);
  // Forward stays where the sensor's forward axis points over the ground, so zeroing
  // doesn't turn the heading. Tilted more than 45 degrees that axis points mostly up or
  // down, and the chip's top or bottom shows better where forward is.
  Vec3 axis = {1, 0, 0};
  if (fabsf(_down.x) > 0.7071f) axis = {0, 0, _down.x < 0 ? 1.0f : -1.0f};
  _forward = normalised(axis - _down * dot(axis, _down));
  _right = cross(_down, _forward);
}

void ZeroCapture::start(uint32_t now) {
  *this = ZeroCapture();
  _running = true;
  _startedAt = now;
}

void ZeroCapture::add(Vec3 accel) {
  if (!_running) return;
  const float g = length(accel);
  Vec3 down = normalised(accel * -1);
  if (!_count++) _first = down;
  _sum = _sum + down;
  if (g < 0.8f || g > 1.2f || dot(down, _first) < 0.985f) _moved = true;  // 10 degrees, for a boat or a hand
}

bool ZeroCapture::finish(uint32_t now, AttitudeZero &result) {
  if (!_running || now - _startedAt < DURATION_MS) return false;
  _running = false;
  result = AttitudeZero();
  if (_moved || _count < 20) return true;
  result.down = normalised(_sum);
  result.valid = true;
  return true;
}

Vec3 CompassCalibration::apply(Vec3 raw) const {
  Vec3 v = raw - offset;
  return {v.x * scale.x, v.y * scale.y, v.z * scale.z};
}

void CompassCalibrator::start(uint32_t now) {
  _running = true;
  _startedAt = now;
  _any = false;
}

int CompassCalibrator::secondsLeft(uint32_t now) const {
  uint32_t elapsed = now - _startedAt;
  return elapsed >= DURATION_MS ? 0 : (int)((DURATION_MS - elapsed + 999) / 1000);
}

void CompassCalibrator::add(Vec3 r) {
  if (!_running) return;
  if (!_any) {
    _min = _max = r;
    _any = true;
  }
  _min = {fminf(_min.x, r.x), fminf(_min.y, r.y), fminf(_min.z, r.z)};
  _max = {fmaxf(_max.x, r.x), fmaxf(_max.y, r.y), fmaxf(_max.z, r.z)};
}

bool CompassCalibrator::finish(uint32_t now, CompassCalibration &result) {
  if (!_running || now - _startedAt < DURATION_MS) return false;
  _running = false;
  result = CompassCalibration();
  Vec3 half = (_max - _min) * 0.5f;
  float average = (half.x + half.y + half.z) / 3;
  float smallest = fminf(half.x, fminf(half.y, half.z));
  // The Earth's field is 250 to 650 mG. A full turn on every axis shows most of
  // it on each, and the three should be similar.
  if (!_any || smallest < 180 || average > 900 || smallest < average * 0.6f) return true;
  result.offset = (_max + _min) * 0.5f;
  result.scale = {average / half.x, average / half.y, average / half.z};
  result.valid = true;
  return true;
}

void DpvAttitude::learnGyroSign(Vec3 downNow, Vec3 predicted) {
  _agreement += dot(downNow - _lastDown, predicted);
  _movement += dot(predicted, predicted);
  if (_movement < 0.02f) return;  // About a second of deliberate movement
  float match = _agreement / _movement;
  if (match > 0.5f) _gyroSign = 1;
  if (match < -0.5f) _gyroSign = -1;
  _agreement = _movement = 0;
}

void DpvAttitude::update(Vec3 accel, Vec3 gyro, Vec3 mag, float dt) {
  float g = length(accel);
  bool steady = g > 0.7f && g < 1.3f;  // Otherwise it is being shaken or bumped
  Vec3 downNow = normalised(accel * -1);
  Vec3 magNow = normalised(mag);

  if (!_started) {
    if (!steady) return;
    _down = _lastDown = downNow;
    _mag = magNow;
    _gyroBias = gyro;
    if (length(gyro) > 0.2f) _gyroBias = Vec3();  // Moving at start up
    _started = true;
    return;
  }

  Vec3 rate = gyro - _gyroBias;
  if (length(rate) < 0.05f) _gyroBias = _gyroBias + rate * (dt / 5);

  Vec3 turnDown = cross(_down, rate) * dt;
  Vec3 turnMag = cross(_mag, rate) * dt;
  if (_gyroSign == 0 && steady && length(rate) > 0.3f) learnGyroSign(downNow, turnDown);
  _lastDown = downNow;
  _down = _down + turnDown * (float)_gyroSign;
  _mag = _mag + turnMag * (float)_gyroSign;

  float k = dt / ((_gyroSign ? SETTLE_WITH_GYRO_S : SETTLE_WITHOUT_GYRO_S) + dt);
  if (steady) _down = _down + (downNow - _down) * k;
  _mag = _mag + (magNow - _mag) * k;
  _down = normalised(_down);
  _mag = normalised(_mag);
}

float DpvAttitude::roll() const { return atan2f(_down.y, _down.z) * DEGREES; }

float DpvAttitude::pitch() const { return asinf(fmaxf(-1, fminf(1, -_down.x))) * DEGREES; }

float DpvAttitude::heading() const {
  Vec3 east = cross(_down, _mag);
  Vec3 north = cross(east, _down);
  float h = atan2f(east.x, north.x) * DEGREES;
  return h < 0 ? h + 360 : h;
}

static const float MOVED_G = 0.05f;             // Also a tilt of about 3 degrees
static const float MOVED_RAD_PER_SECOND = 0.05f;
static const float WORKING_G = 0.5f;            // A sensor that lost its setup reads 0

bool MovementDetector::moved(Vec3 accel, Vec3 gyro) {
  bool still = _started && length(accel) > WORKING_G && length(accel - _accel) < MOVED_G &&
               length(gyro - _gyro) < MOVED_RAD_PER_SECOND;
  if (still) return false;
  _started = true;
  _accel = accel;
  _gyro = gyro;
  return true;
}
