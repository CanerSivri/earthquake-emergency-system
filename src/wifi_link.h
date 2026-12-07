// wifi_link.h - keeps the ESP32 connected to the Wi-Fi network.
//
// Non-blocking: begin() only starts the connection attempt; maintain() is
// called repeatedly and starts a new attempt every WIFI_RETRY_MS while the
// connection is down. (Named wifi_link, not wifi, because macOS file names
// are case-insensitive and "wifi.h" would hide the library's "WiFi.h".)

#pragma once

#include <stdint.h>

namespace wifi_link {

void begin();

// Returns true while connected.
bool maintain(uint32_t nowMs);

// Signal strength in dBm (e.g. -60), 0 when not connected.
int rssi();

}  // namespace wifi_link
