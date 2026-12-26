#include "Lsm9ds1.h"
#include <Arduino.h>
#include <Wire.h>

static const uint8_t ADDRESS_AG = 0x6B;   // Accelerometer and gyro
static const uint8_t ADDRESS_MAG = 0x1E;
static const uint8_t WHO_AM_I = 0x0F;

static const float ACCEL_G = 0.000122f;                 // +-4 g
static const float GYRO_RAD = 0.0175f * 0.01745329f;    // +-500 degrees/s
static const float MAG_MILLIGAUSS = 0.14f;              // +-4 gauss

static bool writeRegister(uint8_t address, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

static bool readRegisters(uint8_t address, uint8_t reg, uint8_t *out, uint8_t count) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(address, count) != count) return false;
  for (uint8_t i = 0; i < count; i++) out[i] = Wire.read();
  return true;
}

// readRegisters() makes the Wire library log an error when nothing is connected
static bool answers(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

static Vec3 vector(const uint8_t *b, float scale) {
  return {(int16_t)(b[0] | b[1] << 8) * scale, (int16_t)(b[2] | b[3] << 8) * scale, (int16_t)(b[4] | b[5] << 8) * scale};
}

bool lsm9ds1Begin() {
  if (!answers(ADDRESS_AG) || !answers(ADDRESS_MAG)) return false;
  uint8_t id = 0;
  if (!readRegisters(ADDRESS_AG, WHO_AM_I, &id, 1) || id != 0x68) return false;
  if (!readRegisters(ADDRESS_MAG, WHO_AM_I, &id, 1) || id != 0x3D) return false;
  bool ok = writeRegister(ADDRESS_AG, 0x22, 0x44);          // CTRL_REG8: whole samples only, auto increment
  ok = writeRegister(ADDRESS_AG, 0x10, 0x68) && ok;         // CTRL_REG1_G: 119 Hz, 500 degrees/s
  ok = writeRegister(ADDRESS_AG, 0x20, 0x70) && ok;         // CTRL_REG6_XL: 119 Hz, 4 g
  ok = writeRegister(ADDRESS_MAG, 0x20, 0xFC) && ok;        // CTRL_REG1_M: temperature compensated, best x/y, 80 Hz
  ok = writeRegister(ADDRESS_MAG, 0x21, 0x00) && ok;        // CTRL_REG2_M: 4 gauss
  ok = writeRegister(ADDRESS_MAG, 0x22, 0x00) && ok;        // CTRL_REG3_M: continuous
  ok = writeRegister(ADDRESS_MAG, 0x23, 0x0C) && ok;        // CTRL_REG4_M: best z
  ok = writeRegister(ADDRESS_MAG, 0x24, 0x40) && ok;        // CTRL_REG5_M: whole samples only
  return ok;
}

bool lsm9ds1Sleep() {
  bool ok = writeRegister(ADDRESS_AG, 0x20, 0x00);    // CTRL_REG6_XL: off
  ok = writeRegister(ADDRESS_AG, 0x10, 0x00) && ok;   // CTRL_REG1_G: off
  ok = writeRegister(ADDRESS_MAG, 0x22, 0x03) && ok;  // CTRL_REG3_M: off
  return ok;
}

bool lsm9ds1Read(Vec3 &accel, Vec3 &gyro, Vec3 &mag) {
  uint8_t g[6], a[6], m[6];
  if (!readRegisters(ADDRESS_AG, 0x18, g, 6)) return false;
  if (!readRegisters(ADDRESS_AG, 0x28, a, 6)) return false;
  if (!readRegisters(ADDRESS_MAG, 0x28 | 0x80, m, 6)) return false;  // Top bit: auto increment
  accel = vector(a, ACCEL_G);
  gyro = vector(g, GYRO_RAD);
  mag = vector(m, MAG_MILLIGAUSS);

  // The accelerometer and gyro x axis is opposite to the magnetometer's, which
  // is the right handed one. Mirroring x reverses the rotations about y and z.
  // References disagree on the gyro's overall sign, so DpvAttitude works it out.
  accel.x = -accel.x;
  gyro.y = -gyro.y;
  gyro.z = -gyro.z;
  return true;
}
