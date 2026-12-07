// safety_task.cpp - see safety_task.h.
//
// State machine:
//
//   CALIBRATING --(2 s still)--> NORMAL <--> WARNING --(2 s sustained)--> ALARM
//        ^                                                                  |
//        +-------------------- reset button pressed -----------------------+
//
// - CALIBRATING: lines stay cut; if the device moved, calibration repeats.
// - Entering ALARM: both relays cut off, buzzer on, red LED, Alarm event.
// - ALARM is left only by the button. The system then recalibrates (the
//   sensor may have shifted during the quake) and only afterwards restores
//   the lines and sends a Reset event.

#include "safety_task.h"

#include <Arduino.h>
#include <Wire.h>

#include "actuators.h"
#include "button.h"
#include "calibration.h"
#include "config.h"
#include "detector.h"
#include "pins.h"
#include "sensor.h"
#include "shared_state.h"
#include "supply_lines.h"

namespace {

constexpr int SENSOR_ERROR_LIMIT = SAMPLE_RATE_HZ;  // 1 s of failed reads
constexpr uint32_t SENSOR_RETRY_MS = 1000;

Mpu6050 sensor(Wire);
Calibrator calibrator(CALIBRATION_SAMPLES);
DetectorConfig detectorConfig;  // defaults, tested in test/test_detection
QuakeDetector detector(detectorConfig);
Button resetButton(PIN_RESET_BUTTON);

Snapshot snap;
bool firstCalibration = true;  // first one sends Startup, later ones Reset
int sensorErrors = 0;
uint32_t lastSensorRetryMs = 0;
// Which lines have been confirmed as cut (and notified) in the current alarm
bool lineCutReported[SUPPLY_LINE_COUNT] = {};

void enterAlarm(uint32_t nowMs) {
  actuators::setLinesSupplied(false);  // the cutoff: every line in SUPPLY_LINES
  actuators::setAlarmSound(true);
  snap.state = SystemState::Alarm;
  snap.alarmUptimeMs = nowMs;
  snap.alarmPeakG = detector.peakG();
  shared::postEvent({EventType::Alarm, nowMs, snap.alarmPeakG});
  Serial.printf("[safety] ALARM: peak %.3f g\n", snap.alarmPeakG);
  for (bool& reported : lineCutReported) {
    reported = false;
  }
}

// While in ALARM: for every line whose relay pin is confirmed at the "cut off"
// level, queue one LineCut notification (once per line per alarm). Runs in
// the same loop iteration as enterAlarm(), so the line messages follow the
// earthquake message in the queue. A line that is not confirmed yet is
// checked again in the next iteration (10 ms later).
void reportCutLines(uint32_t nowMs) {
  for (size_t i = 0; i < SUPPLY_LINE_COUNT; i++) {
    if (!lineCutReported[i] && actuators::isLineCut(i)) {
      lineCutReported[i] = true;
      Event e{EventType::LineCut, nowMs, 0.0f};
      e.line = static_cast<uint8_t>(i);
      shared::postEvent(e);
      Serial.printf("[safety] %s line cut off (relay channel %d)\n",
                    SUPPLY_LINES[i].name, SUPPLY_LINES[i].relayChannel);
    }
  }
}

void finishCalibration(uint32_t nowMs) {
  if (!calibrator.isStable()) {
    // Device moved during calibration: try again, lines stay as they are
    snap.calibrationRetry = true;
    calibrator.reset();
    Serial.println("[safety] calibration unstable, retrying");
    return;
  }
  snap.calibrationRetry = false;
  detector = QuakeDetector(detectorConfig);  // fresh averages and warm-up
  actuators::setLinesSupplied(true);
  snap.state = SystemState::Normal;
  shared::postEvent({firstCalibration ? EventType::Startup : EventType::Reset,
                     nowMs, 0.0f});
  firstCalibration = false;
  const Vec3 off = calibrator.offset();
  Serial.printf("[safety] calibrated: offset x=%.3f y=%.3f z=%.3f g\n", off.x,
                off.y, off.z);
}

void handleSample(const Vec3& raw, uint32_t nowMs) {
  if (snap.state == SystemState::Calibrating) {
    calibrator.addSample(raw);
    if (calibrator.isDone()) {
      finishCalibration(nowMs);
    }
    return;
  }

  const Vec3 a = calibrator.apply(raw);  // gravity and bias removed
  const float h = horizontalMagnitude(a.x, a.y);
  const QuakeState quake = detector.update(h);
  shared::addSample(h, a.z, detector.ratio());

  snap.horizontalG = h;
  snap.verticalG = a.z;
  snap.sta = detector.sta();
  snap.lta = detector.lta();
  snap.ratio = detector.ratio();
  snap.warmedUp = detector.isWarmedUp();

  if (snap.state == SystemState::Alarm) {
    snap.alarmPeakG = detector.peakG();  // keeps growing while it shakes
  } else if (quake == QuakeState::Alarm) {
    enterAlarm(nowMs);
  } else {
    snap.state = (quake == QuakeState::Warning) ? SystemState::Warning
                                                : SystemState::Normal;
  }
}

void readSensor(uint32_t nowMs) {
  if (!snap.sensorOk) {
    // Sensor missing or failed: retry once per second, no detection meanwhile
    if (nowMs - lastSensorRetryMs >= SENSOR_RETRY_MS) {
      lastSensorRetryMs = nowMs;
      snap.sensorOk = sensor.begin();
      sensorErrors = 0;
    }
    return;
  }

  Vec3 raw;
  if (sensor.read(raw)) {
    sensorErrors = 0;
    handleSample(raw, nowMs);
  } else if (++sensorErrors >= SENSOR_ERROR_LIMIT) {
    snap.sensorOk = false;
    Serial.println("[safety] MPU6050 not responding");
  }
}

void handleButton(uint32_t nowMs) {
  if (!resetButton.pressed(nowMs) || snap.state != SystemState::Alarm) {
    return;
  }
  // Manual reset: silence the alarm and recalibrate. The lines stay cut
  // until the new calibration has finished successfully.
  actuators::setAlarmSound(false);
  calibrator.reset();
  snap.state = SystemState::Calibrating;
  snap.alarmPeakG = 0;
  Serial.println("[safety] reset button pressed, recalibrating");
}

void updateLeds(uint32_t nowMs) {
  const bool blink = (nowMs / 500) % 2 == 0;
  const SystemState st = snap.state;
  const bool problem = !snap.sensorOk || !shared::wifiConnected() ||
                       shared::serverWarningActive(nowMs);

  actuators::setGreen(st == SystemState::Normal && snap.sensorOk);
  actuators::setRed(st == SystemState::Alarm);
  actuators::setYellow(st == SystemState::Warning || problem ||
                       (st == SystemState::Calibrating && blink));
}

void safetyTask(void*) {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 400000);  // 400 kHz fast mode
  resetButton.begin();
  snap.sensorOk = sensor.begin();
  if (!snap.sensorOk) {
    Serial.println("[safety] MPU6050 not found, will keep retrying");
  }

  // vTaskDelayUntil wakes the task at fixed 10 ms steps, independent of how
  // long one loop iteration took
  TickType_t lastWake = xTaskGetTickCount();
  for (;;) {
    const uint32_t nowMs = millis();
    readSensor(nowMs);
    if (snap.state == SystemState::Alarm) {
      reportCutLines(nowMs);
    }
    handleButton(nowMs);
    updateLeds(nowMs);
    actuators::updateBuzzer(nowMs);
    snap.linesSupplied = actuators::linesSupplied();
    shared::writeSnapshot(snap);
    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS));
  }
}

}  // namespace

void startSafetyTask() {
  // Core 1, priority 5 (higher than loop() and the network task, which use 1)
  xTaskCreatePinnedToCore(safetyTask, "safety", 4096, nullptr, 5, nullptr, 1);
}
