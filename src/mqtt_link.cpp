// mqtt_link.cpp - see mqtt_link.h.

#include "mqtt_link.h"

#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include "certs.h"
#include "config.h"
#include "shared_state.h"

namespace mqtt_link {

namespace {
WiFiClientSecure tlsClient;
PubSubClient client(tlsClient);
uint32_t lastAttemptMs = 0;
bool everAttempted = false;
char clientId[32];

// Called by PubSubClient for every message on a subscribed topic (only
// <prefix>/cmd). Expected payload: {"cmd": "server_warning"}
void onMessage(char* topic, uint8_t* payload, unsigned int length) {
  JsonDocument doc;
  if (deserializeJson(doc, payload, length)) {
    Serial.println("[mqtt] ignored command: invalid JSON");
    return;
  }
  const char* cmd = doc["cmd"] | "";
  if (strcmp(cmd, "server_warning") == 0) {
    // Only informs the user (display + yellow LED). Remote commands can never
    // reset an alarm or switch the lines: that needs the physical button.
    shared::setServerWarning(millis());
    Serial.println("[mqtt] server warning received");
  } else {
    Serial.printf("[mqtt] unknown command '%s'\n", cmd);
  }
}

bool connect() {
  // Last Will: retained "offline" on the status topic if we drop off
  const bool ok = client.connect(clientId, MQTT_USERNAME, MQTT_PASSWORD,
                                 TOPIC_STATUS, 1, true, "offline");
  if (!ok) {
    // state() codes: -2 = network/TLS failed, 4 = bad username/password,
    // 5 = not authorized (see PubSubClient documentation)
    Serial.printf("[mqtt] connect failed, state %d\n", client.state());
    return false;
  }
  client.publish(TOPIC_STATUS, "online", true);
  client.subscribe(TOPIC_CMD);
  Serial.println("[mqtt] connected");
  return true;
}
}  // namespace

void begin() {
  tlsClient.setCACert(MQTT_ROOT_CA);
  // Defaults are 30 s (TCP connect) and 120 s (TLS handshake); a dead broker
  // would freeze the network task that long, so give up after 10 s each
  tlsClient.setConnectionTimeout(10000);  // milliseconds
  tlsClient.setHandshakeTimeout(10);      // seconds
  client.setServer(MQTT_HOST, MQTT_PORT);
  client.setCallback(onMessage);
  client.setBufferSize(512);  // default 256 bytes is too small for telemetry
  client.setKeepAlive(15);    // broker detects a dead device after ~1.5x this
  client.setSocketTimeout(5);

  // Unique client ID from the chip's MAC address, e.g. "quake-dev-a1b2c3"
  const uint64_t mac = ESP.getEfuseMac();
  snprintf(clientId, sizeof(clientId), "quake-dev-%06lx",
           static_cast<unsigned long>((mac >> 24) & 0xFFFFFF));
}

bool maintain(uint32_t nowMs) {
  if (client.connected()) {
    client.loop();  // handle incoming messages and keep-alive pings
    return true;
  }
  if (!everAttempted || nowMs - lastAttemptMs >= MQTT_RETRY_MS) {
    everAttempted = true;
    lastAttemptMs = nowMs;
    return connect();
  }
  return false;
}

bool publish(const char* topic, const char* payload, bool retained) {
  return client.connected() && client.publish(topic, payload, retained);
}

}  // namespace mqtt_link
