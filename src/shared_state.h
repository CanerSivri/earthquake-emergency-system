// shared_state.h - the only place where the safety task and the network /
// display code exchange data.
//
// The firmware runs as separate FreeRTOS tasks:
//   safety task  (core 1, high priority): sensor -> detection -> relays/LEDs/buzzer
//   network task (core 0, low priority) : Wi-Fi, NTP, MQTT, Telegram
//   loop()       (core 1, low priority) : OLED display
// Rule: the safety task NEVER waits for the others. It only
//   - copies a small snapshot into shared memory (a few microseconds), and
//   - puts events into queues with a timeout of 0 (if a queue is full, the
//     event is dropped instead of blocking).
// The network task takes events from the queues when it is online, so
// notifications that happened offline are sent after the connection returns.

#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

enum class SystemState : uint8_t {
  Calibrating,  // learning the gravity offset; detection not active yet
  Normal,       // monitoring, nothing unusual
  Warning,      // detector conditions met, not yet long enough
  Alarm,        // earthquake detected, lines cut, waiting for manual reset
};

const char* stateName(SystemState state);

// Latest values produced by the safety task (for display and /status)
struct Snapshot {
  SystemState state = SystemState::Calibrating;
  bool sensorOk = false;       // false = MPU6050 not answering
  bool calibrationRetry = false;  // last calibration failed (device moved)
  bool warmedUp = false;       // detector's long-term average is ready
  bool linesSupplied = false;  // relays: true = electricity/water on
  float horizontalG = 0;       // latest sqrt(ax^2 + ay^2) after calibration
  float verticalG = 0;         // latest Z after calibration
  float sta = 0;
  float lta = 0;
  float ratio = 0;
  float alarmPeakG = 0;        // peak horizontal acceleration of the alarm
  uint32_t alarmUptimeMs = 0;  // when the alarm started (millis)
};

// Statistics of the samples since the last telemetry message
struct IntervalStats {
  float peakH = 0;  // largest horizontal magnitude (g)
  float rmsH = 0;   // root mean square of the horizontal magnitude (g)
  float peakZ = 0;  // largest |Z| (g)
  float maxRatio = 0;  // highest STA/LTA ratio
  uint32_t samples = 0;
};

enum class EventType : uint8_t {
  Startup,  // first calibration finished, system armed
  Alarm,    // earthquake detected, lines being cut
  LineCut,  // one supply line's relay confirmed in the "cut off" state
  Reset,    // manual reset done, recalibrated, lines restored
};

struct Event {
  EventType type;
  uint32_t uptimeMs;  // millis() when it happened (converted to clock time later)
  float peakG;        // for Alarm: peak horizontal acceleration
  uint8_t line = 0;   // for LineCut: index into SUPPLY_LINES
};

const char* eventName(EventType type);

namespace shared {

// Create the queues. Call once in setup() before starting the tasks.
void begin();

// --- written by the safety task ---
void writeSnapshot(const Snapshot& s);
void addSample(float horizontalG, float verticalG, float ratio);
void postEvent(const Event& e);  // never blocks

// --- read by the network task / display ---
Snapshot readSnapshot();
IntervalStats takeStats();  // returns the stats and starts a new interval
QueueHandle_t telegramQueue();
QueueHandle_t mqttQueue();

// --- network status, written by the network task ---
void setWifiConnected(bool on);
bool wifiConnected();
void setMqttConnected(bool on);
bool mqttConnected();
void setServerWarning(uint32_t nowMs);  // command received from the app
bool serverWarningActive(uint32_t nowMs);

}  // namespace shared
