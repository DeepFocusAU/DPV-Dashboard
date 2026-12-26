// Minimal driver for the LSM9DS1 on I2C, in the chip's own right handed frame:
// z out of the top of the chip.
#ifndef Lsm9ds1_h
#define Lsm9ds1_h

#include <DpvAttitude.h>

bool lsm9ds1Begin();
bool lsm9ds1Sleep();  // Until the next lsm9ds1Begin(). False if the sensor did not answer.
// accel in g, gyro in rad/s, mag in milligauss. False if the sensor did not answer.
bool lsm9ds1Read(Vec3 &accel, Vec3 &gyro, Vec3 &mag);

#endif
