// sensor.cpp - see sensor.h.

#include "sensor.h"

namespace {
// MPU6050 register addresses (from the MPU-6000/6050 register map)
constexpr uint8_t REG_SMPLRT_DIV = 0x19;    // sample rate divider
constexpr uint8_t REG_CONFIG = 0x1A;        // digital low-pass filter
constexpr uint8_t REG_ACCEL_CONFIG = 0x1C;  // accelerometer range
constexpr uint8_t REG_ACCEL_XOUT_H = 0x3B;  // first of 6 acceleration bytes
constexpr uint8_t REG_PWR_MGMT_1 = 0x6B;    // power / sleep control
constexpr uint8_t REG_WHO_AM_I = 0x75;      // identity register

constexpr float COUNTS_PER_G = 16384.0f;  // valid for the +-2 g range
}  // namespace

Mpu6050::Mpu6050(TwoWire& wire, uint8_t address)
    : wire_(wire), address_(address) {}

bool Mpu6050::writeRegister(uint8_t reg, uint8_t value) {
  wire_.beginTransmission(address_);
  wire_.write(reg);
  wire_.write(value);
  return wire_.endTransmission() == 0;  // 0 = success
}

bool Mpu6050::begin() {
  // Check that a chip answers on the bus. Genuine chips report 0x68; some
  // clones report other values, so we only require that the read works.
  wire_.beginTransmission(address_);
  wire_.write(REG_WHO_AM_I);
  if (wire_.endTransmission(false) != 0) {
    return false;
  }
  if (wire_.requestFrom(address_, static_cast<uint8_t>(1)) != 1) {
    return false;
  }
  wire_.read();

  return writeRegister(REG_PWR_MGMT_1, 0x01) &&    // wake up, use gyro clock
         writeRegister(REG_CONFIG, 0x03) &&        // low-pass filter ~44 Hz
         writeRegister(REG_SMPLRT_DIV, 9) &&       // 1 kHz / (1 + 9) = 100 Hz
         writeRegister(REG_ACCEL_CONFIG, 0x00);    // +-2 g range
}

bool Mpu6050::read(Vec3& out) {
  // Ask for 6 bytes starting at ACCEL_XOUT_H: X high, X low, Y high, Y low,
  // Z high, Z low. Each axis is a signed 16-bit number.
  wire_.beginTransmission(address_);
  wire_.write(REG_ACCEL_XOUT_H);
  if (wire_.endTransmission(false) != 0) {
    return false;
  }
  if (wire_.requestFrom(address_, static_cast<uint8_t>(6)) != 6) {
    return false;
  }
  int16_t raw[3];
  for (int i = 0; i < 3; i++) {
    const uint8_t high = wire_.read();
    const uint8_t low = wire_.read();
    raw[i] = static_cast<int16_t>((high << 8) | low);
  }
  out.x = raw[0] / COUNTS_PER_G;
  out.y = raw[1] / COUNTS_PER_G;
  out.z = raw[2] / COUNTS_PER_G;
  return true;
}
