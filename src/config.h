// config.h - project-wide settings that are not secret and not pin numbers.

#pragma once

#include <stdint.h>

// Load the real secrets if they exist, otherwise the template, so the project
// still compiles on a fresh checkout. A device flashed with the template has
// placeholder credentials and will simply fail to connect.
#if __has_include("secrets.h")
#include "secrets.h"
#else
#warning "include/secrets.h not found: building with placeholder values from secrets.example.h"
#include "secrets.example.h"
#endif

// ---- Sampling and calibration ----
constexpr uint32_t SAMPLE_RATE_HZ = 100;              // sensor readings per second
constexpr uint32_t SAMPLE_PERIOD_MS = 1000 / SAMPLE_RATE_HZ;
constexpr int CALIBRATION_SAMPLES = 2 * SAMPLE_RATE_HZ;  // 2 s of stillness

// ---- Local alarm ----
constexpr uint32_t BUZZER_ON_MS = 400;     // alarm beep pattern: on ...
constexpr uint32_t BUZZER_OFF_MS = 400;    // ... then off
constexpr uint32_t BUTTON_DEBOUNCE_MS = 50;

// ---- Display ----
constexpr uint32_t DISPLAY_PERIOD_MS = 200;  // 5 refreshes per second

// ---- Network ----
constexpr uint32_t WIFI_RETRY_MS = 10000;        // retry Wi-Fi every 10 s when down
constexpr uint32_t MQTT_RETRY_MS = 5000;         // retry MQTT every 5 s when down
constexpr uint32_t TELEMETRY_PERIOD_MS = 1000;   // publish telemetry at 1 Hz
constexpr uint32_t TELEGRAM_POLL_MS = 5000;      // check for /status every 5 s
constexpr uint32_t TELEGRAM_RETRY_MS = 10000;    // wait before re-sending a failed message
constexpr uint32_t SERVER_WARNING_MS = 30000;    // show a server warning for 30 s

// Time zone for NTP (Turkey, UTC+3 all year), POSIX TZ format
constexpr const char* TIME_ZONE = "<+03>-3";
constexpr const char* NTP_SERVER_1 = "pool.ntp.org";
constexpr const char* NTP_SERVER_2 = "time.google.com";

// ---- MQTT topics (all below our personal prefix) ----
#define TOPIC_TELEMETRY MQTT_TOPIC_PREFIX "/telemetry"  // periodic sensor data
#define TOPIC_EVENT     MQTT_TOPIC_PREFIX "/event"      // startup / alarm / reset
#define TOPIC_STATUS    MQTT_TOPIC_PREFIX "/status"     // "online" / "offline" (retained)
#define TOPIC_CMD       MQTT_TOPIC_PREFIX "/cmd"        // commands from the application
