// time_sync.cpp - see time_sync.h.

#include "time_sync.h"

#include <Arduino.h>

#include "config.h"

namespace time_sync {

namespace {
bool started = false;
// Any clock value before 2024-01-01 means "not set yet"
constexpr time_t VALID_AFTER = 1704067200;
}  // namespace

void start() {
  if (started) {
    return;
  }
  started = true;
  // Sets the time zone and starts SNTP in the background
  configTzTime(TIME_ZONE, NTP_SERVER_1, NTP_SERVER_2);
}

bool isSynced() { return time(nullptr) > VALID_AFTER; }

time_t toEpoch(uint32_t uptimeMs) {
  if (!isSynced()) {
    return 0;
  }
  const uint32_t ageMs = millis() - uptimeMs;
  return time(nullptr) - static_cast<time_t>(ageMs / 1000);
}

void format(uint32_t uptimeMs, char* buffer, size_t size) {
  const time_t t = toEpoch(uptimeMs);
  if (t == 0) {
    snprintf(buffer, size, "uptime %lu s (clock not synced)",
             static_cast<unsigned long>(uptimeMs / 1000));
    return;
  }
  struct tm local;
  localtime_r(&t, &local);
  strftime(buffer, size, "%Y-%m-%d %H:%M:%S", &local);
}

}  // namespace time_sync
