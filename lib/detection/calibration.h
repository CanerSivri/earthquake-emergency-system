// calibration.h - removes the constant offset (gravity + sensor bias) from
// accelerometer readings.
//
// Plain C++ with no Arduino dependency, so it can be unit tested on a computer.
//
// Idea: at startup the device lies still. Everything the sensor measures then
// is constant offset: gravity (about 1 g on Z), a small tilt component on X/Y
// and the sensor's own bias. We average N samples per axis and later subtract
// that average from every reading, so a device at rest reads about (0, 0, 0).
// We also compute the standard deviation; if it is large, the device was
// moving during calibration and the result should not be trusted.

#pragma once

struct Vec3 {
  float x;
  float y;
  float z;
};

class Calibrator {
 public:
  // samplesNeeded: how many readings to average (e.g. 200 = 2 s at 100 Hz).
  // maxStdDevG:    largest per-axis standard deviation (in g) still accepted
  //                as "the device was still".
  explicit Calibrator(int samplesNeeded, float maxStdDevG = 0.02f);

  // Forget all samples and start a new calibration.
  void reset();

  // Feed one raw reading (in g). Ignored once enough samples are collected.
  void addSample(const Vec3& raw);

  // True once samplesNeeded readings were collected.
  bool isDone() const;

  // True if done and the device stayed still (std. deviation small enough).
  bool isStable() const;

  // Mean of the collected readings = the offset to subtract.
  Vec3 offset() const;

  // Per-axis standard deviation of the collected readings.
  Vec3 stdDev() const;

  // Returns raw - offset: the reading with gravity and bias removed.
  Vec3 apply(const Vec3& raw) const;

 private:
  int samplesNeeded_;
  float maxStdDevG_;
  int count_;
  // Sums in double so that adding hundreds of samples loses no precision
  double sum_[3];
  double sumSquares_[3];
};
