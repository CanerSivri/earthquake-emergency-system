// network_task.cpp - see network_task.h.
//
// One loop iteration (every 20 ms):
//   1. keep Wi-Fi connected; start NTP when it comes up
//   2. keep MQTT connected; publish queued events and 1 Hz telemetry
//   3. send ONE queued Telegram notification, or else poll for /status
// At most one Telegram HTTPS request per iteration: between two requests the
// loop always comes back to MQTT (keep-alive and telemetry), so a burst of
// alarm messages on a slow network cannot make the device look offline.
// Offline behaviour: telemetry is skipped (it is only "the latest value"),
// events stay in their queues and are delivered once the connection is back.

#include "network_task.h"

#include <Arduino.h>

#include "config.h"
#include "messages.h"
#include "mqtt_link.h"
#include "shared_state.h"
#include "telegram.h"
#include "time_sync.h"
#include "wifi_link.h"

namespace {

// After Wi-Fi comes up, wait this long for NTP before sending events, so
// messages carry the real time. After that they are sent anyway.
constexpr uint32_t WAIT_FOR_CLOCK_MS = 15000;

uint32_t wifiUpSinceMs = 0;
bool wifiWasUp = false;
uint32_t lastTelemetryMs = 0;
uint32_t lastPollMs = 0;
uint32_t lastTelegramFailMs = 0;
bool telegramFailed = false;

bool clockReadyForEvents(uint32_t nowMs) {
  return time_sync::isSynced() || nowMs - wifiUpSinceMs >= WAIT_FOR_CLOCK_MS;
}

// Publish all queued events. An event is removed from the queue only after
// it was published, so nothing is lost while offline.
void flushMqttEvents() {
  Event e;
  char json[192];
  while (xQueuePeek(shared::mqttQueue(), &e, 0) == pdTRUE) {
    messages::eventJson(e, json, sizeof(json));
    if (!mqtt_link::publish(TOPIC_EVENT, json)) {
      return;  // try again in a later iteration
    }
    xQueueReceive(shared::mqttQueue(), &e, 0);
  }
}

void publishTelemetry() {
  const Snapshot s = shared::readSnapshot();
  const IntervalStats stats = shared::takeStats();
  char json[320];
  messages::telemetryJson(s, stats, wifi_link::rssi(), json, sizeof(json));
  mqtt_link::publish(TOPIC_TELEMETRY, json);
}

// Send at most one queued Telegram message per call (each takes ~1-3 s,
// at most ~14 s). Returns true if an HTTPS request was made.
bool flushTelegramEvent(uint32_t nowMs) {
  if (telegramFailed && nowMs - lastTelegramFailMs < TELEGRAM_RETRY_MS) {
    return false;  // wait a bit after a failure instead of retrying immediately
  }
  Event e;
  if (xQueuePeek(shared::telegramQueue(), &e, 0) != pdTRUE) {
    return false;
  }
  char text[320];
  messages::eventText(e, text, sizeof(text));
  if (telegram::send(text)) {
    xQueueReceive(shared::telegramQueue(), &e, 0);
    telegramFailed = false;
  } else {
    telegramFailed = true;
    lastTelegramFailMs = nowMs;
  }
  return true;
}

void networkTask(void*) {
  wifi_link::begin();
  mqtt_link::begin();

  for (;;) {
    const uint32_t nowMs = millis();
    const bool wifiUp = wifi_link::maintain(nowMs);
    shared::setWifiConnected(wifiUp);

    if (wifiUp && !wifiWasUp) {
      wifiUpSinceMs = nowMs;
      time_sync::start();
    }
    wifiWasUp = wifiUp;

    // Interval statistics are taken every second even when offline, so each
    // telemetry message covers only the last second
    const bool telemetryDue = nowMs - lastTelemetryMs >= TELEMETRY_PERIOD_MS;
    if (telemetryDue) {
      lastTelemetryMs = nowMs;
    }

    if (wifiUp) {
      const bool mqttUp = mqtt_link::maintain(nowMs);
      shared::setMqttConnected(mqttUp);
      const bool eventsAllowed = clockReadyForEvents(nowMs);

      if (mqttUp && eventsAllowed) {
        flushMqttEvents();
      }
      if (mqttUp && telemetryDue) {
        publishTelemetry();
      } else if (telemetryDue) {
        shared::takeStats();  // discard
      }

      bool telegramBusy = false;
      if (eventsAllowed) {
        telegramBusy = flushTelegramEvent(nowMs);
      }
      // Poll only in an iteration without a send, and only when no
      // notification is waiting (sending them has priority)
      const bool messagesWaiting =
          uxQueueMessagesWaiting(shared::telegramQueue()) > 0;
      if (!telegramBusy && !messagesWaiting &&
          nowMs - lastPollMs >= TELEGRAM_POLL_MS) {
        lastPollMs = nowMs;
        telegram::poll();
      }
    } else {
      shared::setMqttConnected(false);
      if (telemetryDue) {
        shared::takeStats();  // discard
      }
    }

    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

}  // namespace

void startNetworkTask() {
  // Core 0 (where the Wi-Fi driver also runs), priority 1. TLS needs a larger
  // stack than the default.
  xTaskCreatePinnedToCore(networkTask, "network", 10240, nullptr, 1, nullptr, 0);
}
