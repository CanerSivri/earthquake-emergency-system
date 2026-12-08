// telegram.cpp - see telegram.h.

#include "telegram.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>

#include "certs.h"
#include "config.h"
#include "messages.h"

namespace telegram {

namespace {
constexpr const char* API_BASE = "https://api.telegram.org/bot" TELEGRAM_BOT_TOKEN;
// Short timeouts: while a request runs, the network task cannot service MQTT.
// Worst case for one request: 4 s TCP connect + 5 s TLS handshake + 5 s
// response = 14 s, well below the MQTT keep-alive limit (1.5 x 15 s = 22.5 s)
// and the app's 30 s offline timeout.
constexpr uint32_t CONNECT_TIMEOUT_MS = 4000;
constexpr uint32_t HTTP_TIMEOUT_MS = 5000;
constexpr uint32_t TLS_HANDSHAKE_TIMEOUT_S = 5;

WiFiClientSecure tlsClient;
bool tlsReady = false;
int64_t nextUpdateId = 0;  // Telegram "offset": first update we have not seen

void prepareTls() {
  if (!tlsReady) {
    tlsClient.setCACert(TELEGRAM_ROOT_CA);
    tlsClient.setHandshakeTimeout(TLS_HANDSHAKE_TIMEOUT_S);  // default 120 s
    tlsReady = true;
  }
}
}  // namespace

bool send(const char* text) {
  prepareTls();

  // ArduinoJson builds the body so quotes/newlines in the text are escaped
  JsonDocument body;
  body["chat_id"] = TELEGRAM_CHAT_ID;
  body["text"] = text;
  String payload;
  serializeJson(body, payload);

  HTTPClient http;
  http.setConnectTimeout(CONNECT_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  if (!http.begin(tlsClient, String(API_BASE) + "/sendMessage")) {
    return false;
  }
  http.addHeader("Content-Type", "application/json");
  const int code = http.POST(payload);
  http.end();

  if (code != 200) {
    Serial.printf("[telegram] send failed, HTTP %d\n", code);
    return false;
  }
  return true;
}

bool poll() {
  prepareTls();

  // timeout=0: answer immediately even if there is nothing new
  String url = String(API_BASE) + "/getUpdates?timeout=0&limit=5&offset=" +
               String(static_cast<long long>(nextUpdateId));
  HTTPClient http;
  http.setConnectTimeout(CONNECT_TIMEOUT_MS);
  http.setTimeout(HTTP_TIMEOUT_MS);
  if (!http.begin(tlsClient, url)) {
    return false;
  }
  const int code = http.GET();
  if (code != 200) {
    http.end();
    Serial.printf("[telegram] poll failed, HTTP %d\n", code);
    return false;
  }

  // Keep only the fields we need, to save memory
  JsonDocument filter;
  filter["result"][0]["update_id"] = true;
  filter["result"][0]["message"]["chat"]["id"] = true;
  filter["result"][0]["message"]["text"] = true;
  JsonDocument doc;
  const DeserializationError err = deserializeJson(
      doc, http.getStream(), DeserializationOption::Filter(filter));
  http.end();
  if (err) {
    Serial.printf("[telegram] bad response: %s\n", err.c_str());
    return false;
  }

  const long long allowedChat = atoll(TELEGRAM_CHAT_ID);
  for (JsonObject update : doc["result"].as<JsonArray>()) {
    // Move the offset forward so this update is not delivered again
    nextUpdateId = update["update_id"].as<long long>() + 1;

    const long long chat = update["message"]["chat"]["id"].as<long long>();
    const char* text = update["message"]["text"] | "";
    if (chat != allowedChat) {
      continue;  // ignore everybody except our own chat
    }
    if (strncmp(text, "/status", 7) == 0) {
      char reply[384];
      messages::status(reply, sizeof(reply));
      send(reply);
    } else if (strncmp(text, "/start", 6) == 0 || strncmp(text, "/help", 5) == 0) {
      send("Earthquake detector bot.\n/status - current state of the device");
    }
  }
  return true;
}

}  // namespace telegram
