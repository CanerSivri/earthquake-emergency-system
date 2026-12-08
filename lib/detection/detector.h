// detector.h - earthquake detection with the STA/LTA method.
//
// Plain C++ with no Arduino dependency, so it can be unit tested on a computer.
//
// Input: one sample per call of the horizontal acceleration magnitude
//        h = sqrt(ax^2 + ay^2) in g, after calibration (gravity removed).
//
// STA = short-term average of h (about the last 0.5 s): "how strong is the
//       shaking right now".
// LTA = long-term average of h (about the last 10 s): "how much background
//       vibration is normal here".
// Both are exponential moving averages: avg += (h - avg) / N. This needs no
// sample buffer and behaves like an average over roughly the last N samples.
//
// An earthquake is declared only when ALL of these hold continuously for
// sustainSeconds (2 s by default):
//   1. STA / LTA >= triggerRatio   -> shaking is much stronger than usual
//   2. STA >= minAmplitudeG        -> and strong in absolute terms, so tiny
//                                     changes in a very quiet room don't count
//   3. shake fraction >= minShakeFraction
//                                  -> h was above minAmplitudeG for most of the
//                                     last second. Earthquakes shake
//                                     continuously; door slams and footsteps
//                                     are short hits with quiet gaps between.
// While the conditions hold but not yet long enough, the state is Warning.
// Once Alarm is reached it is latched: it stays until reset() is called
// (manual reset button), even when the shaking stops.

#pragma once

#include <cstdint>

struct DetectorConfig {
  float sampleRateHz = 100.0f;    // how often update() is called
  float staSeconds = 0.5f;        // short-term average window
  float ltaSeconds = 10.0f;       // long-term average window (also warm-up time)
  float triggerRatio = 3.0f;      // STA/LTA level that counts as "shaking"
  float minAmplitudeG = 0.05f;    // absolute amplitude threshold (g)
  float shakeWindowSeconds = 1.0f;  // window of the shake fraction
  float minShakeFraction = 0.5f;  // share of samples that must be above threshold
  float sustainSeconds = 2.0f;    // how long all conditions must hold
  float ltaFloorG = 0.002f;       // lower limit for LTA, avoids dividing by ~0
};

enum class QuakeState : uint8_t {
  Normal,   // nothing unusual
  Warning,  // conditions met, but not yet for sustainSeconds
  Alarm,    // earthquake detected (latched until reset)
};

// Helper: horizontal magnitude sqrt(ax^2 + ay^2).
float horizontalMagnitude(float ax, float ay);

class QuakeDetector {
 public:
  explicit QuakeDetector(const DetectorConfig& config = DetectorConfig());

  // Feed one sample of the horizontal magnitude (g). Returns the new state.
  QuakeState update(float horizontalG);

  // Leave the Alarm state (manual reset). Averages are kept, counters cleared.
  void reset();

  QuakeState state() const { return state_; }
  bool isWarmedUp() const { return samplesSeen_ >= warmupSamples_; }

  float sta() const { return sta_; }
  float lta() const { return lta_; }
  float ratio() const { return ratio_; }
  float shakeFraction() const { return shakeFraction_; }

  // Largest h seen since the current Warning/Alarm episode started (g).
  float peakG() const { return peakG_; }

 private:
  DetectorConfig config_;
  // Window lengths converted from seconds to samples
  float staSamples_;
  float ltaSamples_;
  float shakeSamples_;
  uint32_t sustainSamples_;
  uint32_t warmupSamples_;

  QuakeState state_;
  uint32_t samplesSeen_;
  uint32_t activeSamples_;  // consecutive samples with all conditions met
  float sta_;
  float lta_;
  float ratio_;
  float shakeFraction_;
  float peakG_;
};
