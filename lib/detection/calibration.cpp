// calibration.cpp - see calibration.h for the idea.

#include "calibration.h"

#include <cmath>

Calibrator::Calibrator(int samplesNeeded, float maxStdDevG)
    : samplesNeeded_(samplesNeeded), maxStdDevG_(maxStdDevG) {
  reset();
}

void Calibrator::reset() {
  count_ = 0;
  for (int i = 0; i < 3; i++) {
    sum_[i] = 0.0;
    sumSquares_[i] = 0.0;
  }
}

void Calibrator::addSample(const Vec3& raw) {
  if (isDone()) {
    return;
  }
  const float values[3] = {raw.x, raw.y, raw.z};
  for (int i = 0; i < 3; i++) {
    sum_[i] += values[i];
    sumSquares_[i] += static_cast<double>(values[i]) * values[i];
  }
  count_++;
}

bool Calibrator::isDone() const { return count_ >= samplesNeeded_; }

bool Calibrator::isStable() const {
  if (!isDone()) {
    return false;
  }
  const Vec3 sd = stdDev();
  return sd.x <= maxStdDevG_ && sd.y <= maxStdDevG_ && sd.z <= maxStdDevG_;
}

Vec3 Calibrator::offset() const {
  if (count_ == 0) {
    return {0.0f, 0.0f, 0.0f};
  }
  return {static_cast<float>(sum_[0] / count_),
          static_cast<float>(sum_[1] / count_),
          static_cast<float>(sum_[2] / count_)};
}

Vec3 Calibrator::stdDev() const {
  if (count_ == 0) {
    return {0.0f, 0.0f, 0.0f};
  }
  float result[3];
  for (int i = 0; i < 3; i++) {
    // Variance = mean of squares - square of mean
    const double mean = sum_[i] / count_;
    double variance = sumSquares_[i] / count_ - mean * mean;
    if (variance < 0.0) {
      variance = 0.0;  // tiny negative values can appear from rounding
    }
    result[i] = static_cast<float>(std::sqrt(variance));
  }
  return {result[0], result[1], result[2]};
}

Vec3 Calibrator::apply(const Vec3& raw) const {
  const Vec3 off = offset();
  return {raw.x - off.x, raw.y - off.y, raw.z - off.z};
}
