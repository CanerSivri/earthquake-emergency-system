// wifi_link.cpp - see wifi_link.h.

#include "wifi_link.h"

#include <WiFi.h>

#include "config.h"

namespace wifi_link {

namespace {
uint32_t lastAttemptMs = 0;
bool wasConnected = false;
volatile uint8_t lastReason = 0;  // reason code of the last disconnect

// Called by the Wi-Fi driver whenever a connection attempt fails or drops
void onDisconnected(arduino_event_id_t, arduino_event_info_t info) {
  const uint8_t r = info.wifi_sta_disconnected.reason;
  // 3, 8 and 36 are caused by our own disconnect() before a retry: not a cause
  if (r != 3 && r != 8 && r != 36) lastReason = r;
}

// Diagnostic while offline: is the configured network visible at all?
// Prints channel, signal and security of a match, never the network name.
void reportScan() {
  const int n = WiFi.scanNetworks();
  int match = -1;
  for (int i = 0; i < n; i++) {
    if (WiFi.SSID(i) == WIFI_SSID) { match = i; break; }
  }
  if (match < 0) {
    Serial.printf("[wifi] scan: %d networks visible, configured network NOT among them\n", n);
  } else {
    Serial.printf("[wifi] scan: configured network visible, channel %ld, RSSI %ld dBm, auth type %d\n",
                  (long)WiFi.channel(match), (long)WiFi.RSSI(match), (int)WiFi.encryptionType(match));
  }
  WiFi.scanDelete();
}

// Plain-language hint for the most common reason codes (never prints the SSID)
const char* reasonHint(uint8_t reason) {
  switch (reason) {
    case 201: return "network not found (name wrong, hotspot off, or 5 GHz only)";
    case 210: return "no network with compatible security (WPA3-only?)";
    case 202: return "authentication failed (password wrong?)";
    case 15:
    case 204: return "handshake timeout (password wrong?)";
    case 200: return "beacon timeout (signal lost)";
    case 0:   return "no answer yet";
    default:  return "see ESP-IDF wifi_err_reason_t";
  }
}
}  // namespace

void begin() {
  WiFi.onEvent(onDisconnected, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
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
    Serial.printf("[wifi] not connected, reason %u: %s - retrying\n", lastReason,
                  reasonHint(lastReason));
    WiFi.disconnect();
    reportScan();
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  }
  return connected;
}

int rssi() { return WiFi.status() == WL_CONNECTED ? WiFi.RSSI() : 0; }

}  // namespace wifi_link
