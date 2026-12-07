// wifi_link.cpp - see wifi_link.h.

#include "wifi_link.h"

#include <WiFi.h>

#include "config.h"

namespace wifi_link {

namespace {
uint32_t lastAttemptMs = 0;
bool wasConnected = false;
}  // namespace

void begin() {
  WiFi.mode(WIFI_STA);  // station = normal client, no access point
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  lastAttemptMs = millis();
}

bool maintain(uint32_t nowMs) {
  const bool connected = WiFi.status() == WL_CONNECTED;

  if (connected != wasConnected) {
    wasConnected = connected;
    if (connected) {
      Serial.printf("[wifi] connected, IP %s\n", WiFi.localIP().toString().c_str());
    } else {
      Serial.println("[wifi] disconnected");
    }
  }

  if (!connected && nowMs - lastAttemptMs >= WIFI_RETRY_MS) {
    lastAttemptMs = nowMs;
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
  return connected;
}

int rssi() { return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0; }

}  // namespace wifi_link
