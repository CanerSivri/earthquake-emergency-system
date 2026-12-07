// shared_state.cpp - see shared_state.h.

#include "shared_state.h"

#include <atomic>
#include <cmath>

#include "config.h"

const char* stateName(SystemState state) {
  switch (state) {
    case SystemState::Calibrating: return "CALIBRATING";
    case SystemState::Normal: return "NORMAL";
    case SystemState::Warning: return "WARNING";
    case SystemState::Alarm: return "ALARM";
  }
  return "?";
}

const char* eventName(EventType type) {
  switch (type) {
    case EventType::Startup: return "startup";
    case EventType::Alarm: return "alarm";
    case EventType::LineCut: return "line_cut";
    case EventType::Reset: return "reset";
  }
  return "?";
}

namespace shared {

namespace {
// A spinlock protects the snapshot and the statistics. Holding it only for a
// struct copy keeps the waiting time in the microsecond range.
portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
Snapshot snapshot;

// Running sums for the current telemetry interval
float peakH = 0;
float peakZ = 0;
float maxRatio = 0;
double sumSquaresH = 0;
uint32_t sampleCount = 0;

constexpr int QUEUE_LENGTH = 16;  // room for several alarms with all line messages
QueueHandle_t telegramEvents = nullptr;
QueueHandle_t mqttEvents = nullptr;

std::atomic<bool> wifiUp{false};
std::atomic<bool> mqttUp{false};
std::atomic<uint32_t> serverWarningMs{0};
std::atomic<bool> serverWarningSet{false};
}  // namespace

void begin() {
  telegramEvents = xQueueCreate(QUEUE_LENGTH, sizeof(Event));
  mqttEvents = xQueueCreate(QUEUE_LENGTH, sizeof(Event));
}

void writeSnapshot(const Snapshot& s) {
  portENTER_CRITICAL(&lock);
  snapshot = s;
  portEXIT_CRITICAL(&lock);
}

Snapshot readSnapshot() {
  portENTER_CRITICAL(&lock);
  const Snapshot copy = snapshot;
  portEXIT_CRITICAL(&lock);
  return copy;
}

void addSample(float h, float z, float ratio) {
  const float absZ = std::fabs(z);
  portENTER_CRITICAL(&lock);
  if (h > peakH) peakH = h;
  if (absZ > peakZ) peakZ = absZ;
  if (ratio > maxRatio) maxRatio = ratio;
  sumSquaresH += static_cast<double>(h) * h;
  sampleCount++;
  portEXIT_CRITICAL(&lock);
}

IntervalStats takeStats() {
  IntervalStats stats;
  portENTER_CRITICAL(&lock);
  stats.peakH = peakH;
  stats.peakZ = peakZ;
  stats.maxRatio = maxRatio;
  stats.samples = sampleCount;
  const double sum = sumSquaresH;
  peakH = 0;
  peakZ = 0;
  maxRatio = 0;
  sumSquaresH = 0;
  sampleCount = 0;
  portEXIT_CRITICAL(&lock);
  // The square root is done outside the lock to keep the lock short
  stats.rmsH = stats.samples ? static_cast<float>(std::sqrt(sum / stats.samples)) : 0;
  return stats;
}

void postEvent(const Event& e) {
  // Timeout 0: if a queue is full the event is lost, but the safety task
  // never waits. With 16 slots this only happens after a very long outage.
  xQueueSend(telegramEvents, &e, 0);
  xQueueSend(mqttEvents, &e, 0);
}

QueueHandle_t telegramQueue() { return telegramEvents; }
QueueHandle_t mqttQueue() { return mqttEvents; }

void setWifiConnected(bool on) { wifiUp = on; }
bool wifiConnected() { return wifiUp; }
void setMqttConnected(bool on) { mqttUp = on; }
bool mqttConnected() { return mqttUp; }

void setServerWarning(uint32_t nowMs) {
  serverWarningMs = nowMs;
  serverWarningSet = true;
}

bool serverWarningActive(uint32_t nowMs) {
  return serverWarningSet && nowMs - serverWarningMs < SERVER_WARNING_MS;
}

}  // namespace shared
