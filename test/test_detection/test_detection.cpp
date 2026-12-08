// test_detection.cpp - unit tests for calibration and STA/LTA detection,
// run on the computer with: pio test -e native
//
// Every test builds a synthetic accelerometer signal the way the MPU6050 would
// deliver it (in g, 100 samples per second):
//   raw = gravity on Z + small tilt on X/Y + sensor noise + event
// The signal goes through the same chain as on the device:
//   Calibrator -> horizontalMagnitude -> QuakeDetector

#include <unity.h>

#include <cmath>
#include <functional>
#include <random>

#include "calibration.h"
#include "detector.h"

namespace {

constexpr float kRate = 100.0f;         // samples per second
constexpr float kPi = 3.14159265f;
constexpr float kNoiseG = 0.004f;       // MPU6050 noise per axis (std. dev., g)
constexpr float kTiltX = 0.020f;        // offsets from a slightly tilted mount
constexpr float kTiltY = -0.015f;
constexpr float kGravity = 1.0f;
constexpr int kCalibrationSamples = 200;  // 2 s
constexpr float kQuietStart = 15.0f;    // seconds of quiet before each event

// Extra acceleration (g) caused by an event at time t (s) since the event start
using Event = std::function<Vec3(float t)>;

struct RunResult {
  bool alarm = false;
  float alarmTime = -1.0f;    // seconds after the event start
  float peakG = 0.0f;         // detector's peak at the moment of alarm
  float maxRatio = 0.0f;      // highest STA/LTA seen during the event
  float longestWarning = 0.0f;  // longest Warning episode (s) without alarm
  QuakeState finalState = QuakeState::Normal;
};

// Deterministic noise source: the same seed gives the same "random" signal on
// every run, so the tests always behave the same way.
struct Sensor {
  std::mt19937 rng{12345};
  std::normal_distribution<float> noise{0.0f, kNoiseG};

  Vec3 read(const Vec3& event) {
    return {kTiltX + event.x + noise(rng), kTiltY + event.y + noise(rng),
            kGravity + event.z + noise(rng)};
  }
};

// Calibrate on still data, run kQuietStart seconds of quiet, then the event for
// eventSeconds, then afterSeconds of quiet again.
RunResult run(const Event& event, float eventSeconds, float afterSeconds,
              QuakeDetector* detectorOut = nullptr) {
  Sensor sensor;
  Calibrator calibrator(kCalibrationSamples);
  const Vec3 still = {0.0f, 0.0f, 0.0f};
  while (!calibrator.isDone()) {
    calibrator.addSample(sensor.read(still));
  }
  TEST_ASSERT_TRUE(calibrator.isStable());

  QuakeDetector localDetector;
  QuakeDetector& detector = detectorOut ? *detectorOut : localDetector;
  RunResult result;
  const int total =
      static_cast<int>((kQuietStart + eventSeconds + afterSeconds) * kRate);
  int warningRun = 0;

  for (int i = 0; i < total; i++) {
    const float t = i / kRate - kQuietStart;  // time relative to event start
    const bool inEvent = t >= 0.0f && t < eventSeconds;
    const Vec3 extra = inEvent ? event(t) : still;

    const Vec3 a = calibrator.apply(sensor.read(extra));
    const QuakeState state = detector.update(horizontalMagnitude(a.x, a.y));

    if (t >= 0.0f && detector.ratio() > result.maxRatio) {
      result.maxRatio = detector.ratio();
    }
    if (state == QuakeState::Warning) {
      warningRun++;
      if (warningRun / kRate > result.longestWarning) {
        result.longestWarning = warningRun / kRate;
      }
    } else {
      warningRun = 0;
    }
    if (state == QuakeState::Alarm && !result.alarm) {
      result.alarm = true;
      result.alarmTime = t;
      result.peakG = detector.peakG();
    }
  }
  result.finalState = detector.state();
  return result;
}

// ---- Synthetic events -----------------------------------------------------

// Earthquake-like shaking: several low frequencies (1.5-4 Hz) on both
// horizontal axes, amplitude ramping up over 1 s to about 0.15 g.
Vec3 earthquake(float t) {
  const float ramp = t < 1.0f ? t : 1.0f;
  const float amp = 0.15f * ramp;
  const float x = amp * (0.6f * std::sin(2 * kPi * 2.0f * t) +
                         0.4f * std::sin(2 * kPi * 3.3f * t + 1.0f));
  const float y = amp * (0.5f * std::sin(2 * kPi * 1.5f * t + 0.5f) +
                         0.5f * std::sin(2 * kPi * 4.1f * t + 2.0f));
  const float z = 0.3f * amp * std::sin(2 * kPi * 2.7f * t);
  return {x, y, z};
}

// Damped oscillation: a hit that rings at freqHz and dies out with time
// constant tau seconds. Used for door slams and footsteps.
float ringing(float t, float peakG, float freqHz, float tau) {
  if (t < 0.0f) {
    return 0.0f;
  }
  return peakG * std::exp(-t / tau) * std::sin(2 * kPi * freqHz * t);
}

// Door slam: one strong hit (0.8 g peak) ringing at 25 Hz, dying in ~0.2 s.
Vec3 doorSlam(float t) {
  const float r = ringing(t, 0.8f, 25.0f, 0.05f);
  return {r, 0.6f * r, 0.4f * r};
}

// Footsteps: a hit every 0.5 s (2 steps per second), 0.3 g peak each,
// ringing at 15 Hz and dying in ~0.1 s.
Vec3 footsteps(float t) {
  const float sinceStep = std::fmod(t, 0.5f);
  const float r = ringing(sinceStep, 0.3f, 15.0f, 0.03f);
  return {0.7f * r, 0.5f * r, r};
}

Vec3 nothing(float) { return {0.0f, 0.0f, 0.0f}; }

}  // namespace

void setUp() {}
void tearDown() {}

// ---- Calibration tests ----------------------------------------------------

void test_calibration_removes_gravity_and_tilt() {
  Sensor sensor;
  Calibrator calibrator(kCalibrationSamples);
  while (!calibrator.isDone()) {
    calibrator.addSample(sensor.read({0.0f, 0.0f, 0.0f}));
  }
  TEST_ASSERT_TRUE(calibrator.isStable());

  const Vec3 off = calibrator.offset();
  TEST_ASSERT_FLOAT_WITHIN(0.002f, kTiltX, off.x);
  TEST_ASSERT_FLOAT_WITHIN(0.002f, kTiltY, off.y);
  TEST_ASSERT_FLOAT_WITHIN(0.002f, kGravity, off.z);

  // After applying the offset, a reading at rest is close to zero
  const Vec3 a = calibrator.apply({kTiltX, kTiltY, kGravity});
  TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.0f, a.x);
  TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.0f, a.y);
  TEST_ASSERT_FLOAT_WITHIN(0.002f, 0.0f, a.z);
}

void test_calibration_rejects_movement() {
  Sensor sensor;
  Calibrator calibrator(kCalibrationSamples);
  for (int i = 0; i < kCalibrationSamples; i++) {
    calibrator.addSample(sensor.read(earthquake(i / kRate + 1.0f)));
  }
  TEST_ASSERT_TRUE(calibrator.isDone());
  TEST_ASSERT_FALSE(calibrator.isStable());
}

// ---- Detection tests ------------------------------------------------------

void test_earthquake_triggers_alarm() {
  const RunResult r = run(earthquake, 10.0f, 5.0f);
  TEST_ASSERT_TRUE_MESSAGE(r.alarm, "earthquake must trigger");
  // Not before the 2 s sustain time, and not much later than that
  TEST_ASSERT_TRUE(r.alarmTime >= 2.0f);
  TEST_ASSERT_TRUE(r.alarmTime <= 4.0f);
  // The reported peak is in the range of the simulated shaking
  TEST_ASSERT_TRUE(r.peakG > 0.08f);
  TEST_ASSERT_TRUE(r.peakG < 0.25f);
}

void test_alarm_is_latched_until_reset() {
  QuakeDetector detector;
  // 10 s of shaking followed by 30 s of quiet
  const RunResult r = run(earthquake, 10.0f, 30.0f, &detector);
  TEST_ASSERT_TRUE(r.alarm);
  TEST_ASSERT_EQUAL(static_cast<int>(QuakeState::Alarm),
                    static_cast<int>(r.finalState));

  detector.reset();
  TEST_ASSERT_EQUAL(static_cast<int>(QuakeState::Normal),
                    static_cast<int>(detector.state()));
  TEST_ASSERT_EQUAL_FLOAT(0.0f, detector.peakG());
}

void test_pure_noise_does_not_trigger() {
  const RunResult r = run(nothing, 60.0f, 0.0f);
  TEST_ASSERT_FALSE_MESSAGE(r.alarm, "noise must not trigger");
  TEST_ASSERT_EQUAL_FLOAT(0.0f, r.longestWarning);
}

void test_door_slam_does_not_trigger() {
  const RunResult r = run(doorSlam, 0.5f, 20.0f);
  TEST_ASSERT_FALSE_MESSAGE(r.alarm, "door slam must not trigger");
}

void test_footsteps_do_not_trigger() {
  const RunResult r = run(footsteps, 20.0f, 5.0f);
  TEST_ASSERT_FALSE_MESSAGE(r.alarm, "footsteps must not trigger");
}

void test_short_shake_does_not_trigger() {
  // Real shaking, but only for 1.5 s: shorter than the 2 s sustain time
  const RunResult r = run(earthquake, 1.5f, 10.0f);
  TEST_ASSERT_FALSE_MESSAGE(r.alarm, "short shake must not trigger");
}

// Seen on the real board (2026-12-08): a short bump (the module was touched)
// pushed the ratio above 3, and afterwards the resting level stayed a little
// higher than before (module settled at a slightly different tilt), already
// above 3 x the old LTA. The ratio must come back below the trigger level
// once the LTA has absorbed the new level; it must not stay locked high.
void test_small_lasting_offset_does_not_lock_ratio() {
  QuakeDetector detector;
  for (int i = 0; i < 15 * 100; i++) detector.update(0.0028f);  // rest, 15 s
  for (int i = 0; i < 1 * 100; i++) detector.update(0.15f);      // bump, 1 s
  for (int i = 0; i < 60 * 100; i++) detector.update(0.0105f);   // new level, 60 s
  TEST_ASSERT_EQUAL(QuakeState::Normal, detector.state());
  TEST_ASSERT_LESS_THAN_FLOAT(1.5f, detector.ratio());
}

void test_vertical_only_shaking_does_not_trigger() {
  // Strong up-and-down vibration only: Z is not the trigger signal
  const Event vertical = [](float t) {
    return Vec3{0.0f, 0.0f, 0.2f * std::sin(2 * kPi * 3.0f * t)};
  };
  const RunResult r = run(vertical, 10.0f, 5.0f);
  TEST_ASSERT_FALSE_MESSAGE(r.alarm, "vertical shaking must not trigger");
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_calibration_removes_gravity_and_tilt);
  RUN_TEST(test_calibration_rejects_movement);
  RUN_TEST(test_earthquake_triggers_alarm);
  RUN_TEST(test_alarm_is_latched_until_reset);
  RUN_TEST(test_pure_noise_does_not_trigger);
  RUN_TEST(test_door_slam_does_not_trigger);
  RUN_TEST(test_footsteps_do_not_trigger);
  RUN_TEST(test_short_shake_does_not_trigger);
  RUN_TEST(test_vertical_only_shaking_does_not_trigger);
  RUN_TEST(test_small_lasting_offset_does_not_lock_ratio);
  return UNITY_END();
}
