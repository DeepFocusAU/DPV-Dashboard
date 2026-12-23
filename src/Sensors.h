/*
  Sensors.h - Depth sensor (Blue Robotics Bar30 or Bar02) and motion sensor
  (Adafruit LSM9DS1). Both are on one I2C bus, so one background task reads
  both, 50 times a second for motion and about 8 times a second for depth.
*/
#ifndef Sensors_h
#define Sensors_h

#include <DpvAttitude.h>

struct SensorData {
  bool depthValid = false;  // False if the sensor is missing or stopped answering
  float depth = 0;          // Metres
  float pressure = 0;       // Millibar, including the air above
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

void sensorsBegin(bool freshWater, const CompassCalibration &compass);
void sensorsSetWater(bool freshWater);
void sensorsStartCompassCalibration();
// True once when a calibration ends. result.valid is false if it failed, and the
// previous calibration is then still in use.
bool sensorsTakeCalibration(CompassCalibration &result);
SensorData sensorsRead();
void sensorsSleep();  // Stops reading and turns the motion sensor off, until a restart

#endif
