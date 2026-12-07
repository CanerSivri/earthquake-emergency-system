// sensor.h - MPU6050 accelerometer driver (only the accelerometer is used).
//
// Talks to the chip directly over I2C by writing and reading its registers,
// without an external library, so every step is visible:
//   1. wake the chip up (it starts in sleep mode)
//   2. choose the +-2 g range (most sensitive, 16384 counts per g)
//   3. enable the internal low-pass filter (~44 Hz) to reduce noise
//   4. set the internal sample rate to 100 Hz
// Reading returns the three axes converted to g.

#pragma once

#include <Wire.h>

#include "calibration.h"  // for Vec3

class Mpu6050 {
 public:
  // address: 0x68 when AD0 is unconnected/low (our module), 0x69 when high
  explicit Mpu6050(TwoWire& wire, uint8_t address = 0x68);

  // Configure the chip. Returns false if it does not answer.
  bool begin();

  // Read the latest acceleration (g). Returns false on an I2C error.
  bool read(Vec3& out);

 private:
  bool writeRegister(uint8_t reg, uint8_t value);

  TwoWire& wire_;
  uint8_t address_;
};
