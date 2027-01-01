/*
  Sensors.h - Depth sensor (Blue Robotics Bar30 or Bar02) and motion sensor
  (Adafruit LSM9DS1). Each can have its own I2C bus, or they can share one, so
  one background task reads both, 50 times a second for motion and about 8 times a second for depth.
*/
#ifndef Sensors_h
#define Sensors_h

#include <DpvAttitude.h>

struct SensorData {
  bool depthValid = false;  // False if the sensor is missing or stopped answering
  float depth = 0;          // Metres below the surface pressure, 0 until that is decided
  float pressure = 0;       // Millibar, including the air above
  float surfacePressure = 0;  // Millibar, 0 until it is measured
  float waterTemperature = 0;

  bool motionValid = false;
  uint32_t movements = 0;   // Goes up each time the handset moves
  float roll = 0;
  float pitch = 0;
  float heading = 0;        // Only right if the compass is calibrated
  bool compassCalibrated = false;
  bool calibrating = false;
  int calibrationSeconds = 0;
};

// savedSurface is the last surface pressure measured, for starting under water
void sensorsBegin(bool freshWater, const CompassCalibration &compass, float savedSurface);
void sensorsSetWater(bool freshWater);
void sensorsSetDirection(SensorDirection yArrow);  // Of the motion sensor. Keeps the compass calibration.
void sensorsSetZero(const AttitudeZero &zero);  // Which attitude reads level. Not valid = the sensor's own.
// Zeroes the attitude it is held in for the next 2 seconds, then waits for the nose to be lifted
void sensorsStartZero();
ZeroCapture::Step sensorsZeroStep();
bool sensorsTakeZero(AttitudeZero &result);  // True once when it ends. result.valid is false if it failed.
void sensorsStartCompassCalibration();
// True once when a calibration ends. result.valid is false if it failed, and the
// previous calibration is then still in use.
bool sensorsTakeCalibration(CompassCalibration &result);
SensorData sensorsRead();
void sensorsSleep();  // Stops reading and turns the motion sensor off, until a restart

#endif
