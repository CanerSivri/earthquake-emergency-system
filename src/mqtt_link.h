// mqtt_link.h - MQTT over TLS to EMQX Cloud Serverless (port 8883).
//
// - TLS: WiFiClientSecure checks the broker certificate against the
//   EMQX root CA in certs.h (DigiCert Global Root G2), so the connection is
//   encrypted and we know we talk to the real broker.
// - Login with our own username/password from secrets.h.
// - Last Will: when connecting we tell the broker "if I disappear, publish
//   'offline' on <prefix>/status". After connecting we publish 'online'
//   ourselves. Both are retained, so the application always knows whether
//   the device is online - even if the device loses power.
// - Client ID "quake-dev-<chip id>": unique per device and different from
//   the application's "quake-app-..." (a broker disconnects an older client
//   when a new one connects with the same ID).
// - Subscribes to <prefix>/cmd for commands from our application.
//
// Only used by the network task. A (re)connection attempt can take a few
// seconds, which is fine there because the safety task runs separately.

#pragma once

#include <stdint.h>

namespace mqtt_link {

void begin();

// Reconnects if needed (at most every MQTT_RETRY_MS) and processes incoming
// messages. Call often. Returns true while connected.
bool maintain(uint32_t nowMs);

bool publish(const char* topic, const char* payload, bool retained = false);

}  // namespace mqtt_link
