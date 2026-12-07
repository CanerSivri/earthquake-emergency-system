// mqtt_link.h - MQTT over TLS to HiveMQ Cloud (port 8883).
//
// - TLS: WiFiClientSecure checks the broker certificate against the
//   Let's Encrypt root CAs in certs.h, so the connection is encrypted and we
//   know we talk to the real broker.
// - Login with our own username/password from secrets.h.
// - Last Will: when connecting we tell the broker "if I disappear, publish
//   'offline' on <prefix>/status". After connecting we publish 'online'
//   ourselves. Both are retained, so the application always knows whether
//   the device is online - even if the device loses power.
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
