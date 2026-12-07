// messages.h - builds the texts and JSON payloads the device sends.
//
// Kept in one place so the format of every Telegram message and MQTT payload
// is easy to find, and the network code only has to deliver them.

#pragma once

#include <stddef.h>

#include "shared_state.h"

namespace messages {

// Telegram text for an event (startup / alarm / line cut / reset)
void eventText(const Event& e, char* buffer, size_t size);

// Telegram text answering /status
void status(char* buffer, size_t size);

// MQTT JSON for an event, published on <prefix>/event
void eventJson(const Event& e, char* buffer, size_t size);

// MQTT JSON with the latest values, published on <prefix>/telemetry
void telemetryJson(const Snapshot& s, const IntervalStats& stats, int rssi,
                   char* buffer, size_t size);

}  // namespace messages
