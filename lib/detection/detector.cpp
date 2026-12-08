// detector.cpp - see detector.h for the algorithm description.

#include "detector.h"

#include <cmath>

float horizontalMagnitude(float ax, float ay) {
  return std::sqrt(ax * ax + ay * ay);
}

QuakeDetector::QuakeDetector(const DetectorConfig& config) : config_(config) {
  staSamples_ = config_.staSeconds * config_.sampleRateHz;
  ltaSamples_ = config_.ltaSeconds * config_.sampleRateHz;
  shakeSamples_ = config_.shakeWindowSeconds * config_.sampleRateHz;
  sustainSamples_ =
      static_cast<uint32_t>(config_.sustainSeconds * config_.sampleRateHz);
  // The LTA needs about one full window before it describes the background
  warmupSamples_ = static_cast<uint32_t>(ltaSamples_);

  state_ = QuakeState::Normal;
  samplesSeen_ = 0;
  activeSamples_ = 0;
  sta_ = 0.0f;
  lta_ = 0.0f;
  ratio_ = 0.0f;
  shakeFraction_ = 0.0f;
  peakG_ = 0.0f;
}

QuakeState QuakeDetector::update(float h) {
  // 1. Update the averages
  if (samplesSeen_ == 0) {
    // Start both averages at the first value instead of 0
    sta_ = h;
    lta_ = h;
  }
  sta_ += (h - sta_) / staSamples_;

  // Freeze the LTA only while all trigger conditions hold (Warning; Alarm is
  // latched anyway), so the earthquake itself does not raise the "background"
  // level and hide its own trigger. In Normal the LTA always follows: a small
  // lasting change of the resting level (too weak to pass the amplitude
  // floor) is absorbed instead of locking the ratio high forever.
  if (state_ == QuakeState::Normal) {
    lta_ += (h - lta_) / ltaSamples_;
  }

  const float ltaSafe = (lta_ > config_.ltaFloorG) ? lta_ : config_.ltaFloorG;
  ratio_ = sta_ / ltaSafe;

  // Shake fraction: moving average of "was this sample above the threshold?"
  const float above = (h >= config_.minAmplitudeG) ? 1.0f : 0.0f;
  shakeFraction_ += (above - shakeFraction_) / shakeSamples_;

  samplesSeen_++;

  // 2. Alarm is latched: only reset() leaves it. Keep tracking the peak.
  if (state_ == QuakeState::Alarm) {
    if (h > peakG_) {
      peakG_ = h;
    }
    return state_;
  }

  // 3. No decisions until the LTA has warmed up
  if (!isWarmedUp()) {
    return state_;
  }

  // 4. Check the three conditions and how long they have held
  const bool active = ratio_ >= config_.triggerRatio &&
                      sta_ >= config_.minAmplitudeG &&
                      shakeFraction_ >= config_.minShakeFraction;

  if (active) {
    activeSamples_++;
    if (h > peakG_) {
      peakG_ = h;
    }
    state_ = (activeSamples_ >= sustainSamples_) ? QuakeState::Alarm
                                                 : QuakeState::Warning;
  } else {
    // Any interruption starts the sustain timer over
    activeSamples_ = 0;
    peakG_ = 0.0f;
    state_ = QuakeState::Normal;
  }
  return state_;
}

void QuakeDetector::reset() {
  state_ = QuakeState::Normal;
  activeSamples_ = 0;
  peakG_ = 0.0f;
}
