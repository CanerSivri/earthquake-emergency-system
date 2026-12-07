// time_sync.h - real clock time from the internet (NTP).
//
// The ESP32 has no battery-backed clock: after power-up it only knows how many
// milliseconds have passed since boot (millis()). Once Wi-Fi is up, SNTP gets
// the current time from an NTP server in the background.
//
// Events store millis() when they happen. When a message is sent later (maybe
// after an offline period), the clock time of the event is reconstructed as
//   event time = now - (millis() now - millis() at the event)
// so even notifications delivered late show the correct time.

#pragma once

#include <stddef.h>
#include <stdint.h>
#include <time.h>

namespace time_sync {

// Start SNTP (once, when Wi-Fi is up for the first time). Non-blocking.
void start();

// True once the clock has been set by NTP.
bool isSynced();

// Unix time (seconds since 1970) of a moment given as millis(); 0 if the
// clock is not synced yet.
time_t toEpoch(uint32_t uptimeMs);

// Human-readable time of a millis() moment, e.g. "2026-12-07 15:42:10", or
// "uptime 123 s" when the clock is not synced.
void format(uint32_t uptimeMs, char* buffer, size_t size);

}  // namespace time_sync
