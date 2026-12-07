// secrets.example.h - TEMPLATE for include/secrets.h
//
// How to use:
//   1. Copy this file to include/secrets.h
//   2. Fill in your own values in secrets.h
//   3. Never commit secrets.h (it is listed in .gitignore)
//
// This template is committed to git, so it must only contain placeholders.

#pragma once

// Wi-Fi (2.4 GHz network; the ESP32 does not support 5 GHz)
#define WIFI_SSID          "your-wifi-name"
#define WIFI_PASSWORD      "your-wifi-password"

// Telegram bot (token from @BotFather, chat ID of the chat that receives alerts)
#define TELEGRAM_BOT_TOKEN "123456789:replace-with-your-bot-token"
#define TELEGRAM_CHAT_ID   "123456789"

// MQTT broker (EMQX Cloud Serverless deployment address, TLS only on port 8883)
// Use the device's own user from the EMQX console (Access Control >
// Authentication), never a default login.
#define MQTT_HOST          "xxxxxxxxxx.ala.eu-central-1.emqxsl.com"
#define MQTT_PORT          8883
#define MQTT_USERNAME      "your-device-username"
#define MQTT_PASSWORD      "your-device-password"

// Unique personal topic prefix; all topics live under it, e.g. <prefix>/telemetry
#define MQTT_TOPIC_PREFIX  "cmpe4638/<student-id>/quake"
